# animtimeline

WebKit's animation runtime: CSS animations, CSS transitions and the Web Animations API objects behind them (animations, keyframe effects, the document timeline), running on a [`domtree`](../domtree/README.md) document styled by [`cssstyle`](../cssstyle/README.md). Time is given by the host: nothing here reads a clock or starts a timer. No render tree, page or window.

## What it is

Animation decides which animations each element has, how far along each one is at a given time, which value each animated property has at that moment, and which animation events fire. In the browser the page's rendering update drives it: once per frame it moves the document timeline to the frame's time, updates every animation, sends the animation events, and then resolves style, which applies the animated values and starts or stops CSS animations and transitions for the style changes since the last frame.

Here the host is the page. `update(document, time)` is one rendering update at the time the host chooses, so a program can step an animation to exact times and read the values. Between updates the time stands still. The same C++ runs in the browser, where the page's clock calls it instead.

There is no render tree here. Style is resolved by `cssstyle`'s renderer-free driver, and each resolution of an element's style is a style change event for its animations. What needs boxes answers as for an element without a box: no animation runs on a compositing layer, scroll and view timelines stay inactive, and transforms that depend on the box size use a zero box. The render tree reaches the runtime through an interface (`AnimationRenderServices`) that the engine implements with its renderers.

## What it takes and gives

| Takes | Gives |
|---|---|
| A document whose style `cssstyle` resolves, with `@keyframes` rules and `animation-*` and `transition-*` properties | Animated computed values: `cssstyle::computed_value` reads them at the time of the last update |
| The time, from the host (`update`) | The document's and each element's animations (`getAnimations()`), with their play state, start and current time, and play, pause, seek, cancel and finish |
| | The CSS animation and transition events (`animationstart`, `transitionend` and the rest) dispatched on the document's elements |
| | Whether another update is needed (`needs_update`) |

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `ANIMATION_LAYER` | Registers the animation layer with the DOM. Ensure it before a document's style is first read (before parsing), so that no style change event is missed. |
| `update(&Document, time_ms)` | One rendering update at `time_ms` milliseconds: update animations and send events, then resolve the document's style. |
| `needs_update(&Document) -> bool` | Whether some animation is running or pending, or has events to send. |
| `timeline_current_time(&Document) -> Option<f64>` | `document.timeline.currentTime`. |
| `animations(&Document)`, `element_animations(&Node) -> Vec<Animation>` | `document.getAnimations()` and `element.getAnimations()`. |
| `Animation` | `kind()` (`AnimationKind::Css(name)`, `Transition(property)` or `Script(id)`), `target()`, `play_state()`, `pending()`, `current_time()`, `start_time()`, `playback_rate()`, `play()`, `pause()`, `cancel()`, `finish()`, `set_current_time(ms)`. |
| `EventRecorder::new(&Document)`, `take() -> Vec<AnimationEvent>` | Records the CSS animation and transition events dispatched to a document: type, target, animation name or property, elapsed time, pseudo-element. |

```rust
use domtree::Document;
let doc = Document::new("http://example.test/");
cssstyle::set_viewport(&doc, 800, 600);
animtimeline::ANIMATION_LAYER.ensure();
markdom::parse_html_document(&doc, "<style>@keyframes fade { from { opacity: 0 } to { opacity: 1 } } \
    p { animation: fade 1s linear }</style><p>hi</p>").unwrap();
let p = doc.node().query_selector("p").unwrap().unwrap();
animtimeline::update(&doc, 0.0); // the animation is created and starts at 0ms
animtimeline::update(&doc, 250.0);
assert_eq!(cssstyle::computed_value(&p, "opacity").unwrap(), "0.25");
```

An animation that becomes pending is ready at an update. One that an update's style change event creates starts at that update's time and runs from the next update on; one the host plays or pauses between updates is ready at the next update, with that update's time.

## What C++ it compiles

36 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `animation/` | 32 | Timelines and their controllers (`DocumentTimeline`, `ScrollTimeline`, `ViewTimeline`, `AnimationTimelinesController`, `StyleOriginatedTimelinesController`), animations and effects (`WebAnimation`, `CSSAnimation`, `CSSTransition`, `KeyframeEffect`, `KeyframeEffectStack`, `BlendingKeyframes`), the animation events, `StyleAnimationCoordinator` (which keeps each element's CSS animations and transitions in step with its style), the DOM side (`DocumentAnimationExtension`, which implements the DOM's animation layer), and `AnimationRenderServices` (what the runtime asks the render tree) |
| `platform/animation/` | 4 | The effects handed to a compositor thread (`AcceleratedEffect`, `AcceleratedEffectStack`, `AcceleratedEffectValues`, `AcceleratedTimeline`). This port builds without threaded animations, so they compile to little |

Plus the `.idl` files of the Web Animations API and [shim/animtimeline_ffi.cpp](shim/animtimeline_ffi.cpp), the bridge between Rust and C++.

The time type and the animation data types (`WebAnimationTime`, `WebAnimationTypes.h`) are in `svgdom`, and keyframe resolution and value interpolation in `cssstyle`: style code needs them without the runtime. This crate reaches them through their include roots.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`domtree`](../domtree/README.md), [`cssstyle`](../cssstyle/README.md), [`cssparse`](../cssparse/README.md), [`svgdom`](../svgdom/README.md) (the animation data headers), [`resload`](../support/resload/README.md), [`textshape`](../support/textshape/README.md), [`markdom`](../markdom/README.md) (its test build only) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of the crates above. |

## Build and test

```bash
cargo build -p animtimeline   # compiles
cargo test -p animtimeline    # links and passes
```

Setup is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

[tests/animations.rs](tests/animations.rs) parses HTML with style sheets and steps the time to fixed points (3 tests): a CSS animation's interpolated opacity, length and colour, and its `animationstart` and `animationend` events; the state of a CSS animation's `Animation` object through pausing, seeking and playing again; and a CSS transition started by a class change, halfway and at its end, with its `transitionrun`, `transitionstart` and `transitionend` events.

## Status

**First part: builds and passes its tests on its own** (`margen-build animtimeline`, 2026-12-18: 4 tests, 3 in `tests/` and a doctest). What it does not do yet, and why, is in [STUBS.md](../../docs/STUBS.md) ("animtimeline"); what follows is in [docs/plans/animtimeline.md](../../docs/plans/animtimeline.md).
