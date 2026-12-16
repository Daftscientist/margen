# Plan: `margen-tools`

> **Dropped 2026-12-16 as a crate; the reference-test tools return as a test harness once the crates render pages.** Kept for reference: parts of this plan (moving code out of the old C++ embedding layer) still apply to the crates that take that code.


> Written by a planning agent on 2026-12-16 from the state of the tree at that time. Later decisions in [ROADMAP.md](../../ROADMAP.md) and [DECISIONS.md](../../DECISIONS.md) take precedence (in particular: there is no `margen` facade or `hostbridge` crate, and `platsupport` content goes into `margen-wtf`). Line numbers refer to that tree.

## Purpose

Builds the Phase 1 command-line tools (margen_reftest, margen_features, margen_snapshot, margen_drive, margen_render, margen_smoke) from their C++ sources as Rust [[bin]] targets linked against the margen facade crate, so the reftest/features/snapshot/drive/render suites can run on the crate-built engine (G7 design 6.2, S15). After the cuts below it should also own the tool-support code (RenderPage, FileProvider, PngWriter), which uses only the public margen.h/host.h API.

## Depends on

- margen
- hostbridge

## Where its code comes from

- webkit/Source/Margen/reftest.cpp
- webkit/Source/Margen/features.cpp
- webkit/Source/Margen/feature_images.h
- webkit/Source/Margen/snapshot_tool.cpp
- webkit/Source/Margen/drive.cpp
- webkit/Source/Margen/render.cpp
- webkit/Source/Margen/smoke.cpp
- webkit/Source/Margen/RenderPage.{h,cpp} (move proposed: G7-margen-sources.txt currently files it under the facade with tag api)
- webkit/Source/Margen/FileProvider.{h,cpp} (move proposed, same reason)
- webkit/Source/Margen/PngWriter.{h,cpp} (move proposed, same reason)
- No webkit/Source/WebCore area: once the cuts land, the crate includes nothing from WebCore, WTF or PAL

## Status before this plan

G7 owns this crate. G7 P0 is merged (PR #24, 858a93db). It added the workspace stub (crates/margen-tools/Cargo.toml plus a 2-line src/lib.rs doc comment, no build.rs, no native/) and the manifest docs/cut/G7-margen-sources.txt, which tags drive/features/feature_images.h/reftest/render/smoke/snapshot_tool as `margen-tools`. G7 P0A is merged (PR #28, e45798ea), but it does not touch this crate. The package that fills the crate, MF (G7-packages.md:24 and 203-209: '`margen-tools`: compiles the unchanged tool sources with -Dmain=margen_<tool>_main ... install.sh'), has not started. HB (hostbridge, also a doc-comment stub), which MF waits for, has not started either. PH (parity harness) has not started: there is no scripts/g7-parity.sh, no scripts/g7-parity-compare.py and no tests/parity/. The final composition package X-M (G7-packages.md:283) waits for every lower crate. Include baseline (G7-design.md:365, 369 and 409): margen-tools has 6 TUs scanned, 5 of them violating, 6 violations in total (pagerun 4 = MargenResources.h through FileProvider.h in drive/reftest/render/snapshot_tool; WebCore 2 = smoke.cpp's MIMETypeRegistry.h and ThreadGlobalData.h). RenderPage.cpp's FontRenderOptions.h violation is counted under the facade row today. Nothing about the crate builds or tests today. It is an empty stub.

## Dependencies to cut

### Tools use pagerun's internal resource-provider global instead of the public Engine API

**Evidence.** FileProvider.h:6 and drive.cpp:19 include MargenResources.h. They call the free function Margen::setResourceProvider(ResourceProviderFunction), which is defined in webkit/Source/Margen/MargenLoaderStrategy.cpp:34 (pagerun embedding). Call sites: reftest.cpp:145, render.cpp:76/79, snapshot_tool.cpp:67/70, drive.cpp:85. These are 4 of the crate's 6 include violations (G7-design.md:369).

**Cut.** Change makeFileProvider to return an owned object that exposes the public Margen::ResourceProvider (host.h:41, a userData plus resolve function pointer). The tools then call toolEngine().setResourceProvider(...) (margen.h:50, implemented at Engine.cpp:605). Delete the MargenResources.h include from FileProvider.h and drive.cpp. Afterwards no tool reaches pagerun.

### Response headers are missing from the public resource result, so the wpt .headers sidecar would be lost

**Evidence.** FileProvider.cpp:78-100 applies '<file>.headers' sidecars into ResourceResponseData.headers (for example X-Content-Type-Options), and MargenLoaderStrategy.cpp:106 consumes result.headers. The public ResourceResult (host.h:34-39) has only data, size, mimeType and status, and Engine.cpp:609-619 copies only those fields.

**Cut.** Add response headers to host.h ResourceResult as a header count plus name/value pairs, with a C-compatible layout that the hostbridge #[repr(C)] mirror can copy. Copy them in Engine.cpp's setResourceProvider lambda into ResourceResponseData.headers. This must land together with HB (hostbridge mirror) and the facade change. Without it, switching to the public API changes reftest results for wpt tests that ship .headers files.

### Tool helper writes the text-shaping (textshape) singleton directly

**Evidence.** RenderPage.cpp:8 includes <WebCore/FontRenderOptions.h>, and RenderPage.cpp:30-35 calls WebCore::FontRenderOptions::singleton().setHinting(Full) when MARGEN_PIXEL_ALIGNED_TEXT is set. The owner is textshape: docs/cut/G6-paint-sources.txt:140 and G7-textshape-backend-sources.txt:39.

**Cut.** Move the MARGEN_PIXEL_ALIGNED_TEXT handling into the facade, either as Engine::create(EngineOptions{pixelAlignedText}) or by having Engine::create read the environment variable before the first font is created. RenderPage.cpp then calls only the public API and needs no config.h.

### smoke.cpp is a WebCore/WTF link check, not an API tool

**Evidence.** smoke.cpp:9-11 includes <WebCore/MIMETypeRegistry.h>, <wtf/MainThread.h> and <wtf/text/WTFString.h>, and calls WTF::initializeMainThread() and WebCore::MIMETypeRegistry::isSupportedImageMIMEType. MIMETypeRegistry belongs to G2 resload (G3-design.md:1211). These are the other 2 of the crate's 6 violations.

**Cut.** Rewrite margen_smoke to use only margen.h: Engine::create, createPage 1x1, loadHTML('<p>x'), paint, exit 0. Move the image-MIME check into the resload crate's own cargo test (and initializeMainThread into margen-wtf's tests). Keep the tool name so scripts that call margen_smoke keep working.

### The WebKit build prelude is included by tools that do not need it

**Evidence.** features.cpp:8, smoke.cpp:7 and RenderPage.cpp:4 include Source/Margen/config.h. That pulls in cmakeconfig.h, wtf/Platform.h, WebCore/PlatformExportMacros.h, pal/ExportMacros.h, wtf/FastMalloc.h and wtf/TZoneMalloc.h. features.cpp uses no WTF or WebCore name (grep for WTF, wtf/, WebCore:: and _s finds nothing). Its only includes are feature_images.h and margen/margen.h.

**Cut.** Remove the config.h include from features.cpp. smoke.cpp and RenderPage.cpp lose it as part of the two cuts above. After that the tool TUs compile with only std, margen.h, host.h and libpng. They need no margen_build::Native configuration, no WebKit defines and no vendored WebKit headers.

### Manifest and design disagree on who owns the tool-support files

**Evidence.** docs/cut/G7-margen-sources.txt lists Source/Margen/{RenderPage,FileProvider,PngWriter}.{h,cpp} under the margen facade, with the .h files tagged api. G7-design.md section 6.2 item 1 says margen-tools compiles PngWriter.cpp, FileProvider.cpp and RenderPage.cpp. PngWriter.cpp:8 pulls in libpng (CMakeLists.txt:64 adds PNG::PNG only to margen_render). view.cpp:1198/1297 (pageview) also uses makeFileProvider.

**Cut.** Reclassify the three files as margen-tools, because they are tool support built on the public API and should keep libpng out of the facade. margen-tools then declares links = "margen_tools" and exports its include root and its static support library (toolsupport: FileProvider, PngWriter, RenderPage). pageview depends on it for FileProvider and PngWriter. Update G7-margen-sources.txt so g7-includes.py classifies the files consistently.

### There is no crate-built engine to link the tool binaries against

**Evidence.** crates/margen/src/lib.rs is a 2-line doc comment, with no build.rs and no links key. The tools call Engine::create, Page::loadHTML, paint, snapshot, snapshotToJSON and the interaction API (margen.h:36-166), all implemented only in the CMake-built Engine.cpp and EngineInteraction.cpp. G7-design 6.2 item 2 plans a transitional `integrated-link` feature that links the CMake archives of $MARGEN_INTEGRATED_BUILD, and that build directory exists only on the old build container.

**Cut.** Gate the binaries with required-features = ["engine"] (engine = dep:margen). The default build compiles every tool TU into a static archive against the API headers only. Tests link that archive against an in-crate fake implementation of margen.h (pimpl Engine::Impl and Page::Impl, deterministic paint), passed only to test targets with cargo:rustc-link-arg-tests and compiled only when `engine` is off. Turn `engine` on by default once margen links a real engine (MF integrated-link, finally X-M). cargo build -p margen-tools && cargo test -p margen-tools then pass alone today, and the binaries keep exactly the C++ tools' behavior.

### The API headers are only reachable inside webkit/

**Evidence.** margen.h and host.h exist only at webkit/Source/Margen/include/margen/. Neither crates/margen nor crates/hostbridge declares links or emits cargo:include, so no DEP_MARGEN_INCLUDE or DEP_HOSTBRIDGE_INCLUDE exists for margen-tools' build.rs.

**Cut.** hostbridge owns include/margen/host.h (links = "hostbridge", build.rs prints cargo:include=<crate>/include). margen owns include/margen/margen.h (links = "margen", cargo:include, and cargo:profile=core|full). margen-tools reads DEP_MARGEN_INCLUDE and DEP_HOSTBRIDGE_INCLUDE and never reads the webkit/ tree.

### Build profile and the MARGEN_INTERACTION ABI must match the linked facade

**Evidence.** host.h:20-24 derives MARGEN_INTERACTION from MARGEN_PROFILE_CORE, and margen.h:21, 90 and 134 compile the interaction API in or out depending on it. features.cpp has 27 #if MARGEN_INTERACTION blocks. CMakeLists.txt:59 and 210 build render/reftest and drive only in the full profile.

**Cut.** Add a crate feature `interaction` that forwards to margen/interaction. build.rs defines MARGEN_PROFILE_CORE=1 when the feature is off, and fails if DEP_MARGEN_PROFILE disagrees. The drive binary gets required-features ["engine","interaction"]. features runs in both profiles (features-core.txt covers core).

### The renamed main entry points have C++ linkage and differing signatures

**Evidence.** drive.cpp:74 and smoke.cpp:14 declare int main(). reftest.cpp:127, render.cpp:33, snapshot_tool.cpp:20 and features.cpp:2040 declare int main(int, char**). -Dmain=margen_<tool>_main produces mangled C++ symbols that a Rust extern "C" block cannot call. File-scope helpers (onPicker, onNavigate, state, engine, mimeTypeForPath) are inside anonymous namespaces (reftest.cpp:30, drive.cpp:30, features.cpp:27), so the tool objects do not collide.

**Cut.** Use one cc::Build per tool with -Dmain=margen_<tool>_main. Add shim/entries.cpp, which declares each renamed function with its exact signature and exports extern "C" int margen_tools_<tool>(int, char**). src/bin/<tool>.rs passes std::env::args through as a C argv and calls process::exit with the return code.

## Ready to start

Yes.

### Waits for

- Nothing blocks the cuts, the header-only compile or the fake-engine tests, except agreement with HB on the host.h ResourceResult headers layout. The same agent can make that edit because HB has not started.
- Real binaries that do real work: MF's margen integrated-link mode (needs $MARGEN_INTEGRATED_BUILD, which exists only on the old build container) or, finally, X-M with margen linking the composed crates. X-M waits on pagerun, stylecompose, paintcompose, axtree, docshot and every G3-G6 crate.
- Parity runs: PH (scripts/g7-parity.sh, g7-parity-compare.py and the tests/parity/drive corpus).

## First task

Goal: make crates/margen-tools a real crate where `margen-build margen-tools` (cargo build -p margen-tools && cargo test -p margen-tools) passes today without any engine crate. Afterwards every tool TU compiles against only the public API headers (margen.h and host.h), and its behavior is tested against an in-crate fake engine.

Step 1. Cut the tool sources in webkit/Source/Margen. Keep the monolithic CMake build working and producing identical results.
(a) Change FileProvider.h/.cpp so they no longer include MargenResources.h. Add `struct FileProvider` (owns root, virtualOrigin and per-resolve scratch storage) with `Margen::ResourceProvider provider()`. Make makeFileProvider return std::unique_ptr<FileProvider>, or a process-lifetime static for the tools.
(b) Extend host.h ResourceResult with `const char* const* headerNames; const char* const* headerValues; size_t headerCount;`, defaulting to null/0. In Engine.cpp's setResourceProvider lambda (around line 609), copy them into ResourceResponseData.headers. FileProvider's .headers sidecar (FileProvider.cpp:78-100) fills them.
(c) In reftest.cpp:145, render.cpp:76/79, snapshot_tool.cpp:67/70 and drive.cpp:85, call Margen::toolEngine().setResourceProvider(provider). Remove `#include "MargenResources.h"` from drive.cpp.
(d) RenderPage.cpp: remove config.h and <WebCore/FontRenderOptions.h>. Move configureTextRendering's body into Engine::create in Engine.cpp so it still runs before the first font is created, still gated by MARGEN_PIXEL_ALIGNED_TEXT.
(e) features.cpp: remove `#include "config.h"`.
(f) smoke.cpp: rewrite on margen.h only (Engine::create, createPage("smoke",1,1), loadHTML("<p>x</p>","about:blank"), paint, print one line, exit 0/1). Record that the MIMETypeRegistry check moves to resload's tests.
Run `python3 scripts/g7-includes.py --report-only` on the touched files if the build dir is available. The target is 0 violations for margen-tools, down from 6.

Step 2. Crate layout.
Copy the tool files verbatim into crates/margen-tools/native/Source/Margen/: reftest.cpp, features.cpp, feature_images.h, snapshot_tool.cpp, drive.cpp, render.cpp, smoke.cpp, RenderPage.{h,cpp}, FileProvider.{h,cpp}, PngWriter.{h,cpp}. Add native/sources.txt. Do not use extract-native.py: there is no WebKit closure.
Put copies of margen.h and host.h under crates/margen/include/margen and crates/hostbridge/include/margen. Give both crates `links` plus a build.rs printing cargo:include. Margen also prints cargo:profile (minimal edits to those stubs, in coordination with the MF and HB owners). margen-tools' build.rs reads DEP_MARGEN_INCLUDE and DEP_HOSTBRIDGE_INCLUDE.
Cargo.toml contents:
- dependencies: margen and hostbridge (path)
- build-dependencies: cc and pkg-config (libpng)
- dev-dependencies: png and tempfile
- features: interaction (forwards to margen/interaction), engine (default off for now)
- links = "margen_tools"
- [[bin]] margen_reftest, margen_features, margen_snapshot, margen_render and margen_smoke with required-features ["engine"]; margen_drive with ["engine","interaction"].

Step 3. build.rs. Use plain cc (C++23, -fno-exceptions -fno-rtti to match the facade, no WebKit defines). Compile:
- the toolsupport archive: RenderPage, FileProvider, PngWriter, shim/toolsupport_ffi.cpp
- one archive per tool with -Dmain=margen_<tool>_main
- shim/entries.cpp, which declares `int margen_drive_main();`, `int margen_smoke_main();` and the four `int margen_X_main(int,char**)`, then defines extern "C" margen_tools_<tool>(int,char**)
Define MARGEN_PROFILE_CORE=1 when the interaction feature is off, and panic if DEP_MARGEN_PROFILE disagrees. When CARGO_FEATURE_ENGINE is unset, compile tests/support/fake_engine.cpp and pass it only to tests via cargo:rustc-link-arg-tests. The fake implements every out-of-line symbol in margen.h: Engine::create/~Engine/setResourceProvider/setHostClient/createPage/findPage, every Page member, and snapshotToJSON. Its paint fills the bitmap with a colour derived from the FNV of the loaded content, and its snapshot returns fixed bytes and JSON.

Step 4. src/lib.rs. Add a safe `pub fn run(tool: Tool, args: &[&str]) -> i32` over the extern "C" entries, and safe wrappers for the toolsupport FFI. src/bin/*.rs are one-line mains calling run with std::env::args.

Step 5. Add the tests listed in tests_to_add (file_provider, png_writer, render/reftest/snapshot/features/smoke against the fake, drive under interaction). Use pipe plus dup2 for the stdin tools, one test function per file.

Done when:
- `margen-build margen-tools` passes in the default configuration and with `--features interaction`.
- No file under crates/margen-tools includes anything other than std, libpng, margen.h, host.h or its own headers (check with grep).
- The monolithic build on the old container still passes check-quick.sh with the ratchet GREEN and F01-F29 passing, and drive and render outputs on tests/samples are byte-identical before and after the Step 1 edits.
- No golden list and no existing test is weakened.
- docs/cut/G7-margen-sources.txt is updated to reclassify RenderPage, FileProvider and PngWriter.

## Tests to add

- tests/file_provider.rs (via a small C ABI in shim/toolsupport_ffi.cpp): maps a virtual origin to a root, maps file:// URLs to themselves, returns false for missing files, checks mimeTypeForPath's extension table, checks that a '<file>.headers' sidecar sets Content-Type on mimeType and passes other headers through the new ResourceResult headers.
- tests/png_writer.rs: writePNG round-trip of a 3x2 RGBA buffer, decoded with the `png` dev-dependency (identical pixels and IHDR), plus fnv1a known-answer vectors (empty input and 'a').
- tests/render_fake.rs: runs margen_tools_render in-process against the fake engine on a temp HTML file, then asserts the PNG exists, has the requested size and that the printed FNV matches a second run (determinism).
- tests/reftest_fake.rs: margen_tools_reftest with stdin redirected through a pipe and dup2. Identical test and ref files PASS, a different ref FAILs. Checks the output line format and the probe command. Bad --size or a missing --root exits with 2.
- tests/snapshot_fake.rs: margen_tools_snapshot writes the fake's snapshot bytes and JSON. Checks --sections parsing and the error exit codes.
- tests/features_fake.rs: margen_features with an unknown test id exits 0 and prints nothing. This proves features.cpp links against the whole margen.h surface in both profiles.
- tests/smoke_fake.rs: the rewritten smoke exits 0 against the fake engine.
- tests/drive_fake.rs (feature interaction): a scripted stdin session of load/dump/click/key against the fake. Checks the command parser's output and the clipboard and picker callbacks.
- tests/e2e_engine.rs (feature engine, enabled when margen links a real engine): render tests/samples/hello.html, snapshot it, features F01, and reftest one quick-tier pair. Compare against the integrated binaries' outputs recorded by PH.

## Files outside the crate that change

- webkit/Source/Margen/FileProvider.h and FileProvider.cpp: drop MargenResources.h; return a public ResourceProvider and keep sidecar headers
- webkit/Source/Margen/drive.cpp, reftest.cpp, render.cpp, snapshot_tool.cpp: replace Margen::setResourceProvider(...) with toolEngine().setResourceProvider(...)
- webkit/Source/Margen/smoke.cpp: rewrite on margen.h only
- webkit/Source/Margen/features.cpp: remove the config.h include
- webkit/Source/Margen/RenderPage.cpp: drop config.h and FontRenderOptions; pass the pixel-aligned option through the public API
- webkit/Source/Margen/include/margen/host.h: add response headers to ResourceResult (shared with hostbridge)
- webkit/Source/Margen/include/margen/margen.h: EngineOptions or a pixel-aligned-text option, if the API route is chosen over reading the environment variable in Engine::create
- webkit/Source/Margen/Engine.cpp (around line 605 and Engine::create): copy the headers and apply FontRenderOptions inside the facade
- webkit/Source/Margen/CMakeLists.txt: no change needed if the sources stay in place; keep the monolithic tools building for the final comparison
- crates/hostbridge/{Cargo.toml,build.rs,include/margen/host.h}: links = "hostbridge" and cargo:include (HB package)
- crates/margen/{Cargo.toml,build.rs,include/margen/margen.h}: links = "margen", cargo:include, cargo:profile and feature interaction (MF package)
- docs/cut/G7-margen-sources.txt: reclassify RenderPage, FileProvider and PngWriter as margen-tools
- docs/cut/G7-design.md section 6.2 and G7-packages.md MF: record the cuts. The tool sources are no longer 'unchanged'.
- crates/pageview/Cargo.toml (later): depend on margen-tools for FileProvider and PngWriter instead of compiling its own copies

## Risks

- Overlap with the margen facade: G7-margen-sources.txt assigns RenderPage, FileProvider and PngWriter to margen (tag api), while G7-design 6.2 has margen-tools compile them. If ownership is not settled, g7-partition.py will report double ownership, or the facade will carry libpng.
- Overlap with pageview: view.cpp:1198/1297 uses makeFileProvider, and margen_view links PNG::PNG (CMakeLists.txt:226). Either pageview depends on margen-tools' toolsupport library or the code is duplicated. Duplication would violate the 'pull only what you need / smallest size' goal and the one-owner partition rule.
- Overlap with PH: install.sh, build/pipeline/bin and the parity scripts sit between MF (crate) and PH (harness). Assign clearly which package copies the binaries.
- The host.h ResourceResult change is an ABI change of the host contract. hostbridge's #[repr(C)] mirror (HB), Engine.cpp (facade) and the tools must change together, or the crates disagree on struct layout.
- The design says the tools are built from 'unchanged' sources. These cuts change them, so the integrated pass lists must be re-proven identical: check-quick and the full tier on the old CMake container, which is the only place the monolithic build exists.
- Moving FontRenderOptions setup into Engine::create must still run before the first font is created. It also now affects every engine user that sets MARGEN_PIXEL_ALIGNED_TEXT, not only the tools (the variable is opt-in, so the default does not change).
- The fake engine can drift from margen.h. That is mitigated because it must implement every symbol to link, but its semantics are arbitrary, so the fake tests cover CLI, I/O and format logic only, not rendering correctness.
- Real end-to-end value depends on the margen crate linking an engine. MF's integrated-link mode needs $MARGEN_INTEGRATED_BUILD (old container only), and the crate-only path waits for X-M, the critical-path end of the whole project. Until then, the default `engine`-off build ships no runnable binaries.
- Profile mismatch: MARGEN_INTERACTION changes the compiled API surface. A tools build in one profile linked against a facade built in the other would fail to link or misbehave, so DEP_MARGEN_PROFILE must be checked.
- Replacing libpng with the Rust png crate would remove a system dependency, but it changes the PNG bytes, and render parity requires byte-identical PNGs. Keep libpng (via pkg-config) until parity is redefined over pixels.
- The stdin-driven tools (reftest, drive) are tested in-process through dup2 on fd 0. Tests must not run concurrently within one test binary.

## Size

About 10 agent-hours; about 11 C++ files.
