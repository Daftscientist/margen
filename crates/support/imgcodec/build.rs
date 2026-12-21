use std::path::PathBuf;

/// The system libraries the decoders include and link, by pkg-config name: the PNG, JPEG and WebP codecs (the WebP
/// demuxer reads animated WebP), and Little CMS, which the PNG and JPEG decoders use to convert pixels with an
/// embedded ICC profile to sRGB (USE_LCMS is on, as in the engine's GTK build). GIF, BMP and ICO need no library:
/// WebKit reads them itself.
const CODEC_LIBRARIES: [&str; 5] = ["libpng", "libjpeg", "libwebp", "libwebpdemux", "lcms2"];

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let native = manifest.join("native");
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());

    // The decoders read bytes from resload's SharedBuffer and use gfxtypes' sizes, colours and image value types, over
    // WTF. No paint backend (Skia, NativeImage, GraphicsContext), font, DOM or page header is on the include path, so
    // a dependency on any of them fails here.
    // The C functions are declared in include/margen/imgcodec.h, which the shim includes and the Rust declarations are
    // generated from.
    let ffi = margen_build::Ffi::new("imgcodec");
    let mut build = cc::Build::new();
    margen_build::Native::new().root(&native).dep("margen_resload").dep("margen_gfxtypes").dep("margen_wtf").configure(&mut build);
    ffi.configure(&mut build);
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    for library in CODEC_LIBRARIES {
        let found = pkg_config::Config::new().cargo_metadata(false).probe(library).unwrap_or_else(|e| {
            panic!("imgcodec needs the development files of {library} (found with pkg-config): {e}")
        });
        for path in found.include_paths {
            build.include(path);
        }
    }
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/imgcodec_ffi.cpp"));
    build.compile("margen_imgcodec");
    ffi.generate();

    // This crate's C++ calls resload's (SharedBuffer) and gfxtypes' C++. Rust links a dependency's native library only
    // when the dependent's Rust code names that crate, and nothing in src/ needs their Rust APIs, so the links are
    // declared here, next to the native code that needs them. `-bundle` keeps a single copy of each library.
    for dep in ["RESLOAD", "GFXTYPES"] {
        let dir = std::env::var(format!("DEP_MARGEN_{dep}_LIB_DIR")).expect("the crate publishes its library directory");
        println!("cargo:rustc-link-search=native={dir}");
        println!("cargo:rustc-link-lib=static:-bundle=margen_{}", dep.to_lowercase());
    }
    // The codec libraries come after the static libraries that call them.
    for library in CODEC_LIBRARIES {
        pkg_config::Config::new().probe(library).expect("probed above");
    }

    // Dependents (links = "margen_imgcodec") read DEP_MARGEN_IMGCODEC_ROOT(S) for these headers, and
    // DEP_MARGEN_IMGCODEC_LIB_DIR for the directory of the static library when their own C++ calls the decoders.
    println!("cargo:root={}", native.display());
    println!("cargo:lib_dir={}", out.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
