use std::path::PathBuf;

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");

    let mut build = engine_build(&native);
    // MARGEN_NATIVE_ONLY=<substring> compiles only the matching translation units (a quick compile check while working on the sources;
    // linking a test needs them all).
    let only = std::env::var("MARGEN_NATIVE_ONLY").ok();
    for source in margen_build::Native::sources(&manifest) {
        if only.as_deref().map_or(true, |o| source.to_string_lossy().contains(o)) {
            build.file(source);
        }
    }
    println!("cargo:rerun-if-env-changed=MARGEN_NATIVE_ONLY");
    // The C functions: margen/localization.h (this crate's include directory) follows margen-abi's conventions and uses its glue.
    let include = manifest.join("include");
    let abi_include = PathBuf::from(std::env::var("DEP_MARGEN_ABI_INCLUDE").expect("margen-abi publishes its include directory"));
    let ffi = margen_build::Ffi::new("domtree").header("localization.h").dep("margen_abi", "margen_abi::sys");
    ffi.configure(&mut build);
    build.file(manifest.join("shim/domtree_ffi.cpp"));
    build.file(manifest.join("shim/localization.cpp"));
    build.compile("margen_domtree");
    ffi.generate();

    // Test support, linked only by this crate's tests (cargo_metadata(false) keeps it off the crate's own link line; the tests name it with
    // #[link]). The fixture calls the engine's own string and locale functions, so the tests check what the engine shows, and it links
    // without the parts of the DOM that still wait for other crates.
    let mut fixture = engine_build(&native);
    fixture.include(&include).include(&abi_include).file(manifest.join("tests/fixture/localization_fixture.cpp")).cargo_metadata(false);
    fixture.compile("margen_domtree_test_fixture");
    // The C test: the same ground from C, compiled as strict C11 so the header is checked as C.
    let mut c_tests = cc::Build::new();
    c_tests
        .std("c11")
        .include(&include)
        .include(&abi_include)
        .include(manifest.join("tests/fixture"))
        .file(manifest.join("tests/c/localization_test.c"))
        .flag("-pedantic")
        .flag("-Wall")
        .flag("-Wextra")
        .warnings_into_errors(true)
        .cargo_metadata(false);
    c_tests.compile("margen_domtree_c_tests");

    // This crate's C++ calls resload's C++ (requests, responses, form data, cached resources) and webdata's C++ (origins, the security
    // policy, MIME types, text decoding). Rust links a dependency's native library only when the dependent's Rust code names that crate, so
    // the links are declared here; `-bundle` keeps one copy of each library. resload comes first: it calls webdata.
    let resload = std::env::var("DEP_MARGEN_RESLOAD_LIB_DIR").expect("resload publishes its library directory");
    println!("cargo:rustc-link-search=native={resload}");
    println!("cargo:rustc-link-lib=static:-bundle=margen_resload");
    let webdata = std::env::var("DEP_MARGEN_WEBDATA_LIB_DIR").expect("webdata publishes its library directory");
    println!("cargo:rustc-link-search=native={webdata}");
    println!("cargo:rustc-link-lib=static:-bundle=margen_webdata");

    println!("cargo:root={}", native.display());
    // margen/localization.h, for crates and hosts that call the C functions. The value replaces the one engine_build's
    // configure printed (the Skia include directories the font headers forwarded from textshape), so those directories
    // follow it: crates above see them through this crate's headers. They go when the DOM no longer names Skia types.
    let mut published = vec![include.clone()];
    if let Some(skia) = std::env::var_os("DEP_MARGEN_TEXTSHAPE_INCLUDE") {
        published.extend(std::env::split_paths(&skia));
    }
    println!("cargo:include={}", std::env::join_paths(published).expect("include directories join").to_string_lossy());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=include");
    println!("cargo:rerun-if-changed=tests/fixture");
    println!("cargo:rerun-if-changed=tests/c");
}

/// A C++ build with WebKit's flags and this crate's include roots, then those of the crates below it: htmlparse (SegmentedString,
/// Attribute), the css model with the name tables, the font backend and the drawing vocabulary (not yet cut), resload (requests, responses, form data, cached resources), webdata (origins, URL schemes, MIME types, text decoding, numbers and dates), and WTF.
fn engine_build(native: &std::path::Path) -> cc::Build {
    let mut build = cc::Build::new();
    margen_build::Native::new()
        .root(native)
        .dep("margen_htmlparse")
        .dep("margen_cssparse")
        .dep("margen_textshape")
        .dep("margen_paintlist")
        .dep("margen_resload")
        .dep("margen_webdata")
        .dep("margen_wtf")
        .configure(&mut build);
    build.define("BUILDING_WebCore", None);
    // Not yet cut: the DOM's font, image and drag image headers name the font backend and the drawing vocabulary, and
    // the drag image's Skia type (`USE(SKIA)`); Skia's headers come through textshape (see `Native::headers`). This crate
    // links no Skia itself.
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    build
}
