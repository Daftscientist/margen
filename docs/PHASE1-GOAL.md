# Phase 1 goal: an HTML+CSS renderer carved out of WebCore

> **Historical reference.** This was the goal and checklist for Phase 1 (stripping WebCore to HTML and CSS), which is finished; the instructions below are not for current work. Phase 1's milestones M1 to M9 are not the roadmap's stages. Current design: [ARCHITECTURE.md](ARCHITECTURE.md); current work: [ROADMAP.md](ROADMAP.md).

Goal line for `/goal` (paste as is):

> Complete Phase 1 of Margen. Read CLAUDE.md, then follow docs/PHASE1-GOAL.md milestone by milestone, resuming from docs/PHASE1-PROGRESS.md. Done when scripts/check-phase1.sh exits 0 on a clean rebuild from a fresh clone and docs/PHASE1-REPORT.md lists zero known issues.

## Objective

Deliver `margen`: WebCore 2.54.3 reduced to a library that takes HTML+CSS plus bundled resources and produces a structured snapshot (Margen Core), renders to a bitmap (Graphics) and to a window (Runtime, View), with no JavaScript, no networking, and none of the subsystems dropped in `PROJECT.md` section 4. Scope, element decisions, CSS scope and every other decision live in `PROJECT.md`; this file holds only steps, criteria and rules. Machines, resource policy and verified facts about the tree: `PROJECT.md` sections 2 and 7.

Start every session by reading `CLAUDE.md`, all of `PROJECT.md`, and `PHASE1-PROGRESS.md`; run `scripts/preflight.sh`; continue at the first incomplete milestone.

## Working rules

1. **Ratchet.** Two golden sets, the reftest pass list and the feature-test list, only grow. A test that leaves a golden set is *red*. Restore green by fixing the code or reverting the step.
2. **Tests are evidence.** Keep test files, expectations and golden lists byte-stable. The reftest selection changes only by adding a mechanical exclusion rule (for example "test contains `<video>`"), written to `DECISIONS.md` before the run it affects.
3. **Stub, then delete.** When a deletion cascades, replace the symbol with a stub that aborts with a clear message, and list it in `STUBS.md` with the step that removes it. At the end `STUBS.md` holds only entries marked "Phase 2 restores".
4. **One logical step per commit**, made when the quick tier (below) is green. Message prefix `phase1:`; end commit messages with the attribution line your harness specifies. The repository has no remote; commits stay local.
5. **Progress log.** After every milestone update `PHASE1-PROGRESS.md`: status, evidence (exact command and result), next action. Write it so a cold session can resume from it alone.
6. **Decisions.** Where `PROJECT.md` is silent, choose the option that keeps Phase 2 open (IDL files and generator retained, handle-friendly API), append it to `DECISIONS.md`, and continue. Stop and report only when (a) a requirement is impossible as stated, (b) a resource limit makes a milestone infeasible after the mitigations in `PROJECT.md` 2.4, (c) the work needs an action outside the project directory or on the user's processes or data, or (d) three root-cause attempts at the same failure have not moved it.
7. **Root cause.** Fix crashes, sanitizer reports and golden regressions at the source. A `#if 0` over a failing path counts as a stub and gets a `STUBS.md` entry.
8. **Scope.** Phase 1 only. Phases 2 and 3 enter as design inputs: an API shaped for a C ABI, IDL files and generator kept in the tree.
9. **Machine etiquette.** Apply the resource policy in `PROJECT.md` 2.4. Everything outside the project directory belongs to the user.

## Test tiers

- **Quick tier** (`scripts/check-quick.sh`): build, feature tests, and the quick reftest subset (`tests/reftests/quick.txt`: a fixed, sorted-by-ID sample chosen at M3, about 600 tests spread across directories; target runtime under 10 minutes).
- **Full tier** (`scripts/check-full.sh`): build, feature tests, every selected reftest.
- Run the quick tier before every commit; run the full tier at the end of each M7 group and at M5, M6, M8, M9.
- Reftest contract: viewport 800x600, device pixel ratio 1, scripting off, animation clock frozen at 0, fonts from the provider (Ahem from the WPT checkout), exact RGBA comparison unless the test declares `<meta name=fuzzy>` (honour it), `rel=match` and `rel=mismatch` chains evaluated with WPT semantics.
- WPT: partial, sparse checkout of the pinned revision into `third_party/wpt` (`git clone --filter=blob:none --sparse`, then `sparse-checkout set`); record the revision in `tests/reftests/WPT_REV`. Include: `css/` (priority order if disk forces narrowing: CSS2, css-flexbox, css-grid, css-tables, css-text, css-backgrounds, css-box, css-color, css-fonts, css-position, css-transforms, css-values, css-variables, css-lists, css-overflow, css-display, css-sizing, css-align, css-writing-modes, css-multicol, css-images, css-animations, css-transitions, css-content, css-counter-styles, css-logical, css-pseudo, css-shapes, css-ui, css-contain, css-cascade, css-masking, selectors), `fonts/`, `common/`, `resources/`, `html/rendering/`, `svg/`.
- Mechanical exclusions (generated list `tests/reftests/excluded.tsv`, one reason per row): test or reference contains `<script`, `reftest-wait`, `testharness`, `<iframe`, `<object`, `<embed`, `<video`, `<audio`, `<canvas`, or a remote URL; the reference falls outside the checkout; paged-media (print) reftests.

## Done means

All of these hold on a clean rebuild from a fresh clone; `scripts/check-phase1.sh` (built up milestone by milestone) runs every one and prints PASS or FAIL per line.

- **D1 Build.** `scripts/build.sh` from an empty build directory succeeds in Release. Our own code (`Source/Margen`, harness, viewer) compiles with `-Wall -Wextra -Werror`.
- **D2 No JS.** `nm -C` over every built library and executable finds zero `JSC::` or JavaScriptCore symbols; the build graph has no JavaScriptCore target; `Source/WebCore/bindings/js` is gone; `<script>` and inline handlers are inert (F17).
- **D3 No network.** Binaries link no libsoup, curl or other network library (`ldd`); under `strace -f` the feature tests and a reftest slice create no socket and call no connect, bind, listen or accept (`scripts/check-network.sh`; this also rules out D-Bus and other local daemon connections; benign probes such as `getpeername` on stderr are not counted); `http://` and `https://` URLs reach only the provider (F18).
- **D4 Dropped subsystems absent.** `scripts/check-removed.sh` confirms none of these exist in the tree or build graph: `Source/WebKit`, `Source/WebKitLegacy`, `Source/WebInspectorUI`, `Source/WebDriver`, `Source/WebGPU`, `Source/JavaScriptCore`, `ThirdParty/ANGLE`, `ThirdParty/pdfjs`, WebCore `workers`, `inspector`, `fileapi` (beyond what `input type=file` needs), `crypto`, `mathml`, and under `Modules/` everything for dropped features (webaudio, webgl, WebGPU, mediastream, indexeddb, fetch, streams, websockets, notifications, geolocation and the rest) unless a decision entry justifies a survivor.
- **D5 Kept features work.** Feature tests F01 to F28 all pass.
- **D6 Parity ratchet.** The final reftest pass list is a superset of `tests/golden/reftest-pass.txt`, and the feature-test list a superset of its golden.
- **D7 Determinism.** Three consecutive full runs produce identical pass lists and identical screenshot hashes.
- **D8 Memory safety.** The full tier under ASan+UBSan reports zero findings.
- **D9 Fuzz smoke.** libFuzzer harnesses for HTML-to-pixels (parse, style, layout, paint) and for CSS parsing each run 20 minutes with zero crashes, timeouts or out-of-memory exits, seeded from the reftest corpus.
- **D10 Viewer.** `margen-view page.html` opens an SDL2 window (resize, wheel scroll, hover, click, text input work); `margen-view --screenshot out.png --size WxH page.html` works headless with `SDL_VIDEODRIVER=offscreen` or without any window; screenshots of the sample pages in `tests/samples/` are byte-identical across runs.
- **D11 Report.** `docs/PHASE1-REPORT.md` exists with metrics (source LOC and size before and after, binary sizes, build time and peak memory, reftest counts per directory at golden and at the end, feature table, sanitizer and fuzz summaries, `STUBS.md` contents) and a "Known issues" section that is empty.
- **D12 Hygiene.** Working tree clean; one commit per logical step; `STUBS.md` accurate and containing only "Phase 2 restores" entries; `DECISIONS.md` current.

- **D13 Snapshot and profiles.** `docs/SNAPSHOT-SCHEMA.md` matches the implementation; F24 to F28 pass; the `core` and `full` build profiles (flag sets in `scripts/configure.sh --profile`) both build and pass their suites, with library sizes logged.

If an item cannot be met, say so plainly in the report, leave "Known issues" non-empty, and stop for the user's decision. A report with open issues means Phase 1 is open.

## Milestones

Each milestone ends on a completion criterion; do not start the next until it holds, and log the evidence in `PHASE1-PROGRESS.md`.

**M0 Repo and preflight.** Verify each item and do what is missing. Criterion: `scripts/preflight.sh` prints PREFLIGHT OK; the project is a git repository whose history shows the docs commit and then the pristine import tagged `webkitgtk-2.54.3-pristine`; `git status` is clean; `.gitignore` covers `build/`, `upstream/`, `third_party/`.

**M1 Port skeleton builds.** Add a port (working name `Margen`, `Source/cmake/OptionsMargen.cmake`) that builds WTF, PAL, JavaScriptCore (C-loop interpreter, no JIT, no WebAssembly; it is only a link-time dependency until M7), WebCore with every feature flag off that `PROJECT.md` 4 drops, and the Skia paint backend, and nothing from `Source/WebKit`, `WebKitLegacy`, `WebInspectorUI`, `WebDriver` or `Tools`. Hints (Unverified, confirm in the tree): start from `Source/cmake/OptionsGTK.cmake`, `OptionsJSCOnly.cmake` and `WebKitFeatures.cmake`; `Source/CMakeLists.txt` gates WebKit on `ENABLE_WEBKIT`; take WebCore's source lists from `Source/WebCore/PlatformGTK.cmake` and `SourcesGTK.txt`, keep the glib, skia, freetype, fontconfig, harfbuzz and ICU platform code, drop gtk, soup, gstreamer and WebKit2 pieces; Skia builds from `ThirdParty/skia` and is a long compile; disable unified builds if memory forces it. If a new port proves too entangled, record the alternative you take in `DECISIONS.md`. Criterion: `scripts/build.sh` from an empty `build/` builds `margen_smoke` (links WebCore, WTF, PAL, JSC, Skia; runs and exits 0); build time and peak RSS are logged; the build graph lists none of the excluded top-level components.

**M2 Tracer bullet.** Render a small page end to end through the real pipeline: a `Page` with empty clients (`loader/EmptyClients.h`), HTML loaded through `loader/SubstituteData.h`, scripting disabled via settings (`page/Settings.yaml`), layout, paint into a Skia bitmap, write a PNG. Criterion: the PNG renders the sample (view it and record what you see); it is non-blank; two runs are byte-identical; the sample, PNG hash and commands are in the progress log.

**M3 Reftest rig and golden.** Build `scripts/run-reftests.sh` (quick and full tiers, the contract above), fetch WPT sparsely, generate `excluded.tsv`, choose `quick.txt`, and capture `tests/golden/reftest-pass.txt` from the engine as it stands (JS still linked, scripting off). Create `scripts/check-quick.sh`, `check-full.sh` and the first version of `check-phase1.sh`. Criterion: golden committed; three consecutive full runs give identical pass lists; counts per WPT directory logged; the quick tier runs in the target time or `quick.txt` is resized and the reason logged.

**M4 Embedding API core.** Write `docs/API-PHASE1.md`, then implement `Source/Margen/include/margen/*.h`. The API is C++ in form but shaped for a C ABI: opaque handles, plain structs, callbacks with a user-data pointer, no exceptions across the boundary, explicit ownership. Sketch:
- `Engine`: create and destroy; install `ResourceProvider`, `HostClient`, `Clock`; owns Pages; main-thread only.
- `Page`: create(name, viewport, dpr); `loadHTML(html, baseURL)`; `setViewport`; `setMediaFeatures` (media type, color scheme, reduced motion); `setVisitedLinks(callback)`; `layout()`; `paint(Bitmap&)`; `hitTest`; `snapshot(options)` (see M4b), `dumpLayout()` (diagnostic text view) and `dumpAccessibility()`.
- `ResourceProvider`: synchronous `resolve(url, kind) -> {bytes, mime, status}`. It replaces the loader for every subresource, one request per URL.
- `HostClient`: `onNavigate(url, target, page)`, `onSelectPopup`, `onFilePicker`, `onColorPicker`, `onDateTimePicker`, `onCursorChange`, `onClipboardRead/Write`, `onTextInputState`, `onInvalidate`; plus host-initiated `openFilePicker`-style triggers so the host can start the same action.
- `Clock`: host-driven monotonic time; `tick(ms)` advances animations and transitions.
Criterion: F10 (callback side), F17, F18, F19, F20, F21 and F22 pass on the unstripped engine and join the feature golden; the network-syscall check (D3) reports zero events over the suite.

**M4b Snapshot (Margen Core).** Write `docs/SNAPSHOT-SCHEMA.md` first (design in `PROJECT.md` 4.16), then implement `Page::snapshot(options)` with opt-in sections: tree and geometry, computed styles, layout fragments. Output: FlatBuffers binary plus a JSON debug view of the same data; deterministic byte for byte on identical input; a schema version field. Walk `RenderObject`/`RenderBox` and the inline-layout iterators (not `RenderTreeAsText`); represent anonymous boxes with a null node; keep computed and used values separate. Feature tests assert against snapshots from here on (JSON goldens under `tests/snapshots/`). Criterion: F24 to F28 pass and join the golden; snapshot output is identical across three runs; `dumpLayout()` is generated from the snapshot.

**M5 Interaction and forms.** Input events (pointer move, down, up, wheel; keyboard; text input and IME composition), focus, scrolling, selection, clipboard hooks, editing, form controls and their host hooks, animation clock, media-feature changes, forced standards mode, XHTML. Criterion: F03, F04, F07, F08, F09, F11, F12, F13, F14 and F15 pass and join the golden; full tier green against the reftest golden.

**M6 Demo viewer.** SDL2 viewer `margen-view` over the API (filesystem-backed provider; `--screenshot` and `--size` for headless use; samples in `tests/samples/`). Criterion: D10 holds; progress log records the screenshots viewed.

**M7 Strip.** Delete in this order, stub-then-delete, quick tier green before each commit, full tier at the end of each group. Use `-ffunction-sections -Wl,--gc-sections --print-gc-sections` and `llvm-cov` over the suites to find dead code.
- 7a Networking and loader: remove soup/curl and network code, the loader paths behind the provider.
- 7b `Modules/`: delete every directory for a dropped feature (keep the IDL-bearing ones needed by kept features; decide per directory, log it).
- 7c Workers, storage, fileapi (keep the minimal `File` support for `input type=file`), crypto, mediastream, WebRTC, WebAudio, WebGL and ANGLE, WebGPU, media elements, plugins, `pdfjs`.
- 7d Inspector, XSLT and XMLHttpRequest (keep the XML parser), MathML, canvas (out of Phase 1; `canvas` follows the dropped-element rule in `PROJECT.md` 4.1), `dialog`, `marquee`, frames, `object`/`embed`/`applet`.
- 7e Script plumbing: `ScriptController`, `<script>` and event-handler-attribute compilation become inert, custom-element registry stubbed (parse-only, F21).
- 7f JavaScriptCore: remove `bindings/js`, the JSC build, JS builtins, `SerializedScriptValue` and `DOMWrapperWorld`; lift the `ArrayBuffer` family out of JSC if anything kept still needs it. Keep every `.idl` for a kept feature, `bindings/scripts` (including `CodeGeneratorJS.pm` as reference) and `IDLAttributes.json`; they are Phase 2's inputs.
Criterion: D2, D3 and D4 pass; F16 and F23 pass and join the golden; the reftest golden holds on the full tier; `STUBS.md` holds only "Phase 2 restores" entries.

**M8 Hardening.** Build with ASan+UBSan one tree at a time (delete the tree after use; `PROJECT.md` 2.4), run the full tier, fix findings at the source; build libFuzzer harnesses and run D9. If a sanitizer or fuzz build cannot fit the machine after the stated mitigations, stop and report with measurements. Criterion: D8 and D9.

**M9 Final verification and report.** `git clone` the repository into a fresh directory, run `scripts/build.sh` and `scripts/check-phase1.sh` there, write `docs/PHASE1-REPORT.md`. Criterion: D1 to D13 all hold; the report's "Known issues" is empty.

## Feature tests (`tests/features/`, run by `scripts/run-features.sh`)

Each test loads an HTML snippet through the API and asserts through the layout dump, hit tests, host-callback records or pixel-hash goldens. IDs are stable.

| ID | Covers |
|---|---|
| F01 | Images through the provider: PNG, JPEG, GIF, WebP; `picture`/`source`; `image-set`; CSS backgrounds; missing image shows the standard broken-image result |
| F02 | SVG: inline shapes, text, gradients, `clip-path`/`mask`/`filter` with `url(#id)`; SVG as `<img>`, as CSS background, and as a standalone document |
| F03 | Form controls render; checkbox, radio, range, progress, meter, text input and textarea editing via synthetic key events; `select` popup request with options and host selection; input color, date, time, file raise their host callbacks on activation and on host trigger |
| F04 | `details`/`summary` toggling |
| F05 | Layout smoke: tables, flex, grid, floats, multicol, writing modes |
| F06 | Web fonts: `@font-face` through the provider, `unicode-range`, deterministic first layout, fallback for a missing font |
| F07 | Animations and transitions under the host clock: assert state at 0, 50, 100 percent; reduced-motion toggle |
| F08 | Media queries: viewport resize, color scheme, device pixel ratio 1/2/3, `@media print` evaluation |
| F09 | `:visited` from the host set; `:hover`, `:active`, `:focus`, `:focus-visible`, `:target` |
| F10 | Link click reports `onNavigate(url, target, page)` for `_self`, `_blank`, named targets and modifier keys; the engine never navigates by itself |
| F11 | Scrolling: overflow, wheel, scroll snap, sticky, programmatic scroll |
| F12 | Selection by drag and double-click; copy through the clipboard hook; paste into a control; IME composition appears and commits |
| F13 | `contenteditable` typing, Enter, Backspace, selection |
| F14 | A document without a DOCTYPE lays out in standards mode |
| F15 | XHTML parses; ill-formed XML yields the engine's error document without crashing |
| F16 | Every dropped element parses and follows the fallback rules in `PROJECT.md` 4.1: no crash, deterministic, no linked subsystem |
| F17 | Script inertness: `<script>` and `onclick` do nothing, `<script src>` never reaches the provider, `javascript:` URLs are blocked, `<noscript>` content renders, `meta refresh` ignored, `<base href>` honoured |
| F18 | Provider: every subresource arrives through it exactly once per URL, synchronously; `http(s)` URLs are opaque strings; failure semantics match the standard; no network syscalls |
| F19 | Two Pages render independently in one Engine; destroying one leaves the other intact |
| F20 | Viewport resize relayouts; `vw`/`vh`; device pixel ratio changes pixel output |
| F21 | Custom elements: valid names parse as undefined elements, `:defined` is false, children render |
| F22 | `<template>` content is inert; declarative shadow DOM (`<template shadowrootmode>`) renders |
| F23 | Accessibility tree dump works for a sample page (`accessibility/` still compiled) |
| F24 | Snapshot tree: stable ids, parent and child links, tag, id, classes and attributes, anonymous boxes with null node, pseudo-elements |
| F25 | Snapshot geometry: box-model rectangles in absolute and local coordinates, transforms, clip bounds, scroll and overflow dimensions |
| F26 | Snapshot styles: computed values with units kept, used layout values separate, shared styles interned |
| F27 | Snapshot fragments: line boxes, inline fragments and text runs per element, font per run; an element spanning several lines yields several fragments |
| F28 | Snapshot encoding: FlatBuffers and JSON describe the same data; identical bytes across runs; version field present; sections opt-in |

## Reporting

Record progress after each milestone (rule 5). When finished, `PHASE1-REPORT.md` gives the user what they need to test Phase 1 themselves: how to build, how to run the viewer and the suites, what the numbers are, and any decision they still owe. Phase 1b (display list, SVG and PDF export) and then Phase 2 begin after the user has tested Phase 1.
