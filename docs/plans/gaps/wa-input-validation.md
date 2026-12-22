# Element.animate() and updateTiming(): the argument checks that JavaScript bindings do

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wa-input-validation`. Rank 13 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 40 (40 WPT cases); the list is [tests/wa-input-validation.txt](tests/wa-input-validation.txt) |
| First goal (stage) | style |
| Crates | `animtimeline` |
| Effort estimate | 1.5 days |
| How sure the cause is | checked (the cases the reader makes, `margen_wpt` and the engine code read; each rule tested through the C and Rust API) |

### Cause

The first guess was that the Rust and C API accept values that the web's generated bindings refuse. That was true for some of them and is fixed (see Status), but the 40 tests do not use that API. `margen_wpt` (`webkit/Source/Margen/wpt.cpp`) calls `KeyframeEffect::setKeyframesFromHost` and `AnimationEffect::bindingsUpdateTiming` of the engine directly, from steps that `scripts/verify/wpt_animation_cases.py` writes. Reading both, and testing every rule through the C and Rust API, gives four causes:

| Tests | What the test does | Why it does not throw |
|---|---|---|
| 12: `delay` (3 in `animate.html`, 3 in `updateTiming.html`), `iterationStart` (2 and 2), `endDelay` (2, in `updateTiming.html`) | NaN, Infinity or -Infinity as the member | `AnimationEffect::updateTiming` checks the range of `iterationStart`, `iterations` and `duration` but not that `delay`, `endDelay` and `iterationStart` are finite; WebKit leaves that to the generated bindings. The runner reaches the engine without them. |
| 23: 21 `invalid easing: ...`, 2 `empty property-indexed keyframe with an invalid easing (array)` | `animate({ easing: x }, 2000)`: a property-indexed keyframes argument that has an easing and no property | The engine refuses all 21 easings, with or without the checks added here (tests of the crate). The cases never contain them: `host_keyframes` makes a list of keyframes from the argument, there is no keyframe in it, and the easing is dropped, so the step is `animate` with `keyframes: []` and no `throws` from the engine. |
| 3: `invalid composite value` (keyframes, property-indexed, and as one of the array values) | A composite name that is not `replace`, `add`, `accumulate` or `auto` | `compositeOrAuto` in `wpt.cpp` reads every other name as `auto`. |
| 2: `property-indexed keyframes not loosely sorted by offset` (and with an offset missing) | `{ opacity: [...], offset: [1, 0] }` | `host_keyframes` sorts the keyframes it makes by offset (`sorted(out.values(), ...)`), so the engine, which refuses offsets that go back, is given sorted ones. The web does not sort: the unsorted offsets are the error. |

### Status

Partly done on 2026-12-22. The tests of this group still fail in the engine job, for the causes above, none of which is in a file this package may edit.

Done, in the crate (`crates/animtimeline`): the C API (`margen_animation_animate`, `margen_animation_update_timing`, `margen_animation_set_keyframes`) and so the Rust API now fail with a `TypeError` for a `delay`, `endDelay` or `iterationStart` that is NaN or infinite, and for a fill, direction or composite value that is not one of the ABI's values (`timingConvertsToBindingTypes` and `keyframesConvertToBindingTypes` in `shim/animtimeline_ffi.cpp`; documented on `margen_timing` in the header and on `Timing` in `src/web_animations.rs`). One test per rule in `tests/web_animations.rs`: non-finite delay, end delay and iteration start; an effect easing and a keyframe easing outside the `<easing-function>` grammar (the 24 strings of the web's list and the CSS-wide keywords, which the engine already refused); the easings that are valid; the members that may be infinite (`iterations`, `duration`); and the C ABI's enumerations.

Left, by file (each of which is outside this package's paths):

1. `webkit/Source/Margen/wpt.cpp`: read an unknown composite name as a `TypeError` (3 tests); take the easing of a keyframes argument as a step member and parse it before the keyframes, as the processing of a keyframes argument does (the 23 easing tests, with the reader); refuse a non-finite `delay`, `endDelay` or `iterationStart` (12 tests) unless the engine does, see 3.
2. `scripts/verify/wpt_animation_cases.py`: `host_keyframes` keeps the argument's `easing` when no keyframe is made, and does not sort a property-indexed argument by offset (the 23 easing tests and the 2 offset tests).
3. The finite checks are better made once, in `AnimationEffect::bindingsUpdateTiming` of `crates/animtimeline/native/Source/WebCore/animation/AnimationEffect.cpp`, which the shim and `margen_wpt` both call; the check in the shim is then removed. It is in the shim now because that is a path this package may edit.

Then run the engine job: the 40 tests should pass, and `tests/wpt/baseline.tsv` gains them.

### Brief

1. Add the checks to animate/new_animation/update_timing (Rust) or the shim, returning AnimationError::TypeError, with one unit test per rule in crates/animtimeline/tests. (Done for the C and Rust API; see Status.)
2. Re-run the web-animations area; the 40 cases are animate.html (33) and updateTiming.html (7). (They still fail for the causes in the table.)

Note: Easing rules come from the CSS Easing grammar: only the &lt;easing-function> forms, no CSS-wide keywords, no var().

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/wa-input-validation.txt](tests/wa-input-validation.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/animtimeline/src/web_animations.rs`
- `crates/animtimeline/shim/animtimeline_ffi.cpp`
- `crates/animtimeline/include/margen/animtimeline.h`
- for the rest of the group: `webkit/Source/Margen/wpt.cpp`, `scripts/verify/wpt_animation_cases.py` and `crates/animtimeline/native/Source/WebCore/animation/AnimationEffect.cpp` (see Status)
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `anim-live` owns part of the same paths; start after it merges or coordinate the paths
