# Align: baseline for content alignment, and anchor-center only for self-alignment

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-align-baseline-and-anchor-center`. Rank 32 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 8 (8 WPT cases); the list is [tests/css-align-baseline-and-anchor-center.txt](tests/css-align-baseline-and-anchor-center.txt) |
| First goal (stage) | style |
| Crates | `cssparse` |
| Effort estimate | 1 days |
| Status | written (2026-12-22, `gap-css-d`): 2 cases on the branch, 6 in the package's patch (`gap-css-d.needs-outside.patch`); not run in the engine job yet |
| How sure the cause is | checked (test, failure line and engine code read; the first reading of the place-content cases was wrong, see Cause) |

### Cause

- **place-content with one baseline value (6 cases).** `align-content` already takes `baseline`, `first baseline` and `last baseline`. `justify-content` does not and must not: `justify-content-invalid.html` requires `justify-content: baseline` to be rejected, and it is. The shorthand copied its one value to `justify-content`, so the whole declaration was rejected. The specification fills in `start` instead: `place-content: last baseline` is `last baseline start`. Two baseline values (`first baseline first baseline`) stay invalid.
- **anchor-center (2 cases).** `align-items` and `justify-items` accepted `anchor-center`, which only `align-self` and `justify-self` have: [css-anchor-position-1](https://drafts.csswg.org/css-anchor-position-1/#valdef-justify-self-anchor-center) adds the value to those two properties and no others (draft and published version read on 2026-12-22). `place-items: anchor-center` is rejected with them.

The first reading said that `justify-content` must accept the baseline values. That would have broken three cases that pass.

### Brief

1. Remove `anchor-center` from `consumeAlignItems` and `consumeJustifyItems` (`CSSPropertyParserConsumer+Align.cpp`). Done on the branch.
2. Fill in `start` in `PropertyParserCustom::consumeAlignShorthand` (`CSSPropertyParserCustom.h`) when `place-content` has one value and it is a baseline. Done in the patch. It cannot be done in `consumeJustifyContent`, which sees the same text for `baseline` and for the second half of `baseline baseline`.

### Done when

- every test of [tests/css-align-baseline-and-anchor-center.txt](tests/css-align-baseline-and-anchor-center.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Align.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
