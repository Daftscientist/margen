# Text after an inline-block or float is offset by a fraction of a pixel

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-subpixel-text-offset`. Rank 44 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 21 (21 WPT reftests); the list is [tests/wpt-ref-subpixel-text-offset.txt](tests/wpt-ref-subpixel-text-offset.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `textshape` |
| Effort estimate | 2.5 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

In these 14 tests the text beside an inline-block, a float or a table cell is drawn 1/64 px away from where the reference draws it (a few hundred pixels of antialiasing differ, no shape moves), so the layout is the same up to a rounding of LayoutUnit.

### Brief

1. Find which operation rounds differently: the baseline offset of an inline-block (inline-block-baseline-001..006), the shrink-to-fit width, or the position after a float.
2. Fix the rounding to match WebKit (they pass in WebKit with the same fonts) and re-run the 14 tests.

Note: Also includes vertical-align-sub-001 and -super-001 (an absolutely positioned span with a sub-pixel vertical offset). Several may disappear with fonts-determinism.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done on 2026-12-22 (package `gap-inline-floats`): 0 of 14 pass. The first guess (one operation that rounds differently) is wrong. With the Ahem font the pages of the ten tests are identical, so every box is in the right place; and the display and inline-block-baseline tests fail in WebKit too. The list keeps the 14 tests that do not pass in this tree.

| Test | Cause | State |
|---|---|---|
| `display-008`, `-009`, `-012`, `-013`; `inline-block-baseline-001`, `-002` | WebKit lays out text in units of 1/64 px and starts a new text run at each inline-block. The width of the text before it is rounded to that unit, so the run starts up to 1/64 px from where the reference, one uninterrupted text, has the same letters. One glyph then falls into the next sub-pixel step of the rasterizer (36 to 72 pixels, at most 64 levels). | Fails. Same layout; the `display` tests fail in WebKit trunk too. |
| `float-applies-to-008`, `floats-147` | The same sub-pixel step for one glyph (41 and 57 pixels, at most 64 levels). It depends on the widths of the font: both pass when `serif` is Liberation Serif. | Fails. Same layout. |
| `vertical-align-sub-001`, `-super-001` | Green text covers red text at a position that differs by a fraction of a pixel, so red shows through at the anti-aliased edges (at most 64 levels). Identical with Ahem. | Fails, also in WebKit trunk. |
| `inline-block-baseline-003` to `-006` | The tests ask for a baseline at the higher of the bottom margin edge and the last line when `overflow` is not `visible`. WebKit follows the text of CSS 2.2, which gives the bottom margin edge (`shouldUseMarginBoxAsBaseline` in `webkit/Source/WebCore/layout/integration/LayoutIntegrationBoxGeometryUpdater.cpp`), so "words" sits higher. | Fails, also in WebKit trunk. Kept as WebKit has it. |

Five tests of other groups have the same cause and are in the list since 2026-12-23 (`gap-layout-f`): `position-sticky-table-pixel-rounding`, `css-box-justify-content`, `fieldset-baseline-alignment`, `flexbox-baseline-align-self-baseline-horiz-001` and `grid-baseline-align-cycles-001`. Their boxes are in the same places as in the reference.

Five more are in the list since 2026-12-24 (`gap-css-f`): `counter-suffix`, `css3-counter-styles-020`, `-024` and `-028`, and `contain-layout-baseline-006`. Their render trees have every box and every text run in the same place as the reference. What is one text in the reference is two or three in the test: a list marker and its item, or the parts around a contained box.

### Done when

- every test of [tests/wpt-ref-subpixel-text-offset.txt](tests/wpt-ref-subpixel-text-offset.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- `webkit/Source/WebCore/rendering/RenderBlockFlow.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `boxlayout-2 and g5-modern`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths
