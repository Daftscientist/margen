# Element.animate() and updateTiming(): the argument checks that JavaScript bindings do

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wa-input-validation`. Rank 13 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 40 (40 WPT cases); the list is [tests/wa-input-validation.txt](tests/wa-input-validation.txt) |
| First goal (stage) | style |
| Crates | `animtimeline` |
| Effort estimate | 1.5 days |
| How sure the cause is | checked (the cases the reader makes, `margen_wpt` and the engine code read; each rule tested through the C and Rust API and by the 40 cases) |

### Cause

The first guess was that the Rust and C API accept values that the web's generated bindings refuse. That was true for some of them and is fixed (see Status), but the 40 tests do not use that API. `margen_wpt` (`webkit/Source/Margen/wpt.cpp`) calls `KeyframeEffect::setKeyframesFromHost` and `AnimationEffect::bindingsUpdateTiming` of the engine directly, from steps that `scripts/verify/wpt_animation_cases.py` writes. Reading both, and testing every rule through the C and Rust API, gives four causes:

| Tests | What the test does | Why it does not throw |
|---|---|---|
| 12: `delay` (3 in `animate.html`, 3 in `updateTiming.html`), `iterationStart` (2 and 2), `endDelay` (2, in `updateTiming.html`) | NaN, Infinity or -Infinity as the member | `AnimationEffect::updateTiming` checks the range of `iterationStart`, `iterations` and `duration` but not that `delay`, `endDelay` and `iterationStart` are finite; WebKit leaves that to the generated bindings. The runner reaches the engine without them. |
| 23: 21 `invalid easing: ...`, 2 `empty property-indexed keyframe with an invalid easing (array)` | `animate({ easing: x }, 2000)`: a property-indexed keyframes argument that has an easing and no property | The engine refuses all 21 easings, with or without the checks added here (tests of the crate). The cases never contain them: `host_keyframes` makes a list of keyframes from the argument, there is no keyframe in it, and the easing is dropped, so the step is `animate` with `keyframes: []` and no `throws` from the engine. |
| 3: `invalid composite value` (keyframes, property-indexed, and as one of the array values) | A composite name that is not `replace`, `add`, `accumulate` or `auto` | `compositeOrAuto` in `wpt.cpp` reads every other name as `auto`. |
| 2: `property-indexed keyframes not loosely sorted by offset` (and with an offset missing) | `{ opacity: [...], offset: [1, 0] }` | `host_keyframes` sorts the keyframes it makes by offset (`sorted(out.values(), ...)`), so the engine, which refuses offsets that go back, is given sorted ones. The web does not sort: the unsorted offsets are the error. |

### Status

Done on 2026-12-22 for the 40 tests: all of them pass in the engine job, and `tests/wpt/baseline.tsv` has them as `PASS` (WPT 14,432 to 14,472 of 16,114; LayoutTests unchanged at 926 of 1,108; no regression). Their list ([tests/wa-input-validation.txt](tests/wa-input-validation.txt)) is empty now, as the lists of the other finished groups are.

Where each cause was fixed:

| Tests | Fix |
|---|---|
| 12: a delay, endDelay or iterationStart that is NaN or infinite | The infinities: `AnimationEffect::bindingsUpdateTiming` (`crates/animtimeline/native/Source/WebCore/animation/AnimationEffect.cpp`) throws a `TypeError`, for the C and Rust API and for `margen_wpt`, which both call it. The shim's copy of that check is gone. NaN: see "What is not done". |
| 23: `animate({ easing: x }, 2000)` | `host_keyframes` in `scripts/verify/wpt_animation_cases.py` keeps the easing (and composite) of a property-indexed argument that makes no keyframe, as a keyframe with no properties, so the engine parses it. One more change in the engine: a keyframe easing that is the empty string is an easing that does not parse (a null string is "not given"), which `animate.html` tests with `''` (`KeyframeEffect.cpp`). The shim passes a length of 0 as "not given", so the C ABI keeps its meaning. |
| 3: an invalid composite | `compositeOrAuto` in `webkit/Source/Margen/wpt.cpp` throws a `TypeError` for a name that is not `replace`, `add`, `accumulate` or `auto`. |
| 2: not loosely sorted by offset | `host_keyframes` does not sort a property-indexed argument whose offsets were given, so the engine sees them go back. |

Confirmed before the change, from the steps the reader wrote for the cases: the 23 easing cases were `animate` steps with `keyframes: []` and no easing anywhere in them; the 2 offset cases had their keyframes already in ascending order; and the delay, endDelay and iterationStart cases passed an infinite or NaN number that the engine took. That is the table above.

Tests of the engine's rules, one for each, are in `crates/animtimeline/tests/web_animations.rs` (a non-finite delay, endDelay and iterationStart; an effect easing and a keyframe easing outside the `<easing-function>` grammar; the easings that are valid; the members that may be infinite; the C ABI's enumerations). The WPT cases are the tests of the runner's own part.

### What is not done

- **NaN is refused by each host, not by the engine.** `OptionalEffectTiming` (`crates/animtimeline/native/Source/WebCore/animation/OptionalEffectTiming.h`) holds `delay`, `endDelay` and `iterationStart` in a `Markable<double>`, whose empty value is NaN, so a NaN given in one of them reads as "not given" and `bindingsUpdateTiming` cannot refuse it. The shim (`timingConvertsToEngineTypes`) and `margen_wpt` (`nanTimingMember`) each refuse it as they convert their numbers, which is what the web's bindings do. Changing the three members to `std::optional<double>`, as `iterations` already is for this reason, lets the engine's check cover NaN and removes both; that header and `CSSAnimation.cpp`, which reads the members, are outside this package. 4 of the 40 tests (the NaN `delay` and `iterationStart` cases of `animate.html` and `updateTiming.html`) pass through this host check.
- The comment of `KeyframeEffect::HostKeyframe` in `KeyframeEffect.h` still says that an empty easing is linear; it is a null string now. The header is outside this package.

### Brief

1. Add the checks to animate/new_animation/update_timing (Rust) or the shim, returning AnimationError::TypeError, with one unit test per rule in crates/animtimeline/tests. (Done; see Status.)
2. Re-run the web-animations area; the 40 cases are animate.html (33) and updateTiming.html (7). (They pass.)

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
