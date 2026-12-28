use std::fs;
use std::path::{Path, PathBuf};

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let webcore = native.join("Source/WebCore");
    let pal = webcore.join("PAL/pal");

    // native/sources.txt holds three groups of translation units, each compiled with the flags of the upstream
    // target that owns it:
    //   Source/WTF/          WTF itself.
    //   Source/WebCore/PAL/  PAL's per-thread data, log channels and text codecs.
    //   Source/WebCore/      the WebCore globals every layer needs: per-thread data, timers, common atom strings.
    let mut wtf_sources = Vec::new();
    let mut pal_sources = Vec::new();
    let mut webcore_sources = Vec::new();
    for source in margen_build::Native::sources(&manifest) {
        if source.starts_with(&pal) {
            pal_sources.push(source);
        } else if source.starts_with(&webcore) {
            webcore_sources.push(source);
        } else {
            wtf_sources.push(source);
        }
    }

    // The crate's C functions are declared in include/margen/wtf.h, which the shims include.
    let ffi = margen_build::Ffi::new("wtf");
    let mut base = cc::Build::new();
    // margen-platform's header (margen/platform.h) and its definition USE_MARGEN_PLATFORM=1, which every crate above
    // receives with the native roots so that WTF's headers mean the same thing in all of them.
    margen_build::Native::new().root(&native).headers("margen_platform").configure(&mut base);
    ffi.configure(&mut base);

    // The PAL and WebCore groups. margen-build lists this crate's WTF directories (Source/WTF/wtf/...) before its
    // WebCore ones, which is right for WTF but would make "Logging.h" in a WebCore file find WTF's. The engine
    // compiles these files with WebCore's directories only, so those come first for quoted includes.
    let mut webcore_build = base.clone();
    for name in ["BUILDING_WebCore", "STATICALLY_LINKED_WITH_PAL", "STATICALLY_LINKED_WITH_WTF"] {
        webcore_build.define(name, None);
    }
    let mut pal_build = webcore_build.clone();
    // In PAL's own files "Logging.h" and "ThreadGlobalData.h" name PAL's headers, not the WebCore headers of the
    // same name in platform/, so PAL's directory is searched first for them.
    pal_build.flag(format!("-iquote{}", pal.display()));
    for dir in webcore_include_order(&webcore) {
        pal_build.flag(format!("-iquote{}", dir.display()));
        webcore_build.flag(format!("-iquote{}", dir.display()));
    }
    pal_build.files(&pal_sources);
    webcore_build.files(&webcore_sources);
    // The C ABI the crate's tests drive (timers, per-thread data, text encodings, common atom strings).
    webcore_build.file(manifest.join("shim/webcore_base_ffi.cpp"));
    // The native start of the engine thread (src/engine.rs).
    webcore_build.file(manifest.join("shim/engine_thread.cpp"));
    let pal_objects = pal_build.compile_intermediates();
    let webcore_objects = webcore_build.compile_intermediates();

    // WTF plus the objects above, as one static library: no link line can then list the groups in the wrong order.
    let mut build = base;
    build.define("BUILDING_WTF", None);
    // margen-build puts Source/WTF after the WebCore directories, so that "config.h" in the crates above means
    // WebCore's config.h; WTF's own files (and the shims compiled with them) mean WTF's.
    build.flag(format!("-iquote{}", native.join("Source/WTF").display()));
    build.files(&wtf_sources);
    // Allocator shim: the system allocator replaces bmalloc/libpas, which are not part of this crate.
    build.file(manifest.join("shim/allocator_shim.cpp"));
    // C entry points of the host-driven run loop, wrapped by src/host_loop.rs.
    build.file(manifest.join("src/host_loop.cpp"));
    build.objects(pal_objects.iter().chain(&webcore_objects));
    build.compile("margen_wtf");
    ffi.generate();

    // WTF's text code uses ICU.
    for lib in ["icu-uc", "icu-i18n"] {
        pkg_config::probe_library(lib).unwrap_or_else(|e| panic!("{lib}: {e}"));
    }
    // GCC's runtime keeps the atomic operations the processor has no instruction for in a library of their own;
    // the runtimes of the other systems include them.
    if std::env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("linux") {
        println!("cargo:rustc-link-lib=atomic");
    }

    // Own root for dependents that read DEP_MARGEN_WTF_ROOT; configure() above already published the root list
    // (DEP_MARGEN_WTF_ROOTS) that margen-build prefers, and told Cargo to run this script again when one of the
    // root's sources or headers changes.
    println!("cargo:root={}", native.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=src/host_loop.cpp");
}

/// This crate's WebCore directories in the order the engine searches them when it compiles WebCore: Source/WebCore,
/// every directory below it (sorted, depth first) except PAL, then PAL/pal/text.
fn webcore_include_order(webcore: &Path) -> Vec<PathBuf> {
    fn walk(dir: &Path, skip: &Path, out: &mut Vec<PathBuf>) {
        if dir == skip {
            return;
        }
        out.push(dir.to_path_buf());
        let Ok(entries) = fs::read_dir(dir) else { return };
        let mut subdirs: Vec<PathBuf> = entries.flatten().map(|e| e.path()).filter(|p| p.is_dir()).collect();
        subdirs.sort();
        for subdir in subdirs {
            walk(&subdir, skip, out);
        }
    }
    let mut dirs = Vec::new();
    if webcore.is_dir() {
        walk(webcore, &webcore.join("PAL"), &mut dirs);
    }
    let pal_text = webcore.join("PAL/pal/text");
    if pal_text.is_dir() {
        dirs.push(pal_text);
    }
    dirs
}
