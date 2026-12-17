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

use std::ffi::{OsStr, OsString};
use std::fs;
use std::path::{Path, PathBuf};

/// A set of vendored native roots (each a crate's `native/` directory).
#[derive(Default)]
pub struct Native {
    /// Roots in the order they were added: the crate's own first, then each dependency's root list.
    /// Merged into include order by [`merge_roots`].
    roots: Vec<PathBuf>,
}

impl Native {
    pub fn new() -> Self {
        Self::default()
    }

    /// Add a vendored `native/` directory (this crate's own root comes first).
    pub fn root(mut self, root: impl Into<PathBuf>) -> Self {
        self.roots.push(root.into());
        self
    }

    /// Add a dependency's native roots: its whole ordered list from `DEP_<LINKS>_ROOTS` when it publishes
    /// one, otherwise its own root from `DEP_<LINKS>_ROOT`. Cargo sets both for `links` dependencies.
    pub fn dep(mut self, links: &str) -> Self {
        let roots = dep_roots(links, |var| std::env::var_os(var));
        self.roots.extend(roots);
        self
    }

    /// The include-order root list: the crate's own root, then its dependencies' roots (see [`merge_roots`]).
    pub fn roots(&self) -> Vec<PathBuf> {
        merge_roots(&self.roots)
    }

    /// Configure a `cc::Build` for compiling WebKit sources from these roots, and publish the root list
    /// (`cargo:roots`) for the crate's dependents.
    pub fn configure(&self, build: &mut cc::Build) {
        let out = PathBuf::from(std::env::var("OUT_DIR").expect("OUT_DIR"));
        let roots = self.roots();
        // Dependents (links crates) read this as DEP_<LINKS>_ROOTS; own root first.
        println!("cargo:roots={}", roots_value(&roots).to_string_lossy());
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
        if std::env::var("PROFILE").map(|p| p == "release").unwrap_or(false) {
            build.define("NDEBUG", None);
        }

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
        dirs.push(forward);
        for d in dirs {
            if d.is_dir() {
                build.include(d);
            }
        }
        // GLib is part of WTF's platform layer on this port; HarfBuzz and libxml2 are headers the font and XML parser declarations name.
        for library in ["glib-2.0", "harfbuzz", "libxml-2.0"] {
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
    fn roots_value_round_trips_with_colon_separator() {
        let roots = paths(&["/x/markdom/native", "/x/domtree/native", "/x/margen-wtf/native"]);
        let value = roots_value(&roots);
        #[cfg(unix)]
        assert_eq!(value, OsString::from("/x/markdom/native:/x/domtree/native:/x/margen-wtf/native"));
        assert_eq!(split_roots(&value), roots);
    }
}
