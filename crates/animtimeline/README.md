# animtimeline

**CSS animations, CSS transitions and the Web Animations objects behind them, stepped by a clock your program holds.**

[![Pipeline 2 of 4 · Style](https://img.shields.io/badge/pipeline-2_of_4_%C2%B7_Style-B6DE39?labelColor=181B17)](../../README.md)
[![Status: works with and without layout](https://img.shields.io/badge/status-works_with_and_without_layout-536F0A?labelColor=181B17)](#what-it-does)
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
| | When the next update is needed (`next_update`): for the next frame, at a time you can sleep until, or not before something changes |
| Keyframes and timing as Rust values (`animate`, `new_animation`) | An `Animation` on that element: the Web Animations API of `element.animate()` without a script engine, its effect timing and keyframes (read and replaced), playback control and `commitStyles()` |
| Scroll positions and boxes, when your program does the layout (`set_scroll_container`, `set_box`); for a document that [`boxlayout`](../boxlayout/README.md) laid out, the crate asks that layout | Scroll and view timelines that move with them, and transforms in percent |

## What it does

All of this is tested on its own, with nothing but a parsed document, and what needs geometry on a document with a layout too:

- CSS animations: interpolated opacity, lengths and colours, with the `animationstart` and `animationend` events.
- The `Animation` object of a CSS animation: play state, pausing, seeking and playing again.
- CSS transitions started by a style change, halfway and at their end, with `transitionrun`, `transitionstart` and `transitionend`, including transitions from `@starting-style` rules for an element that has no earlier style. A starting style inherits what the transitions of the element's ancestors lead to, not what they show now.
- One style change event for the whole document: the first style you read after a change starts the animations and transitions of every element at the same moment, as in a browser, with those of `::before`, `::after`, `::marker`, `::first-line`, `::first-letter` and `::backdrop`. (By the specification, `transition` does not apply to `::first-line` and `::first-letter`, only `animation` does, and neither applies to `::selection` and the other highlights. `animate()` works on all of them.) SVG elements take part wherever they are. While no style of the document names a transition, an animation or a timeline there is nothing to start, and reading a style resolves only that element and its ancestors. To know that, the crate searches the style sheets and the inline styles for such a name at the first read after each change, until it finds one; that search takes longer the larger the document is. One order differs from a browser: if a value changes, you read only another element, and the document's first `transition` arrives together with a second value, the transition starts from the value of the last `update` ([KI-140](../../docs/KNOWN-ISSUES.md)).
- The cascade after animations: an `!important` declaration wins over an animation, and a value that depends on an animated one (`em` lengths on an animated `font-size`) follows it.
- Animations made by your program: `animate(element, keyframes, options)` and `new_animation` (the same, left idle), with offsets, easing, composite, `id` and a pseudo-element target; `Animation` reads and updates its effect timing (`getTiming`, `getComputedTiming`, `updateTiming`), reads and replaces its keyframes (`getKeyframes`, `setKeyframes`), sets the playback rate and start time, reverses, and reports and sets its replace state (`persist`) and `commitStyles()`. Arguments that the web refuses fail with the web's error name (`TypeError`, `InvalidStateError`...). The checks that the web's bindings make are made here too: a `delay`, `endDelay` or `iterationStart` that is NaN or infinite, an easing that is not a CSS `<easing-function>` (no `inherit`, no `var()`, a `cubic-bezier()` with x outside 0 to 1, `steps()` with a count that is not a whole number of 1 or more), and keyframe offsets that are out of range or go back, are a `TypeError`.
- Timelines: the document's, document timelines with another origin, scroll timelines and view timelines (`Timeline`), for your own animations and for `animation-timeline` in a style sheet, with the range of the timeline that an animation takes (`animation-range`, `range_start`, `range_end`). They follow the scroll positions and boxes you give with `set_scroll_container` and `set_box`. For a document that a `TreeLayout` of `boxlayout` laid out they need nothing from you: the crate asks for the boxes of the last layout, those of `::before` and `::after` too. Lay the document out again after a change and before `update`, so that they are those of the page as it is. A box of such a layout that scrolls (`Element.scrollTop` and the like) moves its timelines; what you say with `set_scroll_container` goes before that. The viewport does not scroll by itself, so it stays at its start until you say how far it is scrolled.
- Transforms with percentages between lists of different functions, which are blended as matrices and need the size of the box: the one you give with `set_box`, or that of the layout.
- `advance(document, ms)`: the host's clock in steps. `next_update(document)`: how long it can stand still.
- The web's own form of these calls, in a [`margen`](../margen/README.md) `Window` with the `Animations` engine: `element.animate()`, `getAnimations()`, `Animation`, `KeyframeEffect`, the timelines and the events, from Rust, C, C++, Python and Bun. This crate compiles the C interface of it, [webapi/margen/web_animations.h](webapi/margen/web_animations.h).
- Checked against the web-platform-tests, in the engine's own test run rather than in this crate: the "Animations and transitions" area of the [WPT subset](../../tests/wpt/README.md) runs the tests of `css/css-animations`, `css/css-transitions` and `web-animations`; the README has [how many pass](../../README.md#web-platform-tests-results). The pages that use a script run too, in a `Window` under Bun.

What it leaves to others, by decision:

- **Painting and compositing.** Every animation is applied to the style. Moving a layer on a compositor thread belongs to the crates that paint ([decision](../../docs/DECISIONS.md)).
- **Scrolling.** The crate reads how far something is scrolled and moves nothing. For a box with `position: sticky`, `set_box` takes the place it has without sticking; one that a layout placed counts where it is stuck ([STUBS](../../docs/STUBS.md)).
- **The frame rate.** Your program decides how often it draws; `next_update` only says what is needed.
- **Newer drafts.** Where a specification changed after WebKit 2.54.3, the crate does what that version does. [The list](../../docs/plans/animtimeline-complete.md) has every case.

## Rust API

Everything is exported by [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `ANIMATION_LAYER` | Registers the animation layer with the DOM. Ensure it before a document's style is first read (before parsing), so that no style change is missed. |
| `update(&Document, time_ms)` | One rendering update at `time_ms` milliseconds: update animations and send events, then resolve the document's style. |
| `advance(&Document, delta_ms) -> f64` | One rendering update `delta_ms` after the last one (the first call starts the clock at 0); returns the new time. |
| `next_update(&Document) -> NextUpdate` | When the next `update` is needed: `NextFrame`, `At(ms)` (an animation waits for its delay or its next step) or `Never` (only a change can make one necessary). |
| `needs_update(&Document) -> bool` | Whether some animation is running or pending, or has events to send. |
| `timeline_current_time(&Document) -> Option<f64>` | `document.timeline.currentTime`. |
| `animations(&Document)`, `element_animations(&Node) -> Vec<Animation>` | `document.getAnimations()` and `element.getAnimations()`. |
| `animate(&Node, &[Keyframe], &AnimateOptions) -> Result<Animation, AnimationError>`, `new_animation(...)` | `element.animate(keyframes, options)`: makes the animation and plays it; `new_animation` leaves it idle. `Keyframe::at(offset)` or `Keyframe::new()`, then `.property(name, value)` and `.easing(..)`; property names are the CSS ones or the web's camelCase. `AnimateOptions` holds `timing: Timing` (delay, end delay, fill, iteration start, iterations, duration, direction, easing), `id`, `composite`, `pseudo_element`, `timeline` (`OnTimeline::Document`, `Nothing` or `Of(timeline)`), `range_start` and `range_end` (CSS text). |
| `Animation` | `kind()` (`AnimationKind::Css(name)`, `Transition(property)` or `Script(id)`), `target()`, `play_state()`, `pending()`, `current_time()`, `start_time()`, `playback_rate()`, `play()`, `pause()`, `cancel()`, `finish()`, `set_current_time(ms)`, and for the Web Animations API: `id()`, `set_id()`, `effect_timing()`, `computed_timing()`, `update_timing(&Timing)`, `keyframes()`, `set_keyframes(..)`, `set_playback_rate(r)`, `update_playback_rate(r)`, `reverse()`, `set_start_time(ms)`, `replace_state()`, `persist()`, `commit_styles()`, `timeline()`, `set_timeline(..)`, `range_start()`, `set_range_start(css)`, `range_end()`, `set_range_end(css)`, `overall_progress()`. `position()`, `start_position()` and their setters are the times with their unit, for an animation on a scroll or view timeline. |
| `Timeline` | `Timeline::document(&doc)`, `with_origin(&doc, ms)`, `scroll(&source, axis)` and `view(&subject, axis, inset)`; `kind()`, `current_time()` (`TimelineTime::Millis` or `Percent`), `axis()`, `source()`, `subject()`, `offsets()`. |
| `set_scroll_container(&Node, Option<ScrollContainer>)`, `set_box(&Node, Option<ElementBox>)` | How far an element (or the document) is scrolled, and where the box of an element is, for a program that does that itself. `None` takes it back. |
| `AnimationError` | A refused argument or state: `name()` is the web's error name (`TypeError`, `InvalidStateError`, `NotSupportedError`...). |
| `EventRecorder::new(&Document)`, `take() -> Vec<AnimationEvent>` | Records the CSS animation and transition events dispatched to a document: type, target, animation name or property, elapsed time, pseudo-element. |

Playback changes are pending until the animation is ready, as on the web: `reverse()` or `update_playback_rate()` takes effect at the next update, and `play()` and `pause()` as well. An animation that becomes pending is ready at an update. One that an update's style change creates starts at that update's time and runs from the next update on; one you play or pause between updates is ready at the next update, with that update's time.

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`domtree`](../domtree/README.md), [`cssstyle`](../cssstyle/README.md), [`cssparse`](../cssparse/README.md), [`svgdom`](../svgdom/README.md) (the animation data headers), [`resload`](../support/resload/README.md), [`fontcore`](../support/fontcore/README.md), [`markdom`](../markdom/README.md), [`boxlayout`](../boxlayout/README.md) and [`textshape`](../support/textshape/README.md) (its test build only) |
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

Tests: [tests/laid_out.rs](tests/laid_out.rs) has documents with a layout: their style change events, transforms in percent, and scroll and view timelines. [tests/style_change_events.rs](tests/style_change_events.rs) has the style change event of the whole document, the pseudo-elements, starting styles and SVG elements. [tests/timelines.rs](tests/timelines.rs) has the timelines, the ranges, the geometry a program gives, the refused arguments and `next_update`. [tests/effects.rs](tests/effects.rs) moves and copies effects. [tests/web_animations.rs](tests/web_animations.rs) runs the real engine code on parsed documents: an animation made by the host on the document's time, `advance`, keyframe offsets, easing and property names, the arguments the web refuses, effect timing read and updated, keyframes read and replaced, playback rate, reverse and start time, replacement and `persist`, `commitStyles`, the implicit keyframe of a CSS animation, a custom property registered while it animates, a transition started by an edit the host makes, an animation on a pseudo-element, `@starting-style` transitions, and the cascade after animations. [tests/animations.rs](tests/animations.rs) parses HTML with style sheets and steps the time to fixed points: a CSS animation's interpolated opacity, length and colour, and its `animationstart` and `animationend` events; the state of a CSS animation's `Animation` object through pausing, seeking and playing again; and a CSS transition started by a class change, halfway and at its end, with its events. The example above runs as a documentation test.

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
