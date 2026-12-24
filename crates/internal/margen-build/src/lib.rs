//! Shared build-script logic for Margen's native crates.
//!
//! Every native crate vendors the exact upstream (WebKit) files it needs under `native/`, mirroring
//! upstream paths (`native/Source/WTF/wtf/...`, `native/Source/WebCore/css/parser/...`). This helper sets
//! the compiler flags WebKit expects and the include roots for the crate itself and the native roots of
//! the crates it depends on, and regenerates the small forwarding headers (`<WebCore/X.h>`) that the
//! upstream build creates from `native/forwarding.tsv`.
//!
//! Native roots are transitive. `configure` publishes the crate's whole ordered root list as
//! `cargo:roots=<own>:<dep>:...` (Cargo hands it to direct dependents as `DEP_<LINKS>_ROOTS`), so a crate
//! names only its direct native dependencies and still sees every crate below them: inserting a crate
//! under cssparse changes cssparse's build script and nothing above it. `cargo:root` (the crate's own
//! root, `DEP_<LINKS>_ROOT`) is still read as a fallback for crates that do not publish `roots`.
//!
//! Headers that live outside the native-root scheme, Skia's, are published by their crate as `cargo:include` (include
//! directories) and `cargo:defines` (definitions the headers must be compiled with). A crate that includes them
//! names that crate with [`Native::headers`]; `configure` then republishes the same two values for its own
//! dependents, so a crate that sees such a header through a lower crate's headers gets the directories and
//! definitions without a Cargo dependency of its own, the way it gets the native roots.

use std::collections::BTreeSet;
use std::ffi::{OsStr, OsString};
use std::fs;
use std::path::{Component, Path, PathBuf};

mod ffi;
pub mod lto;

pub use ffi::Ffi;

/// Whether the crate is being built for a target with no operating system (`thumbv7em-none-eabihf`,
/// `wasm32-unknown-unknown`), which Cargo tells build scripts in `CARGO_CFG_TARGET_OS`.
pub fn no_os() -> bool {
    std::env::var("CARGO_CFG_TARGET_OS").is_ok_and(|os| os == "none" || os == "unknown")
}

/// Lays out structures the way clang does everywhere else, also on Windows, where it follows Microsoft's compiler: there
/// neighbouring bit-fields of different types do not share storage, which makes some of WebKit's structures larger than
/// WebKit checks they are. All C++ that shares structures must agree on this, so [`Native::configure`] applies it, and a
/// crate whose C++ is not configured there (margen-skia) calls this itself.
pub fn one_struct_layout(build: &mut cc::Build) {
    if std::env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("windows") {
        build.flag("-mno-ms-bitfields");
    }
}

/// A set of vendored native roots (each a crate's `native/` directory).
#[derive(Default)]
pub struct Native {
    /// The crate's own root, when it has one ([`Native::root`]): its sources and headers are what the build
    /// script watches (see [`Native::configure`]).
    own: Option<PathBuf>,
    /// Roots in the order they were added: the crate's own first, then each dependency's root list.
    /// Merged into include order by [`merge_roots`].
    roots: Vec<PathBuf>,
    /// Include directories and definitions of the crates that publish headers outside the native roots, own
    /// dependencies first and then what the crates below them forward (see [`Native::headers`]).
    published: Published,
}

/// Include directories and definitions that a crate publishes for the code that includes its headers.
#[derive(Default, Clone, Debug, PartialEq)]
struct Published {
    include: Vec<PathBuf>,
    defines: Vec<(String, Option<String>)>,
}

impl Published {
    /// Add `other`'s directories and definitions after this one's, leaving out any already present (a definition is
    /// present when its name is: every crate below publishes the same value for it).
    fn extend(&mut self, other: Published) {
        for dir in other.include {
            if !self.include.contains(&dir) {
                self.include.push(dir);
            }
        }
        for (name, value) in other.defines {
            if !self.defines.iter().any(|(have, _)| *have == name) {
                self.defines.push((name, value));
            }
        }
    }
}

impl Native {
    pub fn new() -> Self {
        Self::default()
    }

    /// Add a vendored `native/` directory (this crate's own root comes first).
    pub fn root(mut self, root: impl Into<PathBuf>) -> Self {
        let root = root.into();
        if self.own.is_none() && self.roots.is_empty() {
            self.own = Some(root.clone());
        }
        self.roots.push(root);
        self
    }

    /// Add a dependency's native roots: its whole ordered list from `DEP_<LINKS>_ROOTS` when it publishes
    /// one, otherwise its own root from `DEP_<LINKS>_ROOT`. Cargo sets both for `links` dependencies.
    ///
    /// Whatever headers that crate forwards (`DEP_<LINKS>_INCLUDE`, `DEP_<LINKS>_DEFINES`, see [`Native::headers`]) come
    /// with it.
    pub fn dep(mut self, links: &str) -> Self {
        let roots = dep_roots(links, |var| std::env::var_os(var));
        self.roots.extend(roots);
        self.published.extend(read_published(links, |var| std::env::var_os(var)));
        self
    }

    /// Add the headers of a crate that publishes them outside the native roots (`margen_skia`): its include
    /// directories from `DEP_<LINKS>_INCLUDE` (required) and its definitions from `DEP_<LINKS>_DEFINES`. Cargo hands
    /// them only to direct dependents, so this is for the crate that depends on the publisher; `configure` forwards
    /// them to everything above, which reads them through [`Native::dep`].
    pub fn headers(mut self, links: &str) -> Self {
        self.published.extend(published_headers(links, |var| std::env::var_os(var)));
        self
    }

    /// The include-order root list: the crate's own root, then its dependencies' roots (see [`merge_roots`]).
    pub fn roots(&self) -> Vec<PathBuf> {
        merge_roots(&self.roots)
    }

    /// Configure a `cc::Build` for compiling WebKit sources from these roots, and publish the root list
    /// (`cargo:roots`) for the crate's dependents.
    ///
    /// When the crate has its own root, the build script is also told to run again when one of its files
    /// changes: `sources.txt`, `forwarding.tsv`, every source `sources.txt` lists and every file in the include
    /// directories of the root (see [`watch_root`]). The roots of the crates below are theirs to watch: when a
    /// lower crate's header changes its build script runs again, and Cargo then runs the build scripts of the
    /// crates that depend on it (through `links`) again too.
    ///
    /// With cross-language LTO ([`lto`]) the C++ is compiled to ThinLTO bitcode.
    pub fn configure(&self, build: &mut cc::Build) {
        let out = PathBuf::from(std::env::var("OUT_DIR").expect("OUT_DIR"));
        let roots = self.roots();
        // Dependents (links crates) read this as DEP_<LINKS>_ROOTS; own root first.
        println!("cargo:roots={}", roots_value(&roots).to_string_lossy());
        if !self.published.include.is_empty() {
            println!("cargo:include={}", roots_value(&self.published.include).to_string_lossy());
            let defines: Vec<(&str, Option<&str>)> = self.published.defines.iter().map(|(name, value)| (name.as_str(), value.as_deref())).collect();
            println!("cargo:defines={}", defines_value(&defines));
        }
        build
            .cpp(true)
            .std("c++23")
            .warnings(false)
            .flag_if_supported("-fno-exceptions")
            .flag_if_supported("-fno-rtti")
            .flag_if_supported("-fcoroutines")
            .flag_if_supported("-fno-strict-aliasing")
            .flag_if_supported("-fvisibility=hidden")
            .flag_if_supported("-ffunction-sections")
            .flag_if_supported("-fdata-sections")
            .flag_if_supported("-Wno-nullability-completeness")
            .define("BUILDING_GTK__", "1")
            .define("BUILDING_WEBKIT", "1")
            .define("BUILDING_WITH_CMAKE", "1")
            .define("HAVE_CONFIG_H", "1")
            .define("_GLIBCXX_ASSERTIONS", "1");
        // Every crate must agree on this: it decides which functions of the C library the inline allocation functions of
        // WTF's headers call, and memory from one crate is freed in another (bmalloc/bmalloc.h).
        if std::env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("windows") {
            build.define("HAVE_ALIGNED_ALLOC", "0");
        }
        one_struct_layout(build);
        if std::env::var("PROFILE").map(|p| p == "release").unwrap_or(false) {
            build.define("NDEBUG", None);
        }
        lto::apply(build);

        let forward = out.join("forward");
        let mut dirs: Vec<PathBuf> = Vec::new();
        for root in &roots {
            dirs.push(root.join("config"));
            collect_dirs(&root.join("generated"), &mut dirs);
            // Source/WTF itself (it holds only WTF's config.h next to wtf/) comes after the WebCore directories,
            // below: a WebCore file's "config.h" is WebCore's, which margen-wtf owns next to WTF's. margen-wtf's
            // build.rs puts Source/WTF first for its own WTF files with -iquote.
            for top in ["Source/bmalloc", "Source/PAL", "Source/ThirdParty/skia"] {
                let d = root.join(top);
                if d.is_dir() {
                    dirs.push(d);
                }
            }
            // The WTF directories upstream puts on the include path (not every subdirectory: some hold
            // platform shims such as a Darwin <malloc.h> that must not shadow system headers).
            for sub in ["", "dtoa", "fast_float", "persistence", "simdutf", "text", "text/icu", "threads", "unicode"] {
                dirs.push(root.join("Source/WTF/wtf").join(sub));
            }
            for top in ["Source/WebCore", "Source/PAL/pal"] {
                collect_dirs(&root.join(top), &mut dirs);
            }
            // The engine does not put PAL's own directory on the quoted-include path (PAL is reached as <pal/X.h> through forwarding headers), and its
            // ThreadGlobalData.h would shadow WebCore's platform/ThreadGlobalData.h.
            let pal_in_webcore = root.join("Source/WebCore/PAL");
            dirs.retain(|d| !d.starts_with(&pal_in_webcore));
            // PAL's own text codecs are found by the unquoted-name includes of PAL translation units (ThreadGlobalData.cpp includes "TextCodecICU.h").
            dirs.push(pal_in_webcore.join("pal/text"));
            let wtf = root.join("Source/WTF");
            if wtf.is_dir() {
                dirs.push(wtf);
            }
            write_forwarding(root, &roots, &forward);
        }
        if let Some(own) = &self.own {
            let own_dirs: Vec<&PathBuf> = dirs.iter().filter(|d| d.starts_with(own)).collect();
            for path in watch_root(own, &own_dirs) {
                println!("cargo:rerun-if-changed={}", path.display());
            }
        }
        dirs.push(forward);
        // Last, so that nothing a crate vendors is shadowed by a published directory.
        dirs.extend(self.published.include.iter().cloned());
        // Windows allows a command 32,767 characters, and the crates high in the graph name over 400 directories. From
        // the crate's own directory, where Cargo runs build scripts and so the compiler, their names are a third shorter,
        // and as long in every checkout. (A response file would not do: sccache does not cache a command that has one, or
        // reads it and starts the compiler with the long command after all.)
        let here = if cfg!(windows) { std::env::current_dir().ok() } else { None };
        for d in dirs {
            if d.is_dir() {
                build.include(here.as_deref().and_then(|here| relative_to(here, &d)).unwrap_or(d));
            }
        }
        for (name, value) in &self.published.defines {
            build.define(name, value.as_deref());
        }
        // Libraries whose headers WTF's text code (ICU), the font code (HarfBuzz) and the XML parser (libxml2) name in
        // headers that the crates above include.
        for library in ["glib-2.0", "icu-uc", "harfbuzz", "libxml-2.0"] {
            if let Ok(found) = pkg_config::Config::new().cargo_metadata(false).probe(library) {
                for p in found.include_paths {
                    build.include(p);
                }
            }
        }
    }

    /// Vendored source files listed in `<root>/sources.txt` (paths relative to the crate directory).
    pub fn sources(crate_dir: &Path) -> Vec<PathBuf> {
        let list = crate_dir.join("native/sources.txt");
        fs::read_to_string(&list)
            .unwrap_or_else(|e| panic!("{}: {e}", list.display()))
            .lines()
            .filter(|l| !l.trim().is_empty())
            .map(|l| crate_dir.join(l))
            .collect()
    }
}

/// The files of a crate's own native root that its build depends on: `sources.txt` and `forwarding.tsv`, every
/// source `sources.txt` lists, and every file in `include_dirs` (the root's directories on the include path) and
/// the directories below them. The list is sorted and holds each file once. Directories are not listed: Cargo
/// would scan them whole on every build, and a header that is added only matters once a listed file includes it.
pub fn watch_root(root: &Path, include_dirs: &[&PathBuf]) -> Vec<PathBuf> {
    let mut files = BTreeSet::new();
    for table in ["sources.txt", "forwarding.tsv"] {
        let path = root.join(table);
        if path.is_file() {
            files.insert(path);
        }
    }
    if let Some(crate_dir) = root.parent() {
        if root.join("sources.txt").is_file() {
            files.extend(Native::sources(crate_dir));
        }
    }
    for dir in include_dirs {
        collect_files(dir, &mut files);
    }
    files.into_iter().collect()
}

fn collect_files(dir: &Path, out: &mut BTreeSet<PathBuf>) {
    let Ok(entries) = fs::read_dir(dir) else { return };
    for entry in entries.flatten() {
        let path = entry.path();
        match entry.file_type() {
            Ok(kind) if kind.is_dir() => collect_files(&path, out),
            Ok(_) => {
                out.insert(path);
            }
            Err(_) => {}
        }
    }
}

/// Configure `build` for code that includes the headers of a dependency that publishes them outside the native-root
/// scheme, the way `margen-skia` publishes Skia's: the include directories it prints as `cargo:include` (a path list,
/// read here as `DEP_<LINKS>_INCLUDE`) and the preprocessor definitions that code must be compiled with, printed as
/// `cargo:defines` (read as `DEP_<LINKS>_DEFINES`, written with [`defines_value`]). Cargo hands both only to direct
/// dependents. This is for a build that does not go through [`Native::configure`] (which [`Native::headers`] feeds,
/// and which forwards the headers to the crates above); a crate that others depend on uses `headers` instead.
pub fn use_published_headers(build: &mut cc::Build, links: &str) {
    let published = published_headers(links, |var| std::env::var_os(var));
    for dir in published.include {
        build.include(dir);
    }
    for (name, value) in published.defines {
        build.define(&name, value.as_deref());
    }
}

/// The `cargo:defines` value for a list of preprocessor definitions: `NAME` or `NAME=VALUE`, separated by spaces.
/// Panics on a name or value that holds whitespace, which the format cannot carry.
pub fn defines_value(defines: &[(&str, Option<&str>)]) -> String {
    let mut items = Vec::new();
    for (name, value) in defines {
        let item = match value {
            Some(value) => format!("{name}={value}"),
            None => name.to_string(),
        };
        assert!(!name.is_empty() && !item.contains(char::is_whitespace), "definition {item:?} cannot be published in cargo:defines");
        items.push(item);
    }
    items.join(" ")
}

/// Split a `cargo:defines` value (see [`defines_value`]) into names and optional values.
pub fn parse_defines(value: &str) -> Vec<(String, Option<String>)> {
    value
        .split_whitespace()
        .map(|item| match item.split_once('=') {
            Some((name, value)) => (name.to_string(), Some(value.to_string())),
            None => (item.to_string(), None),
        })
        .collect()
}

/// What a dependency publishes for code that includes its headers: include directories from `DEP_<LINKS>_INCLUDE`
/// and definitions from `DEP_<LINKS>_DEFINES`; nothing when it publishes none. `env` looks a variable up.
fn read_published(links: &str, env: impl Fn(&str) -> Option<OsString>) -> Published {
    let upper = links.to_uppercase();
    let include = env(&format!("DEP_{upper}_INCLUDE")).map(|value| split_roots(&value)).unwrap_or_default();
    let defines = env(&format!("DEP_{upper}_DEFINES")).map(|value| parse_defines(&value.to_string_lossy())).unwrap_or_default();
    Published { include, defines }
}

/// [`read_published`] for a dependency that must publish include directories (`DEP_<LINKS>_INCLUDE` is required).
fn published_headers(links: &str, env: impl Fn(&str) -> Option<OsString>) -> Published {
    let published = read_published(links, env);
    if published.include.is_empty() {
        let var = format!("DEP_{}_INCLUDE", links.to_uppercase());
        panic!("{var} is not set: is the dependency declared with `links = \"{links}\"` and does it print cargo:include?");
    }
    published
}

/// A dependency's root list from its `DEP_<LINKS>_ROOTS` (the ordered list it published with `cargo:roots`),
/// falling back to `DEP_<LINKS>_ROOT` (its own root) when it publishes no list. `env` looks a variable up.
fn dep_roots(links: &str, env: impl Fn(&str) -> Option<OsString>) -> Vec<PathBuf> {
    let upper = links.to_uppercase();
    let list = format!("DEP_{upper}_ROOTS");
    if let Some(value) = env(&list) {
        let roots = split_roots(&value);
        if !roots.is_empty() {
            return roots;
        }
    }
    let single = format!("DEP_{upper}_ROOT");
    match env(&single) {
        Some(value) if !value.is_empty() => vec![PathBuf::from(value)],
        _ => panic!("neither {list} nor {single} is set: is the dependency declared with `links = \"{links}\"`?"),
    }
}

/// Split a `roots` value (the platform path-list separator: `:` on Unix), dropping empty entries.
fn split_roots(value: &OsStr) -> Vec<PathBuf> {
    std::env::split_paths(value).filter(|p| !p.as_os_str().is_empty()).collect()
}

/// Join roots into a `roots` value (the platform path-list separator: `:` on Unix).
fn roots_value(roots: &[PathBuf]) -> OsString {
    std::env::join_paths(roots).unwrap_or_else(|e| panic!("native root cannot be published in cargo:roots: {e}"))
}

/// Merge roots, in the order they were added, into include order. The first entry (the crate's own root)
/// stays first. Every other root keeps only its LAST occurrence: a root that reappears later was reached
/// again through a later dependency, so it is a lower layer than everything between and must come after
/// it (markdom adds domtree's [domtree, cssparse, wtf] then htmlparse's [htmlparse, wtf]: wtf belongs after
/// htmlparse, not before it). Empty entries are dropped.
pub fn merge_roots(entries: &[PathBuf]) -> Vec<PathBuf> {
    let entries: Vec<&PathBuf> = entries.iter().filter(|p| !p.as_os_str().is_empty()).collect();
    let Some((own, rest)) = entries.split_first() else { return Vec::new() };
    let mut out = vec![(*own).clone()];
    for (i, root) in rest.iter().enumerate() {
        if root == own || rest[i + 1..].contains(root) {
            continue;
        }
        out.push((*root).clone());
    }
    out
}

/// The path that leads from the directory `from` to `to`, both absolute; `None` when there is none, because they are on
/// different drives of a Windows machine, or when one of them holds a `..`, which a link could make mean something else.
fn relative_to(from: &Path, to: &Path) -> Option<PathBuf> {
    if !from.is_absolute() || !to.is_absolute() || from.components().chain(to.components()).any(|c| c == Component::ParentDir) {
        return None;
    }
    let shared = from.components().zip(to.components()).take_while(|(a, b)| a == b).count();
    // The drive is the first component on Windows; on other systems `/` is, which all absolute paths share.
    if shared == 0 {
        return None;
    }
    let up = from.components().skip(shared).map(|_| Component::ParentDir);
    let path: PathBuf = up.chain(to.components().skip(shared)).collect();
    Some(if path.as_os_str().is_empty() { PathBuf::from(".") } else { path })
}

fn collect_dirs(dir: &Path, out: &mut Vec<PathBuf>) {
    let Ok(entries) = fs::read_dir(dir) else { return };
    out.push(dir.to_path_buf());
    let mut subdirs: Vec<PathBuf> = entries.flatten().map(|e| e.path()).filter(|p| p.is_dir()).collect();
    subdirs.sort();
    for s in subdirs {
        collect_dirs(&s, out);
    }
}

/// Recreate the forwarding headers: `<forward>/WebCore/X.h` containing `#include "<vendored upstream X.h>"`.
/// Names that already resolve directly through an include root are skipped.
fn write_forwarding(root: &Path, roots: &[PathBuf], forward: &Path) {
    let table = root.join("forwarding.tsv");
    let Ok(text) = fs::read_to_string(&table) else { return };
    for line in text.lines() {
        let Some((name, rel)) = line.split_once('\t') else { continue };
        // Names that already resolve through an include root (<wtf/X.h> via Source/WTF, <bmalloc/X.h> via
        // Source/bmalloc) need no forwarding header; the rest (libpas, WebCore, pal) do.
        let direct = match name.split_once('/') {
            Some(("wtf", _)) => root.join("Source/WTF").join(name),
            Some(("bmalloc", _)) => root.join("Source/bmalloc").join(name),
            _ => PathBuf::new(),
        };
        if direct.is_file() {
            continue;
        }
        // A crate may forward to a file that a crate below it vendors (it reaches that header through the lower crate's native root).
        let target = roots.iter().map(|r| r.join(rel)).find(|t| t.is_file()).unwrap_or_else(|| root.join(rel));
        let path = forward.join(name);
        if let Some(parent) = path.parent() {
            let _ = fs::create_dir_all(parent);
        }
        let body = format!("#include \"{}\"\n", target.display());
        if fs::read_to_string(&path).map(|c| c != body).unwrap_or(true) {
            fs::write(&path, body).expect("write forwarding header");
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::HashMap;

    fn paths(names: &[&str]) -> Vec<PathBuf> {
        names.iter().map(PathBuf::from).collect()
    }

    /// The `DEP_*` environment a build script sees, from (variable, root list) pairs.
    fn env(vars: &[(&str, &[&str])]) -> HashMap<String, OsString> {
        vars.iter().map(|(var, roots)| (var.to_string(), roots_value(&paths(roots)))).collect()
    }

    /// What `Native::new().root(own).dep(..)...` collects and merges, with `vars` as the environment.
    fn resolve(own: &str, deps: &[&str], vars: &HashMap<String, OsString>) -> Vec<PathBuf> {
        let mut entries = vec![PathBuf::from(own)];
        for links in deps {
            entries.extend(dep_roots(links, |var| vars.get(var).cloned()));
        }
        merge_roots(&entries)
    }

    #[test]
    fn markdom_graph_keeps_todays_include_order() {
        // markdom's build script: root(markdom).dep(domtree).dep(cssparse).dep(htmlparse).dep(wtf), wtf publishing only ROOT.
        let vars = env(&[
            ("DEP_MARGEN_DOMTREE_ROOTS", &["domtree", "cssparse", "wtf"]),
            ("DEP_MARGEN_CSSPARSE_ROOTS", &["cssparse", "wtf"]),
            ("DEP_MARGEN_HTMLPARSE_ROOTS", &["htmlparse", "wtf"]),
            ("DEP_MARGEN_WTF_ROOT", &["wtf"]),
        ]);
        let got = resolve("markdom", &["margen_domtree", "margen_cssparse", "margen_htmlparse", "margen_wtf"], &vars);
        assert_eq!(got, paths(&["markdom", "domtree", "cssparse", "htmlparse", "wtf"]));
    }

    #[test]
    fn svgdom_graph_keeps_todays_include_order() {
        let vars = env(&[
            ("DEP_MARGEN_DOMTREE_ROOTS", &["domtree", "cssparse", "wtf"]),
            ("DEP_MARGEN_CSSPARSE_ROOTS", &["cssparse", "wtf"]),
            ("DEP_MARGEN_WTF_ROOT", &["wtf"]),
        ]);
        let got = resolve("svgdom", &["margen_domtree", "margen_cssparse", "margen_wtf"], &vars);
        assert_eq!(got, paths(&["svgdom", "domtree", "cssparse", "wtf"]));
    }

    #[test]
    fn lower_crates_publish_the_lists_their_dependents_read() {
        let wtf = resolve("wtf", &[], &HashMap::new());
        assert_eq!(wtf, paths(&["wtf"]));
        let vars = env(&[("DEP_MARGEN_WTF_ROOTS", &["wtf"])]);
        let cssparse = resolve("cssparse", &["margen_wtf"], &vars);
        assert_eq!(cssparse, paths(&["cssparse", "wtf"]));
        assert_eq!(resolve("htmlparse", &["margen_wtf"], &vars), paths(&["htmlparse", "wtf"]));
        let vars = env(&[("DEP_MARGEN_CSSPARSE_ROOTS", &["cssparse", "wtf"]), ("DEP_MARGEN_WTF_ROOTS", &["wtf"])]);
        assert_eq!(resolve("domtree", &["margen_cssparse", "margen_wtf"], &vars), paths(&["domtree", "cssparse", "wtf"]));
    }

    #[test]
    fn a_crate_inserted_below_cssparse_reaches_dependents_without_their_edits() {
        // cssparse gains a dependency on a new crate `fonts`; domtree's build script is unchanged.
        let vars = env(&[("DEP_MARGEN_CSSPARSE_ROOTS", &["cssparse", "fonts", "wtf"]), ("DEP_MARGEN_WTF_ROOTS", &["wtf"])]);
        assert_eq!(resolve("domtree", &["margen_cssparse", "margen_wtf"], &vars), paths(&["domtree", "cssparse", "fonts", "wtf"]));
    }

    #[test]
    fn dep_falls_back_to_root_without_roots() {
        let vars = env(&[("DEP_MARGEN_WTF_ROOT", &["/w/native"])]);
        assert_eq!(dep_roots("margen_wtf", |var| vars.get(var).cloned()), paths(&["/w/native"]));
        // A ROOTS list wins over ROOT when both are set.
        let vars = env(&[("DEP_MARGEN_CSSPARSE_ROOTS", &["/c/native", "/w/native"]), ("DEP_MARGEN_CSSPARSE_ROOT", &["/c/native"])]);
        assert_eq!(dep_roots("margen_cssparse", |var| vars.get(var).cloned()), paths(&["/c/native", "/w/native"]));
        // An empty ROOTS value carries no roots: fall back to ROOT.
        let mut vars = env(&[("DEP_MARGEN_CSSPARSE_ROOT", &["/c/native"])]);
        vars.insert("DEP_MARGEN_CSSPARSE_ROOTS".into(), OsString::new());
        assert_eq!(dep_roots("margen_cssparse", |var| vars.get(var).cloned()), paths(&["/c/native"]));
    }

    #[test]
    #[should_panic(expected = "DEP_MARGEN_NONE_ROOTS nor DEP_MARGEN_NONE_ROOT")]
    fn dep_without_root_or_roots_panics() {
        dep_roots("margen_none", |_| None);
    }

    #[test]
    fn empty_and_duplicate_entries() {
        assert_eq!(merge_roots(&[]), Vec::<PathBuf>::new());
        assert_eq!(merge_roots(&paths(&["", ""])), Vec::<PathBuf>::new());
        // Empty entries are dropped wherever they are, including before the own root.
        assert_eq!(merge_roots(&paths(&["", "own", "", "a", ""])), paths(&["own", "a"]));
        // Duplicates keep their last position; the own root stays first even when a dependency lists it again.
        assert_eq!(merge_roots(&paths(&["own", "a", "b", "a", "own", "c", "b"])), paths(&["own", "a", "c", "b"]));
        assert_eq!(merge_roots(&paths(&["own", "own", "own"])), paths(&["own"]));
        // Empty entries in a published list (`a::b:`) are dropped too.
        assert_eq!(split_roots(OsStr::new(":/a::/b:")), paths(&["/a", "/b"]));
        assert_eq!(split_roots(OsStr::new("")), Vec::<PathBuf>::new());
    }

    #[test]
    fn published_headers_read_include_list_and_definitions() {
        let mut vars = env(&[("DEP_MARGEN_SKIA_INCLUDE", &["/s/headers", "/s/skia"])]);
        vars.insert("DEP_MARGEN_SKIA_DEFINES".into(), OsString::from("SK_RELEASE SK_R32_SHIFT=16 SK_TRIVIAL_ABI=[[clang::trivial_abi]]"));
        let Published { include, defines } = published_headers("margen_skia", |var| vars.get(var).cloned());
        assert_eq!(include, paths(&["/s/headers", "/s/skia"]));
        assert_eq!(
            defines,
            vec![
                ("SK_RELEASE".to_string(), None),
                ("SK_R32_SHIFT".to_string(), Some("16".to_string())),
                ("SK_TRIVIAL_ABI".to_string(), Some("[[clang::trivial_abi]]".to_string())),
            ]
        );
        // Definitions are optional.
        let vars = env(&[("DEP_MARGEN_SKIA_INCLUDE", &["/s/skia"])]);
        assert_eq!(published_headers("margen_skia", |var| vars.get(var).cloned()).defines, vec![]);
    }

    #[test]
    fn a_crate_that_publishes_nothing_forwards_nothing() {
        let vars = env(&[("DEP_MARGEN_WTF_ROOTS", &["wtf"])]);
        assert_eq!(read_published("margen_wtf", |var| vars.get(var).cloned()), Published::default());
    }

    #[test]
    fn headers_reach_the_crates_above_through_the_crates_between() {
        // textshape names margen-skia; cssparse depends on textshape; domtree on cssparse. Each republishes what it read.
        let mut skia = env(&[("DEP_MARGEN_SKIA_INCLUDE", &["/s/headers", "/s/skia"])]);
        skia.insert("DEP_MARGEN_SKIA_DEFINES".into(), OsString::from("SK_RELEASE SK_R32_SHIFT=16"));
        let mut textshape = Published::default();
        textshape.extend(published_headers("margen_skia", |var| skia.get(var).cloned()));
        let forwarded = |links: &str, published: &Published| {
            let mut vars = env(&[(&format!("DEP_{}_INCLUDE", links.to_uppercase()), &published.include.iter().map(|p| p.to_str().unwrap()).collect::<Vec<_>>())]);
            let defines: Vec<(&str, Option<&str>)> = published.defines.iter().map(|(n, v)| (n.as_str(), v.as_deref())).collect();
            vars.insert(format!("DEP_{}_DEFINES", links.to_uppercase()), OsString::from(defines_value(&defines)));
            vars
        };
        let vars = forwarded("margen_textshape", &textshape);
        let mut cssparse = Published::default();
        cssparse.extend(read_published("margen_textshape", |var| vars.get(var).cloned()));
        assert_eq!(cssparse, textshape);
        // A crate that reaches Skia through two lower crates lists each directory and definition once.
        let vars = forwarded("margen_cssparse", &cssparse);
        let mut domtree = Published::default();
        domtree.extend(read_published("margen_cssparse", |var| vars.get(var).cloned()));
        domtree.extend(read_published("margen_cssparse", |var| vars.get(var).cloned()));
        assert_eq!(domtree.include, paths(&["/s/headers", "/s/skia"]));
        assert_eq!(domtree.defines.len(), 2);
    }

    #[test]
    #[should_panic(expected = "DEP_MARGEN_NONE_INCLUDE is not set")]
    fn published_headers_need_an_include_list() {
        published_headers("margen_none", |_| None);
    }

    #[test]
    fn defines_round_trip() {
        let defines = [("A", None), ("B", Some("1")), ("C", Some("x=y"))];
        let value = defines_value(&defines);
        assert_eq!(value, "A B=1 C=x=y");
        let parsed = parse_defines(&value);
        let back: Vec<(&str, Option<&str>)> = parsed.iter().map(|(n, v)| (n.as_str(), v.as_deref())).collect();
        assert_eq!(back, defines);
        assert_eq!(parse_defines("  "), vec![]);
    }

    #[test]
    #[should_panic(expected = "cannot be published")]
    fn defines_with_whitespace_are_refused() {
        defines_value(&[("A", Some("two words"))]);
    }

    #[test]
    #[cfg(unix)]
    fn relative_paths_lead_from_one_directory_to_another() {
        let relative = |from: &str, to: &str| relative_to(Path::new(from), Path::new(to));
        assert_eq!(relative("/m/crates/boxlayout", "/m/crates/svgdom/native/Source"), Some(PathBuf::from("../svgdom/native/Source")));
        assert_eq!(relative("/m/crates/boxlayout", "/m/crates/boxlayout/native"), Some(PathBuf::from("native")));
        // A name that only starts the same is another directory.
        assert_eq!(relative("/m/crates/svg", "/m/crates/svgdom"), Some(PathBuf::from("../svgdom")));
        assert_eq!(relative("/m/crates", "/usr/include"), Some(PathBuf::from("../../usr/include")));
        assert_eq!(relative("/m", "/m"), Some(PathBuf::from(".")));
        assert_eq!(relative("/m/link/../crates", "/m/native"), None);
        assert_eq!(relative("crates", "/m/native"), None);
    }

    #[test]
    fn roots_value_round_trips_with_colon_separator() {
        let roots = paths(&["/x/markdom/native", "/x/domtree/native", "/x/margen-wtf/native"]);
        let value = roots_value(&roots);
        #[cfg(unix)]
        assert_eq!(value, OsString::from("/x/markdom/native:/x/domtree/native:/x/margen-wtf/native"));
        assert_eq!(split_roots(&value), roots);
    }
}
