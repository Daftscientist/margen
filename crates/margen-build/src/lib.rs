//! Shared build-script logic for Margen's native crates.
//!
//! Every native crate vendors the exact upstream (WebKit) files it needs under `native/`, mirroring
//! upstream paths (`native/Source/WTF/wtf/...`, `native/Source/WebCore/css/parser/...`). This helper sets
//! the compiler flags WebKit expects and the include roots for the crate itself and the native roots of
//! the crates it depends on (their `DEP_<LINKS>_ROOT` metadata), and regenerates the small forwarding
//! headers (`<WebCore/X.h>`) that the upstream build creates from `native/forwarding.tsv`.

use std::fs;
use std::path::{Path, PathBuf};

/// A set of vendored native roots (each a crate's `native/` directory).
#[derive(Default)]
pub struct Native {
    roots: Vec<PathBuf>,
}

impl Native {
    pub fn new() -> Self {
        Self::default()
    }

    /// Add a vendored `native/` directory (this crate's, or a dependency's `DEP_*_ROOT`).
    pub fn root(mut self, root: impl Into<PathBuf>) -> Self {
        self.roots.push(root.into());
        self
    }

    /// Add a dependency's native root from the `DEP_<LINKS>_ROOT` variable Cargo sets for `links` crates.
    pub fn dep(self, links: &str) -> Self {
        let var = format!("DEP_{}_ROOT", links.to_uppercase());
        let root = std::env::var(&var).unwrap_or_else(|_| panic!("{var} not set: is the dependency declared with `links = \"{links}\"`?"));
        self.root(root)
    }

    /// Configure a `cc::Build` for compiling WebKit sources from these roots.
    pub fn configure(&self, build: &mut cc::Build) {
        let out = PathBuf::from(std::env::var("OUT_DIR").expect("OUT_DIR"));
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
        for root in &self.roots {
            dirs.push(root.join("config"));
            collect_dirs(&root.join("generated"), &mut dirs);
            for top in ["Source/WTF", "Source/bmalloc", "Source/PAL", "Source/ThirdParty/skia"] {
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
            write_forwarding(root, &self.roots, &forward);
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
