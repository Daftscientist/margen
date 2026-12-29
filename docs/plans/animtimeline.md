# Plan: `animtimeline`

> Written on 2026-12-17 from the tree after the crates became the source (#71) and after the style preparation (#80); file names and line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. The crate exists since 2026-12-18 (see the status below). This plan recorded what was cut already, what is left, and how to create the crate once `cssstyle` exists.

## Status 2026-12-18: first part built

The crate exists (`crates/animtimeline`) and passes its tests on its own (`margen-build animtimeline`: 3 tests in `tests/animations.rs` and a doctest). What was done, against the sections below ([DECISIONS.md](../DECISIONS.md), "The animtimeline crate runs animations on host time"):

- **The runtime files moved** (`git mv`): all of `animation/` (32 `.cpp`, 46 `.h`, 34 `.idl`), the compositor group from `platform/animation/` (`AcceleratedEffect`, `AcceleratedEffectStack`, `AcceleratedEffectValues`, `AcceleratedTimeline`, `TimelineIdentifier.h`, `ProgressResolutionData.h`) with three `.idl` files, and `StyleAnimationCoordinator` from `stylecompose/` (it is the runtime's bookkeeping of style-originated animations; it lost the `StyleCompose` namespace). The compositor group is owned here ("Compositor files" below: moved, not removed); with threaded animations off in this port it compiles to little.
- **Link 3 is cut.** The render tree, the frame view and the page are reached through `AnimationRenderServices` (in the crate), whose defaults answer as for an element without a box; `rendering/RenderAnimationServices.cpp` in `webkit/` implements it with the renderer code that was in the runtime, and the composition root registers it. `StyleUsedValueExtractor` is replaced by `ComputedStyleSerializer` (in `cssstyle`) through `serializeComputedValue`, which is what the extractor does for an element without a renderer. The code that reaches the page or layers for threaded animations is inside `ENABLE(THREADED_ANIMATIONS)`, which this port does not build.
- **Link 5 is cut for the clock.** A document without a window takes its time from the host (`AnimationTimelinesController::updateAnimationsAndSendEventsFromHost`); no timer runs for it and nothing reads the wall clock (`DocumentTimeline::removeReplacedAnimations` and `CSSTransition`'s ordering used `MonotonicTime::now()`). The `Settings` reads remain: `domtree` documents have their own settings object, so they are not an upward edge; making them crate options is left.
- **Without a render tree**, `cssstyle`'s renderer-free driver hands each resolved style to the animation layer (`DOMAnimationLayer::animateRendererFreeStyle`), which runs the style change event the composer's tree resolver runs.
- **Link 4** (upper crates calling the runtime directly) is unchanged: those callers are in `webkit/` above the crate and call down, which is allowed.

Not done yet, from "Tests to add": implicit keyframes, custom property registration during an animation, and the test without the crate. Scope left out of the first part is in [STUBS.md](../STUBS.md) ("animtimeline").

## Status 2026-12-21: animations made by the host, `@starting-style`, the cascade after animations

Done on top of the first part ([DECISIONS.md](../DECISIONS.md), "animtimeline: animations made by the host, and the style change event of the composer"; limits in [STUBS.md](../STUBS.md), "animtimeline (2026-12-21)"):

- **The Web Animations API for a host without a script engine.** `animate()`, `new_animation()` and the `Animation` methods for effect timing, keyframes, playback rate, start time, `reverse()`, the replace state, `persist()` and `commitStyles()` (`src/web_animations.rs`, `shim/animtimeline_ffi.cpp`, `KeyframeEffect::setKeyframesFromHost`). 13 tests in `tests/web_animations.rs` run the real engine code.
- **`advance(document, ms)`**, the step `Window.advance(ms)` is to call.
- **The renderer-free style change event** now makes the starting style (`@starting-style` transitions) and applies the cascade after animations, as `Style::TreeResolver::createAnimatedElementUpdate` does.

Left, and who has it: ~~a `Window` crate that calls `advance`~~ (done on 2026-12-24, below), and the engine's `Page`; a pseudo-element computed-value API in `cssstyle`, which animations on pseudo-elements need to be read without resolving on demand; the match result passed through `DOMAnimationLayer` (it saves the second resolution this crate makes); scroll and view timelines and compositing, which wait for `rendertree`.

## Status 2026-12-22: the animation tests of the web-platform-tests run in the engine job

The "Animations and transitions" area of the WPT subset (`css/css-animations`, `css/css-transitions`, `web-animations`; [tests/wpt/README.md](../../tests/wpt/README.md)) runs in the engine job on every pull request, 2,452 of its 2,710 tests passing on 2026-12-22, with every test in `tests/wpt/baseline.tsv`. Its clock is not `advance`: the cases set each animation's `currentTime`, as the tests do, because `advance` refuses a document that has a window and an engine page has one ([DECISIONS.md](../DECISIONS.md), "the WPT runner sets the current time"). What the area leaves out and why it fails is in [STUBS.md](../STUBS.md) ("animtimeline", 2026-12-22).

## Status 2026-12-24: the `Window` runs animations

`Animations` is an engine in a window's list, and `Window::advance(ms)` steps its clock ([DECISIONS.md](../DECISIONS.md), "the Window runs Animations"; limits in [STUBS.md](../STUBS.md#the-animations-engine-on-the-window-2026-12-24)):

- **The web's own API.** This crate compiles the `web_animations` group of the C interface (`webapi/margen/web_animations.h`), and Rust, C, C++, Python and Bun use it. What WebKit does in its script bindings, such as taking a keyframes argument apart, is in `AnimationsForHosts.cpp`.
- **`advance` first applies what the program did**, at the time it still is, and then takes the step. Geometry follows an animated size.
- **Corrected on the way, all in the path without a render tree:** elements below a hidden one (their animations end), an animation on a timeline that does not exist, keyframes with a shorthand or without offsets, and effects that read an older style of their element.
- **The script tests of the web-platform-tests run on it.** What still fails is sorted into groups in [gaps/script-animations.md](gaps/script-animations.md).

## Status 2026-12-29: a `Window` with a layout is what is left

Every limit but one (geometry in a `Window`, which waits for `window-treelayout`) has a result: fixed, left out by a decision, or another owner, one line each in [animtimeline-complete.md](animtimeline-complete.md). New in the crate: the style change event of the whole document, timelines, ranges, `next_update`, and the geometry that a layout or the program gives.

## Purpose

`animtimeline` is the running part of animation: CSS animations, CSS transitions and the Web Animations API (`Animation`, `KeyframeEffect`, `DocumentTimeline`, `ScrollTimeline`, `ViewTimeline`, `getAnimations()`). It decides which animations exist for each element, how far along each one is at a given time, which value each animated property has at that moment, and which animation events fire.

It is **optional**. A program that renders still pages leaves it out; the document then behaves as if nothing is animating, because the DOM talks to animation only through an interface (`DOMAnimationLayer`, in `domtree`) whose default implementation does nothing.

What it is not:

- Parsing `@keyframes`, `animation-*` and `transition-*` is in `cssparse`.
- Turning a `@keyframes` rule into resolved keyframe styles (`Style::ResolvedKeyframes`) and the maths of blending one value into another (`Style::Interpolation`, `KeyframeInterpolation`) are in `cssstyle`. A still page needs neither, but they are style computations and need nothing from the runtime.
- Driving style updates when animations tick (the "update style, apply animated values" loop) is in `stylecompose`, which calls into this crate.

## What it takes and gives

| Takes | Gives |
|---|---|
| The document and its elements (`domtree`), which call the crate through `DOMAnimationLayer` | The animation objects of each document and element, and the Web Animations API on them (generated from the `.idl` files in `animation/`) |
| Computed style with its `animation-*` and `transition-*` lists, and resolved keyframes, from `cssstyle` | Animated values: each running keyframe effect writes its current values into a computed style (`KeyframeEffect::apply`) |
| Value interpolation (`Style::Interpolation`) from `cssstyle` | Animation and transition events (`animationstart`, `transitionend`, playback events) dispatched on DOM nodes |
| The current time and "run animations now", from the host through `pagerun` | When the next animation frame is needed, so the host knows when to call again |
| For scroll and view timelines: scroll offsets and box sizes, from `rendertree` (through an interface; see link 3) | |

## Depends on

- `margen-wtf`
- `cssparse`
- `domtree`
- `svgdom` (it holds `animation/WebAnimationTime.h` and `animation/WebAnimationTypes.h`)
- `cssstyle` (does not exist yet)
- `margen-build` (build dependency)

Not `rendertree`: it sits above `animtimeline` (see [DECISIONS.md](../DECISIONS.md), 2026-12-16 "animation, scrolling and the shared base"). What the runtime needs from the box tree comes through an interface; that is the largest remaining cut (link 3).

## Where its code comes from

`webkit/Source/WebCore/animation/` has 31 `.cpp`, 47 `.h` and 34 `.idl` files. Three kinds:

**Keyframe and time data, used by style and not part of the runtime.** Style code needs these and none of them needs the runtime any more:

| File | Where it is | Why style needs it |
|---|---|---|
| `animation/WebAnimationTime.h`, `animation/WebAnimationTypes.h` | `crates/svgdom/native` | The time type, and `AnimatableCSSProperty`, `CSSPropertiesBitSet` and `AnimationImpact`, used by `PropertyCascade.h`, `StyleInterpolation.h`, `Styleable.h` and the style builder |
| `platform/animation/AnimationDataTypes.h` | `crates/svgdom/native` | The plain data types that `WebAnimationTypes.h` re-exports |
| `style/StyleResolvedKeyframes.{h,cpp}` | `webkit/`, for `cssstyle` | The keyframe container that `Style::Resolver::keyframeStylesForAnimation` fills from a `@keyframes` rule |
| `platform/animation/KeyframeInterpolation.{h,cpp}`, `AnimationMalloc.{h,cpp}`, `CompositeOperationParsing.h` | `webkit/`, for `cssstyle` | The interpolation step, the allocator of the interpolation wrappers, parsing of `composite` |
| `animation/WebAnimationTime.cpp`, `animation/WebAnimationTimePrecision.h` | `webkit/`, for `cssstyle` | The implementation of the time type, and the precision of time values (see "Cuts done") |

`WebAnimationTime.cpp` is style-side code that happens to sit in `animation/`. A file's directory does not decide its owner. It can move to `platform/animation/`, next to `KeyframeInterpolation.cpp`, which includes its header, when `cssstyle` is created.

**The runtime, owned by `animtimeline`**: every other file in `animation/` (30 `.cpp`, 46 `.h`, all 34 `.idl`). The main pieces:

- Timelines and their controller: `AnimationTimeline`, `DocumentTimeline`, `ScrollTimeline`, `ViewTimeline`, `AnimationTimelinesController`, `StyleOriginatedTimelinesController`, `FrameRateAligner`.
- Animations and effects: `WebAnimation`, `CSSAnimation`, `CSSTransition`, `StyleOriginatedAnimation`, `AnimationEffect`, `KeyframeEffect`, `KeyframeEffectStack`, and the timing types (`EffectTiming`, `AnimationEffectTiming`, `TimelineRangeValue`, ...). `BlendingKeyframes` is the runtime's own subclass of `Style::ResolvedKeyframes`: it adds filling in implicit keyframes from a `KeyframeEffect`.
- Events: `AnimationEventBase`, `AnimationPlaybackEvent`, `CSSAnimationEvent`, `CSSTransitionEvent`, `StyleOriginatedAnimationEvent`.
- The DOM side: `DocumentAnimationExtension` (it implements `DOMAnimationLayer` through `DocumentAnimationLayer` and holds per-document and per-element animation state), `ElementAnimationRareData`, `ElementAnimationAccessors`.
- Accelerated (compositor) effects: `AcceleratedEffectStackUpdater` and `AcceleratedTimelinesUpdater`. Together with `platform/animation/AcceleratedEffect*.cpp` and `AcceleratedTimeline.cpp`, which include runtime headers, these need an owner decision; they only matter with a compositor (see "Compositor files").

The composition root that installs the layer (`registerAnimationLayer()`, called from `registerEngineDOMLayers()` in `page/EngineDOMLayers.cpp`) stays outside the crate. `webkit/Source/Margen/g3_an_plumbing.cpp` and `g4_p9_plumbing.cpp` are existing end-to-end checks of the layer and good sources for the crate's tests.

## Cuts done

The data side (the first table above) is done. Two changes made it so:

1. **The style preparation (#80).** `Style::ResolvedKeyframes` took the keyframe container out of `animation/BlendingKeyframes`, whose implicit-keyframe step now hands the style class plain values instead of a `KeyframeEffect`. The data types, `KeyframeInterpolation`, `AnimationMalloc` and `CompositeOperationParsing` moved out of `animation/`. Custom property registration no longer walks the animation runtime: it calls `DOMAnimationLayer::customPropertyRegistrationDidChange()`, which `DocumentAnimationLayer` implements and the null layer ignores. The dead `ViewTimeline.h` include in `StyleBuilderCustom.h` is gone.
2. **This package.** `WebAnimationTime.cpp` included `WebAnimationUtilities.h`, a runtime header, only for `secondsToWebAnimationsAPITime()` and `timeEpsilon`. Both moved, unchanged, to the new header `animation/WebAnimationTimePrecision.h`, which includes nothing but `<cmath>` and `<wtf/Seconds.h>`. `WebAnimationUtilities.h` includes it, so runtime users are unaffected, and `WebAnimationTime.cpp` now builds without any runtime header.

**Evidence** (remote syntax checker, `scripts/margen-vendor` on Depot, 2026-12-17, on the tree rebased onto main at #88):

- Integrated tree: every `animation/` and `platform/animation/` translation unit and the unified bundles that contain them: 69 checked, 0 failed.
- With animation disabled: the 46 runtime headers of `animation/` were deleted (kept: `WebAnimationTime.h` and `WebAnimationTypes.h` from `svgdom`, and `WebAnimationTimePrecision.h`). Then every translation unit of `style/`, `css/`, `dom/`, `svg/` and `platform/animation/`, plus `WebAnimationTime.cpp` and the five generated sources of `cssstyle` (`StyleBuilderGenerated`, `StyleChangedAnimatablePropertiesGenerated`, `StyleComputedStyleProperties`, `StyleExtractorGenerated`, `StyleInterpolationWrapperMap`) was checked: 1260 checked, 0 failed. Five more files fail with or without animation; they are listed in `scripts/native/syntax-baseline.txt` (they lack includes that their unified bundle supplies) and are for `cssstyle` to fix. The same check with `WebAnimationTime.cpp` as it was on main fails on that file (`WebAnimationUtilities.h` not found); that is the cut above.
- An include scan of everything outside the runtime (all of `webkit/Source/WebCore`, `webkit/Source/Margen` and every crate's `native/`): no file in `style/`, `css/`, `dom/`, `svg/`, `html/` or any crate includes a runtime header. What still includes one is listed under link 4.

## Remaining links

Links 1 and 2 of the first version of this plan (custom property registration, the dead `ViewTimeline.h` include) were cut by the style preparation and are gone. Three remain, plus the compositor files.

### 3. The runtime reaches the box tree, the page and the style composer (animtimeline to rendertree, page and stylecompose)

**Evidence.** Included from the runtime, by file:

- `rendering/`: `AcceleratedEffectStackUpdater.cpp`, `AnimationTimelinesController.cpp`, `DocumentAnimationExtension.cpp`, `DocumentTimeline.cpp`, `KeyframeEffect.cpp`, `ScrollTimeline.cpp`, `ViewTimeline.cpp` and `WebAnimation.cpp`: renderers, layers, scrollable areas, `LocalFrameViewBase`, and `StyleableRenderAdapter`, which wraps an element with its renderer. `ScrollTimeline.cpp` and `ViewTimeline.cpp` read scroll offsets, scroll ranges and box geometry.
- `stylecompose/`: `AnimationTimeline.cpp`, `CSSTransition.cpp`, `DocumentAnimationExtension.cpp`, `StyleOriginatedAnimation.cpp` and `WebAnimation.cpp` call `StyleAnimationCoordinator`. `KeyframeEffect.cpp` (:72, :351, :472) and `WebAnimation.cpp` (:54, :1768, :1822, :1829) use `StyleUsedValueExtractor` to serialize a property of a given computed style.
- `page/`: `AcceleratedEffectStackUpdater.cpp` includes `DocumentPage.h`; `DocumentTimeline.cpp` uses `Performance` to convert the time origin.
- `Settings` is read in `AnimationTimelinesController.cpp`, `DocumentTimeline.cpp`, `ScrollTimeline.cpp`, `KeyframeEffect.cpp` and `KeyframeEffectStack.cpp`.
- `AnimationTimelinesController.h` includes `GraphicsLayer.h` (a compositor layer type).

**Cut.**

- *Box tree.* What the runtime asks the box tree is narrow: the renderer of an animation target (whether it is composited, and its box size for transform-based effects), the scroll offsets and scroll range of a scroll container (scroll and view timelines), and whether a layer runs an accelerated effect. Declare that as an interface in `animtimeline` (an "animation target geometry" interface), implemented by `rendertree` and installed by the composition root, with a null implementation that reports "no box". Scroll and view timelines then stay inactive, as they do for an element without a box today.
- *Style composer.* The `StyleAnimationCoordinator` calls are the cut called "animation orchestration has a cycle with animation/ and rendering/" in [stylecompose.md](stylecompose.md): list management moves into `DocumentAnimationExtension`, and the read-only accelerated queries go behind the layer. The `StyleUsedValueExtractor` calls need a new operation on `DOMStyleLayer` (in `domtree`): serialize a property, or a custom property, of a *given* computed style for an element. The operations that interface has today read the element's own style and do not fit.
- *Page.* `DocumentPage.h` is replaced by the geometry interface above; the time origin comes from the host (link 5).
- *Settings.* The reads are feature switches and become crate options passed when the layer is installed (link 5).

### 4. Upper crates call the runtime directly (rendertree, stylecompose, pagerun, paintcompose, axtree to animtimeline)

**Evidence.** These include runtime headers and have to keep working without `animtimeline`:

- `rendering/`: `RenderLayerBacking.cpp` (`KeyframeEffectStack`, `KeyframeEffect`, `BlendingKeyframes`), `RenderLayerCompositor.cpp` and `updating/ElementRendererFactory+Element.cpp` and `updating/RenderTreeBuilderGeneratedContent.cpp` (`KeyframeEffectStack`), `RenderViewTransition.cpp` (`WebAnimation::PlayState`, `DocumentTimeline`), `StyleableRenderAdapter.cpp`.
- `stylecompose/`: `StyleAnimationCoordinator`, `StyleTreeResolver`, `DocumentUpdateDriver`, `RenderTreeUpdaterGeneratedContent`, `StyleUsedValueExtractor`.
- `page/`: `DocumentPageRuntime.cpp`, `Page.cpp`, `Page.h` (`AcceleratedTimelinesUpdater`), `LocalFrame.cpp`, `PageColorSampler.cpp`; and `WebCoreDOMAndRenderingPrefix.h`.
- `paint/compose/IntegratedCompositing.cpp` and `paint/g5/a2/RenderElementPaint.cpp` (`BlendingKeyframes`).
- `accessibility/isolatedtree/AXIsolatedObject.cpp` (`WebAnimation`).
- `webkit/Source/Margen/`: `Engine.cpp`, `g1_plumbing.cpp`, `g3_an_plumbing.cpp`, `g4_p9_plumbing.cpp`. These become the crate's tests or stay with the composition root.

**Cut.** Calls from crates above `animtimeline` point down and are allowed, but each of those crates must still work when `animtimeline` is left out. So they reach it through the layer registry rather than by including runtime headers: extend `DOMAnimationLayer` (or add a style-level animation layer next to it) with the queries they make: has an effect stack, is running an accelerated transform, play state for view transitions, "service animations now". Each caller is moved when its crate is created; until then they keep compiling against `webkit/`.

### 5. The clock and the page settings

**Evidence.** `DocumentTimeline.cpp:320` reads `MonotonicTime::now()`; `DocumentTimeline.cpp:170` asks the document host to schedule a rendering update; the `Settings` reads are listed under link 3.

**Cut.** Time comes from the host ([ARCHITECTURE.md](../ARCHITECTURE.md), "Hosts"): the timeline reads the time the host last supplied, never the system clock, so a headless host can advance it step by step. The `Settings` reads become crate options.

### Compositor files (owner decision)

`AcceleratedEffect`, `AcceleratedEffectStack`, `AcceleratedEffectValues` and `AcceleratedTimeline` (in `platform/animation/`) and the two updaters in `animation/` exist to hand animations to a compositor thread. `platform/animation/AcceleratedEffect.cpp` includes six runtime headers (`KeyframeEffect.h`, `WebAnimation.h`, `AnimationEffect.h`, `AnimationTimeline.h`, `BlendingKeyframes.h`, `StyleOriginatedAnimation.h`), so it reaches up from `platform/` into `animation/`; `AcceleratedEffect.h` includes `AnimationEffectTiming.h`. No crate uses a compositor yet. The choice is between moving the group into `animtimeline` (the plain data types in `platform/animation/values/` can stay below) and removing it; see Risks. It does not block the crate, because those files can be left out of its source list until then.

## Ready to start

Everything that can be cut before `cssstyle` exists is cut (the data side). Creating the crate waits for `cssstyle`.

### Waits for

- The `cssstyle` crate, which owns the data files listed above.
- Link 3, so that the crate links without the box tree, the page and the style composer.

## First task (once `cssstyle` exists)

1. Cut link 3: add the target-geometry interface, route the runtime files through it, add the computed-style serialization operation to `DOMStyleLayer`, and give `rendertree` (or, until it has renderers, the composition root) the implementation.
2. Create `crates/animtimeline`: `Cargo.toml` depending on `margen-wtf`, `cssparse`, `domtree`, `svgdom` and `cssstyle`; `build.rs` through `margen-build`; `git mv` the runtime files listed above into `crates/animtimeline/native/` keeping their `Source/...` paths, list their `.cpp` files in `sources.txt` and their public headers in `forwarding.tsv`; reach lower headers through the include roots the lower crates export.
3. A small Rust API: install the animation layer into a document context, advance time, read the animated value of a property, list a document's animations.
4. Then links 4 and 5, one upper crate at a time, as those crates are created.

## Tests to add

All tests call the real C++:

- A `@keyframes` animation on an element: after advancing time by half its duration, the computed value of the animated property is halfway (linear timing).
- A transition: changing a transitioned property starts a `CSSTransition`; `transitionrun`, `transitionstart` and `transitionend` fire in that order as time advances.
- Implicit keyframes: a `@keyframes` rule with only a `to` keyframe takes its start value from the element's style (exercises `BlendingKeyframes::fillImplicitKeyframes` for CSS animations, including a non-default `animation-timing-function`).
- Pausing and seeking through the Web Animations API (`pause()`, `currentTime`), the same mechanism `seekAnimations` uses in [DECISIONS.md](../DECISIONS.md).
- Custom property registration: registering a custom property with `@property` while an animation of it runs recomputes the keyframes (exercises `customPropertyRegistrationDidChange`).
- Without the crate: a document with an animation still lays out with the unanimated style, and `getAnimations()` is empty (the null layer). This test lives in `cssstyle` or `stylecompose`.

`webkit/Source/Margen/g3_an_plumbing.cpp` already checks most of the layer's behaviour and can be ported.

## Files outside the crate that should change

This package owns only `animation/` and this plan, so these are left to others:

- `docs/plans/README.md`: add a row for `animtimeline` between `cssstyle` and `rendertree`. `README.md`, `docs/ROADMAP.md` and `docs/ARCHITECTURE.md` still say that `animtimeline` has no plan; they should drop it from their "not yet" lists.
- `docs/plans/cssstyle.md` says `WebAnimationTime` can move to `platform/animation/` once this preparation has merged. With it, the move of `WebAnimationTime.cpp` is a file move for `cssstyle` (`git mv`, and its line in the source list).
- Links 3 and 4 touch `domtree` (`DOMAnimationLayer.h`, `DOMStyleLayer.h` and their null layers), `stylecompose/`, `rendering/` and `page/`.

## Risks

- **Other packages edit the same files.** `cssstyle` and `stylecompose` work touches `StyleResolver.cpp`, `StyleCustomPropertyRegistry.cpp`, `DOMAnimationLayer.h` and the `StyleAnimationCoordinator` callers. Each change here is small and stated above so merges can be reconciled.
- **Accelerated effects.** The compositor path (`AcceleratedEffect*`, `GraphicsLayerAnimation`) has no owner and only matters with a compositor. If no crate wants it, it is better removed (and listed in [STUBS.md](../STUBS.md)) than carried.
- **Scroll and view timelines** need real scroll geometry; with the null geometry interface they stay inactive. Tests for them belong to the first version that has `rendertree` renderers.
- **Promises.** The Web Animations promises (`ready`, `finished`) are already removed because there is no JavaScript engine (see [STUBS.md](../STUBS.md)); the crate inherits that. The Python and Bun packages make their own.
