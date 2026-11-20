# Implementation-time decisions

Append-only. Planning-time decisions live in `PROJECT.md` section 11. One entry per decision: date, milestone, what was decided, the alternatives, why, and what keeps Phase 2 open.

## 2026-11-19, M1: the "port" is PORT=GTK plus an `HTMLCSS` mode switch

- **Decided:** build with `-DPORT=GTK -DHTMLCSS=ON` instead of adding a new `HtmlCss` port. `HTMLCSS` is a CMake option declared at the top of `Source/cmake/OptionsGTK.cmake`; it skips requirements that exist only for the GTK UI process (the GTK package lookup, translations and dist targets in `Source/PlatformGTK.cmake`) and builds bmalloc, WTF, WebCore and JavaScriptCore as static libraries so our own executables can link them.
- **Alternative:** a new port (`OptionsHtmlCss.cmake` plus `PlatformHtmlCss.cmake` in WTF, JSC, WebCore, PAL, and `HtmlCss` in `ALL_PORTS`). Rejected: WTF's `Platform.h` keys every `PLATFORM(GTK)` check on `BUILDING_GTK__`, and a differently named port would lose all of it. The GTK-derived platform layer (glib run loop, Skia, TextureMapper, Adwaita theme) is what we want to keep anyway.
- **Why it works:** WebCore no longer links GTK itself; its libraries are GLib, Cairo (a few sources), Tasn1 and optional X11/Wayland, and every heavier dependency (GStreamer, libsecret, gamepad, spellcheck, GBM) hangs off a feature flag. The flags live in `scripts/configure.sh`; the only source edits are the `HTMLCSS` guards.
- **Phase 2:** unaffected; IDL files and `bindings/scripts` are untouched.
- Also decided here: JavaScriptCore builds as the C-loop interpreter without JIT, WebAssembly or sampling profiler (they conflict with `ENABLE_C_LOOP`); builds run under a cgroup memory cap (`scripts/build.sh`, MemoryHigh 4G, MemoryMax 5G) because desk is a shared workstation.

## 2026-11-19, M1: project renamed to Margen (user decision)

- **Decided:** the project is called **Margen**. Name mapping applied across the tree: `htmlcss` to `margen`, `HtmlCss` to `Margen`, the CMake switch `HTMLCSS` to `MARGEN`, `Source/HtmlCss` to `Source/Margen`, targets `htmlcss_*` to `margen_*`. Entries above this one still use the old names (history is append-only).
- **Kept on purpose:** the on-disk project path `projects/webcore-htmlcss` and the build directory `build/htmlcss`. CMake build directories contain absolute paths, so moving either forces a full rebuild (about 1.5 hours of compile). Rename them at a moment when a rebuild happens anyway, such as the clean-clone rebuild in M9.
- **Layers and scope:** the layer names (Core, Graphics, Runtime, View) and the snapshot-first scope (pick A: display list, SVG and PDF in Phase 1b) were confirmed by the user on 2026-11-19 and are recorded in `PROJECT.md` sections 1 and 4.16.

## 2026-11-19, M3: reftest rig decisions

- **Golden excludes blank-versus-blank passes.** The first capture has 12,263 stable passes, of which 181 compared two uniformly blank pages. Some of those are legitimate, others pass only because a missing resource left both sides blank, and the second kind would turn red later for the wrong reason. The golden is the stable passes minus those 181 (12,082 tests). Alternative: keep all 12,263 (rejected: weaker ratchet).
- **Guard against a blank render path.** Every comparison reports `blank=1` when both pages are uniform; every run counts blank passes; canary probes (three known pages and one real test) abort the run if they render wrongly. This was added after the first runner pass produced a false 100% (XHTML rendered blank).
- **Document load path.** HTML goes through `DocumentWriter::insertDataSynchronously` (as WebCore's own `TestPage` does); XML types (XHTML, SVG) go through `addData`, because the XML parser does not implement the synchronous insert.
- **Determinism inputs.** Fonts are the system set plus WPT's Ahem through a generated fontconfig file; `GSETTINGS_BACKEND=memory` and `LC_ALL=C.UTF-8` keep desktop settings from affecting rendering. Animation clock freezing is not done yet (M5); in three full runs no test differed, so it has not mattered so far.
- **Quick tier stays at the 585-test sample** even though the full tier takes only about 2.5 minutes; the quick tier is the pre-commit guard (36 s including the build check).
- **Golden rebase at M4 (deviation from "only grows", flagged to the user).** The loader stub made 64 golden tests pass for the wrong reason. Dropping them keeps later runs from going red for a reason that is not a regression, and keeping them listed in `tests/golden/dropped-m4.txt` plus KI-3 keeps them from being forgotten. Alternatives considered: keep them in the golden and live with a red ratchet (rejected: hides real regressions among known noise), or revert the loader (rejected: the loader is the milestone). Procedure and numbers: `tests/golden/README.md`.
- **WebKit default settings.** WebCore's built-in settings defaults are conservative (images off, many features off), while WebKit's embedders apply different defaults from `UnifiedWebPreferences.yaml`. Margen applies the "WebKit" column through a generated file (`scripts/gen-webkit-defaults.py`, 577 settings), with five exclusions found by bisecting against the reftests: StandardFontFamily, FixedFontFamily, SansSerifFontFamily, SerifFontFamily (WebKit's platform-neutral names would replace fontconfig's generic families) and MinimumLogicalFontSize (Safari's 9 px clamp; WPT assumes none). `MARGEN_DEFAULTS_SKIP=lo-hi` skips settings by number for bisecting.
- **Trusted-profile settings in `renderDocument`.** Sandbox flags cleared (the empty-clients page is created fully sandboxed, which blocks local resources), universal and file access allowed, image decoding synchronous, accelerated drawing and compositing off.
- **Loader strategy.** `MargenLoaderStrategy` serves each subresource from the provider on a later run-loop turn (never inside `loadResource`, so WebCore has wired the loader before data arrives); `data:` URLs are left to WebCore; a missing resource fails with a 404 error. `renderDocument` pumps the run loop until pending requests settle (5 s limit per round).
- **Test fonts: Ahem only, not WPT's whole fonts directory (second golden rebase, flagged to the user).** The first runner exposed `AHEM_serif.TTF` and friends, making Ahem the default font and every text comparison a block comparison. The runner and the feature tests now install `Ahem.ttf` alone over the system fonts. The golden was recaptured (14,746 tests; 288 old members no longer pass, 207 new passes) and the old lists are kept in `tests/golden/superseded/`. Cost: results depend on the machine's system fonts (`tests/golden/FONTS_FINGERPRINT`). Alternative: bundle a fixed font set for full portability; deferred, it would be a good Phase 1 hardening item if the user wants goldens that transfer across machines.
- **Navigation reporting.** The host client reports only user-input navigations; `<meta http-equiv=refresh>` stays enabled in the engine (it carries `Content-Language` and charset, which `:lang()` tests need) but its redirect is dropped in the frame loader client. Disabling `httpEquivEnabled` broke `css/CSS2/selectors/lang-selector-006.xht`.
- **Fork edits to WebKit headers** (to be listed in the licence modification notices): `loader/EmptyFrameLoaderClient.h` (`final` removed from two policy methods, `override` added), `loader/EmptyClients.h` (`final` removed from `setCursor` and `windowRect`).
- **Golden growth.** Capabilities that make more tests pass (M4 resource loader, M5 interaction) grow the golden with `scripts/ratchet.py grow`; nothing is ever removed to make a run green.

## 2026-11-19, M4b: snapshot decisions

- **One model, three writers.** Capture fills a plain model; FlatBuffers, JSON and the layout text are all written from it, and a decoder reads the FlatBuffers back into the model. That makes "binary and JSON describe the same data" a test (`snapshotToJSON(bytes) == snapshotJSON`) rather than a hope. Alternative: let `flatc` generate the JSON (rejected: its text form is not strict JSON and would add a second source of truth).
- **FlatBuffers stays** (user deferred the choice; default recorded in `PROJECT.md` 4.16) although it is not smaller than JSON for small pages: measured and recorded. The reasons to keep it are typed zero-copy reads and stable cross-language code generation; size is handled by compression.
- **Generated header is committed.** Builds do not need `flatc`; `scripts/gen-snapshot-schema.sh --check` runs in the acceptance script. Alternative: generate during the build (rejected: adds a tool requirement for every user of the library).
- **`dumpLayout()` is the snapshot's text view.** Its text format keeps the engine's classic `at (x,y) size WxH` shape so existing assertions still work.
- **Fork note.** No WebKit source files were edited for M4b; the build changes are in our own CMake (inherit WebCore's include list).

## 2026-11-20, M5: interaction decisions

- **Key bindings are Margen's own table.** WebCore's `Editor::handleKeyboardEvent` only calls the embedder's `EditorClient`; WebKit's ports implement the key-to-command mapping in their UI layer. `MargenEditing.cpp` maps keydown (delete, move, extend selection, word and document moves, select all, clipboard, undo, redo) and keypress (text, Enter) to editor commands. It is reached through a handler registered in WebCore's empty editor client (`setEmptyEditorKeyboardEventHandler`). Alternative: a full `EditorClient` subclass (about 60 methods copied from the empty client); rejected as more code to carry for the same behaviour.
- **The empty editor client is permissive.** Its `should*` answers are true. We are the only consumer of the empty clients in this tree.
- **Pickers are request and answer, not blocking calls.** `onPicker` raises a request with an id; the host answers with `completePicker` or `cancelPicker`, from inside the callback or later. This fits a C ABI, async UI toolkits and tests alike. Host callbacks are queued until the engine call returns to Margen's code (see the progress log).
- **Time input gets a host picker** although WebKit has none; the host decides whether to show one. Alternative: leave time inputs inline-only (rejected: the Phase 1 criteria list time).
- **`cancelComposition` removes the uncommitted text** (WebCore's own leaves it). It returns false when nothing is being composed.
- **`seekAnimations` is the animation clock.** It pauses and seeks the Web Animations objects of CSS animations and transitions. Alternative: replace WebCore's timeline clock (rejected: no supported hook; this uses the same public animation API the web platform exposes). Animations remain real-time unless seeked.
- **Forced standards mode locks the document's compatibility mode right after parsing starts** (`setCompatibilityMode(NoQuirksMode)` then `lockCompatibilityMode()`), so both the parser and style see standards mode from the first token. The test tools turn it off with `setForceStandardsMode(false)`, because WPT's expectations include quirks mode behaviour.
- **Scrolling is never animated** (`ScrollAnimatorEnabled` off): a wheel step or `scrollTo` lands at once, which keeps output deterministic.
- **A page starts focused and active.** Selections and carets show without host action; `setFocused(false)` turns that off.
- **Fork edits** are listed in the M5 progress log entry.

## 2026-11-20, M6: viewer decisions

- **The viewer is a host, not part of the engine.** It uses only `margen.h` (plus the shared file provider and PNG writer) and builds only when SDL2 is present. Phase 2 bindings are written against the same surface.
- **Navigation and picker callbacks are queued** until the engine call returns to Margen's own code. Found while writing the viewer (a link click reloaded the page inside its own event). Alternative: tell hosts to defer themselves (rejected: every host and every language binding would have to rediscover it).
- **Select and colour popups are rendered by the engine** as small pages instead of drawing widgets with SDL (SDL has no text rendering). It keeps the viewer free of a second UI toolkit and shows the architecture working.
- **A scripted window mode (`--events`)** exists so the SDL input path is testable without a display (offscreen driver) and with a real X11 window (Xvfb). Frames are engine output, so they are identical across video drivers; the check asserts it.

## 2026-11-20, M7a: networking removal decisions

- **A Margen platform network layer replaces libsoup's** instead of porting the generic stubs in other ports (curl, Cocoa). The libsoup headers were copied and stripped of everything that touched `SoupMessage`, GIO TLS or `GUri`; what is left is the data classes WebCore's loader and cache code needs (`ResourceRequest`, `ResourceResponse`, `ResourceError`, `CertificateInfo`, `AuthenticationChallenge`, `NetworkStorageSession`). Alternative: delete these classes and their callers (rejected for 7a: the loader and cache code that stays uses them; they shrink as callers go).
- **No public suffix list.** Same-site decisions treat a host's last two labels as its registrable domain. Cookies and storage access do not exist, so only `SecurityOrigin` same-site checks see it. Alternative: bundle a suffix list (rejected: extra data for no behaviour a trusted-profile engine uses).
- **`MARGEN_BUILD` is the strip switch.** One definition exposed to every target (`cmakeconfig.h`), used for the few guards that cannot be expressed through existing feature flags.


## 2026-11-20, M7: loader, history and platform strip decisions

- **`javascript:` URLs are inert in the loader.** A navigation to one is dropped (`FrameLoader::loadWithNavigationAction`, `continueLoadAfterNavigationPolicy`); `executeJavaScriptURL`, `DocumentWriter::replaceDocumentWithResultOfExecutingJavascriptURL` and the `ShouldReplaceDocumentIfJavaScriptURL` plumbing are gone.
- **No Navigation API in the loader.** `NavigationAction::navigationAPIType`, `pendingDispatchNavigateEvent`, `FrameLoadRequest::isFromNavigationAPI` and `skipNavigateEvent`, `FrameLoadType::NavigationAPIReplace`, `HistoryController::goToItemForNavigationAPI`, `HistoryItem` state objects and navigation keys, `FrameLoader::updateURLAndHistory` and `dispatchNavigateEvent` are removed. History traversal and fragment navigation stay.
- **Reporting API is gone from the loader.** COEP/CORP violation bodies, COOP, integrity-policy and CSP-hash reports are removed; the COEP/COOP header parsing and enforcement stay. `PingLoader::sendViolationReport` is removed.
- **`lexicalFrameFromCommonVM()` callers use `InitiatedByMainFrame::Unknown`**, the value they got when no script was running.
- **Resource Timing, the threadable loaders (XHR, fetch, EventSource) and `SubframeLoader` leave the build** (`DROP` in `scripts/strip-lists.py`): only dropped APIs used them.
- **`FetchOptions.h` has the Fetch destination and mode names** (`fetchDestinationName`, `parseFetchDestination`, `fetchModeName`) that the generated enum conversions used to provide.

## 2026-11-20, user decision: the viewer ships a default interaction layer with webview-standard behaviour

- **Decided (user):** margen-view provides, by default, all interactive UI that a browser webview provides, with the behaviour users know from the web: select popups (arrow keys, Enter, Esc, type-ahead, scrolling, edge-aware placement), a colour picker, date and time pickers (calendar), a file chooser, context menu basics, and scrollbars/cursors as standard. Today the viewer has only simple mouse-only select and colour popups; date, time and file pickers are declined.
- **Scope:** this is View-layer work (host side, optional, built only with SDL2). It uses only the public API (onPicker, completePicker, keyEvent, ...). Apps may replace it with native UI; the engine and callbacks do not change. Phase 1 acceptance (callbacks fire correctly) is unchanged; the full layer is scheduled after the M7 strip, before M8, so it is tested by the sanitizer and fuzz runs.
- **Open point recorded:** the file chooser needs a dialog toolkit; SDL has none. Default: a viewer-drawn file browser page rendered by the engine (same approach as the popups).
