# Container query units in math functions with sign()

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-math-container-units`. Rank 52 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 (6 WPT cases); the list is [tests/css-math-container-units.txt](tests/css-math-container-units.txt) |
| First goal (stage) | harness issue |
| Crates | none (the test runner) |
| Effort estimate | 1.5 days as first estimated for an engine change; the runner change below is about 0.5 day |
| How sure the cause is | checked (the three test files, the failure lines and the runner's code read; the engine's answer matches the six sibling cases that pass) |
| Status | not fixed by `gap-css-values`: the cause is in the test runner, whose files that package does not own |

### Cause

The engine is right and the runner is not. In `color-computed-color-function.html`, `color-computed-hwb.html` and `color-computed-lab.html` the target sits in `#container { container-type: inline-size }`. The tests set the width of the container with a script, call `test_computed_value` for a color that has `sign(2cqw - 10px)` in it, set another width and call it again, with a different alpha so that the two cases have different names:

```js
document.getElementById("container").style.width = "1000px";
test_computed_value("color", `color(srgb calc(0.5 + (sign(2cqw - 10px) * 0.1)) 0 0 / 0.51)`, `color(srgb 0.6 0 0 / 0.51)`);
document.getElementById("container").style.width = "100px";
test_computed_value("color", `color(srgb calc(0.5 + (sign(2cqw - 10px) * 0.1)) 0 0 / 0.52)`, `color(srgb 0.4 0 0 / 0.52)`);
```

`scripts/verify/wpt_cases.py` reads the `test_computed_value` calls with literal arguments and never runs the script around them, so neither assignment takes effect and `margen_wpt` computes both cases with the container as wide as the page (the width of a block box). Wide is what the `/ 0.51` cases expect, and they pass in the engine job; the six listed here are the `/ 0.52` cases, which expect the 100px answer (0.4, `lab(40 ...)`, `hwb(100deg ...)`) and get the wide one (0.6, `lab(60 ...)`, `hwb(120deg ...)`). The engine job's failure lines for them show exactly that: `computed "color(srgb 0.6 0 0 / 0.52)", expected "color(srgb 0.4 0 0 / 0.52)"`.

The cause written first, that `cqw` without a container is resolved against the viewport, was wrong: there is a container, and `cqw` is evaluated against it.

### Brief

1. In `wpt_cases.py`, when the text before a `test_computed_value` call has a statement of the form `document.getElementById("<id>").style.<property> = "<literal>";` (the form all five `color-computed-*` files that do this use; `-rgb.html` and `-hsl.html` do it for `fuzzy_test_computed_color`, a helper the runner does not read, so only the three files above have cases), record it with the case as a setup step: the element id, the property and the value, in the order they appear, since the last call.
2. In `webkit/Source/Margen/wpt.cpp`, the `computed` kind applies the steps to the loaded page's element before it computes the case, then restores nothing (the next case's own steps set what it needs, as the script does).
3. Run the engine job: the six cases pass, and nothing else changes unless another file uses the same form.

Not an engine change: do not alter how `cqw` is resolved.

### Done when

- every test of [tests/css-math-container-units.txt](tests/css-math-container-units.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- `tests/wpt/README.md` says that a `style` assignment before a case is applied; `scripts/check-doc-links.py` passes

### May edit

- `scripts/verify/wpt_cases.py`
- `webkit/Source/Margen/wpt.cpp`
- `tests/wpt/README.md`

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
