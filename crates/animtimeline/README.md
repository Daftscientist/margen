# animtimeline

**CSS animations, CSS transitions and the Web Animations objects behind them, stepped by a clock your program holds.**

[![Pipeline 2 of 4 · Style](https://img.shields.io/badge/pipeline-2_of_4_%C2%B7_Style-B6DE39?labelColor=181B17)](../../README.md)
[![Status: first part works](https://img.shields.io/badge/status-first_part_works-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: Document › **Style** › Layout › Paint (it runs on the styles from [`cssstyle`](../cssstyle/README.md)). See the [pipeline graphic](../../README.md) at the top of the main README.

Animation decides which animations each element has, how far along each one is at a given time, which value each animated property has at that moment, and which animation events fire. In a browser the page's rendering update drives it, once per frame. Here your program is the page: `update(document, time)` is one rendering update at the time you choose, so you can step an animation to exact times and read the values. Between updates time stands still, and nothing reads a clock or starts a timer.

Stop here when you want styles at a moment in an animation, for example to test an animation, to export frames, or to drive your own renderer.

## Example

Parse a page with a `@keyframes` rule, start the animation, step the time to 250 ms and read the animated opacity. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p animtimeline` runs it.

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

```bash
cargo test -p animtimeline
```

## What it takes and gives

| Takes | Gives |
|---|---|
| A document whose style [`cssstyle`](../cssstyle/README.md) resolves, with `@keyframes` rules and `animation-*` and `transition-*` properties | Animated computed values: `cssstyle::computed_value` reads them at the time of the last update |
| The time, from your program (`update`) | The document's and each element's animations (`getAnimations()`), with their play state, start and current time, and play, pause, seek, cancel and finish |
| | The CSS animation and transition events (`animationstart`, `transitionend` and the rest), dispatched on the document's elements and recordable |
| | Whether another update is needed (`needs_update`) |

## What works today, and what is planned

**Works today** (the first part, tested on its own):

- CSS animations: interpolated opacity, lengths and colours, with the `animationstart` and `animationend` events.
- The `Animation` object of a CSS animation: play state, pausing, seeking and playing again.
- CSS transitions started by a style change, halfway and at their end, with `transitionrun`, `transitionstart` and `transitionend`.
- Style resolved without a box tree: every resolution of an element's style counts as a style change for its animations.

**Planned:**

- Animations that need boxes: transforms with percentages (they resolve against a zero-sized box today), scroll and view timelines (inactive today because nothing is a scroll container), and animations on a compositing layer. These come with `rendertree` and a crate that composites.
- Animations on pseudo-elements, which are resolved only when read today, and `@starting-style` transitions.
- Animations created from script (`Element.animate()`, `new Animation()`) and the `ready` and `finished` promises. They need the language bindings, because there is no JavaScript engine here.
- Telling your program when to call `update` beyond `needs_update`: the frame rate of animations is not exposed yet.

The precise limits, and why each exists, are in [docs/STUBS.md](../../docs/STUBS.md) ("animtimeline"); what follows is in [docs/plans/animtimeline.md](../../docs/plans/animtimeline.md).

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `ANIMATION_LAYER` | Registers the animation layer with the DOM. Ensure it before a document's style is first read (before parsing), so that no style change is missed. |
| `update(&Document, time_ms)` | One rendering update at `time_ms` milliseconds: update animations and send events, then resolve the document's style. |
| `needs_update(&Document) -> bool` | Whether some animation is running or pending, or has events to send. |
| `timeline_current_time(&Document) -> Option<f64>` | `document.timeline.currentTime`. |
| `animations(&Document)`, `element_animations(&Node) -> Vec<Animation>` | `document.getAnimations()` and `element.getAnimations()`. |
| `Animation` | `kind()` (`AnimationKind::Css(name)`, `Transition(property)` or `Script(id)`), `target()`, `play_state()`, `pending()`, `current_time()`, `start_time()`, `playback_rate()`, `play()`, `pause()`, `cancel()`, `finish()`, `set_current_time(ms)`. |
| `EventRecorder::new(&Document)`, `take() -> Vec<AnimationEvent>` | Records the CSS animation and transition events dispatched to a document: type, target, animation name or property, elapsed time, pseudo-element. |

An animation that becomes pending is ready at an update. One that an update's style change creates starts at that update's time and runs from the next update on; one you play or pause between updates is ready at the next update, with that update's time.

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`domtree`](../domtree/README.md), [`cssstyle`](../cssstyle/README.md), [`cssparse`](../cssparse/README.md), [`svgdom`](../svgdom/README.md) (the animation data headers), [`resload`](../support/resload/README.md), [`textshape`](../support/textshape/README.md), [`markdom`](../markdom/README.md) (its test build only) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of the crates above. |

## Inside: the C++ it compiles

36 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `animation/` | 32 | Timelines and their controllers (`DocumentTimeline`, `ScrollTimeline`, `ViewTimeline`, `AnimationTimelinesController`, `StyleOriginatedTimelinesController`), animations and effects (`WebAnimation`, `CSSAnimation`, `CSSTransition`, `KeyframeEffect`, `KeyframeEffectStack`, `BlendingKeyframes`), the animation events, `StyleAnimationCoordinator` (which keeps each element's CSS animations and transitions in step with its style), the DOM side (`DocumentAnimationExtension`, which implements the DOM's animation layer), and `AnimationRenderServices` (what the runtime asks the render tree) |
| `platform/animation/` | 4 | The effects handed to a compositor thread (`AcceleratedEffect`, `AcceleratedEffectStack`, `AcceleratedEffectValues`, `AcceleratedTimeline`). This port builds without threaded animations, so they compile to little |

Plus the `.idl` files of the Web Animations API and [shim/animtimeline_ffi.cpp](shim/animtimeline_ffi.cpp), the bridge between Rust and C++.

The time type and the animation data types (`WebAnimationTime`, `WebAnimationTypes.h`) are in `svgdom`, and keyframe resolution and value interpolation in `cssstyle`: style code needs them without the runtime. This crate reaches them through their include roots.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

The C functions that Rust calls in the C++ are declared once, in [include/margen/animtimeline.h](include/margen/animtimeline.h). The C++ shim includes that header, so the compiler rejects a definition that does not match, and the Rust declarations in the `sys` module are generated from it when the crate builds ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo build -p animtimeline   # compiles
cargo test -p animtimeline    # links and passes
```

Setup is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests: [tests/animations.rs](tests/animations.rs) parses HTML with style sheets and steps the time to fixed points: a CSS animation's interpolated opacity, length and colour, and its `animationstart` and `animationend` events; the state of a CSS animation's `Animation` object through pausing, seeking and playing again; and a CSS transition started by a class change, halfway and at its end, with its events. The example above runs as a documentation test.
