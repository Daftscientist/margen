# Phase 2 architecture: stage crates over one native engine (design, agreed 2026-11-21)

Status: design. Phase 1 (the engine, snapshot, tools, viewer) is the implementation base; nothing here changes Phase 1 acceptance. The Rust workspace starts on a clean branch (`rust-workspace`) after the C ABI exists.

## Principle

WebCore's DOM, style, render tree and layout are one tightly coupled C++ object graph. Wrapping each stage in Rust does not make the stages independent libraries, and Margen does not pretend it does. Instead:

- The stages are **typed views over stable handles into one native engine**. A handle has identity (the same node is the same node in every crate), refcounted ownership, and mutation semantics (a DOM change after layout makes layout dirty; the handle API says so).
- **No serialization between stages.** JSON and FlatBuffers (`docshot`) are export formats for crossing a process or language boundary, not the transport between crates. Stages pass handles and read through traversal interfaces.
- **Independence means stop-at-a-stage**: you can load HTML, resolve CSS, get layout geometry and stop, without a runtime, a surface or a window. A stage asks the engine to bring everything before it up to date (`ensure_style`, `ensure_layout`); the earlier stages need no separate calls.
- The interfaces are implemented through C++ bindings (the C ABI over the existing engine). No rewrite of WebCore internals.

## Crates

| Crate | Owns or exposes | Notes |
|---|---|---|
| `markdom` | document and node handles (HTML, XHTML, SVG in; document out) | identity, lifetime, mutation API; the base every other crate depends on |
| `cssparse` | tokens, rules, selectors, at-rules, declarations, stylesheet objects | stylesheet objects are native handles attached to a document, or CSS text; not a Rust AST |
| `cssstyle` | cascade and computed styles for a document's nodes | works on `markdom` handles; styles are attached to the document by the engine |
| `resload` | resource provider interface, caching, URL and data URL handling | the `ResourceProvider` contract plus a standalone Rust cache; also usable without the engine |
| `imgcodec` | encoded image to image data and metadata | wraps WebCore's decoders (pixel parity) or a pure Rust decoder |
| `textshape` | font discovery, matching, metrics, shaping, glyph runs | wraps the engine's font stack; query API standalone |
| `rendertree` | render objects and their relations to document nodes | see "WebCore reality" below |
| `boxlayout` | geometry on the render tree (block, inline, flex, grid, table, SVG) | operates on `rendertree`; no runtime needed |
| `docshot` | read-only traversal of the laid-out document, plus JSON and FlatBuffers export | traversal is the primary interface; serialization is optional and for crossing boundaries |
| `pixpaint` | paint and raster to bitmap (Skia behind a backend interface) | later split: `paintlist` (command generation) and `raster` (Skia); see below |
| `axtree` | accessibility roles, names, states, relations; export | reads the document handles |
| `pagerun` | hit testing, events, editing, focus, selection, scrolling, forms, animation timelines, update scheduling and invalidation | optional: nothing below it depends on it |
| `hostbridge` | the **contract** for host capabilities (clipboard, pickers, navigation, cursors, resource requests) | traits and C vtables only; no OS code; null/test hosts at most |
| `pageview` | window adapters, input translation, clipboard integration, popup presentation, cursors, navigation policy | implements `hostbridge` for real; the default interaction layer from the viewer moves here |
| `margen` | facade re-exporting the common path | |
| `margen-sys` (hidden) | raw FFI to the native library | everything above sits on it |

Dependency rule: lower-level crates stay platform-agnostic. `pagerun` is not a prerequisite for `boxlayout` or `pixpaint`. Only `pageview` knows an OS.

## WebCore reality (what the interfaces must respect)

1. **Style and render tree update together.** `Style::TreeResolver` and `RenderTreeUpdater` run in one step (`Document::updateStyleIfNeeded`). `cssstyle` and `rendertree` are two views of one update; the API offers `ensure_style` (computed styles readable) and `ensure_render_tree` (the same step plus render object access), not two separately runnable phases.
2. **One engine per process, main thread only.** Handles are `!Send` and `!Sync`; an `Engine` token enforces the single instance.
3. **Mutation invalidates.** DOM and style changes dirty style, render tree and layout. Handles expose dirtiness (`is_layout_clean`) and every reading call ensures cleanliness first, except where the doc says "as of last update".
4. **Handles over pointers.** Public handles are opaque ids with generation counters, not raw pointers, so a stale handle fails cleanly after its node is destroyed.
5. **Stylesheet round trip.** WebCore's style system needs its own `StyleSheetContents` attached to its `Document`; `cssparse` therefore returns native stylesheet handles (or CSS text). A Rust-side AST that `cssstyle` consumes would mean re-implementing the style system and is out of scope.

## hostbridge: contract, not implementation

`hostbridge` defines what the engine may ask of the outside world and what the host may tell the engine, as types and traits (and the equivalent C function-pointer tables). The implementations (SDL, winit, a test double) live in `pageview` or other adapters. Today's `HostClient` and `ResourceProvider` in `margen.h` are the C++ form of this contract; `view.cpp` and the `popup*.cpp` files are an implementation.

## Paint split (future)

`pixpaint` splits into command generation and rasterisation. WebCore already has the pieces (`DisplayList::Recorder` and the display list items) and Phase 1b already plans a display list export; the split makes the display list the interface between `paintlist` and `raster`, which also gives SVG and PDF output (record once, replay into a different backend).

## Order of work

1. Close Phase 1 (M8 hardening, M9 fresh-clone verification and report).
2. Phase 2a: C ABI with stage entry points (document, stylesheet, style, render tree, layout, snapshot, paint, accessibility, runtime, host contract) and handle tables.
3. Phase 2b: `margen-sys`, then the standalone crates (`hostbridge`, `resload`, the `docshot` reader), then the stage crates in dependency order, then `pageview`.
4. Examples: `parse-dom`, `resolve-css`, `inspect-layout`, `render-png`, `interactive-view`, each stopping at its stage.
