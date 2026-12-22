# Floats: negative margins and image floats

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-floats-legacy`. Rank 54 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 7 (7 LayoutTests); the list is [tests/lt-floats-legacy.txt](tests/lt-floats-legacy.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

Float avoidance with negative margins and floats inside inlines; the position is off by the margin.

### Brief

1. Do this with wpt-ref-float-does-not-fit and wpt-ref-bfc-beside-float.

Note: 7 tests.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: `fast/block/float/float-box-with-negative-horizontal-margin.html` passes in the engine job since the default serif has the vertical metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), and left the list. Tests that remain: 6. The change was in the font, so the cause above still stands for them.

### Result

Done on 2026-12-22 (package `gap-inline-floats`): 1 of 7 passes, 4 more with the patch. The first guess (float avoidance off by the margin) holds for one test only. The list keeps the 6 tests that do not pass in this tree.

| Test | Cause | State |
|---|---|---|
| `float-box-with-negative-horizontal-margin` | The vertical metrics of the default font. | Passes since group 16. |
| `floats-offset-image-quirk`, `-quirk-lineheight`, `-strict`, `-strict-lineheight` | `GraphicsContextSkia::drawRect` strokes the region that is the border itself, so the grey outline of an image without a source is painted half a pixel outside of its box and shows around the black cover (160 pixels). | Pass with `gap-inline-floats.needs-outside.patch`. |
| `float-avoider-with-negative-margin` | The block with the negative margin moves below the float, as `new-fc-beside-float-with-margin-rtl` in [group 69](wpt-ref-bfc-beside-float.md#result). | Fails, also in WebKit trunk ([279297](https://webkit.org/b/279297)). |
| `floats-wrap-inside-inline-007` | The first word is 60.57px wide in the default font and 60px are free beside the floats, so it moves down one line more than the test expects. Passes with Liberation Serif, whose letters are narrower. | Fails. The layout is right for this font. |

### Done when

- every test of [tests/lt-floats-legacy.txt](tests/lt-floats-legacy.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/floats/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
