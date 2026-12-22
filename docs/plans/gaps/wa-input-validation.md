# Element.animate() and updateTiming(): the argument checks that JavaScript bindings do

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wa-input-validation`. Rank 13 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 40 (40 WPT cases); the list is [tests/wa-input-validation.txt](tests/wa-input-validation.txt) |
| First goal (stage) | style |
| Crates | `animtimeline` |
| Effort estimate | 1.5 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

WebKit does these checks in its generated JavaScript bindings (finite numbers, easing syntax, composite names, keyframe offset order) and Margen has no bindings, so the Rust and C API accept the values (infinite or NaN delay, endDelay and iterationStart, easings such as "inherit", "var(--x)", "steps(0.1, start)" or cubic-bezier with x outside 0 to 1, an invalid composite, property-indexed keyframes not loosely sorted) and nothing throws a TypeError.

### Brief

1. Add the checks to animate/new_animation/update_timing (Rust) or the shim, returning AnimationError::TypeError, with one unit test per rule in crates/animtimeline/tests.
2. Re-run the web-animations area; the 40 cases are animate.html (33) and updateTiming.html (7).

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
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `anim-live` owns part of the same paths; start after it merges or coordinate the paths
