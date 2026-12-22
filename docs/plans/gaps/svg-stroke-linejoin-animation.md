# stroke-linejoin animates discretely, with miter-clip and arcs

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-svg-stroke-linejoin-animation`. Rank 46 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 5 (5 WPT cases) (all pass now; the list file is removed) |
| First goal (stage) | style |
| Crates | none (the change is in the WPT runner) |
| Effort estimate | 1 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The WPT runner made SVG-namespace elements for the tags `rect` and `path`, where `createElement` in an HTML document makes an HTML element; an SVG element outside an `<svg>` root takes no part in animations here, so `stroke-linejoin` stayed at miter. The property itself is already discrete.

### Brief

1. In the WPT runner (`webkit/Source/Margen/wpt.cpp`, `element` step), make HTML elements for the tags `rect` and `path` too.

Note: All 5 cases are in web-animations animation-types (interpolation, accumulation, addition).

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done 2026-12-22 (`gap-parser-anim`). All 5 tests pass in the engine job, with no regression.

The first triage's cause (the animation type of the property is not discrete) was wrong. `stroke-linejoin` and `stroke-linecap` are `"animation-type": "discrete"` in `CSSProperties.json` already and their wrapper is `DiscreteWrapper`. The tests make their element with `createElement(t, 'rect')` in an HTML document, which is an HTML element; the WPT runner made an SVG-namespace `rect` outside an `<svg>` root, and an SVG element there takes no part in animations (the failure line read "stroke-linejoin of the element is miter, expected round"; the same case on a `div` passed, and on a `rect` inside an `<svg>` too). The runner (`webkit/Source/Margen/wpt.cpp`, `element` step) makes HTML elements for every tag now. Why an SVG element without an `<svg>` root does not animate is not looked for (docs/STUBS.md). No `animtimeline` or `cssstyle` file changed.

### Done when

- every test of the group's list passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/Margen/wpt.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `anim-live`, `cssom-live` own part of the same paths; start after they merge or coordinate the paths
