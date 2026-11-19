# Phase 1 progress

Resume here. Update after every milestone (status, evidence, next action). `PHASE1-GOAL.md` defines the milestones.

**Next action:** see the first row below that is not `done`.

| Milestone | Status | Evidence |
|---|---|---|
| M0 Repo and preflight | done | 2026-11-19: `scripts/preflight.sh` prints PREFLIGHT OK on desk; pristine import tagged `webkitgtk-2.54.3-pristine` (history was later rebuilt clean for the repository); `git status` clean; `.git` 203 MB |
| M1 Port skeleton builds | done | 2026-11-19: `scripts/build.sh margen_smoke` builds from an empty tree and `build/htmlcss/bin/margen_smoke` exits 0 (image/png and image/jpeg supported=1). Graph has zero targets from WebKit, WebKitLegacy, WebInspectorUI, WebDriver, MiniBrowser, ANGLE, pdfjs. See the log. |
| M2 Tracer bullet | done | 2026-11-19: `build/htmlcss/bin/margen_render --size 800x600 tests/samples/hello.html out.png` renders the sample through the real pipeline (empty clients, scripting off). Output viewed and correct; three runs give byte-identical PNGs (36,191 bytes, fnv1a `67a767f6c4baa3fd`). See the log. |
| M3 Reftest rig and golden | pending | |
| M4 Embedding API core | pending | |
| M5 Interaction and forms | pending | |
| M6 Demo viewer | pending | |
| M7 Strip (7a to 7f) | pending | |
| M8 Hardening | pending | |
| M9 Final verification and report | pending | |

## Log

(Newest first. One entry per milestone or significant event: date, what was done, exact commands and results, surprises, time and peak memory for builds.)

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
