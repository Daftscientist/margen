# em and percentage lengths inherited as computed values

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-inherited-em-lengths`. Rank 77 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 3 (3 WPT reftests); the list is [tests/wpt-ref-inherited-em-lengths.txt](tests/wpt-ref-inherited-em-lengths.txt) |
| First goal (stage) | style |
| Crates | `cssstyle` |
| Effort estimate | 1.5 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

margin and padding in em, or in percent, set on a parent and inherited with the keyword inherit are resolved against the wrong font size or width in the child.

### Brief

1. Print the computed values for the three tests and compare with the references; fix the inherit path for lengths.

Note: 3 tests.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

The cause above is wrong: inherited em and percentage lengths are computed correctly. Read in the engine job on 2026-12-22 (the reftest and its reference rendered at 800x600 and compared pixel by pixel): in all three tests every edge matches except the bottom of the green box, which is one or two pixel rows too tall (margin-em-inherit-001: 784 pixels, two rows of 392; margin-percentage-inherit-001: 200 pixels, one row of 200; padding-em-inherit-001: 800 pixels, two rows of 400). The left, top and right edges, which are where the inherited margins and paddings act, are exact. The extra rows are the space below the inline image in the child, which is the descent of the strut: the CI machine's default `serif` is Noto Serif (`fc-match serif`), whose descent is larger than the Times-like font the tests assumed, so the line box is taller by about 0.05 of the font size (1px at 16px, 2px at 24 to 40px). padding-percentage-inherit-001 passes because its parent has a fixed height, so the box does not depend on the line box of the image.

A cssstyle test (`crates/cssstyle/tests/computed_keywords.rs`) pins the computed values the tests rest on: "margin: 2em 3em 1em 4em" at 28px inherited by a 40px child stays "56px 84px 28px 112px", the same for padding, and a percentage stays a percentage.

The three tests are the cause of [wpt-ref-default-font-strut](wpt-ref-default-font-strut.md) and are listed there; this list is emptied. No code changed for this group.

### Done when

- every test of [tests/wpt-ref-inherited-em-lengths.txt](tests/wpt-ref-inherited-em-lengths.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssstyle/native/Source/WebCore/style/StyleBuilderCustom.h`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
