//! Builds Skia from the engine's own copy, with the configuration the engine's CMake build gives it
//! (`Source/ThirdParty/skia/CMakeLists.txt`) in Margen's core profile: CPU raster only, fonts through fontconfig and
//! FreeType, the PNG and JPEG decoders, no image encoders. docs/plans/margen-skia.md explains each choice.
//!
//! Every translation unit is compiled through the C++ compiler cache the build environment provides (cc uses sccache
//! when it is Cargo's RUSTC_WRAPPER, as on the Depot builders), so a rebuild with unchanged sources compiles nothing.

use std::collections::BTreeSet;
use std::fs;
use std::path::{Path, PathBuf};

/// Definitions that every user of Skia's headers must see, because they change the headers' declarations or the ABI
/// (CMake `target_compile_definitions(Skia PUBLIC ...)`). Published to dependents as `cargo:defines`.
const PUBLIC_DEFINES: &[(&str, Option<&str>)] = &[
    ("SK_DISABLE_LEGACY_GL_MAKE_NATIVE_INTERFACE", None),
    ("SK_DISABLE_LEGACY_IMAGE_READBUFFER", None),
    ("SK_DISABLE_LEGACY_INIT_DECODERS", None),
    ("SK_DISABLE_LEGACY_PNG_WRITEBUFFER", None),
    ("SK_DISABLE_TRACING", None),
    ("SK_DISABLE_WEBGL_INTERFACE", None),
    ("SK_ENABLE_PRECOMPILE", None),
    // The engine's SKIA_DEBUG option is off outside Debug builds; Margen builds Skia the same way in every profile.
    ("SK_RELEASE", None),
    // Saves reference counting in sk_sp<>; changes the ABI, so users must see it too (the engine compiles with clang).
    ("SK_TRIVIAL_ABI", Some("[[clang::trivial_abi]]")),
    ("SK_ASSUME_GL", Some("0")),
    ("SK_ASSUME_GL_ES", Some("1")),
    ("SK_ASSUME_WEBGL", Some("0")),
    // Little-endian pixel layout (BGRA in memory for N32).
    ("SK_R32_SHIFT", Some("16")),
];

/// Definitions only Skia's own files are compiled with (CMake `PRIVATE`).
const PRIVATE_DEFINES: &[(&str, Option<&str>)] = &[
    ("SKIA_IMPLEMENTATION", Some("1")),
    ("SK_CODEC_DECODES_PNG", None),
    ("SK_GAMMA_APPLY_TO_A8", None),
    ("SK_USER_CONFIG_HEADER", Some("\"./WebKitSkiaConfig.h\"")),
    ("SK_TYPEFACE_FACTORY_FREETYPE", None),
    // USE_SKIA_OPENTYPE_SVG, on in the engine: SVG glyphs in OpenType fonts, with the shaper on HarfBuzz.
    ("SK_ENABLE_SVG", None),
    ("SK_DISABLE_LEGACY_SKSHAPER_FUNCTIONS", None),
    ("SK_SHAPER_HARFBUZZ_AVAILABLE", None),
    ("SK_SHAPER_PRIMITIVE_AVAILABLE", None),
];

/// Sources the engine adds outside the main source list, for this configuration (Linux, not Android, core profile,
/// USE_SKIA_ENCODERS off, USE_SKIA_OPENTYPE_SVG on). Each must also appear in the engine's CMakeLists.txt, which the
/// build checks, so a Skia update that renames one fails here rather than linking without it.
const CONFIGURED_SOURCES: &[&str] = &[
    // Fonts: FreeType rasterisation and the fontconfig font manager (not WIN32; not ANDROID).
    "src/ports/SkFontHost_FreeType.cpp",
    "src/ports/SkFontHost_FreeType_common.cpp",
    "src/ports/SkOSFile_posix.cpp",
    "src/ports/SkTypeface_proxy.cpp",
    "src/ports/SkFontConfigInterface.cpp",
    "src/ports/SkFontConfigInterface_direct.cpp",
    "src/ports/SkFontConfigInterface_direct_factory.cpp",
    "src/ports/SkFontMgr_fontconfig.cpp",
    "src/ports/SkLog_stdio.cpp",
    // USE_SKIA_ENCODERS off (the core profile): the encoders' entry points, returning no data.
    "src/encode/SkPngEncoder_none.cpp",
    "src/encode/SkJpegEncoder_none.cpp",
    "src/encode/SkWebpEncoder_none.cpp",
    // USE_SKIA_OPENTYPE_SVG.
    "src/core/SkBase64.cpp",
    "src/effects/SkColorMatrix.cpp",
    "src/utils/SkOSPath.cpp",
    "src/utils/SkParseColor.cpp",
    "src/utils/SkParsePath.cpp",
    "src/xml/SkDOM.cpp",
    "src/xml/SkXMLParser.cpp",
    "modules/skresources/src/SkAnimCodecPlayer.cpp",
    "modules/skresources/src/SkResources.cpp",
    "modules/skshaper/src/SkShaper.cpp",
    "modules/skshaper/src/SkShaper_factory.cpp",
    "modules/skshaper/src/SkShaper_harfbuzz.cpp",
    "modules/skshaper/src/SkShaper_primitive.cpp",
    "modules/svg/src/SkSVGAttribute.cpp",
    "modules/svg/src/SkSVGAttributeParser.cpp",
    "modules/svg/src/SkSVGCircle.cpp",
    "modules/svg/src/SkSVGClipPath.cpp",
    "modules/svg/src/SkSVGContainer.cpp",
    "modules/svg/src/SkSVGDOM.cpp",
    "modules/svg/src/SkSVGEllipse.cpp",
    "modules/svg/src/SkSVGFe.cpp",
    "modules/svg/src/SkSVGFeBlend.cpp",
    "modules/svg/src/SkSVGFeColorMatrix.cpp",
    "modules/svg/src/SkSVGFeComponentTransfer.cpp",
    "modules/svg/src/SkSVGFeComposite.cpp",
    "modules/svg/src/SkSVGFeDisplacementMap.cpp",
    "modules/svg/src/SkSVGFeFlood.cpp",
    "modules/svg/src/SkSVGFeGaussianBlur.cpp",
    "modules/svg/src/SkSVGFeImage.cpp",
    "modules/svg/src/SkSVGFeLightSource.cpp",
    "modules/svg/src/SkSVGFeLighting.cpp",
    "modules/svg/src/SkSVGFeMerge.cpp",
    "modules/svg/src/SkSVGFeMorphology.cpp",
    "modules/svg/src/SkSVGFeOffset.cpp",
    "modules/svg/src/SkSVGFeTurbulence.cpp",
    "modules/svg/src/SkSVGFilter.cpp",
    "modules/svg/src/SkSVGFilterContext.cpp",
    "modules/svg/src/SkSVGGradient.cpp",
    "modules/svg/src/SkSVGImage.cpp",
    "modules/svg/src/SkSVGLine.cpp",
    "modules/svg/src/SkSVGLinearGradient.cpp",
    "modules/svg/src/SkSVGMask.cpp",
    "modules/svg/src/SkSVGNode.cpp",
    "modules/svg/src/SkSVGOpenTypeSVGDecoder.cpp",
    "modules/svg/src/SkSVGPath.cpp",
    "modules/svg/src/SkSVGPattern.cpp",
    "modules/svg/src/SkSVGPoly.cpp",
    "modules/svg/src/SkSVGRadialGradient.cpp",
    "modules/svg/src/SkSVGRect.cpp",
    "modules/svg/src/SkSVGRenderContext.cpp",
    "modules/svg/src/SkSVGSVG.cpp",
    "modules/svg/src/SkSVGShape.cpp",
    "modules/svg/src/SkSVGStop.cpp",
    "modules/svg/src/SkSVGText.cpp",
    "modules/svg/src/SkSVGTransformableNode.cpp",
    "modules/svg/src/SkSVGUse.cpp",
];

/// Color-management kernels the engine compiles with extra instruction sets on x86 (it checks the flags are
/// supported, and clang supports them). Skia picks one at run time from what the CPU offers.
const SKCMS_HSW: (&str, &[&str]) = ("modules/skcms/src/skcms_TransformHsw.cc", &["-mf16c", "-mavx2"]);
const SKCMS_SKX: (&str, &[&str]) =
    ("modules/skcms/src/skcms_TransformSkx.cc", &["-mavx512f", "-mavx512dq", "-mavx512cd", "-mavx512bw", "-mavx512vl"]);

/// System libraries Skia links in this configuration (pkg-config names): fonts, the PNG and JPEG decoders, the XML
/// parser of the SVG glyph support, the HarfBuzz shaper, and zlib (PDF writer, PNG).
const SYSTEM_LIBRARIES: &[&str] = &["fontconfig", "freetype2", "harfbuzz", "expat", "libpng", "libjpeg", "zlib"];

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());
    let roots = skia_roots(&manifest);
    let tree = roots
        .iter()
        .find(|root| root.join("CMakeLists.txt").is_file())
        .unwrap_or_else(|| panic!("no Skia source tree (with its CMakeLists.txt) in {roots:?}"))
        .clone();
    let cmake = fs::read_to_string(tree.join("CMakeLists.txt")).expect("read Skia's CMakeLists.txt");

    // The engine's source list, then the core profile's filter (no `src/gpu/`: Ganesh and the shared GPU code; the CPU
    // path keeps `src/text/gpu` and `src/sksl`), then the sources the engine adds for this configuration.
    let mut sources: BTreeSet<String> = main_source_list(&cmake).into_iter().filter(|s| !s.starts_with("src/gpu/")).collect();
    for source in CONFIGURED_SOURCES {
        assert!(cmake.contains(source), "{source} is no longer in Skia's CMakeLists.txt; update CONFIGURED_SOURCES");
        sources.insert(source.to_string());
    }
    let x86 = matches!(std::env::var("CARGO_CFG_TARGET_ARCH").as_deref(), Ok("x86_64" | "x86"));
    let per_file_flags: Vec<(&str, &[&str])> = if x86 { vec![SKCMS_HSW, SKCMS_SKX] } else { Vec::new() };
    for (source, _) in &per_file_flags {
        sources.remove(*source);
    }

    // Header forwarders for the `<skia/...>` names the engine's own code includes (the engine's CMake makes them with a
    // symbolic link from Skia/Headers/top/skia to include/, which cannot span the several roots).
    let headers = out.join("headers");
    write_forwarding_headers(&roots, &headers);

    let mut base = cc::Build::new();
    base.cpp(true)
        .std("c++23")
        // Third-party code: its warnings are Skia's business, and the engine silences most of them too.
        .warnings(false)
        .flag("-fno-exceptions")
        .flag("-fno-rtti")
        .flag("-ffunction-sections")
        .flag("-fdata-sections")
        .flag("-fvisibility=hidden")
        // Skia's own target flags: exact floating point (no fused multiply-add), and strict aliasing.
        .flag("-ffp-contract=off")
        .flag("-fstrict-aliasing");
    if std::env::var("PROFILE").map(|p| p == "release").unwrap_or(false) {
        base.define("NDEBUG", None);
    }
    for root in &roots {
        base.include(root);
    }
    for (name, value) in PUBLIC_DEFINES {
        base.define(name, *value);
    }
    // The shim below is a user of Skia and is compiled the way a dependent compiles: the published include
    // directories and definitions only.
    let mut shim = base.clone();

    let mut skia = base;
    for (name, value) in PRIVATE_DEFINES {
        skia.define(name, *value);
    }
    // A few of Skia's files include a header of their own directory by its bare name ("skcms_public.h" from
    // modules/skcms/src). When that header is held in another root, the compiler's search next to the including file
    // misses it, so the directories of those roots are added to the quoted-include path.
    for root in roots.iter().filter(|root| **root != tree) {
        for dir in header_dirs(root) {
            skia.flag(format!("-iquote{}", dir.display()));
        }
    }
    if x86 {
        skia.define("SK_ENABLE_AVX512_OPTS", None);
    } else {
        // What the engine does when the extra instruction sets are not available.
        skia.define("SKCMS_DISABLE_HSW", None).define("SKCMS_DISABLE_SKX", None);
    }
    for library in ["fontconfig", "freetype2", "harfbuzz"] {
        for dir in pkg_config::Config::new().cargo_metadata(false).probe(library).unwrap_or_else(|e| panic!("{library}: {e}")).include_paths {
            skia.include(dir);
        }
    }
    let mut objects = Vec::new();
    for (source, flags) in &per_file_flags {
        let mut build = skia.clone();
        build.file(resolve(&roots, source));
        for flag in *flags {
            build.flag(flag);
        }
        objects.extend(build.compile_intermediates());
    }
    for source in &sources {
        skia.file(resolve(&roots, source));
    }
    objects.extend(skia.compile_intermediates());

    // The C entry points of src/probe.rs: draw and read back, match a font and measure a glyph.
    shim.include(&headers).file(manifest.join("shim/probe.cpp"));
    objects.extend(shim.compile_intermediates());

    // One static library, so no link line can list the parts in the wrong order.
    let mut library = cc::Build::new();
    library.cpp(true).objects(&objects);
    library.compile("margen_skia");
    for name in SYSTEM_LIBRARIES {
        pkg_config::probe_library(name).unwrap_or_else(|e| panic!("{name}: {e}"));
    }

    // For dependents (Cargo hands these to crates that list this one as a dependency):
    //   DEP_MARGEN_SKIA_INCLUDE  the include directories for Skia's headers, as `<skia/core/SkCanvas.h>` (the
    //                            forwarders) and as `"include/core/SkCanvas.h"` (the source roots, which Skia's headers
    //                            use among themselves);
    //   DEP_MARGEN_SKIA_DEFINES  the definitions code that includes them must be compiled with;
    //   DEP_MARGEN_SKIA_LIB_DIR  the directory of libmargen_skia.a, for crates whose C++ calls Skia but whose Rust
    //                            code does not name this crate.
    // margen_build::use_published_headers applies the first two to a cc::Build.
    let mut include = vec![headers];
    include.extend(roots.iter().cloned());
    println!("cargo:include={}", std::env::join_paths(&include).expect("include path list").to_string_lossy());
    println!("cargo:defines={}", margen_build::defines_value(PUBLIC_DEFINES));
    println!("cargo:lib_dir={}", out.display());

    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    for root in &roots {
        println!("cargo:rerun-if-changed={}", root.display());
    }
}

/// The directories that together hold the engine's copy of Skia, each laid out like Skia's own tree (`include/`,
/// `src/`, `modules/`). The bulk is in `webkit/Source/ThirdParty/skia`, which no crate owns yet; this crate's own
/// `native/Source/ThirdParty/skia` comes first once the files move here. Some of Skia's headers were claimed by
/// crates that include them before this crate existed (`cssparse` and `domtree` hold 65 of them); they are found in
/// those crates' `native/` until they move here (docs/DECISIONS.md, 2026-12-17 "margen-skia").
fn skia_roots(manifest: &Path) -> Vec<PathBuf> {
    const IN_TREE: &str = "Source/ThirdParty/skia";
    let workspace = manifest.parent().and_then(Path::parent).expect("crate inside the workspace's crates/");
    let mut roots = Vec::new();
    let own = manifest.join("native").join(IN_TREE);
    if own.is_dir() {
        roots.push(own);
    }
    let engine = workspace.join("webkit").join(IN_TREE);
    if engine.is_dir() {
        roots.push(engine);
    }
    let mut crates: Vec<PathBuf> = fs::read_dir(workspace.join("crates"))
        .expect("read crates/")
        .flatten()
        .map(|entry| entry.path())
        .filter(|path| path.as_path() != manifest)
        .collect();
    crates.sort();
    for dir in crates {
        let claimed = dir.join("native").join(IN_TREE);
        if claimed.is_dir() {
            roots.push(claimed);
        }
    }
    roots
}

/// The `.cpp`/`.cc` files of `add_library(Skia STATIC ...)` in the engine's CMakeLists.txt: the sources it always
/// builds. Duplicates in the list collapse.
fn main_source_list(cmake: &str) -> BTreeSet<String> {
    let start = cmake.find("add_library(Skia STATIC").expect("add_library(Skia STATIC in Skia's CMakeLists.txt");
    let mut sources = BTreeSet::new();
    for line in cmake[start..].lines().skip(1) {
        let line = line.trim();
        if line == ")" {
            return sources;
        }
        if line.ends_with(".cpp") || line.ends_with(".cc") {
            sources.insert(line.to_string());
        }
    }
    panic!("add_library(Skia STATIC ...) is not closed in Skia's CMakeLists.txt");
}

/// The file a source path names, in the first root that has it.
fn resolve(roots: &[PathBuf], rel: &str) -> PathBuf {
    roots.iter().map(|root| root.join(rel)).find(|path| path.is_file()).unwrap_or_else(|| panic!("{rel} is in none of {roots:?}"))
}

/// Write `<headers>/skia/<path>` for every header under a root's `include/` (the engine's `skia/` framework headers)
/// and `<headers>/skia/modules/svg/<path>` for the SVG module's, each including the real file. Unchanged files are
/// left alone so their timestamps do not trigger rebuilds.
fn write_forwarding_headers(roots: &[PathBuf], headers: &Path) {
    let mut seen = BTreeSet::new();
    for root in roots {
        for (from, to) in [("include", "skia"), ("modules/svg/include", "skia/modules/svg")] {
            let base = root.join(from);
            let mut files = Vec::new();
            collect_headers(&base, &mut files);
            for file in files {
                let rel = file.strip_prefix(&base).unwrap();
                let forwarder = headers.join(to).join(rel);
                // A root earlier in the list wins, like on the include path.
                if !seen.insert(forwarder.clone()) {
                    continue;
                }
                fs::create_dir_all(forwarder.parent().unwrap()).expect("create forwarding header directory");
                let body = format!("#include \"{}\"\n", file.display());
                if fs::read_to_string(&forwarder).map(|old| old != body).unwrap_or(true) {
                    fs::write(&forwarder, body).expect("write forwarding header");
                }
            }
        }
    }
}

/// The directories under `root` that hold headers, sorted.
fn header_dirs(root: &Path) -> Vec<PathBuf> {
    let mut files = Vec::new();
    collect_headers(root, &mut files);
    let dirs: BTreeSet<PathBuf> = files.iter().filter_map(|file| file.parent().map(Path::to_path_buf)).collect();
    dirs.into_iter().collect()
}

fn collect_headers(dir: &Path, out: &mut Vec<PathBuf>) {
    let Ok(entries) = fs::read_dir(dir) else { return };
    for entry in entries.flatten() {
        let path = entry.path();
        if path.is_dir() {
            collect_headers(&path, out);
        } else if path.extension().is_some_and(|e| e == "h") {
            out.push(path);
        }
    }
}
