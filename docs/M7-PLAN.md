# M7 plan: stripping WebCore (written 2026-11-20, after 7a)

> **Historical reference.** The plan for Phase 1 milestone 7, the strip, which is finished. The branch and steps below are not for current work. Current work: [ROADMAP.md](ROADMAP.md).

`PHASE1-GOAL.md` lists 7a to 7f in an order. Measured facts changed the order; the choice and its reasons are here so a cold session can continue.

## Facts (measured on the 2.54.3 tree)

- 1,737 generated `JS*.cpp` binding files plus `bindings/js` are about half of WebCore's compile time. Everything that touches a shared header rebuilds all of WebCore (about 70 minutes at 2 jobs on the development workstation).
- About 1,000 non-generated WebCore files mention JavaScriptCore: Modules 257, bindings 244, dom 120, inspector 114, page 75, html 58, workers 47, platform 40, crypto 24, fileapi 14, testing 14, css 12, domjit 11, bridge 10, loader 9, worklets 6, xml 5, animation 5 and a few more. Outside the directories that are dropped anyway, about 330 files remain; they hold about 1,400 `JSC::` mentions (JSValue 242, JSGlobalObject 218, VM 59, GC visiting 56, Strong 55, JSObject 46, JSLockHolder 42, typed arrays and ArrayBuffer about 90, Yarr 17, microtask queue types 30, console types).
- `Sources.txt` lists 5,397 unified-source entries; dropped directories account for about 980 of them (Modules 571, bindings 158, inspector 83, workers 74, crypto 32, mathml 17, fileapi 13, others).

## Decision: JavaScript first, then everything dropped, in one pass

Removing the JS bindings first makes every later rebuild roughly half as long, and it removes the main source of coupling (the generated bindings reference every IDL type, so dropped features cannot be deleted while the bindings still exist). So 7b to 7f run as one surgery with the compiler as the guide, in this order:

1. **Build graph surgery** (cheap, no source edits): no JavaScriptCore target, no `GENERATE_BINDINGS`, no builtins generation, no `bindings/js`; remove dropped directories' entries from `Sources*.txt`, `Headers.cmake`, the IDL lists and include-directory lists; keep every `.idl` file and `bindings/scripts` in the tree. Scripts that live under JavaScriptCore but serve other things (`xxd.pl`, `cssmin.py`, `jsmin.py`) move to WebCore.
2. **Discovery:** build with `ninja -k 0`. Removing list entries does not change any other file, so compile errors appear only where kept code includes removed headers (cheap), and the link step lists the undefined symbols (the real dependencies).
3. **Fix in batches.** Edits to widely included headers (Document.h, EventTarget.h, ScriptExecutionContext.h, Node.h, ...) are accumulated and made together, then one full rebuild. Edits to single .cpp files are made as the errors show them.
4. **Delete the dead directories** (`git rm`), then `scripts/check-removed.sh`.

## What stays as C++ (Phase 2 regenerates the DOM API over it)

DOM core and events, Selectors, MutationObserver, Range and Selection, editing, CSSOM, geometry, ResizeObserver, IntersectionObserver, SVG, forms, and the observers' abstract callback classes. What goes with JS: wrappers, GC visiting and opaque roots, `ScriptController`, `DOMWrapperWorld`, `SerializedScriptValue`, DOM timers, `<script>` execution and fetching, event-handler attribute compilation, JS-facing promises, the custom-element registry's callbacks (the registry becomes parse-only), `Internals`.

## Replacements needed (decide as the errors show them; log each in DECISIONS.md)

- `InspectorInstrumentation`: an inline no-op header with the same call surface.
- Console: `Document::addConsoleMessage` and friends drop messages (or forward to a host log callback later).
- `ArrayBuffer` family (used by Blob, ImageData and others): lifted out of JSC into WTF/WebCore names (no `JSC::` symbols).
- `JSC::Yarr` (used by `input pattern`): lifted out and renamed, or `pattern` validation becomes "always matches" (decision when reached).
- Microtask queue: the HTML event loop keeps a plain C++ microtask queue (MutationObserver delivery needs a checkpoint).
- Promises in kept classes (WebAnimation `ready` and `finished`, FontFace `loaded`, FontFaceSet `ready`, ImageLoader `decode`): the promise members go; the state they report stays queryable from C++.

## Acceptance for M7

D2, D3 (done in 7a) and D4 pass; F16 and F23 pass and join the golden; the reftest golden holds on the full tier; `STUBS.md` holds only "Phase 2 restores" entries; library sizes and build time before and after are logged for the report.

## Progress

See `PHASE1-PROGRESS.md` (log entries titled "M7"). The git tag `phase1-pre-js-removal` marks the last commit with a working JS-bearing build.

## Working state (update as you go)

- **Branch `m7-strip`** holds the surgery (WIP commits, build red until step 3 completes); `main` stays green and is merged from the branch when the full tier passes. Tag `phase1-pre-js-removal` = last JS-bearing green commit.
- **Done so far (2026-11-20):** step 1 lists pruned by `scripts/strip-lists.py` (idempotent; `DROP` and `KEEP` lists at the top are the source of truth for what is dropped); JS bindings generation, builtins and the `WebCoreJSBindings` and `WebCoreInspector` subtargets removed from `WebCore/CMakeLists.txt`; modern media controls rules removed; precompiled headers disabled (`-DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON` in `configure.sh`: the prefix headers name dropped headers); more features set OFF in `configure.sh`.
- **Tools:** `scripts/find-dropped-includes.py [--by-includer] [--generated]` lists kept files that include a header living only in a dropped directory (the dependency worklist; output also saved under `build/logs/`); `scripts/syntax-check.sh FILE.cpp...` compiles single files with `-fsyntax-only` using the real WebCore flags (about 10 s a file); `build/logs/js-worklist.txt` (regenerate with the script in the log) ranks surviving files by JS-related hits.
- **Measured worklist after step 1:** 592 surviving files with about 4,900 hits (many are false positives such as JSON); `dom` 207 files, `page` 111, `html` 49, `loader` 37, `css` 29, `animation` 9. The central headers carry few direct hits each (ScriptExecutionContext.h 14, EventTarget.h 8, Event.h 4, Document.h 13, Node.h 2): ScriptWrappable base, WebCoreOpaqueRoot, DOMWrapperWorld, JSC::VM and JSGlobalObject in signatures, SerializedScriptValue, ServiceWorker types, console and error reporting.
- **Next:** (a) core headers by hand (ScriptExecutionContext, EventTarget, Event, EventListener, Node, Document, LocalDOMWindow, LocalFrame, Page, PageConfiguration, Chrome, ChromeClient); (b) mechanical passes for ScriptWrappable, WebCoreOpaqueRoot, JS*.h includes, InspectorInstrumentation calls; (c) per-directory fix-ups checked with `syntax-check.sh`; (d) full build, then link; (e) JavaScriptCore removal from the build graph and tree; (f) `git rm` of dead directories; (g) F16, F23, `check-removed.sh`, D2 and D4.

