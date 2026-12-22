# rendertree

**WebKit's render tree: the tree of boxes the engine builds from the DOM and computed style, and the contract through which layout and painting plug into it.**

[![Pipeline 3 of 4 · Layout](https://img.shields.io/badge/pipeline-3_of_4_%C2%B7_Layout-B6DE39?labelColor=181B17)](../../README.md)
[![Status: tree in the whole engine, contract on its own](https://img.shields.io/badge/status-tree_in_the_whole_engine-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-owns)

Where it sits: Document › Style › **Layout** › Paint, between computed style ([`cssstyle`](../cssstyle/README.md)) and the layout engine ([`boxlayout`](../boxlayout/README.md)). See the [pipeline graphic](../../README.md) at the top of the main README.

A render tree is the tree of boxes the engine builds from the DOM and computed style: a block for a `<div>`, an inline for a `<span>`, a text box for each text node, a table with its sections, rows and cells, a list item with its marker, a form control, an SVG shape. Where the DOM and the box model disagree, the tree adds boxes of its own (an anonymous block around text next to a block, the missing row and cell of a table). The tree does not lay itself out or paint itself: other parts of the engine do that (layout, painting, compositing, invalidation, form-control metrics), and each plugs into a tree through one switchboard, WebKit's `RenderStageServices`, the stage contract.

This crate owns both: the renderer classes (`RenderObject`, `RenderElement`, `RenderBox`, `RenderBlockFlow`, `RenderInline`, `RenderText`, the table, list, flex, grid, replaced, form-control and SVG renderers and the rest), the tree builder that creates and edits them, the renderer factory, hit testing, selection geometry, the render tree dump, and the stage contract. Each renderer holds only its tree half: what a renderer is, its place in the tree, its node and style, its state flags and the geometry layout published to it. The layout and paint halves were split out family by family and belong to the layout engine and the painters ([docs/STUBS.md](../../docs/STUBS.md), the "G5" sections).

> **The tree runs in the whole engine; the crate's own build compiles the contract only.** The renderer files still name 46 headers that no crate owns yet and 23 headers of the layout engine and the drawing crates above it ([unclaimed-headers.tsv](unclaimed-headers.tsv), [upper-headers.tsv](upper-headers.tsv); each row says which crate the header belongs to and why the tree still includes it), so `cargo build -p rendertree` compiles only the stage contract, and the Rust API below is the contract's. The engine job builds every file of the crate with the rest of the engine and tests the tree there ([docs/TESTING.md](../../docs/TESTING.md)).

## Example

The Rust API drives the stage contract. Start with no stage installed (asking for layout says so, instead of crashing), bind a renderer, then install a layout client. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p rendertree` runs it.

```rust
use rendertree::{Renderer, StageKind, StageServices, Status};

let services = StageServices::new();
// No stage is installed: the tree can exist, but layout cannot run.
assert_eq!(services.require(StageKind::Layout), Status::MissingLayout);

let renderer = Renderer::new();
assert_eq!(services.attach_renderer(&renderer), Status::Ok);
assert_eq!(renderer.bound_services(), Some(services.id()));

// A layout client arriving later fills the slot.
struct Layout;
impl rendertree::StageClient for Layout {}
assert_eq!(services.install_layout(Layout), Status::Ok);
assert_eq!(services.require(StageKind::Layout), Status::Ok);
```

```bash
cargo test -p rendertree
```

## What it takes and gives

| Takes | Gives |
|---|---|
| A DOM node and its computed style | A renderer of the right class: the factory chooses it from the element and its `display` (block, inline, list item, table part, flex, grid, replaced, form control, SVG) |
| An edit of the DOM, through the style composer ([`stylecompose`](../stylecompose/README.md)) | The tree edited in place: renderers created, restyled or destroyed, anonymous blocks and table parts added or removed, generated content and list markers |
| Stage clients (layout, paint, compositing, invalidation, control metrics) | Per-tree stage services: which stages are present, in what state, bound to which renderers. With no layout client the tree can still be built, edited and read |
| A laid-out tree | Hit tests, selection and caret rectangles, and the render tree dump (`RenderTreeAsText`) |

## What works today, and what is planned

**Works today, in the whole engine.** The engine job builds the crate's files with the rest of the engine and runs `margen_g5_plumbing`, the crate's engine test ([native/Source/Margen/g5_plumbing.cpp](native/Source/Margen/g5_plumbing.cpp) and the two files next to it):

| What | Checked |
|---|---|
| **Real pages give WebKit's render tree.** 93 pages of WebKit's own LayoutTests are loaded at 800 by 600 and dumped; for each, the renderer tree (every renderer's class and flags, its node, its z-index, the layers and the nesting) equals the one in the dump WebKitGTK expects. The geometry in the dumps is not compared: it is layout's answer and depends on the fonts | 93 of 93 match ([native/Source/Margen/render-tree-dumps](native/Source/Margen/render-tree-dumps/README.md)) |
| **Editing the tree needs no layout.** A page is edited through the DOM (a block inserted into an inline, an element hidden, one removed, a list item added, an inline made a block); the style update alone rebuilds the tree while layout is still pending, every element's renderer carries its computed style, and the tree and then its dump equal those of a fresh page with the final markup | `checkTreeMutationWithoutLayout` |
| **A tree without a layout engine.** Text renderers attached and edited in a context that never had a layout client answer every query that reaches layout with "none" or the truthful empty answer instead of failing; asking for layout says `MissingLayout` | `checkTreeOnlyTextAttachment` and the families' checks |
| **The stage contract on a live page.** Renderers join their document's services as they are created and leave them when destroyed; each renderer family (blocks, layers, grid, flex, tables, controls, text and inline, lines, SVG) forwards its layout and paint calls to the installed clients, and to fakes in the tests | `margen_g5_plumbing` |

**Works today, on its own** (`cargo test -p rendertree`):

- **The stage contract.** One slot per stage. A tree context can exist with any stage missing: asking for a missing stage returns a status such as `MissingLayout`, never a crash. Renderer bindings, layout attachments (told exactly once when they must go), typed families whose handles start working when the family arrives and stop when the stage they depend on is detached, and one stage running at a time. The rules are strict on purpose: a stage that was used cannot be swapped for another one later, and shutting a tree down is idempotent.
- **The boundary.** [tests/boundary.rs](tests/boundary.rs) fails when a crate below the render tree includes one of its headers, when the render tree includes a header that is neither its own, a lower crate's nor one of the two recorded lists, when a row of those lists does not say which crate the header belongs to and why it is included, or when a file is missing from the crate's records.

**Not yet:**

- **The crate's own build of the tree.** It needs the 46 headers of [unclaimed-headers.tsv](unclaimed-headers.tsv) in a crate (most are the paint, compositing and theme halves of the renderers, which go to the painters, and the scrolling and editing classes no crate has taken), and the tree files to stop naming the 23 headers of [upper-headers.tsv](upper-headers.tsv) (the layout engine's state and the drawing types). Both lists only shrink. Each row says what removes the include.
- **A Rust API for the tree, behind the `Window`.** The public API is the web's, from one `Window` ([docs/BINDINGS.md](../../docs/BINDINGS.md#the-public-api-decided-2026-12-21)); a box tree or render tree read from a window comes as an output function of a crate (`boxes(window)` in `boxlayout`). It needs the crate's own build first: an API that builds and walks a real tree has to run the renderer code, which a crate that compiles only the stage contract cannot.
- The details, with what removes each limit, are in [docs/STUBS.md](../../docs/STUBS.md) ("rendertree v1") and the plan in [docs/plans/rendertree.md](../../docs/plans/rendertree.md).

## Rust API

Everything is in [src/lib.rs](src/lib.rs), a safe API over a small C bridge ([shim/rendertree_ffi.cpp](shim/rendertree_ffi.cpp)).

| Item | What it does |
|---|---|
| `StageServices::new()` | A bare tree context (`RenderStageServices::create()`): nothing installed, nothing bound. A reference-counted handle; `clone` shares it. |
| `install_layout`, `install_paint`, `install_compositing`, `install_invalidation`, `install_control_metrics` | Install a stage client (any `StageClient`). `Busy` if the slot is taken, the stage was already used, or a stage is running. |
| `require(kind)`, `was_detached(kind)` | Whether a stage can run now (`Ok`, `Missing*` or `Detached`); whether it was installed and then detached. Asking is not use. |
| `detach_service(kind)` | Detach a stage: tell its client and families about every bound renderer, revoke gated family handles, destroy layout attachments. |
| `attach_renderer`, `detach_renderer` | Bind and unbind a renderer. |
| `attach_layout`, `layout_attachment`, `detach_layout` | Give a bound renderer a layout attachment (recording into an `AttachmentProbe`), read it, destroy it. |
| `execute(kind) -> ExecutionScope`, `is_executing`, `run_layout(renderer)` | Run a stage for the life of a scope; call the layout client as the tree does. |
| `install_probe_family(gate)`, `probe_family() -> FamilyHandle` | A counting typed family, optionally gated on a stage, and a cached handle to it (`is_usable`, `visit`). |
| `install_lifecycle_family(&LifecycleProbe, kind)` | A family that counts the renderer detaches it hears. |
| `shutdown()`, `is_active()`, `downgrade() -> WeakServices` | End the tree (idempotent); a weak reference that clears when the services are destroyed. |
| `Renderer`, `Document` | The opaque identities. `bound_services()` is the native lookup. Dropping a renderer unbinds it, as a destroyed renderer does. |
| `TreeScope`, `RendererBinding` | Bind a document or a renderer for a scope (`RenderTreeStageScope`, `RenderStageRendererBinding`). |
| `Status`, `StageKind` | Mirror WebKit's `RenderStageStatus` and `RenderStageKind` value for value. |
| `StageClient`, `CountingClient`, `Counter` | Receive a stage's callbacks (`layout`, `will_detach_renderer`), on the engine thread; a client that counts them in shared counters. |
| `AttachmentProbe`, `AttachmentEvent` | Record what happens to a layout attachment: `WillDetach { renderer_bound }`, then `Destroyed`. |
| `integrated::{set_installer, create, attach, detach}` | The engine's own path: a registered installer fills each new tree, and renderers join their document's tree as they are created. |

**Threading.** Every native call runs on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)), which every Margen crate shares, as the render tree runs on WebKit's main thread next to the DOM. Stage client callbacks and the integrated installer are called there, inside the call that triggers them, so a `StageClient` must be `Send` (`CountingClient` counts with atomics). No handle is `Send` or `Sync`: use each from the thread that created it.

**Aborts.** Breaking a native rule aborts the process, as WebKit's `RELEASE_ASSERT` does, rather than returning an error: detaching a renderer or an attachment while a stage is running, or dropping a `Document` while a tree still names it. A panic inside a `StageClient` callback also aborts, because it would unwind through C++.

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates (the crate's own build) | [`margen-wtf`](../internal/margen-wtf/README.md) (WTF), [`cssparse`](../cssparse/README.md) (only for the WebCore configuration headers `config.h`, `LayoutUnit.h` and the export macros; none of its code is called), [`svgdom`](../svgdom/README.md) (headers only: two of the stage contract headers are `svgdom`'s files; nothing of it is linked) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU). |

## Inside: the C++ it owns

444 C++ files, about 97,000 lines, under [native/Source](native/Source), at the paths they have in WebKit:

| Where | What |
|---|---|
| `WebCore/rendering/` | The renderers and their tree halves, the render layer's tree state, hit testing, selection, the render tree dump |
| `WebCore/rendering/updating/` | The tree builder (`RenderTreeBuilder` and its parts for blocks, inlines, lists, tables, ruby, multi-column, form controls, SVG, first letter, generated content), teardown and the renderer factory |
| `WebCore/rendering/svg/` | The SVG renderers of both engines (layer-based and legacy) |
| `WebCore/rendering/stage/` | The stage contract (`RenderStageServices.cpp`) and the typed family interfaces of each renderer family |
| `WebCore/layout/integration/inline/` | What a tree reads from a block's lines: the line and box iterators |
| `Margen/` | The engine test, built by the engine job as `margen_g5_plumbing`, and the LayoutTests pages it compares |

[native/sources.txt](native/sources.txt) lists the 200 translation units; the engine job compiles all of them. The crate's own build compiles one of them, `rendering/stage/RenderStageServices.cpp`, the stage contract (`CARGO_BUILT` in [build.rs](build.rs)), plus the bridge between Rust and C++, [shim/rendertree_ffi.cpp](shim/rendertree_ffi.cpp). [native/forwarding.tsv](native/forwarding.tsv) names every header (`WebCore/RenderBox.h`), and [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3 and whether it is unchanged. `RenderTreeNativeAPI.h` is the C ABI the tree will offer once it builds on its own; nothing implements it yet.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate, the lowest one that needs it; headers that belong to a lower crate are reached through that crate's include roots. So 97 of the render tree's headers, among them `RenderObject.h`, `RenderElement.h`, `RenderBox.h`, `RenderBlockFlow.h`, `RenderText.h`, `RenderView.h` and two of the stage contract's (`RenderStageServices.h`, `LayoutAttachment.h`), are `svgdom`'s: the SVG elements include them, and `svgdom` is below. Their `.cpp` files are here.

The branches of WebKit's other ports (iOS, macOS, Cocoa, Windows) were removed from the moved files, so the crate is built in the one configuration Margen has.

The C functions that Rust calls in the C++ are declared once, in [include/margen/rendertree.h](include/margen/rendertree.h). The C++ shim includes that header, so the compiler rejects a definition that does not match, and the Rust declarations in the `sys` module are generated from it when the crate builds ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo test -p rendertree
```

Setup (clang 20 and the development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build). The crate's own build compiles one C++ file, but the first build also compiles `margen-wtf` and `cssparse`. The tree itself is built and tested by the engine job: `scripts/margen-engine` ([docs/TESTING.md](../../docs/TESTING.md)).

Tests: [tests/boundary.rs](tests/boundary.rs) checks the crate's records and its boundary (above). [tests/stage.rs](tests/stage.rs) has one test per group of rules: missing stages, reinstall after use, late slot fill, revocation on detach, detach and nested execution while running, attachment teardown, idempotent shutdown, scope and binding lookups, lifecycle families, weak references, and integrated attach without an installer. [tests/integrated.rs](tests/integrated.rs) runs in its own process, because a registered installer lasts for the whole process. The example above runs as a documentation test.

To check that the crate builds and passes from a copy of the workspace without `webkit/`, and links nothing of layout, painting, graphics or the page:

```bash
scripts/check-isolation.sh rendertree 'Layout::|LayoutIntegration::|GraphicsContext|ImageBuffer|GraphicsLayer|RenderLayerBacking|RenderLayerCompositor|WebCore::(Page|LocalFrame)|Sk[A-Z]' margen-wtf cssparse margen-build
```

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
