# rendertree

**WebKit's render tree contract: how layout, painting and the other stages plug into a tree of boxes.**

[![Pipeline 3 of 4 · Layout](https://img.shields.io/badge/pipeline-3_of_4_%C2%B7_Layout-B6DE39?labelColor=181B17)](../../README.md)
[![Status: first part works](https://img.shields.io/badge/status-first_part_works-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: Document › Style › **Layout** › Paint (the contract between the stages; the box tree itself is not in it yet). See the [pipeline graphic](../../README.md) at the top of the main README.

A render tree is the tree of boxes the engine builds from the DOM and computed style. It does not lay itself out or paint itself: other parts of the engine do that (layout, painting, compositing, invalidation, form-control metrics), and each plugs into a tree through one switchboard, WebKit's `RenderStageServices`. That switchboard is the stage contract, and **it is all this crate holds today (v0)**. The renderer classes come in later versions. There is no layout engine, painter or page behind it.

The real stage clients are C++ in their own crates (layout in [`boxlayout`](../boxlayout/README.md), painting in the planned `paintcompose`), installed through the same `RenderStageServices`. The Rust API here exists to drive the contract and test it. Use this crate when you are building a stage that has to plug into a render tree.

## Example

Start with no stage installed (asking for layout says so, instead of crashing), bind a renderer, then install a layout client. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p rendertree` runs it.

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
| Stage clients, renderer and document identities, layout attachments | Per-tree stage services: which stages are present, in what state, bound to which renderers |

Renderers and documents are opaque here. The stage code never looks inside them: it only uses their addresses as keys. So a v0 `Renderer` or `Document` is an identity with no content. The comment at the top of [shim/rendertree_ffi.cpp](shim/rendertree_ffi.cpp) states this and what must change if the stage code ever reads renderer state.

## What works today, and what is planned

**Works today** (v0, tested on its own, with the isolation check below):

- **Stage clients.** One slot per stage. A tree can be built and inspected with any stage missing: asking for a missing stage returns a status such as `MissingLayout`, never a crash and never a hidden dependency on a layout engine.
- **Renderer bindings.** Each renderer is bound to its tree's services, and the services can be looked up from a renderer or from a document.
- **Layout attachments.** The layout engine hangs its per-renderer state on the tree through an opaque `LayoutAttachment`, and is told exactly once when that state must go.
- **Typed families.** Stage crates add their own typed interfaces to a tree (for example, all the layout operations of a box), and renderers cache a handle to each. A handle can be taken before its family arrives, starts working when it does, and stops working when the stage it depends on is detached.
- **Execution.** Only one stage runs at a time, and nothing can be installed or detached while one does.

The rules are strict on purpose: a stage that was used cannot be swapped for another one later, detaching a stage tells every bound renderer about it, and shutting a tree down is idempotent.

**Planned** (v1, the tree itself):

- The renderer classes (`RenderObject`, `RenderElement`, `RenderBox` and the rest), with their tree and state parts already separated from layout and painting code.
- The tree builder, which builds boxes from the DOM and computed style, and the C ABI in `RenderTreeNativeAPI.h` (vendored, not implemented yet).
- That needs the DOM ([`domtree`](../domtree/README.md), [`svgdom`](../svgdom/README.md)), a computed-style crate ([`cssstyle`](../cssstyle/README.md)), and the graphics, text and image crates below them. The plan, its order and its risks are in [docs/plans/rendertree.md](../../docs/plans/rendertree.md).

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
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md) (WTF), [`cssparse`](../cssparse/README.md) (only for the WebCore configuration headers `config.h`, `LayoutUnit.h` and the export macros; none of its code is called), [`svgdom`](../svgdom/README.md) (headers only: two of the stage contract headers are `svgdom`'s files; nothing of it is linked) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU). |

## Inside: the C++ it compiles

One `.cpp` file, listed in [native/sources.txt](native/sources.txt): `Source/WebCore/rendering/stage/RenderStageServices.cpp`. With it come the stage headers it uses (`RenderStageServices.h`, `LayoutAttachment.h`, and the layout, paint, compositing, invalidation and control-metrics client interfaces), and `RenderTreeNativeAPI.h`, the C ABI the full render tree will implement (vendored now, not implemented yet).

Plus the bridge between Rust and C++, [shim/rendertree_ffi.cpp](shim/rendertree_ffi.cpp).

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

The C functions that Rust calls in the C++ are declared once, in [include/margen/rendertree.h](include/margen/rendertree.h). The C++ shim includes that header, so the compiler rejects a definition that does not match, and the Rust declarations in the `sys` module are generated from it when the crate builds ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo test -p rendertree
```

Setup (clang 20 and the development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build). The crate's own C++ is one file, but the first build also compiles `margen-wtf` and `cssparse`.

Tests: [tests/stage.rs](tests/stage.rs) has one test per group of rules: missing stages, reinstall after use, late slot fill, revocation on detach, detach and nested execution while running, attachment teardown, idempotent shutdown, scope and binding lookups, lifecycle families, weak references, and integrated attach without an installer. [tests/integrated.rs](tests/integrated.rs) runs in its own process, because a registered installer lasts for the whole process. The example above runs as a documentation test.

To check that the crate builds and passes from a copy of the workspace without `webkit/`, and links nothing of layout, painting, graphics or the page:

```bash
scripts/check-isolation.sh rendertree 'Layout::|LayoutIntegration::|GraphicsContext|ImageBuffer|GraphicsLayer|RenderLayerBacking|RenderLayerCompositor|WebCore::(Page|LocalFrame)|Sk[A-Z]' margen-wtf cssparse margen-build
```

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
