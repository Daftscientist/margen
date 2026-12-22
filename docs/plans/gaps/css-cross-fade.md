# cross-fade() images

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-cross-fade`. Rank 51 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 8 (8 WPT cases); the list is [tests/css-cross-fade.txt](tests/css-cross-fade.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `pixpaint` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

background-image does not accept cross-fade(&lt;mix>? &lt;image> , &lt;mix>? &lt;image> ...) in the current syntax (percentages first, more than two images, nested), and image-set(light-dark(...)) is accepted where it must be rejected.

### Brief

1. Update the cross-fade consumer to the CSS Images 4 grammar and serialization; reject light-dark() inside image-set().

Note: Seven valid cases and one invalid case.

### Done when

- every test of [tests/css-cross-fade.txt](tests/css-cross-fade.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Image.cpp`
- `crates/cssparse/native/Source/WebCore/css/CSSCrossfadeValue.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
