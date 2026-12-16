# Plan: `pageview`

> **Dropped 2026-12-16 as a crate; the viewer returns as an example program.** Kept for reference: parts of this plan (moving code out of the old C++ embedding layer) still apply to the crates that take that code.


> Written by a planning agent on 2026-12-16 from the state of the tree at that time. Later decisions in [ROADMAP.md](../../ROADMAP.md) and [DECISIONS.md](../../DECISIONS.md) take precedence (in particular: there is no `margen` facade or `hostbridge` crate, and `platsupport` content goes into `margen-wtf`). Line numbers refer to that tree.

## Purpose

The OS window adapter at the top of the stack: the SDL2 demo viewer `margen-view` (view.cpp, view_support.*) and its HTML popups (select, colour, date/time, file chooser, context menu: popups.*, popup_*.cpp). It implements the host side of the hostbridge contract for an OS window (cursors, clipboard, pickers, invalidation, navigation) and drives pages only through the public `margen.h` API. Its own objects must contain no WebCore or WTF symbols.

## Depends on

- hostbridge (host.h types and, later, the Rust HostClient/ResourceProvider traits)
- margen (margen.h API headers always; linked engine only behind an `engine` feature)

## Where its code comes from

- webkit/Source/Margen/view.cpp (1316 lines)
- webkit/Source/Margen/view_support.cpp, view_support.h
- webkit/Source/Margen/popups.cpp, popups.h
- webkit/Source/Margen/popup_color.cpp, popup_datetime.cpp, popup_file.cpp
- (nothing under webkit/Source/WebCore: the closure is margen/margen.h + margen/host.h + SDL2 + libstdc++)

## Status before this plan

Gate G7, package PV (docs/cut/G7-packages.md:211-217, 'now (after MF)', size 1/4 day). G7 P0 (#24) and P0A (#28) are merged. P0 created the stub (crates/pageview/src/lib.rs has a 2-line doc comment, there is no build.rs or native/) and the manifest docs/cut/G7-pageview-sources.txt, which lists exactly the 8 files above. No commit mentions HB, MF or PV (`git log | grep` finds only P0/P0A/AXR-related G7 commits), so hostbridge and margen are still stubs. Design baseline (G7-design.md:60 and :366): 6 TUs, and 1 include violation, 'pagerun 1 (MargenResources.h through FileProvider.h)'. I confirmed it in the tree: view.cpp:31-32 includes FileProvider.h, which includes MargenResources.h (tagged pagerun api in G7-pagerun-sources.txt:565). The design also says pageview is 'already only margen/margen.h and SDL' (G7-design.md:60). That is wrong. view.cpp:31-34 also includes FileProvider.h, MargenResources.h, PngWriter.h and RenderPage.h, which are non-public tool headers (G7-margen-sources.txt:21-26), and RenderPage.cpp:8 includes <WebCore/FontRenderOptions.h>. Today the only build is CMake target margen_view (webkit/Source/Margen/CMakeLists.txt:218-233), which compiles the view sources plus PngWriter.cpp and all of ${margen_COMMON_SOURCES}.

## Dependencies to cut

### Resource loading through a pagerun-internal header

**Evidence.** view.cpp:1198 and view.cpp:1297 `Margen::setResourceProvider(makeFileProvider("", ""))`. The declaration is in MargenResources.h:34 (pagerun, implemented in MargenLoaderStrategy.cpp:34), reached through FileProvider.h (margen tool header). The public equivalent already exists: `Engine::setResourceProvider(const ResourceProvider&)` (margen.h; Engine.cpp:605-621 wraps the internal one).

**Cut.** Add a pageview-owned file provider `MargenView::fileResourceProvider()` plus `mimeTypeForPath` (in a new native/Source/Margen/view_files.{h,cpp}, or in Rust through hostbridge's ResourceProvider once HB lands). Install it with `engine.setResourceProvider(...)`. Drop the FileProvider.h and MargenResources.h includes from view.cpp. Behaviour difference: wpt '.headers' sidecars (FileProvider.cpp:78-100) are lost. No file in tests/samples has one (find finds none), so check-viewer is unaffected. Alternative if MF prefers it: margen exposes a public file provider in margen.h.

### Engine construction through the tool helper

**Evidence.** view.cpp:34 includes RenderPage.h, and view.cpp:1197/1296 call `toolEngine()`. RenderPage.cpp:8 includes <WebCore/FontRenderOptions.h>, so linking that helper puts a WebCore object into the viewer.

**Cut.** Replace it with a function-local `static std::unique_ptr<Engine> engine = Engine::create();` in view.cpp. This is identical behaviour: toolEngine() does only that, and configureTextRendering is only on the renderDocument path, which the viewer does not use. Remove the RenderPage.h include.

### PNG writing and frame hash in the margen-owned PngWriter

**Evidence.** view.cpp:33 includes PngWriter.h. writePNG is called at view.cpp:940 and :1222, fnv1a at :1129, :1176 and :1226. PngWriter.cpp is in the margen manifest (G7-margen-sources.txt:25) and is also linked by margen-tools. Compiling it again inside pageview would give the partition a duplicate TU and duplicate `Margen::writePNG` symbols at link time.

**Cut.** pageview owns `pageview_write_png` and `pageview_fnv1a`, implemented in Rust (the `png` crate and a 6-line FNV-1a) and exported as `extern "C"` through a small native/Source/Margen/view_png.h. view.cpp calls those. check-viewer compares the printed RGBA fnv1a hashes and same-binary PNGs (scripts/check-viewer.sh:52, 69-72, 105, 142), so a different PNG encoder does not break parity. This also removes libpng from pageview.

### Cursor contract leaks WebCore enum values

**Evidence.** MargenClients.cpp:262 `client.onCursorChange(..., static_cast<int>(cursor.type()))` passes WebCore::PlatformCursorType (platform/Cursor.h:79) raw. view.cpp:132-136 hard-codes those numbers ('WebCore's Cursor::Type values ... PlatformCursorType').

**Cut.** hostbridge (HB) adds a `CursorKind` enum to host.h and to its Rust mirror. pagerun's embedding (EMB2, MargenClients.cpp) maps PlatformCursorType to CursorKind. pageview switches systemCursorFor() to CursorKind. Until then, keep the numbers and add a test that pins them.

### API headers live only in webkit/Source/Margen/include

**Evidence.** popups.h:12, view_support.h:8 and view.cpp:37 include "margen/margen.h", which includes "host.h" (margen.h:17). The hostbridge and margen crates are stubs with no build.rs and no `links`, so there is no DEP_*_INCLUDE for pageview to use. G7-margen-sources.txt:20 tags margen.h as `api` and :27 tags host.h as `hostbridge`.

**Cut.** hostbridge vendors native/include/margen/host.h and margen vendors native/include/margen/margen.h. Each gets a build.rs that only prints `cargo:include=` and a `links` key. margen's default features compile no native code and link nothing, so pageview can depend on it header-only. The `engine` feature in pageview turns on margen's linking mode (integrated-link from MF now, the crate pipeline after X-M).

### Hidden data contract on the snapshot JSON schema

**Evidence.** view_support.cpp:17 has a hand-written JSON reader. view_support.cpp:194-197 and :267-269 call `snapshotJSON` and read the 'href' attribute (view_support.cpp:326) for linkAt/controlIdAt/measureTexts. This ties the viewer to docshot's schema (docs/SNAPSHOT-SCHEMA.md).

**Cut.** Not a link-time coupling, so it does not block. Pin the schema fields the viewer reads with a fake-engine test that feeds a fixture JSON. Later, ask MF for public `Page::linkAt` and `Page::controlAt` hit-test calls so the JSON reader can be deleted.

### Two copies of the sources (CMake and the crate)

**Evidence.** CMakeLists.txt:224 `set(margen_view_SOURCES view.cpp view_support.cpp popups.cpp popup_color.cpp popup_datetime.cpp popup_file.cpp PngWriter.cpp ${margen_COMMON_SOURCES})`

**Cut.** After vendoring, point the CMake margen_view target at crates/pageview/native/Source/Margen/* and delete the webkit/Source/Margen copies, so there is one source of truth. The monolith then stays only as the comparison build.

## Ready to start

Yes.

### Waits for

- The real `margen-view` binary (feature `engine`) and the check-viewer parity run wait for the margen facade to link an engine: MF's integrated-link mode, which needs the CMake archives of $MARGEN_INTEGRATED_BUILD that exist only on the old build container, or X-M's crate pipeline, which waits for every lower crate
- The Rust `hostbridge::HostClient` implementation (the PV brief's Rust module) and the CursorKind cut wait for HB's traits and #[repr(C)] mirrors
- Nothing blocks the first task: headers can be exported by tiny build.rs files in hostbridge and margen, the popup and view objects compile against headers only, and the tests use a fake engine

## First task

Goal: make pageview a real crate that passes `margen-build pageview` (cargo build -p pageview && cargo test -p pageview) on its own, with no engine, no WebCore, no WTF and no extract-native.py. Its build needs only header exports from hostbridge and margen, plus SDL2.

Steps:
1. Builder: in .depot/cargo.Dockerfile add `libsdl2-dev` to the apt-get install list.
2. Header exports, the minimum needed. If HB or MF already landed this, use theirs instead.
   a. crates/hostbridge: copy webkit/Source/Margen/include/margen/host.h to crates/hostbridge/native/include/margen/host.h. Add `links = "margen_hostbridge"` and a build.rs that prints `cargo:include=<CARGO_MANIFEST_DIR>/native/include` and rerun-if-changed. Compile no native code.
   b. crates/margen: same with margen.h into crates/margen/native/include/margen/margen.h, and `links = "margen_facade"`. Default features compile and link nothing.
3. Vendor (plain copy from webkit/Source/Margen at d03ba494) into crates/pageview/native/Source/Margen/: view.cpp, view_support.cpp, view_support.h, popups.cpp, popups.h, popup_color.cpp, popup_datetime.cpp, popup_file.cpp. List the .cpp files in native/sources.txt.
4. Cut the non-API includes in the vendored view.cpp. Remove the includes of FileProvider.h, MargenResources.h, PngWriter.h and RenderPage.h (view.cpp:31-34).
   a. New view_files.{h,cpp} (namespace MargenView): fileResourceProvider() returns a Margen::ResourceProvider that resolves file:// URLs, and mimeTypeForPath() uses the same extension table as FileProvider.cpp. Replace view.cpp:1198/1297 with `engine.setResourceProvider(MargenView::fileResourceProvider())`. Replace mimeTypeForPath at view.cpp:308/1211.
   b. Replace toolEngine() at view.cpp:1197/1296 with a function-local static from `Engine::create()`.
   c. New view_png.h declares `extern "C" bool pageview_write_png(const char*, const uint8_t*, int, int); uint64_t pageview_fnv1a(const uint8_t*, size_t);`. Implement both in src/png.rs with the `png` crate, unpremultiplied RGBA8 and the same FNV-1a 64-bit constants as PngWriter.cpp. Replace the calls at view.cpp:940, 1129, 1176, 1222 and 1226.
5. crates/pageview/build.rs: use plain cc::Build, NOT margen_build::Native, so no WebKit or WTF include root is visible. Settings: C++20, -Wall -Wextra -Werror, -fno-exceptions -fno-rtti as the CMake target has. Include paths: DEP_MARGEN_HOSTBRIDGE_INCLUDE and DEP_MARGEN_FACADE_INCLUDE. Add a static_assert(MARGEN_INTERACTION) in a small shim, because the viewer requires the full profile.
   a. Archive margen_pageview_popups: popups*.cpp and view_support.cpp (no SDL).
   b. Archive margen_pageview_view: view.cpp and view_files.cpp, compiled with -Dmain=margen_view_main and the SDL2 cflags from pkg-config.
   c. Also compile a test shim shim/pageview_test_ffi.cpp with C entry points over the Popup classes, placeNear, Scroller, resolveUrl and mimeTypeForPath.
   d. Do not link margen. Emit the SDL2 link only for the view archive.
6. Cargo.toml: dependencies hostbridge and margen (default-features = false), png. Feature `engine = ["margen/integrated-link"]`, or leave it empty with a TODO if MF has not defined that feature yet. Add `[[bin]] name = "margen-view"`, path src/bin/margen-view.rs, `required-features = ["engine"]`. The bin passes argv to margen_view_main.
7. Tests (all must run without the engine):
   a. tests/popups.rs and tests/support.rs (cases in tests_to_add).
   b. tests/isolation.rs runs `nm -C -u` on the archives in OUT_DIR (path exported via cargo:rustc-env) and fails on WebCore::, WTF:: or bmalloc.
   c. tests/fake_engine.rs links view.cpp against tests/fake_engine.cpp, built by build.rs only for tests (a separate archive, with links only from the test target). It checks: --screenshot writes a PNG whose decoded pixels hash to the printed fnv1a, two runs are identical, and with SDL_VIDEODRIVER=offscreen a short --events script (move, click, text, key Enter, scroll, hash, quit) runs and exits 0.
8. Update docs/cut/G7-pageview-sources.txt (new files) and the pageview src/lib.rs doc comment.

Done criteria:
- `margen-build pageview` reports build=OK and test=OK, with all new tests passing.
- `margen-build hostbridge margen` still passes.
- `nm -u` of the pageview archives has no WebCore:: or WTF:: symbols.
- No existing test is weakened or removed.
- The CMake margen_view target is untouched in this task (the switch is a follow-up).

## Tests to add

- tests/popups.rs: through a C-ABI test shim (shim/pageview_test_ffi.cpp, which compiles popups*.cpp with headers only and links no engine and no SDL): select popup keyboard navigation, type-ahead with an injected setPopupClock, disabled, separator and group rows; colour popup #rrggbb/#rrggbbaa parse and round-trip; date/time popup value, min, max and step clamping for date/time/datetime-local/month/week with a fixed clock (MARGEN_VIEW_NOW semantics); file popup listing of tests/samples/chooser; context menu chooses the action; placeNear above/below/clamp; Scroller setSizes/ensureVisible/centerOn/drag; htmlEscape
- tests/support.rs: MargenView::resolveUrl (file: URLs, fragments, ../ paths) and mimeTypeForPath for the new pageview file provider
- tests/isolation.rs: run `nm -C -u` over the pageview static archive(s) in OUT_DIR and fail on any `WebCore::`, `WTF::` or `bmalloc` reference (the PV brief requires this check as a test). It also asserts that the only Margen:: references are public margen.h members (Engine::*, Page::*, snapshotToJSON)
- tests/fake_engine.rs plus tests/fake_engine.cpp (a test-only definition of the margen.h Engine/Page members that paints a deterministic bitmap from the loaded HTML length): link view.cpp, built with -Dmain=margen_view_main, against the fake. Then: --screenshot writes a valid PNG whose decoded RGBA fnv1a matches the printed hash; two runs are byte-identical; --size/--dpr/--seek parsing; with SDL_VIDEODRIVER=offscreen (or dummy) an --events script of move/click/key/text/scroll/shot/hash/pos/quit runs and calls the expected Page methods in order; linkAt/controlIdAt on a fixture snapshot JSON
- tests/cursor.rs: pin the cursor numbers view.cpp:132-136 uses, until the hostbridge CursorKind enum replaces them
- Under feature `engine` (once MF integrated-link or X-M exists): tests/viewer_parity.rs runs the real margen-view --screenshot over tests/samples/*.html and compares fnv1a with the CMake margen-view, and scripts/check-viewer.sh passes with BIN set to the crate binary

## Files outside the crate that change

- .depot/cargo.Dockerfile: add libsdl2-dev to the apt-get line (the builder image has no SDL2 today, so pkg-config sdl2 fails). libpng-dev is not needed if PNG writing moves to Rust
- crates/hostbridge/Cargo.toml (+ links = "margen_hostbridge"), new crates/hostbridge/build.rs (prints cargo:include only), new crates/hostbridge/native/include/margen/host.h (vendored copy). Coordinate with or defer to package HB
- crates/margen/Cargo.toml (+ links = "margen_facade", features engine/integrated-link off by default), new crates/margen/build.rs (header export only by default), new crates/margen/native/include/margen/margen.h. Coordinate with or defer to package MF
- Cargo.lock (png, crc32fast, fdeflate/miniz_oxide; pkg-config and cc are already present)
- scripts/check-viewer.sh:17: `BIN=${BIN:-build/htmlcss/bin/margen-view}` so the crate binary can be checked
- webkit/Source/Margen/CMakeLists.txt:224: build margen_view from crates/pageview/native/Source/Margen/* (plus the new view_files.cpp) and drop PngWriter.cpp and ${margen_COMMON_SOURCES} that the viewer does not need. Then delete webkit/Source/Margen/{view.cpp,view_support.*,popups.*,popup_*.cpp}
- Later, owned by HB and EMB2: webkit/Source/Margen/include/margen/host.h (CursorKind enum) and webkit/Source/Margen/MargenClients.cpp:262 (map PlatformCursorType to CursorKind)
- docs/cut/G7-pageview-sources.txt: new paths and the added view_files.*/view_png.h; docs/cut/G7-design.md:60 corrects 'already only margen/margen.h and SDL'

## Risks

- Overlap with hostbridge (HB): the header-export build.rs and the vendored host.h belong to HB's crate. Doing it here can collide with HB's PR, so coordinate or land it as a minimal P0b-style commit. The PV brief's 'SDL host as hostbridge::HostClient for Rust users' duplicates the trait surface HB defines. pageview must implement HB's trait, not define its own
- Overlap with margen and margen-tools (MF): FileProvider/mimeTypeForPath and PngWriter/fnv1a get a second, pageview-owned implementation. That is small duplicated logic, chosen over a coupling. The alternative is for MF to publish a file provider in margen.h and keep one copy
- Docs are inaccurate: G7-design.md:60 says pageview already uses only margen.h and SDL, but view.cpp:31-34 includes four non-API Margen headers, one of which leads to WebCore (RenderPage.cpp:8)
- The builder image has no SDL2 (.depot/cargo.Dockerfile installs only glib, icu, harfbuzz and libxml2), so the crate cannot build remotely until the Dockerfile change lands. Offscreen or dummy SDL video drivers must be available in Ubuntu's libsdl2
- The real binary depends on MF's integrated-link mode, which links CMake archives that exist only on the old build container. That cannot run on Depot, so parity with the CMake margen-view may only be checkable after X-M
- Two copies of the viewer sources (webkit/Source/Margen and crates/pageview/native) drift until the CMake target is switched to the crate copy and the originals are deleted
- The cursor ints passed through HostClient::onCursorChange are WebCore::PlatformCursorType values (MargenClients.cpp:262). This is a semantic coupling that needs an HB/EMB2 change to host.h
- view_support parses snapshotJSON output with its own JSON reader (view_support.cpp:17, 194-197, 267-269), so it silently depends on docshot's schema
- MARGEN_INTERACTION: the viewer cannot build against a core-profile margen. The feature wiring must make that a clear compile error
- G6-design.md:118 calls drag images a 'pagerun/pageview concern'. DragImageSkia is WebCore and must stay in pagerun or pixpaint; pageview must not take it
- The fake engine defines margen.h class members in a test TU. It must never get into the non-test archive, or it would shadow the real engine with feature engine

## Size

About 7 agent-hours; about 10 C++ files.
