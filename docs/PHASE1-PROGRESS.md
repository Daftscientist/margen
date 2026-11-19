# Phase 1 progress

Resume here. Update after every milestone (status, evidence, next action). `PHASE1-GOAL.md` defines the milestones.

**Next action:** see the first row below that is not `done`.

| Milestone | Status | Evidence |
|---|---|---|
| M0 Repo and preflight | done | 2026-11-19: `scripts/preflight.sh` prints PREFLIGHT OK on desk; pristine import tagged `webkitgtk-2.54.3-pristine` (history was later rebuilt clean for the repository); `git status` clean; `.git` 203 MB |
| M1 Port skeleton builds | done | 2026-11-19: `scripts/build.sh margen_smoke` builds from an empty tree and `build/htmlcss/bin/margen_smoke` exits 0 (image/png and image/jpeg supported=1). Graph has zero targets from WebKit, WebKitLegacy, WebInspectorUI, WebDriver, MiniBrowser, ANGLE, pdfjs. See the log. |
| M2 Tracer bullet | done | 2026-11-19: `build/htmlcss/bin/margen_render --size 800x600 tests/samples/hello.html out.png` renders the sample through the real pipeline (empty clients, scripting off). Output viewed and correct; three runs give byte-identical PNGs (36,191 bytes, fnv1a `67a767f6c4baa3fd`). See the log. |
| M3 Reftest rig and golden | done | 2026-11-19: `scripts/run-reftests.sh --tier full` runs 18,120 WPT reftests in about 2.5 min; three consecutive full runs are identical (12,263 pass, 5,856 fail, 1 timeout; 0 tests differ). Golden `tests/golden/reftest-pass.txt` = 12,082 tests. `scripts/check-quick.sh` (36 s) is green. See the log. |
| M4 Embedding API core | done | 2026-11-19: public API `webkit/Source/Margen/include/margen/margen.h` (Engine, Page, ResourceProvider, HostClient) documented in `docs/API-PHASE1.md`; the reftest and render tools run on it. Feature tests F10, F17 to F22 pass (`scripts/run-features.sh`, golden `tests/golden/features-pass.txt`); `scripts/check-network.sh` finds no socket created or connected. Full reftest tier: 14,859 pass, identical in three runs, golden (14,746) green. |
| M4b Snapshot (Core) | done | 2026-11-19: `Page::snapshot` (FlatBuffers), `Page::snapshotJSON`, `snapshotToJSON`, `dumpLayout` generated from the snapshot; schema `docs/SNAPSHOT-SCHEMA.md` and `webkit/Source/Margen/snapshot/snapshot.fbs`; feature tests F24 to F28 pass (12 of 12 feature tests), byte-identical across runs and across processes. See the log. |
| M5 Interaction and forms | pending | |
| M6 Demo viewer | pending | |
| M7 Strip (7a to 7f) | pending | |
| M8 Hardening | pending | |
| M9 Final verification and report | pending | |

## Log

(Newest first. One entry per milestone or significant event: date, what was done, exact commands and results, surprises, time and peak memory for builds.)

### 2026-11-19: M4b snapshot

- **Shape.** One plain C++ model (`snapshot/SnapshotModel.h`) filled by the capture walker (`SnapshotCapture.cpp`, the only part that touches WebCore) and turned into FlatBuffers (`toFlatBuffer`), JSON (`toJSON`) or the layout text (`toLayoutText`); `fromFlatBuffer` decodes bytes back into the model, so `snapshotToJSON(bytes)` is an independent check that the binary holds exactly what the JSON says. Generated header `snapshot_generated.h` is committed; `scripts/gen-snapshot-schema.sh --check` verifies it is current.
- **Tables.** nodes (composed tree: shadow trees and slots resolved), boxes (render tree with absolute, local and bounding rects, padding, border and margin, transform, clip, scroll size), lines, fragments (text runs on lines with the font actually used), styles (interned computed styles with a used-value flag), all opt-in by section.
- **Measured (hello.html, 800x600):** tree 2,968 B binary vs 2,321 B JSON; tree+boxes 6,484 vs 5,132; all sections 62,200 vs 57,617; all sections gzipped 8,609 B. The FlatBuffers form is *not* smaller than the JSON (alignment padding and offsets); its value is typed zero-copy reads from other languages. Three runs in separate processes give the same md5.
- **Implementation findings.** (1) `Element::attributes()` dereferences the element data without a null check, so an element without attributes crashes it (found by backtrace and stage tracing); guarded with `hasAttributes()`. (2) The first walk used `composedTreeDescendants`; after that crash was fixed I kept the recursive `composedTreeChildren` walk, which is the simpler documented form. (3) Several WebCore headers our targets include pull in internal headers that are not exported (for example `StyleExtractor.h`), so our targets now inherit WebCore's whole include list with `$<TARGET_PROPERTY:WebCore,INCLUDE_DIRECTORIES>`, our own directory first so our `config.h` wins. (4) Latin text in a `direction:rtl` block is left-to-right at the bidi level; the RTL test uses Hebrew.
- **Limits recorded in the schema doc.** Doctype and comment nodes are not listed; line rects in vertical writing modes are unflipped; `FirstLine` and `Other` pseudo values are reserved (version 0.1 reports Before, After, Marker and FirstLetter); computed values of layout-dependent properties are reported as used values and flagged.
- **`dumpLayout()`** is now `toLayoutText(snapshot)`; the existing feature tests that read it (F10, F17 to F22) still pass.
- Next: M5 (input, editing, forms, host pickers, clipboard, animation clock, media features).

### 2026-11-19: M4 embedding API core

- **API.** `Engine` (one per process) creates named `Page`s; `Page` has `loadHTML`, `setViewport`, `setMediaFeatures`, `layout`, `paint`, `dumpLayout`, `mouseEvent`. Host side: `ResourceProvider` (function pointer plus user data) and `HostClient` (`onNavigate`, `onInvalidate`, `onCursorChange`). Implementation in `Engine.cpp`, `MargenClients.{h,cpp}` (chrome and frame loader clients derived from WebCore's empty clients), `MargenLoaderStrategy.cpp`.
- **What each piece reuses.** The WebCore client pattern (`ChromeClient`, `FrameLoaderClient`, `LoaderStrategy`, `PlatformStrategies`) is the engine's own embedding mechanism; Margen implements it and forwards to plain-struct callbacks, so no WebCore type leaks into the public header.
- **Fork edits to WebKit sources** (list for the licence modification notices): `loader/EmptyFrameLoaderClient.h` (`final` removed from the two policy methods), `loader/EmptyClients.h` (`final` removed from `setCursor` and `windowRect`), `platform/glib/LowPowerModeNotifierGLib.cpp` (no GIO power-profile monitor), `wtf/glib/TimeZoneGLib.cpp` (no timezone change listener).
- **Network check findings.** The first strace showed D-Bus connections, not network traffic, from three places: GIO modules (GVfs; now disabled by environment defaults the engine sets), `LowPowerModeNotifier` (system bus, patched out) and `WTF::listenForTimeZoneChangeNotifications` called by the JavaScriptCore VM constructor (system bus, patched out). D3 is now defined precisely and enforced by `scripts/check-network.sh`: zero sockets created, zero connects. The link-time half (no libsoup) still fails until M7a.
- **Problems found and fixed on the way.** (1) The first `ResourceKind`/`Page` names clashed with WebCore's inside `namespace Margen`; qualified. (2) Disabling `http-equiv` to ignore `<meta refresh>` broke `:lang()` (Content-Language); reverted and the redirect is dropped in the frame loader client instead. (3) F21 first failed because of font metrics, which exposed that the reftest font setup made Ahem the default font everywhere (see `tests/golden/README.md`, second rebase); fixed by installing only `Ahem.ttf`.
- **Two golden rebases in this milestone**, both documented and flagged: 64 tests that passed only under the stub loader (KI-3), and 288 that passed only under all-Ahem text (KI-5), with 207 new passes.
- **Not done in M4 (moved on purpose).** Pickers, clipboard, text-input state and the animation clock belong to M5; the structured snapshot is M4b.
- Next: M4b (snapshot schema, `Page::snapshot`, F24 to F28).

### 2026-11-19: M3 reftest rig and golden

- Pieces: `Source/Margen/RenderPage.{h,cpp}` (shared render path), `margen_reftest` (batch comparison tool: one process renders many pages, compares, flushes a result line per comparison, supports `probe` lines), `scripts/run-reftests.py` (graph evaluation, worker chunks of 250 comparisons, crash and 40 s timeout isolation, `--repeat` determinism mode), `scripts/run-reftests.sh`, `scripts/check-quick.sh`, `scripts/check-full.sh`, first `scripts/check-phase1.sh` (D1, D6, D7 real; the rest print TODO and count as failure), `scripts/ratchet.py`, `tests/golden/`.
- **Caught a false green before it mattered.** The first runner pass reported 40 of 40 passing. Viewing a real test showed a blank white page: `.xht` (XHTML) documents rendered nothing because the XML parser does not support `insertDataSynchronously`, so test and reference were both blank and "matched". Fix: feed XML types through `DocumentWriter::addData`, as `SVGImage` does. Guards added so this cannot hide again: a `blank=1` flag on comparisons where both pages are uniform, a blank-versus-blank pass count in every run, and canary probes (known green and blank reference pages, and one real test) that abort the run if the render path is broken.
- Semantics implemented: a test passes when at least one `rel=match` reference holds (including its own reference chain) and every `rel=mismatch` reference holds. Assumed to match WPT; absolute parity numbers are not the point, the ratchet is relative.
- Results, full tier, identical across three runs: 18,120 tests in about 150 s per run: PASS 12,263 (67.7%), FAIL 5,856, TIMEOUT 1. By directory: css/CSS2 71.8%, css-text 77.5%, css-flexbox 75.7%, css-transforms 87.0%, css-color 89.6%, css-grid 60.3%, css-writing-modes 46.8%, css-multicol 46.0%, css-backgrounds 35.2%, css-overflow 28.0%. The low ones are mostly tests that load images and stylesheets; there is no resource loader until M4, after which the golden grows.
- Golden policy: stable passes minus the 181 blank-versus-blank passes (some pass only because a missing image left both sides blank). 12,082 tests. Provenance in `tests/golden/README.md`.
- Quick tier: the 585-test sample runs in 5 s, the whole `check-quick.sh` in 36 s. The full tier is cheap enough (about 2.5 min) that it can run often.
- Known issues found (see `docs/KNOWN-ISSUES.md`): one consistent hang, and a few GLib and CSS-calc warnings on worker stderr.
- Next: M4 (embedding API core, the resource provider replacing the stub loader strategy).

### 2026-11-19: M2 tracer bullet

- Tool: `margen_render` (`webkit/Source/Margen/render.cpp`, `MargenPlatformStrategies.{h,cpp}`). Pipeline: `Page` with `pageConfigurationWithEmptyClients`, scripting and accelerated compositing off, `LocalFrameView`, HTML loaded through `DocumentWriter` (`insertDataSynchronously`), layout, paint into a Skia `ImageBuffer`, pixels read back, PNG written with libpng. Modelled on `SVGImage.cpp` and `testing/TestPage.cpp`.
- Sample `tests/samples/hello.html` (heading, wrapped paragraph, three flex cards with rounded corners, gradient box with asymmetric radii and a border). Viewed the PNG: all of it renders correctly. Three runs: identical bytes, fnv1a `67a767f6c4baa3fd`. The tool's non-white pixel count is uninformative here (the page background is off-white), so hash plus viewing is the evidence.
- First crash: segfault in `PlatformStrategies::loaderStrategy()` during `Page::create`. WebCore expects the embedder to register platform strategies (loader, pasteboard, media, blob registry) first. Fixed by deriving `MargenPlatformStrategies` from WebCore's own `Tools/TestWebKitAPI/Tests/WebCore/TestPlatformStrategies.cpp` (Apple BSD-2 header kept, modification notice added; see `docs/LICENSING.md`). Startup order, from `TestPageHarness.h`: `JSC::initialize()`, `WTF::initializeMainThread()`, install strategies, create the page. In M4 the loader strategy becomes the resource provider and the pasteboard strategy the clipboard hook.
- Compile gotchas: `LocalFrame::view()` and `document()` are declared inline with their bodies in `DocumentView.h` and `LocalFrameInlines.h`, which our code must include.
- Housekeeping done alongside: project renamed to Margen; private GitHub repository `Daftscientist/margen` created and pushed (history rebuilt as three clean commits without the planning transcript; backup bundle outside the repo); licensing files added; snapshot scope (pick A) recorded in `PROJECT.md` 4.16 and `PHASE1-GOAL.md` (new M4b, F24 to F28, D13).
- Next: M3 (reftest rig and golden).

### 2026-11-19: M1 port skeleton builds

- Approach: `PORT=GTK` plus a `MARGEN` mode switch, not a new port (`DECISIONS.md`). Fork edits so far: `Source/cmake/OptionsGTK.cmake` (switch, GTK lookup guarded, static library types), `Source/PlatformGTK.cmake` (guarded), `Source/CMakeLists.txt` (adds `Source/Margen`), new `Source/Margen/` (smoke target, `config.h` prelude).
- Flags live in `scripts/configure.sh`: components off (WebKit, WebKitLegacy, WebInspectorUI, WebDriver, MiniBrowser, tests, WebGPU), JSC as C-loop with no JIT, WebAssembly or sampling profiler, dropped features off, GStreamer off.
- Dependencies installed beyond M0: libcairo2-dev libepoxy-dev libgcrypt20-dev libtasn1-6-dev libsoup-3.0-dev libegl-dev libgles-dev libgbm-dev libdrm-dev libx11-dev zlib1g-dev unifdef.
- Build times at 3 jobs under the cgroup cap (MemoryHigh 4G, MemoryMax 5G): WTF 5 min 20 s; WebCore + JavaScriptCore + Skia + PAL (6,786 steps) 2,290 s; the remaining WebCore sub-libraries plus the smoke link about 60 min wall clock (ran alongside other work). WebCore is split into several sub-libraries (WebCoreStyle and others), and an executable needs all of them, not just `libWebCore.a`.
- Memory: largest single compile process about 1.7 GB; minimum available RAM 2.56 GB; peak swap use 8.4 GB of 10.2 GB (about 3.9 GB of that was other apps' baseline); peak load 5.6. Build tree 1.8 GB; disk free 12 GB.
- Gotchas fixed: GTK package lookup, GStreamer, gettext/translations and the C-loop/sampling-profiler conflict at configure time; OBJECT libraries that nothing could link; missing `config.h` prelude (WEBCORE_EXPORT) and `cmakeconfig.h` include path for our own targets.
- Still linked at this point, by design: `libsoup-3.0` (network backend, removed in M7a, check D3).
- WPT pinned at `4f52a077e116ab514602459a21f59a334037bd55`; manifest builder, ratchet tool and fetch script written (M3 prerequisites): 21,989 reftests found, 18,120 selected, 3,869 excluded by mechanical rules, quick sample 585.
- Next: M2 (build `margen_render`, render a sample page to PNG).

### 2026-11-19: M0 setup on desk

- Machine at the end of setup: 6 cores; 11.7 GB RAM with about 3.9 GB available; 6.3 GB swap free (4 GB zram full, 6 GB `/swapfile` added); 15 GB disk free.
- Installed clang-20, lld-20, cmake, ninja, ruby, gperf, ccache and the dev libraries listed in `PROJECT.md` 2.2.
- Idle desktop apps were quit with SIGTERM to free memory; nothing else was touched (details in the untracked `docs/MACHINES.local.md`).
- Pristine tree verified against the published sha256 and imported untouched.
- Next: M1 (port skeleton). The biggest unknown is whether WebCore builds without `Source/WebKit` in a new port (`PROJECT.md` section 7, Unverified).
