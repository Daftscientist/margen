# animtimeline

**CSS animations, CSS transitions and the Web Animations objects behind them, stepped by a clock your program holds.**

[![Pipeline 2 of 4 · Style](https://img.shields.io/badge/pipeline-2_of_4_%C2%B7_Style-B6DE39?labelColor=181B17)](../../README.md)
[![Status: works without boxes](https://img.shields.io/badge/status-works_without_boxes-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: Document › **Style** › Layout › Paint (it runs on the styles from [`cssstyle`](../cssstyle/README.md)). The main README shows [the four parts](../../README.md#use-all-of-it-or-one-part).

Animation decides which animations each element has, how far along each one is at a given time, which value each animated property has at that moment, and which animation events fire. In a browser the page's rendering update drives it, once per frame. Here your program is the page: `update(document, time)` is one rendering update at the time you choose, so you can step an animation to exact times and read the values. Between updates time stands still, and nothing reads a clock or starts a timer.

Animations you make yourself work the same way: `animate()` takes keyframes and timing as Rust values, as `element.animate()` does on the web, and the animation runs on the same clock. `advance(document, ms)` moves that clock forward by a step, which is what `Window.advance(ms)` of the public API calls.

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
| Keyframes and timing as Rust values (`animate`, `new_animation`) | An `Animation` on that element: the Web Animations API of `element.animate()` without a script engine, its effect timing and keyframes (read and replaced), playback control and `commitStyles()` |

## What works today, and what is planned

**Works today** (tested on its own):

- CSS animations: interpolated opacity, lengths and colours, with the `animationstart` and `animationend` events.
- The `Animation` object of a CSS animation: play state, pausing, seeking and playing again.
- CSS transitions started by a style change, halfway and at their end, with `transitionrun`, `transitionstart` and `transitionend`, including transitions from `@starting-style` rules for an element that has no earlier style.
- The cascade after animations: an `!important` declaration wins over an animation, and a value that depends on an animated one (`em` lengths on an animated `font-size`) follows it.
- Animations made by your program: `animate(element, keyframes, options)` and `new_animation` (the same, left idle), with offsets, easing, composite, `id` and a pseudo-element target; `Animation` reads and updates its effect timing (`getTiming`, `getComputedTiming`, `updateTiming`), reads and replaces its keyframes (`getKeyframes`, `setKeyframes`), sets the playback rate and start time, reverses, and reports and sets its replace state (`persist`) and `commitStyles()`. Arguments that the web refuses fail with the web's error name (`TypeError`, `InvalidStateError`...). The checks that the web's bindings make are made here too: a `delay`, `endDelay` or `iterationStart` that is NaN or infinite, an easing that is not a CSS `<easing-function>` (no `inherit`, no `var()`, a `cubic-bezier()` with x outside 0 to 1, `steps()` with a count that is not a whole number of 1 or more), and keyframe offsets that are out of range or go back, are a `TypeError`.
- `advance(document, ms)`: the host's clock in steps.
- The web's own form of these calls, in a [`margen`](../margen/README.md) `Window` with the `Animations` engine: `element.animate()`, `getAnimations()`, `Animation`, `KeyframeEffect`, the timelines and the events, from Rust, C, C++, Python and Bun. This crate compiles the C interface of it, [webapi/margen/web_animations.h](webapi/margen/web_animations.h).
- Style resolved without a box tree: every resolution of an element's style counts as a style change for its animations.
- Checked against the web-platform-tests, in the engine's own test run rather than in this crate: the "Animations and transitions" area of the [WPT subset](../../tests/wpt/README.md) runs the tests of `css/css-animations`, `css/css-transitions` and `web-animations`; the README has [how many pass](../../README.md#web-platform-tests-results). The tests that need promises, events, frames or a script engine's objects are left out, and some failures come from properties the engine does not support or from checks that WebKit makes in its script bindings. The gaps are listed in [docs/STUBS.md](../../docs/STUBS.md) ("animtimeline", 2026-12-22).

**Planned:**

- Animations that need boxes: transforms with percentages (they resolve against a zero-sized box today), scroll and view timelines (inactive today because nothing is a scroll container), and animations on a compositing layer. These need boxes from layout, which this crate does not read, and a crate that composites.
- Animations of pseudo-elements without a box of their own, such as `::selection`: their style is worked out only when it is read. Those of `::before`, `::after` and `::marker` move with their element.
- Telling your program when to call `update` beyond `needs_update`: the frame rate of animations is not exposed yet.

The precise limits, and why each exists, are in [docs/STUBS.md](../../docs/STUBS.md) ("animtimeline"); what follows is in [docs/plans/animtimeline.md](../../docs/plans/animtimeline.md).

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `ANIMATION_LAYER` | Registers the animation layer with the DOM. Ensure it before a document's style is first read (before parsing), so that no style change is missed. |
| `update(&Document, time_ms)` | One rendering update at `time_ms` milliseconds: update animations and send events, then resolve the document's style. |
| `advance(&Document, delta_ms) -> f64` | One rendering update `delta_ms` after the last one (the first call starts the clock at 0); returns the new time. |
| `needs_update(&Document) -> bool` | Whether some animation is running or pending, or has events to send. |
| `timeline_current_time(&Document) -> Option<f64>` | `document.timeline.currentTime`. |
| `animations(&Document)`, `element_animations(&Node) -> Vec<Animation>` | `document.getAnimations()` and `element.getAnimations()`. |
| `animate(&Node, &[Keyframe], &AnimateOptions) -> Result<Animation, AnimationError>`, `new_animation(...)` | `element.animate(keyframes, options)`: makes the animation and plays it; `new_animation` leaves it idle. `Keyframe::at(offset)` or `Keyframe::new()`, then `.property(name, value)` and `.easing(..)`; property names are the CSS ones or the web's camelCase. `AnimateOptions` holds `timing: Timing` (delay, end delay, fill, iteration start, iterations, duration, direction, easing), `id`, `composite` and `pseudo_element`. |
| `Animation` | `kind()` (`AnimationKind::Css(name)`, `Transition(property)` or `Script(id)`), `target()`, `play_state()`, `pending()`, `current_time()`, `start_time()`, `playback_rate()`, `play()`, `pause()`, `cancel()`, `finish()`, `set_current_time(ms)`, and for the Web Animations API: `id()`, `set_id()`, `effect_timing()`, `computed_timing()`, `update_timing(&Timing)`, `keyframes()`, `set_keyframes(..)`, `set_playback_rate(r)`, `update_playback_rate(r)`, `reverse()`, `set_start_time(ms)`, `replace_state()`, `persist()`, `commit_styles()`. |
| `AnimationError` | A refused argument or state: `name()` is the web's error name (`TypeError`, `InvalidStateError`, `NotSupportedError`...). |
| `EventRecorder::new(&Document)`, `take() -> Vec<AnimationEvent>` | Records the CSS animation and transition events dispatched to a document: type, target, animation name or property, elapsed time, pseudo-element. |

Playback changes are pending until the animation is ready, as on the web: `reverse()` or `update_playback_rate()` takes effect at the next update, and `play()` and `pause()` as well. An animation that becomes pending is ready at an update. One that an update's style change creates starts at that update's time and runs from the next update on; one you play or pause between updates is ready at the next update, with that update's time.

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`domtree`](../domtree/README.md), [`cssstyle`](../cssstyle/README.md), [`cssparse`](../cssparse/README.md), [`svgdom`](../svgdom/README.md) (the animation data headers), [`resload`](../support/resload/README.md), [`fontcore`](../support/fontcore/README.md), [`markdom`](../markdom/README.md) (its test build only) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of the crates above. |

## Inside: the C++ it compiles

37 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `animation/` | 33 | Timelines and their controllers (`DocumentTimeline`, `ScrollTimeline`, `ViewTimeline`, `AnimationTimelinesController`, `StyleOriginatedTimelinesController`), animations and effects (`WebAnimation`, `CSSAnimation`, `CSSTransition`, `KeyframeEffect`, `KeyframeEffectStack`, `BlendingKeyframes`), the animation events, `StyleAnimationCoordinator` (which keeps each element's CSS animations and transitions in step with its style), the DOM side (`DocumentAnimationExtension`, which implements the DOM's animation layer), and `AnimationRenderServices` (what the runtime asks the render tree) |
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

Tests: [tests/web_animations.rs](tests/web_animations.rs) runs the real engine code on parsed documents: an animation made by the host on the document's time, `advance`, keyframe offsets, easing and property names, the arguments the web refuses, effect timing read and updated, keyframes read and replaced, playback rate, reverse and start time, replacement and `persist`, `commitStyles`, the implicit keyframe of a CSS animation, a custom property registered while it animates, a transition started by an edit the host makes, an animation on a pseudo-element, `@starting-style` transitions, and the cascade after animations. [tests/animations.rs](tests/animations.rs) parses HTML with style sheets and steps the time to fixed points: a CSS animation's interpolated opacity, length and colour, and its `animationstart` and `animationend` events; the state of a CSS animation's `Animation` object through pausing, seeking and playing again; and a CSS transition started by a class change, halfway and at its end, with its events. The example above runs as a documentation test.

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
