# Plan: `margen-skia`

> Written on 2026-12-17, with the crate's first version. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence.

## Purpose

Skia is the engine's rasteriser (behind the paint backend) and its font backend (Skia typefaces loaded through fontconfig and FreeType). Two crates need it: `textshape`, for the font backend that is still in `webkit/` and `domtree`, and `pixpaint`, which turns a display list into pixels. If each built its own Skia, a program linking both would hold two copies, with two sets of global caches. `margen-skia` builds Skia once and every crate that uses it depends on this one.

It is a plain Skia crate: no WebCore code, no window or platform code. The engine's Skia glue (`SkiaPaintBackend`, `GraphicsContextSkia`, `FontCacheSkia` and the other Skia font files) belongs to the crates that use it and does not come here. [ARCHITECTURE.md](../ARCHITECTURE.md#any-renderer) keeps Skia behind the paint backend: nothing below `pixpaint` draws with it, and `paintlist` never depends on this crate.

## What the crate provides

- **Skia's C++ library**, `libmargen_skia.a`, built from the engine's own copy with the engine's configuration, and the system libraries it links (fontconfig, FreeType, HarfBuzz, expat, libpng, libjpeg, zlib).
- **Skia's headers**, for dependents, published by the build script like the other crates publish theirs (Cargo `links = "margen_skia"` metadata):

  | Variable | What it holds |
  |---|---|
  | `DEP_MARGEN_SKIA_INCLUDE` | Include directories: a directory of forwarders for the `<skia/core/SkCanvas.h>` names the engine's code uses (the engine's CMake makes them with a symbolic link, `Skia/Headers/top/skia` to `include/`), then the source roots, for the `"include/core/SkCanvas.h"` names Skia's headers use among themselves |
  | `DEP_MARGEN_SKIA_DEFINES` | The definitions every user of the headers must be compiled with: the engine's `target_compile_definitions(Skia PUBLIC ...)`. Some change declarations or the ABI (`SK_R32_SHIFT=16`, `SK_TRIVIAL_ABI`), so a dependent that leaves them out miscompiles |
  | `DEP_MARGEN_SKIA_LIB_DIR` | The directory of the library, for a crate whose C++ calls Skia but whose Rust code does not name this crate (the pattern of `cssparse` linking `gfxtypes`) |

  `margen_build::use_published_headers(&mut build, "margen_skia")` applies the first two to a `cc::Build`. Cargo passes them only to direct dependents, so a crate whose own headers include Skia's (as `textshape`'s `FontPlatformData.h` will) lists `margen-skia` too.
- **A small Rust API**, `probe`, that draws into a raster surface and reads it back, and matches a font through fontconfig and measures a glyph. It exists for the tests and for hosts that want to check a Skia build; the crates above use Skia from C++.

## Which parts of Skia are built

The engine's configuration is `webkit/Source/ThirdParty/skia/CMakeLists.txt` with the options of Margen's core profile ([DECISIONS.md](../DECISIONS.md), 2026-11-21 "build profiles `core` and `full`": `MARGEN_PROFILE_CORE=ON`, `USE_SKIA_ENCODERS=OFF`) and the port defaults (`USE_SKIA_OPENTYPE_SVG=ON`, Linux, not Android). `build.rs` reproduces it:

| Part | Built | Where the list comes from |
|---|---|---|
| Core (canvas, bitmaps, paths, paint, shaders, effects, image filters, images, path ops, SkSL as the CPU raster pipeline uses it, `src/text`, the PDF writer, skcms colour management) | yes | `add_library(Skia STATIC ...)`, read from the CMakeLists.txt at build time, so a Skia update is picked up |
| GPU: Ganesh and the shared GPU code (`src/gpu/`), `SK_GANESH`, `SK_GL`, the EGL interface | no | The core profile's filter (CMakeLists.txt, "Margen core profile"); `src/text/gpu` and `src/sksl` stay because the CPU path uses them |
| Fonts: `SkFontMgr_fontconfig`, the FreeType scanner and rasteriser (`SkFontHost_FreeType*`), `SkFontConfigInterface*`, `SkTypeface_proxy`, POSIX files, stdio log | yes | The `NOT WIN32`, `NOT ANDROID` branch; `SK_TYPEFACE_FACTORY_FREETYPE` |
| OpenType SVG glyphs: the SVG module, `SkDOM` and the XML parser (expat), the skresources module, the shaper on HarfBuzz | yes | `USE_SKIA_OPENTYPE_SVG`; `SK_ENABLE_SVG`, `SK_SHAPER_HARFBUZZ_AVAILABLE` |
| PNG and JPEG decoders (`src/codec`) | yes | In the main list. Nothing in WebCore calls `SkCodec` today (the engine decodes images with its own decoders), but they are in the engine's main list, Skia's PDF writer uses them, and `SkImages::DeferredFromEncodedData` (in `src/codec`) is how Skia turns encoded bytes into an image. Leaving them out would change the engine's configuration and save only compile time, which the cache already saves |
| Image encoders | no, the `*_none.cpp` entry points instead | `USE_SKIA_ENCODERS=OFF`; listed in [STUBS.md](../STUBS.md) |

The sources outside the main list are named in `build.rs` (`CONFIGURED_SOURCES`); the build checks that each still appears in the CMakeLists.txt, so a Skia update that renames one fails the build instead of dropping a file.

Compiler settings follow the engine's: C++23, clang (the workspace's `CXX`), `-fno-exceptions -fno-rtti`, Skia's own `-ffp-contract=off -fstrict-aliasing`, `NDEBUG` and `SK_RELEASE` (the engine's `SKIA_DEBUG` is off outside Debug builds), the private definitions (`SKIA_IMPLEMENTATION`, `SK_CODEC_DECODES_PNG`, `SK_GAMMA_APPLY_TO_A8`, `SK_USER_CONFIG_HEADER="./WebKitSkiaConfig.h"`), and on x86 `SK_ENABLE_AVX512_OPTS` with skcms' two kernels compiled with the AVX2 and AVX-512 flags the engine gives them (Skia picks one at run time). On other architectures the build defines `SKCMS_DISABLE_HSW` and `SKCMS_DISABLE_SKX`, as the engine does when the flags are missing. Skia's warnings are not shown: they are third-party code's, and the engine silences most of them too. The engine also names per-file flags for `SkOpts_hsw.cpp` and `SkOpts_skx.cpp`, which this Skia no longer has, and LoongArch flags, which Margen does not build for; neither is reproduced.

## Where the sources are

The build reads the engine's copy in place, as one tree made of several directories with Skia's layout:

1. `crates/margen-skia/native/Source/ThirdParty/skia`, once the files move here (not yet);
2. `webkit/Source/ThirdParty/skia`, which holds all of Skia's sources and most headers. The Depot build context sends it (`.depot/cargo.Dockerfile.dockerignore`);
3. `native/Source/ThirdParty/skia` of any other crate: `cssparse` (51 headers: the core value types, `SkTypes.h`, `SkUserConfig.h`, skcms' public header) and `domtree` (14: fonts and image info), which claimed them before this crate existed.

Most of Skia's files include each other by root-relative names (`"include/core/SkTypes.h"`), which the include path resolves across the three. skcms includes its own directory's headers by bare name, so the directories of the roots other than `webkit/`'s are on the quoted-include path for Skia's compile (not for dependents, which need only the public headers). [DECISIONS.md](../DECISIONS.md), 2026-12-17 "margen-skia", records why the files were not moved in this step.

The move is the first follow-up: `git mv webkit/Source/ThirdParty/skia crates/margen-skia/native/Source/ThirdParty/skia`, and the 65 headers from `cssparse` and `domtree` with it, whose crates then reach them through this crate (`margen_build::use_published_headers`) instead of their copies under `native/generated/Skia/Headers`. `build.rs` needs no change for it: it already looks in its own `native/` first.

## How the build is cached

Every Skia translation unit goes through the compiler cache. The `cc` crate runs the C++ compiler through sccache when sccache is Cargo's `RUSTC_WRAPPER`, which it is on the Depot builders (`.depot/cargo.Dockerfile`), and sccache keeps its objects in Depot Cache, keyed by the preprocessed source and the flags. So a build in which neither Skia nor the flags changed compiles nothing; it only fetches 591 objects and archives them. Measured on Depot with `margen-build margen-skia` (wall time includes sending the build context):

| Run | Build | Wall | Compiles |
|---|---|---|---|
| Empty cache (first build) | 12 s | 21 s | 591 C++ cache misses |
| Cached, nothing changed | 3 s | 12 s | 591 C++ cache hits, 0 misses |

The builders have many cores and the `cc` crate compiles in parallel (its `parallel` feature, bounded by Cargo's jobserver), so even a cold build is short. A prebuilt static library kept in a Depot cache mount, keyed by a hash of the Skia sources, was the alternative; it is not needed at these times, and it would need its own invalidation for compiler and flag changes, which sccache's keys already cover.

Locally, without sccache, a cold build compiles the 591 files once; Cargo then reruns the build script only when `build.rs`, `shim/` or a file under a Skia root changes.

## Depends on

- `margen-build` (build-dependency): `defines_value`, to publish the definitions.
- System libraries, through pkg-config: `fontconfig`, `freetype2`, `harfbuzz`, `expat`, `libpng`, `libjpeg`, `zlib`. The build image installs their development packages (libpng and libjpeg-turbo are shared with `imgcodec`).

No Margen crate: Skia does not use WTF or WebCore.

## Used by (next)

- `textshape`, for the font backend ([textshape.md](textshape.md), "Follow-up: the font backend"): `Font`, `FontCascade`, `FontCache`, the glyph pages, `WidthIterator`, `ComplexTextController` and the Skia font files. It links this crate and reads its headers.
- `pixpaint` ([pixpaint.md](pixpaint.md)): the Skia paint backend, `GraphicsContextSkia`, image buffers.
- `paintlist` does not depend on it ([paintlist.md](paintlist.md)); until the paint vocabulary loses its last Skia types (G6), `cssparse` and `domtree` keep including the Skia headers they hold.

## Tests

`margen-build margen-skia` builds the crate and runs them on Depot. They call real Skia through `shim/probe.cpp`, which is compiled the way a dependent compiles (published include directories and definitions only), so its build also checks those.

- `tests/raster.rs`: a rectangle drawn into a raster surface and read back covers exactly its pixels; fractional edges cover the pixels whose centres are inside; a half-transparent fill blends source-over; a zero-sized surface is refused.
- `tests/fonts.rs`: with a private `FONTCONFIG_FILE` that lists only `tests/data/Ahem.ttf`, `Ahem` is matched by family (also as `ahem`), loaded with FreeType, and its `X` glyph measures one em wide from the ascent (0.8 em) to the descent (0.2 em) at several sizes; a space advances one em with no ink; a family that is not installed matches nothing.
- A documentation example for `probe::fill_rect`.

## Status

### 2026-12-17: the crate (branch agent/margen-skia)

Done: the build image has the fontconfig, FreeType, expat and zlib development packages (libpng, libjpeg-turbo and HarfBuzz were there); the crate builds Skia as above and passes its 10 tests on Depot; `margen-build` gained `use_published_headers`, `defines_value` and `parse_defines` (12 tests, 8 before). Every other crate gives the same result as on main (`margen-build` of all 18 crates after rebasing onto `imgcodec`, #101): the same tests pass, and `domtree`, `markdom` and `svgdom` fail their test links on the same 27, 29 and 27 undefined symbols (sorted lists compared with `comm`), none of them Skia's.

Open:

1. Move the Skia sources into the crate (see "Where the sources are"). Outside this package's paths: it moves files out of `webkit/`, `cssparse` and `domtree`.
2. The font backend in `textshape`, then `pixpaint`, depend on this crate.
3. `docs/plans/README.md` and the count of existing crates in ARCHITECTURE.md still describe `margen-skia` as planned, without a plan.
