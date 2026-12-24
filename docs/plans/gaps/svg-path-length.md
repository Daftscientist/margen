# SVG pathLength as a CSS property

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-svg-path-length`. Rank 42 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 (6 WPT cases); the list is [tests/svg-path-length.txt](tests/svg-path-length.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `svgdom` |
| Effort estimate | 1 days |
| Status | done (2026-12-22, `gap-css-e`): 6 of 6 pass in the engine job with the package's patch to files outside its paths (`gap-css-e.needs-outside.patch`); without it none changes |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

path-length is not a CSS property in this tree (only the pathLength attribute exists), so a keyframe on it is dropped.

### Brief

1. Add path-length (none | &lt;length [0,∞]>) and use it where the pathLength attribute is used. The first version of this step said &lt;number>, which the tests and the draft do not have.

Note: 6 cases, all in web-animations animation-types.

### Result

- The property is `none` or a non-negative length, not a number: the tests animate it from `10px` to `50px`, and the [SVG 2 draft](https://w3c.github.io/svgwg/svg2-draft/paths.html#PathLengthProperty) says the same.
- A length wins over the `pathLength` attribute; `none` leaves the attribute in charge. The attribute does not set the property, because its value is a number.
- The 18 tests of the property in the SVG area (`svg/path/distance/path-length-css-*` and `svg/path/parsing/path-length-*`) pass with the patch too.
- Dashes and the `startOffset` of a text path are scaled by it. `getTotalLength()` and `getPointAtLength()` do not use it, as they do not use the attribute.

### Done when

- every test of [tests/svg-path-length.txt](tests/svg-path-length.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `svg-render` own part of the same paths; start after they merge or coordinate the paths
