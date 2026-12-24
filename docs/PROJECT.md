# Margen: project reference

> **Historical reference.** This was the project's single source of truth during planning and Phase 1. The current design is in [ARCHITECTURE.md](ARCHITECTURE.md) and current work in [ROADMAP.md](ROADMAP.md); where they differ (for example, the one-library-in-four-layers design below was replaced by separate crates), they win. The decision log in section 11 is still appended to.

Single source of truth for scope, decisions, design notes and verified facts. `PHASE1-GOAL.md` holds the steps; this file holds the what and the why. When a decision changes, edit it here and add a line to section 11.

Labels used throughout:

- **Decided**: the user made the call.
- **Default**: Claude proposed it and the user did not object.
- **Assumed**: Claude's assumption; listed in section 10 for confirmation.
- **Verified**: checked in the 2.54.3 tree or on the machines on 2026-11-19.
- **Unverified**: recalled from memory; check before relying on it.

Paths are relative to the repository root unless absolute.

---

## 1. Goal and phases

**End goal (Decided).** Native UI for native apps, written in HTML+CSS, rendered by a real browser engine so CSS behaviour matches a browser. Everything not needed for HTML+CSS rendering is removed. Input is HTML+CSS (plus bundled resources); output is pixels on screen.

**Second goal (Decided).** Take the JS-facing DOM API out of the JS engine and turn it into generated bindings (C ABI, then py, node, rust, go and others), so a server-side or app runtime has the full DOM API with none of the other web APIs, no JS engine, and compiled business logic.

| Phase | What | Status |
|---|---|---|
| 0 | Setup: pin source, settle scope | Done (this document) |
| 1 | Strip WebCore to an HTML+CSS engine with a small embedding API, a structured snapshot export (Core), raster output (Graphics), interaction (Runtime) and a viewer (View); no JS, no networking. Fully tested. | Done ([PHASE1-REPORT.md](PHASE1-REPORT.md)) |
| 1b | Display list, SVG and PDF export (Graphics) | After the user has tested Phase 1 |
| 2 | C ABI and language bindings generated from WebCore's IDL | In progress ([ROADMAP.md](ROADMAP.md)) |
| 3 | Canvas returns as a host-writable compositor surface plus Canvas 2D | Deferred; design in section 6 |
| Later | Optional platform-API packages (clipboard etc.); native webview in place of iframes | Only if needed |

Priority (Decided): Phases 1 and 2. Phase 3 and "Later" wait.

**Name and layers (Decided 2026-11-19).** The project is **Margen**, "an HTML/CSS engine based on WebKit". One native library with four layers: Core (DOM, CSS, layout, snapshots), Graphics (painting, raster; later display lists and export), Runtime (events, state, editing, host bridge), View (viewport, input adapter, presentation; a separate optional shell). Build profiles pick which parts compile. Details: section 4.16.

**Glossary** (terms were used loosely during planning; these are the definitions):

- **Baseline** had two meanings. *Git baseline* = the pristine upstream import, tagged `webkitgtk-2.54.3-pristine`. *Phase 1 baseline* = the first working stripped build; avoid the bare word.
- **Stage** applies only to canvas (section 6): stage 1 CPU surface, stage 2 Canvas 2D, stage 3 GPU texture import. Stages are sub-steps of Phase 3.
- **Golden / ratchet**: the golden pass list is the set of tests passing on the unstripped engine; it may only grow (the ratchet).
- **Page**: the user's name for a named, independently rendered document; maps to `WebCore::Page` (section 4.11). The word "screen" means the physical monitor (`PlatformScreen`) and is not used for this.
- **Quirks mode**: legacy compatibility layout mode triggered by a missing or old DOCTYPE; reproduces 1990s browser bugs (box sizing, table cell heights, line heights). We force standards mode.
- **SMIL**: SVG's declarative animation elements (`<animate>`, `<animateTransform>`, `<set>`, `<animateMotion>`). Not kept.
- **Reftest**: a test whose page is rendered and compared pixel-for-pixel with a reference page (web-platform-tests `rel=match` / `rel=mismatch`). Needs no JS when the test avoids script.
- **WPT**: web-platform-tests, the cross-browser conformance suite.
- **IDL / WebIDL**: the interface definition files (`*.idl`) that define the DOM API; the input to the bindings generator.

---

## 2. Environment

### 2.1 Build machine (Verified 2026-11-19)

Ubuntu 24.04, GCC 13.3, clang-20 and lld-20, 6 cores (Xeon E-2276G, no hyperthreading), about 12 GB RAM, about 10 GB swap (4 GB zram plus a 6 GB swap file), about 96 GB disk. It is a live workstation shared with its owner: everything outside the project directory belongs to the owner. Machine-specific details (addresses, access, off-limits directories, what was changed) live in the untracked `docs/MACHINES.local.md`.

### 2.2 What was set up (2026-11-19)

Packages (apt): `cmake ninja-build clang-20 lld-20 llvm-20 ruby gperf ccache pkg-config unzip rsync libharfbuzz-dev libicu-dev libjpeg-dev libwebp-dev libxml2-dev libsqlite3-dev libwoff-dev liblcms2-dev libbrotli-dev libfreetype-dev libfontconfig-dev libpng-dev libglib2.0-dev libsdl2-dev libcairo2-dev libepoxy-dev libgcrypt20-dev libtasn1-6-dev libsoup-3.0-dev libegl-dev libgles-dev libgbm-dev libdrm-dev libx11-dev zlib1g-dev unifdef`. Installed versions: cmake 3.28.3, ninja 1.11.1, ruby 3.2.3, gperf 3.1, ccache 4.9.1.

Swap file (recreate after a reboot): `sudo fallocate -l 6G /swapfile && sudo chmod 600 /swapfile && sudo mkswap /swapfile && sudo swapon -p 10 /swapfile`

Project directory: `upstream/` (tarball, sha256 verified), `webkit/` (extracted, 522 MB), `docs/`, `scripts/`, `tests/`.

SDL3 is not packaged for Ubuntu 24.04; the demo viewer targets **SDL2**.

### 2.3 Pinned source (Verified)

WebKitGTK **2.54.3**, the latest point release of the current stable series (even minor numbers are stable; WebKitGTK has no LTS). Tarball `webkitgtk-2.54.3.tar.xz`, 47.7 MiB (503.4 MiB unpacked, 522 MB on disk). SHA-256 `2779c1b46f88762e8400650271ba14452dc4e30b37059981552d8b562b7d0862` matches the value in webkitgtk.org's `.sums` file. The `.asc` signature exists and has not been checked (no signing key imported); the checksum comes from the same server, so it guards against corruption, not substitution.

Source URL: `https://webkitgtk.org/releases/webkitgtk-2.54.3.tar.xz`. The tarball holds no git history, no `LayoutTests`, no WPT, and only the GTK port's CMake options (`Source/cmake/OptionsGTK.cmake`; no WPE options file).

### 2.4 Resource policy

- Compile jobs: `JOBS` from `scripts/env.sh` (about 1.5 GB per job, bounded by cores). Link one target at a time (CMake job pool). Lower jobs when swap use passes 80%; never kill user processes.
- Release builds without debug info (`-g0`). ccache capped at 2 GB inside `build/.ccache`. Build trees are disposable.
- Disk: stop and report below 2.5 GB free. Sanitizer builds (Phase 1, hardening) run one at a time; delete each sanitizer tree after use.
- Long commands run in the background and are waited on; foreground commands stay under about 10 minutes.

---

## 3. Why WebCore

Decided by the user after this analysis.

CSS parity has three layers: (1) parsing, cascade, selectors and computed values; (2) layout (block, inline, flex, grid, tables, floats, writing modes); (3) painting, text shaping, fonts, images.

- **Stylo** (Firefox) is DOM-agnostic and gives real parity for layer 1, but layout is separate. **Blitz** pairs Stylo with Taffy (flex, grid, block only) and has a visible parity gap in layout. **Servo** layout is closer but not browser-exact. The user ruled all three out for parity.
- **Gecko** layout is not extractable (XPCOM, cycle collector, frame tree). **Blink** is separable only with heavy Chromium `base`, Oilpan, `cc` and V8-binding dependencies.
- **WebCore** is the most portable of the C++ engines: many ports have forced an abstract platform layer; the DOM is refcounted (`Ref<>`/`RefPtr<>`), which suits language handles in Phase 2; a client-interface pattern (`ChromeClient`, `EmptyClients`) already exists for embedders.

Other engines considered and not chosen: litehtml (limited CSS), RmlUi, Sciter, Ultralight (proprietary), NetSurf libs, Ladybird/LibWeb (own engine, not one of the three parity targets).

The DOM cannot be removed from a browser engine: parser, style resolution and render-tree construction all operate on `Node`/`Element`. What is removed is the script-facing API (Phase 1) and what is regenerated is the binding layer (Phase 2).

---

## 4. Scope decisions

### 4.1 HTML elements

Source: `webkit/Source/WebCore/html/HTMLTagNames.in` (about 150 entries; Verified).

**Kept, no decision needed**: `html head body div span p h1-h6 main section article nav aside header footer search hgroup address figure figcaption blockquote q cite pre listing xmp plaintext code kbd samp var a b i u s em strong small mark sub sup big strike tt abbr acronym dfn bdi bdo br wbr hr ul ol li dl dt dd menu dir center font basefont nobr ruby rb rt rtc rp data time` and the table family `table caption colgroup col thead tbody tfoot tr td th`; also `slot`, `template`, `style`, `base`, `title`, `link`, `meta`, `script`, `noscript` (with the rules below), `picture`, `source` (inside picture), `map`/`area` kept by default.

**Decided yes**

- `img`; `picture` and `source` (responsive images; Default).
- **Inline SVG** (about 83 tags in `svg/svgtags.in`; line count, includes a few header lines), SVG as `<img>`, SVG as CSS background, `url(#id)` references from `clip-path`, `mask`, `filter`. Reason (user): "this is how shit is presented". Static SVG and CSS animation on SVG: yes. SMIL: no.
- Form controls: `form` (container; no submission), `input` (text-like types, checkbox, radio, range, number, and also color, date, time, file), `button`, `label`, `fieldset`, `legend`, `textarea`, `output`, `progress`, `meter`, `select`, `option`, `optgroup`, `datalist`, `selectedcontent`. For `select` and for input types color, date, time and file, the engine calls the host; the host opens the picker, and the host can also trigger the same action itself.
- `details` and `summary` (Default).
- Custom elements: yes (Decided, via the user's rule "if not web standard, no"; custom elements are a standard). Defining them needs Phase 2 callbacks; Phase 1 parses them as undefined custom elements.

**Decided no**

- `iframe` (a native webview may replace it later; avoids owning a network stack), `frame`, `frameset`, `noframes`.
- `video`, `audio`, `track`. `marquee`. `dialog`.
- `canvas`: out of Phase 1; returns in Phase 3 (section 6).
- `object`, `embed`, `applet`, `param`: no plugins (Default).
- `attachment`, `model`, `keygen`, `bgsound` (Default).
- MathML (about 49 tags in `mathml/mathtags.in`): no (Default; `ENABLE_MATHML` off).

**Behaviour of dropped elements** (Default; tested by feature test F16). The HTML parser stays spec-compliant and unchanged. Rendering:

- Children render as fallback content: `video`, `audio`, `object`, `canvas`, `applet`, `marquee` (plain block, no scrolling).
- `display: none`: `iframe`, `frame`, `frameset`, `noframes`, `noembed`, `track`, `param`, `bgsound`, `keygen`, `embed`, and `dialog` (the user-agent stylesheet's closed-dialog rule; no top layer).
- Always: no crash, deterministic layout, no linked subsystem.

**Script-related elements and attributes** (Default): `<script>` parses as an inert element (never executed, never fetched, provider never called); inline event-handler attributes (`onclick` etc.) are inert; `javascript:` URLs are blocked with no callback; `<noscript>` content renders (the document behaves as scripting disabled); `<meta http-equiv=refresh>` is ignored; `<meta charset>` is honoured; `<meta name=viewport>` is ignored (desktop semantics); `<base href>` is honoured; `<link>` honours `rel=stylesheet` only (preload, prefetch, icon, manifest ignored); `<style>` kept.

### 4.2 CSS and rendering (Decided: all CSS)

Everything in CSS stays: selectors, cascade, layout modes, animations and transitions (with a deterministic host-driven clock), `@font-face`, `@import`, `url()` and `image-set()`, `:visited` (host supplies the visited set), print CSS (`@media print` evaluation), media queries driven by host state (viewport, `prefers-color-scheme`, `prefers-reduced-motion`, device pixel ratio). Not possible without JS and therefore out: `paint()` (Houdini worklets). Paint backend: **Skia** (Decided; the GTK port default: `USE_SKIA` defaults ON and `USE_CAIRO` is set OFF in `Source/cmake/OptionsGTK.cmake`; Verified). CPU raster to a bitmap is sufficient in Phase 1; GPU is Phase 3.

### 4.3 Parsing modes

- **Quirks mode: forced standards mode** (Default). Keep the code; force the document compatibility mode to no-quirks, because removing the checks is invasive.
- **XHTML / XML parsing: kept** (Decided). It is also required for standalone SVG documents, which are XML (`DOMImplementation.cpp` special-cases `image/svg+xml`; the XML-parser inference is Unverified in detail). XSLT and XMLHttpRequest are dropped.
- Declarative Shadow DOM (`<template shadowrootmode>`) is parser behaviour and stays.

### 4.4 Resources and networking (Decided: no networking, resources bundled)

All resources (images, stylesheets, `@import`, fonts, `url()`) come from a host-supplied **resource provider**: a synchronous callback `resolve(url, kind) -> {bytes, mime, status}`. Remote URLs have no special meaning; they are strings passed to the provider. Fonts and linked assets are bundled at app compile time. The loader and network stack (`loader/`, soup/curl code) are removed; one request per URL (cache), deterministic first layout (no flash of unstyled text). Web-platform-tests root-relative URLs (`/fonts/Ahem.ttf`, `/css/...`) are served by the test provider from the local WPT checkout.

### 4.5 Input and editing

In scope for Phase 1 (Assumed; native UI is unusable without them): hit testing; pointer move/down/up/wheel; keyboard; text input and IME composition via host API; focus and `:hover/:active/:focus/:focus-visible`; scrolling (overflow, snap, sticky) with engine-painted scrollbars; text selection; clipboard read/write through host callbacks; `contenteditable` and text-control editing. Drag and drop: code retained, host wiring deferred (Assumed).

### 4.6 SVG

Kept (4.1). SMIL timing code (`svg/animation`, 92 KB; the animate elements live elsewhere in `svg/`) is not kept. `svg/` totals 3.0 MB. SVG is a larger parsing attack surface (section 4.14).

### 4.7 Canvas, WebGL, WebGPU

- **WebGL and WebGPU: dropped** (Decided; they target games, 3D, maps and ML, not HTML+CSS sites). Dropping WebGL removes most of `ThirdParty/ANGLE` (136 MB). WebKit's WebGPU in this tree is Apple's Metal implementation (`Source/WebGPU`: 25 files mention Metal; Vulkan appears only as an enum name in `WebGPU.h`), with no Linux or Windows backend, so it would not be cross-platform anyway.
- **Canvas: dropped from Phase 1, returns in Phase 3** as a host-writable compositor surface using the standard `ImageBitmapRenderingContext`, plus the Canvas 2D API. Design: section 6.
- GPU content later: the host is native, so a host-owned GPU surface can be composited into a layout box (a native-surface placeholder), instead of putting WebGPU in the DOM. Not planned now.

### 4.8 JavaScript

Removed entirely by the end of Phase 1: `bindings/js` (300 entries), the JavaScriptCore build, JS builtins, `ScriptController`, `DOMWrapperWorld`, `SerializedScriptValue`. Until the final removal step, JSC is built as cheaply as possible (C loop interpreter, no JIT, no WebAssembly: options `ENABLE_C_LOOP`, `ENABLE_JIT`, `ENABLE_DFG_JIT`, `ENABLE_FTL_JIT`, `ENABLE_WEBASSEMBLY` all exist in `Source/cmake/WebKitFeatures.cmake`; Verified) and scripting is disabled by setting. The IDL files and `bindings/scripts` stay in the tree for Phase 2.

### 4.9 API scope (Decided)

Only engine APIs: those that need the DOM, style, layout or paint, so they must live inside WebCore. Kept (arrive with Phase 2 bindings): DOM core and events (pointer, keyboard, focus, composition, input), Selectors, `MutationObserver`, Range and Selection, `contenteditable`/editing, CSSOM (`getComputedStyle`, `CSSStyleSheet`), geometry (`getBoundingClientRect`, `DOMRect`, `DOMMatrix`), `ResizeObserver`, `IntersectionObserver`, Web Animations, `requestAnimationFrame` (host frame clock), custom elements and Shadow DOM, `DOMParser`/`XMLSerializer`, Font Loading API, ARIA.

**No platform APIs in v1** (Decided): Clipboard, Notifications, Geolocation, Permissions, Gamepad, File System Access, Share, Battery, WebAuthn, device APIs. The host language already runs natively with OS access. If ever added: separate opt-in packages, compiled in only when the user needs them, exposed by the same IDL-to-FFI generator. Engine features (SVG, canvas, editing) are compile-time selectable too; the generator skips bindings for compiled-out interfaces (the IDL `[Conditional=…]` mechanism).

**Dropped** (Decided/Default): `fetch`, XMLHttpRequest, WebSocket, WebRTC, EventSource, workers and service workers, localStorage/IndexedDB/Cache, WebAssembly, the JS builtins (`Promise`, `Intl`, `JSON`, `structuredClone`), Web Audio and media, `crypto.subtle` (`WebCore/crypto`, 1.2 MB), Streams, Payment, WebXR, Speech.

**Engine-to-host hooks** (not user-facing web APIs, always needed): clipboard backing for editing, drag and drop, cursor shape, text input and IME, file and colour and date pickers, select popups, media-query inputs, link navigation, frame clock.

### 4.10 Trusted profile

All code is the app's own. Permission prompts, secure-context checks, same-origin and CORS machinery are unnecessary: everything is granted, one origin, one global. This is why the `CheckSecurity*`, `Exposed`, `Global` and `SecureContext` IDL attributes lose meaning.

### 4.11 Pages and navigation (Decided: name "Pages")

A Page is one `WebCore::Page` (tab-level object holding a main frame and its document). One engine instance hosts many Pages, on one thread. A link click is intercepted and reported to the host as `onNavigate(url, target, source page)`; the host decides which document goes into which Page. This mirrors HTML: `target=_self` navigates the current Page and replaces its document; `target=settings` addresses a named, separate, live Page. The host owns the window or surface (size, position, DPI) and routes input. In WebCore these correspond to `ChromeClient` window rect and `PlatformScreen` hooks. Phase 1 implements multiple Pages and the callback; the Page registry and routing API are Phase 2.

### 4.12 Custom elements

Yes (4.1). Phase 1: valid custom element names parse as undefined elements (`:defined` false, children render, no crash); `CustomElementRegistry` is stubbed when JS goes. Phase 2: registry restored with callback-based definitions (`define("my-button", impl)` from Rust or Go) and `[CEReactions]` handling.

### 4.13 Accessibility (Assumed)

Keep `accessibility/` (2.6 MB) compiled in Phase 1 and expose a tree dump for tests. The platform bridge (AT-SPI on Linux, UIA, NSAccessibility) is later work and is required before real apps ship.

### 4.14 Security stance

Removing JS removes most WebKit exploit classes (JIT bugs, type confusion, script-timed DOM mutation). Remaining surface: image decoders (PNG, JPEG, WebP, GIF), font parsers (FreeType, HarfBuzz, WOFF2), the HTML and CSS parsers, style and layout, SVG, and the XML parser. Low risk for trusted app content; real risk for untrusted content (email, user HTML, server-side input). There is no sandbox (WebKit's process sandbox lives in `Source/WebKit`, which is dropped). Phase 2 re-introduces reentrancy hazards when host callbacks mutate the DOM during layout. Phase 1 mitigates with sanitizer runs and fuzzing (`PHASE1-GOAL.md`).

### 4.15 License and maintenance

WebCore is LGPL-2/2.1 with BSD-licensed parts. Modifications to LGPL files must remain available under the LGPL, and static linking affects how apps can ship; keep every license header. Fork policy: pinned release 2.54.3, no rebase to `main`; cherry-pick security fixes from later 2.54.x releases. WebKit changes fast (the inline-layout integration is mid-migration), so staying on a release is the cost control. Licensing details and the release checklist: `docs/LICENSING.md`.

### 4.16 Snapshot and export: Margen Core and Graphics (Decided 2026-11-19; scope pick A)

Input is HTML+CSS plus bundled assets. Outputs: a **RenderSnapshot** (Core), raster images (Graphics, Phase 1), and display list, SVG and PDF (Graphics, Phase 1b). Painting is optional: a snapshot is produced without painting.

Snapshot sections, each opt-in:

- **Tree and geometry**: stable per-snapshot node ids; parent and child links; tag, id, classes and attributes (enough for a read-only query layer); box-model geometry (margin, border, padding, content boxes) in absolute and local coordinates; transforms; clip bounds; scroll and overflow dimensions. Anonymous renderers (anonymous blocks, list markers, generated content) have no DOM node, so they appear as boxes with `node: null`, a kind and a parent link.
- **Computed styles**: CSS units and structured values preserved; computed values kept separate from used layout values (used values come from box geometry, since `getComputedStyle` mixes the two); shared styles interned in a style table.
- **Layout fragments**: line boxes, inline fragments and text runs per element (one element can produce many fragments), and the font used for each run. Glyph positions come on request, captured at draw time through the display list (text is shaped during layout, but the final glyph runs are practical to capture at `drawGlyphs` or in the display list).
- **Paint and display list** (Phase 1b): ordered drawing commands.

Format (Default, user deferred to Claude): schema-first and columnar, with string and style interning, modelled on Chromium's DevTools `DOMSnapshot.captureSnapshot`. Binary encoding: **FlatBuffers** (zero-copy reads in C++, Rust, Python, Go and JS; built-in JSON conversion), plus a JSON debug view. Considered: Cap'n Proto (similar, weaker Python and Go support), Protocol Buffers (not zero-copy), MessagePack and CBOR (schemaless). A schema version field; additive changes only within a major version.

Implementation: a structured walker over `RenderObject`/`RenderBox` and the inline-layout iterators (`Source/WebCore/layout/integration/inline`). `RenderTreeAsText` is a diagnostic facility and is not the extraction foundation (it stays for debugging).

Display list (Phase 1b): WebCore already records one (`platform/graphics/displaylists`: `DisplayList`, items, `Recorder`). It needs a conversion layer to our own schema (ops array plus a resource table of fonts and images): its items reference engine-specific fonts and images; filters, masks and backdrop effects can require intermediate surfaces, so recording does not guarantee zero rasterization; and WebCore's display lists may hold non-thread-safe font objects (reported, unverified). SVG export: from the display list or Skia's SVG canvas (source present in the vendored Skia; whether it is built is unverified); best effort, text as outlines. PDF: Skia's PDF backend sources are in the build and are probably the better vector format.

Read-only consumers: a snapshot reader in any language needs no engine (tree traversal, selector matching over the recorded attributes, geometry queries). Mutating a document and re-laying it out needs the engine, so the DOM API stays a Phase 2 binding over WebCore's own DOM (a second DOM in Rust fed from snapshots was considered and rejected: it duplicates the engine).

Layers (one native library, `libmargen`, with build profiles):

- **Margen Core**: DOM, CSS, layout, snapshots.
- **Margen Graphics**: painting, raster, and from Phase 1b display lists and export.
- **Margen Runtime**: events, state, editing, host bridge (callbacks).
- **Margen View**: viewport, input adapter, presentation; a separate optional host-side shell (the SDL viewer), not part of the engine library.

Build profiles are named sets of compile-time flags (like Cargo features). `core` builds parse, style, layout and snapshot without GPU code, image encoders, or the isolated interaction paths; `full` builds everything. WebCore cannot be split physically into separate engine and graphics libraries: layout and paint are methods of the same render classes, and editing is tied to selection painting. Layout still needs fonts and image sizes, so FreeType, HarfBuzz, the font parts of Skia and the image decoders stay in `core`. Savings are measured, not assumed.

Packaging: the C library (Phase 2 ABI) is the product. Rust crates (`margen-sys` plus safe crates per layer), Python wheels, npm packages and Go modules are wrappers shipping prebuilt per-platform binaries; compiling WebKit from a crate's `build.rs` is not viable (hours of compile, many GB of RAM).

Name and attribution: "Margen: an HTML/CSS engine based on WebKit." WebKit is a trademark of Apple Inc.; Margen is not affiliated with or endorsed by Apple or the WebKit project. Licensing: `docs/LICENSING.md`.

---

## 5. Phase 2 design notes

### 5.1 Bindings pipeline

Source of truth: the IDL files (`webkit/Source/WebCore/**/*.idl`; 1,826 of them, most belonging to features we drop). Generator today (Verified in the 2.54.3 tree): `Source/WebCore/bindings/scripts/` holds `IDLParser.pm`, `CodeGenerator.pm`, `CodeGeneratorJS.pm` (about 463 KB), `generate-bindings.pl`, `generate-bindings-all.pl`, `preprocess-idls.pl`, `IDLAttributes.json`. Only the JS backend exists (the ObjC, GObject and CPP backends were removed upstream). Plan: keep the parser and `CodeGenerator.pm`; write a new backend that emits a C ABI over the implementation classes (`Element::getAttribute(...)` and so on, which are JS-free C++); wrap that with pyo3, napi, cgo and cbindgen. The implementation classes carry no JS knowledge, so the generator can be developed while JSC is still linked.

IDL extended attributes (about 130 in WebKit's `IDLAttributes.json`; list seen on upstream `main`, re-check against 2.54.3 where it matters):

- **Delete (JS glue, about 55)**: `Custom*` and `JSCustom*` families, `GenerateIsReachable`, `CustomIsReachable`, `GenerateAddOpaqueRoot`, `ActiveDOMObject`, `DOMJIT`, `CallWith`, `SetterCallWith`, `JSBuiltin`, `ReportExtraMemoryCost`, `ReportExternalMemoryCost`, `PromiseProxy`, `ReturnsOwnPromise`, `ReturnsPromisePair`, `CachedAttribute`, `PrivateIdentifier`, `PublicIdentifier`, `MasqueradesAsUndefined`, `SkipVTableValidation`, `EnabledForWorld`, `ExportToWrappedFunction`, and similar.
- **Keep (real semantics)**: `Reflect`, `ReflectURL`, `ReflectSetter` (HTML attribute reflection); `CEReactions` (WebKit's name; Blink's older name was `CustomElementCallbacks`); `RaisesException` and `MayThrow*` (`ExceptionOr<T>` becomes `Result<T, DOMException>`); `ImplementedAs` and `ImplementedBy` (IDL name to C++ method); `Conditional`, `EnabledBySetting` (build-time and runtime feature gating); `SameObject`, `NewObject`; `Default`, `InvalidValueDefault`, `MissingValueDefault`, `Enumerated` (reflection defaults); `Serializable`, `Transferable` only if structured clone returns (not planned).
- **Mostly drop (type conversion)**: `Clamp`, `EnforceRange`, `LegacyNullToEmptyString`, `AtomString`, `AllowShared`; typed languages enforce ranges themselves. Pick behaviour deliberately where it matters.
- **Irrelevant under the trusted profile**: `CheckSecurity*`, `Exposed`, `Global`, `SecureContext`, `DoNotCheckSecurity*`, `EnabledForContext`, `LegacyUnforgeable`, `LegacyOverrideBuiltIns`, `PutForwards` (`element.style = "…"` has no meaning in typed APIs), `Replaceable`.

Real cost is elsewhere: (1) writing the new backend (type conversions for `IDLDOMString`, `IDLUnion`, `IDLSequence`, `IDLPromise` and so on live today in `bindings/js/JSDOMConvert*.h`); (2) rewriting hand-written `JS*Custom.cpp` behaviour wherever IDL says `[Custom]` (event-listener wrapping, live-collection named getters); (3) design problems in 5.2 to 5.7.

### 5.2 Lifetime model

WebCore's DOM is refcounted with no GC cycles inside the tree (parents are weak, children own). A language handle is one strong `Ref<>`, released on drop or finalise. Cross-heap cycles (a listener closure in the host language holding a node) are the host's responsibility: weak handles or an explicit `dispose()`. An arena or slab with generational handles (as in Blitz) is the alternative and maps cleanly to FFI. Note: the JS GC's wrapper-reachability rules (`GenerateIsReachable`, opaque roots) encode real liveness semantics (a node with listeners stays alive while its tree is alive); the handle model must reproduce the observable parts.

### 5.3 Threading

DOM and engine are main-thread-only (`isMainThread()` asserts, global state). A server runtime needs one designated engine thread with an actor or message queue in front of it; `WTF::initializeMainThread` designates the thread. One engine instance per process is the safe default.

### 5.4 WebIDL is JS-shaped

Needs explicit design: overloads and unions (distinct names or enums per language); Promise-returning APIs (futures); event callbacks across FFI (reimplement the abstract `EventListener`); live collections (`HTMLCollection`, `NodeList`) and named property getters; `DOMException` mapping; `BufferSource` and typed arrays (WebCore uses JSC's `ArrayBuffer` family directly, defined at `Source/JavaScriptCore/runtime/ArrayBuffer.h`; 95 WebCore headers mention `ArrayBuffer`; it must be lifted out of JSC before JSC goes); microtask, `MutationObserver` and custom-element-reaction timing (define your own event loop). String ABI (UTF-8 with lengths vs UTF-16): open, decide in the Phase 2 design.

### 5.5 ABI rules (proposed)

Opaque handles; plain structs; callbacks with a user-data pointer; no C++ exceptions across the boundary; explicit ownership and release callbacks; one header per feature group so compile-time feature selection shrinks the ABI. Phase 1's embedding API is shaped to match (see `PHASE1-GOAL.md`, M4).

### 5.6 Testing Phase 2

WPT DOM tests use `testharness.js`, which needs a JS engine. For tests only, bind QuickJS (or similar) onto the C ABI to run them. This verifies parity without shipping an engine.

### 5.7 Precedent

Dioxus + Blitz is Rust-native with no JS, but with its own DOM API. `wasm-bindgen`/`web-sys` binds DOM to Rust through a JS engine. The full-fidelity web DOM API with no engine is the differentiator.

---

## 6. Phase 3: canvas as a host-writable surface

Idea (Decided): the `<canvas>` element becomes a compositor surface that anything can write into (any language, any GPU API), plus the Canvas 2D API for easy drawing from py or node. If hard, canvas stays dropped.

Stage 1, CPU surface: use the standard **`ImageBitmapRenderingContext`** (`transferFromImageBitmap`; Verified present in `Source/WebCore/html/canvas/ImageBitmapRenderingContext.idl`). `html/ImageBitmap.h` has `ImageBitmap::create(Ref<ImageBuffer>, originClean, …)` (Verified), so host pixels become an `ImageBuffer`, then an `ImageBitmap`, with no web types in between; the standard `createImageBitmap(source)` path is Promise- and JS-bound and is bypassed. Bindings expose a factory such as `ImageBitmap.fromPixels(bytes, w, h, stride, format, colorSpace)`; the standard analogue is `new ImageData(bytes, w, h)`, and `ImageData → createImageBitmap → transfer` is a standards-only copying fallback. ABI decisions to make in Phase 2 (cheap now, painful later): `transferFromImageBitmap` consumes the bitmap, so present one per frame and avoid per-frame allocation with a buffer pool: the engine holds a buffer until composited, then calls a release callback; explicit pixel format and colour space; host bitmaps are always `originClean`; first version copies (whether `ImageBuffer` can wrap external memory zero-copy is Unverified). The host may draw on its own thread while the engine is main-thread-only, so use double buffering.

Stage 2: Canvas 2D on the same backing store (`ImageBuffer`; `CanvasRenderingContext2DBase.cpp` draws into it; Verified). The IDL generator then gives every language `fillRect`, `drawImage` and the rest. A canvas has one context mode; decide shared-buffer rules (host writes between frames).

Stage 3: GPU texture import (DMA-BUF on Linux, IOSurface on macOS, shared D3D handles on Windows) via Skia backend textures, plus fences. Hardest, last; needs a GPU compositing path (CPU-only painting forces a readback every frame).

Entanglement (Verified by grep): canvas types appear in about 33 files outside `html/canvas`, `Modules`, `inspector`, `bindings`, `workers` and `testing` (about 9 in `rendering/`, 5 each in `style/`, `page/`, `dom/`, `css/`, 4 in `accessibility/`). `html/canvas` holds 313 files, likely including the WebGL classes. Removing canvas is moderate work; keep `ImageBuffer` (many things use it).

---

## 7. Verified facts about the tree

All from `webkit/` (WebKitGTK 2.54.3) unless noted; sizes from `du`.

- Top level: `CMakeLists.txt Documentation NEWS Source Tools`.
- `Source/`: ThirdParty 204 MB (ANGLE 136 MB, skia 54 MB, pdfjs 11 MB, gtest 2.5 MB), WebCore 115 MB, JavaScriptCore 72 MB, WebKit 41 MB, WTF 24 MB, WebInspectorUI 23 MB, bmalloc 12 MB, WebGPU 2.2 MB, WebDriver 0.5 MB, cmake 0.7 MB.
- `Source/WebCore/` subdirectories: platform 23 MB, Modules 19 MB, rendering 9.1, css 8.7, html 7.8, style 6.5, page 6.3, dom 5.9, svg 3.0, bindings 3.0, layout 2.9, loader 2.6, accessibility 2.6, editing 2.4, inspector 2.2, workers 1.9, PAL 1.9, crypto 1.2, animation 1.1, testing 1.1, xml 0.7, contentextensions 0.5, mathml 0.3, cssjit 0.3, fileapi 0.2.
- CMake: `Source/CMakeLists.txt` gates `Source/WebKit` on `ENABLE_WEBKIT` (and `ENABLE_WEBKIT_LEGACY`); `ENABLE_WEBKIT` is set in `OptionsJSCOnly.cmake` and `OptionsCocoa.cmake`, not in `OptionsGTK.cmake`. Port option files present: `OptionsCocoa OptionsCommon OptionsGTK OptionsIOS OptionsJSCOnly OptionsMSVC`. Feature options that exist in `WebKitFeatures.cmake`: `ENABLE_UNIFIED_BUILDS ENABLE_C_LOOP ENABLE_JIT ENABLE_DFG_JIT ENABLE_FTL_JIT ENABLE_WEBASSEMBLY ENABLE_MATHML ENABLE_VIDEO ENABLE_WEB_AUDIO ENABLE_WEBGL ENABLE_WEB_RTC ENABLE_OFFSCREEN_CANVAS ENABLE_XSLT USE_SKIA`. No flag exists for SVG, accessibility or libxml2 (always on or implicit).
- Embedding entry points: `Source/WebCore/loader/EmptyClients.{h,cpp}`, `loader/SubstituteData.h`, `loader/ResourceLoader.h`, `page/PageConfiguration.h`, `page/ChromeClient.h`, `page/Settings.yaml`, `platform/graphics/ImageBuffer.h`.
- Bindings: 1,826 `.idl` files under WebCore; `bindings/js` has 300 entries; generator files listed in 5.1.
- WebGPU: `Source/WebGPU` is the Metal implementation (Swift, ObjC++, block-callback `wgpu*WithBlock` functions in `WebGPU.h`/`WebGPUExt.h`); `WebCore/Modules/WebGPU` (2.5 MB) is the IDL front end.
- Canvas: see section 6.

**Unverified (check before relying)**: that WebCore builds without `Source/WebKit` in a new port (`ENABLE_WEBKIT=OFF` exists but no port builds WebCore that way today; this is the largest technical unknown in Phase 1); that JSC builds as a C-loop interpreter with the current tree; that `ImageBuffer` can wrap external memory; which `Modules/` subdirectories contain anything we keep; exact behaviour of standalone SVG through the XML parser.

---

## 8. Phase 1 deliverable shape

The Margen library (layers in section 1) plus tools: `Source/Margen/` (API), a headless render/test harness, an SDL2 demo viewer, and the test suites. API sketch in `PHASE1-GOAL.md`, milestone M4. Language: C++ internally, with the public header shaped for a later C ABI (opaque handles, plain structs, callbacks with user data, no exceptions across the boundary).

---

## 9. Risks

1. **WebCore without WebKit2 in a new port**: unproven; may require substantial CMake and platform-layer work (start from `PlatformGTK.cmake` and the glib, skia, freetype, fontconfig, harfbuzz and ICU platform code; drop gtk, soup, gstreamer and WebKit2 pieces).
2. **Build resources**: desk has about 3.5 GB RAM available, 14 GB disk, 6 cores. The unstripped build (before deletions) is the heaviest; builds get lighter as subsystems go. Sanitizer builds and fuzzing are the likeliest to strain it; the policy in 2.4 sequences them. From memory, WebKit builds usually want 16 GB or more; treat this as the main schedule risk. A cloud box with at least 16 GB RAM, 8 cores and 100 GB disk would remove it.
3. **Font determinism**: tests assume Ahem (WPT) and system fonts; reftests compare test with reference in the same engine, so they match on any machine, but screenshot goldens are machine-specific.
4. **Fork drift and security fixes** (4.15).
5. **Accessibility bridge** is deferred but required before shipping apps.
6. **LGPL obligations** for static linking.
7. **Hidden entanglement**: `Document` and `Page` touch almost everything; deletions cascade. Mitigation: ratchet tests, stub-then-delete, linker garbage-collection reports (`-ffunction-sections -Wl,--gc-sections --print-gc-sections`) and `llvm-cov` over the test suites to find dead code.

---

## 10. Assumptions to confirm (Claude's, not the user's)

1. Linux x86_64 only for Phase 1; base port is GTK's platform layer without GTK UI code; SDL2 demo viewer; headless-first testing.
2. Parity oracle: a pinned WPT subset of reftests, measured differentially against the unstripped engine (golden ratchet) rather than against other browsers.
3. Accessibility tree kept compiled and dumped for tests only; platform bridge later (4.13).
4. Text editing, IME, selection, scrolling and clipboard hooks are in Phase 1 scope (4.5); drag and drop wiring deferred.
5. Dropped-element rendering fallbacks (4.1) and script-related behaviours (4.1).
6. Multiple Pages and the navigation callback exist in Phase 1; the registry and routing API come in Phase 2.
7. `<meta name=viewport>` ignored; `<link>` honours stylesheets only; `javascript:` URLs blocked.
8. Custom elements are parse-only in Phase 1.
9. Fuzzing budget (about 20 minutes per harness) and sanitizer scope are adequate for "no issues".
10. FlatBuffers (with a JSON debug view) as the snapshot binary format (4.16).
11. Margen-authored code was licensed LGPL-2.1-or-later, copyright "Margen contributors". **Superseded 2026-12-22:** what Margen's contributors write is `MIT OR Apache-2.0`, WebKit's files keep their own licences, and each file's licence is recorded (`docs/LICENSING.md`, `docs/DECISIONS.md` "licensing is per file").
12. Git commits carry a local placeholder author identity; set the real one before publishing.

---

## 11. Decision log

2026-11-19, in order, with the user's words where they matter.

1. Idea: fork WebCore into an HTML+CSS-only native renderer. Claude: feasible, but the DOM cannot be removed (parser, style, render tree depend on it); WebCore, Blink and Gecko are separable to different degrees.
2. User, end goal: "native ui for native apps, written in html+css using either firefoxes stuff, chromiums stuff or webkits stuff, so we have good parity, and then rip out everything i dont need" and later turn the JS DOM API into bindings "so we now have a server side app runtime, that literally has the full js dom api, none of the other web apis, and only handles the stuff we want, with the dom to languages of our choice not using an engine, so buisness logic can be compiled too."
3. User: "we cant do stylo or blitz cus like its lowk a horrible parity gap. gotta be webcore. even servo is not good enough." Decided: WebCore.
4. User on IDL extended attributes: probably not needed since only the DOM API is wanted. Claude's check: about 55 attributes are pure JS glue and can go; about 30 encode real semantics and stay; the hard parts are the hand-written custom bindings and lifetime, promise, overload and collection design, not the attributes (5.1).
5. Source pinned to WebKitGTK 2.54.3 (latest stable; checksum verified). User: "the source might be massive … watch out"; checked size before extraction (503 MiB unpacked).
6. Element decisions: SVG yes; iframe no ("perhaps integrate native apps webview for this later, so we dont gotta deal with having and maintaining networking"); canvas keep (see 11); video/audio no; marquee no; forms yes; select yes; input color/date/time/file yes with host-opened pickers ("they would also have access to the host in the backend business logic"); dialog no; XHTML keep; link clicks routed between named screens; `:visited`/print keep; fonts and linked assets bundled at compile time; all CSS.
7. User, screens: bindings should let you set window size and position and "define the concept of screens, and these screens are named and then clicks can go between the screens". Renamed **Pages** (4.11).
8. Platform APIs: "we could like not and let them use the language they r alr in that is running literally on the host". Decided: engine APIs only; optional platform packages later; compile-time selectable.
9. WebGL and WebGPU: no.
10. Custom elements: yes.
11. Canvas: user wants the `<canvas>` element as a "Writable Compositor Surface… supported by anything", plus the Canvas 2D API "for languages like py or nodejs", "prolly the canvas compositor layer later, and if its hard we can drop canvas completely for now". Then: use `ImageBitmapRenderingContext`, extended so sources need not be internal web types, so one can feed it "via the abi nicely". Decided: design the ABI now, implement in Phase 3; canvas dropped from Phase 1.
12. SMIL: no. Skia: yes (confirmed to be what the GTK port uses).
13. Priority: Phases 1 and 2; goal prompt for Phase 1 ("fully tested", "no issues at all"); everything written down; transcript saved.
14. Build machine: use desk. User: "you can sort out so theres more ram available on desk, just dont delete like unrecoverable shit from disk" and "just make it work. dont compromise on chucking out shit". Done: toolchain installed, swap added, two idle apps quit, source re-downloaded and verified on desk (section 2.2).
15. User, on building the DOM API in Rust from the snapshot instead of from WebCore: "bad idea prolly then, we duplicating shit". Rejected: the snapshot is output only (no cascade, no layout rules), and a second DOM fed to WebCore would duplicate the engine. A read-only snapshot reader needs no engine (4.16).
16. Scope pick A confirmed ("ok"): Phase 1 delivers Core (snapshot v0 plus layout fragments), Graphics (raster), Runtime and View; display list, SVG and PDF follow as Phase 1b.
17. Name: **Margen**, "an HTML/CSS engine based on WebKit", with layers Core, Graphics, Runtime, View. Rename applied 2026-11-19 (`DECISIONS.md`).
18. Repository: private GitHub repository `margen` under the user's account, to be flipped public at the first release (allowed; see `docs/LICENSING.md`). The planning transcript stays out of the repository; machine-specific details stay out of tracked docs.
19. Licensing: "make sure it's all done appropriately in terms of licencing". Done as `docs/LICENSING.md`, `LICENSE.md`, `NOTICE.md`; Margen-authored code under LGPL-2.1-or-later (assumed, section 10; **superseded 2026-12-22** by the per-file model: `MIT OR Apache-2.0` for the project's own code, see item 11).
20. Snapshot format: user is familiar with Chromium and deferred ("is snapshot the best format in JSON and binary? ... can we think of a better method"). Chosen: columnar tables with interning, modelled on Chromium's `DOMSnapshot`, FlatBuffers plus JSON debug view (4.16).

2026-12-16:

21. User: the point is "composeable primitives from a browser engine", so that a later project (for example "an electron competitor") can use only the crates it needs. Decided: the crates are the API. The `margen` facade, `margen-tools`, `pageview` and `hostbridge` crates are dropped; each crate defines its own small callback interface.
22. User: no JavaScript engine, but "a system that exposes bindings able to be used for any language of choice", with the web APIs "the exact same as they would be in js". Restates the second goal (section 1) with an API list: CSSOM, CSSOM View, HTML DOM, UI Events, Pointer Events, Selection and Accessibility (essential); Web Animations, Resize, Intersection and Mutation Observers, Drag and Drop (recommended); Canvas (optional). See `README.md`.
23. Animation becomes the optional crate `animtimeline`; scrolling is split across `rendertree`, `paintcompose` and `pagerun`; per-thread state, timers and text encoders join `margen-wtf`. (User: yes to the proposals.)
24. Builds move to Depot; the dedicated build container is no longer used. Work happens on `main`; old branches were removed, with unmerged work kept as `wip/*` and `archive/*` tags.
25. User: "keep window management and platform integration outside pagerun itself, so the same interactive document can run inside a native window, an embedded application, a remote surface or a headless environment." Decided; also applied to accessibility (platform bridges are host adapters) and to the run loop (host-driven). See `ARCHITECTURE.md`, section Hosts.
26. User, the idea in one line: "HTML and CSS as a native software primitive. Any language. Any renderer. No browser required." Now the README headline and the project description.

