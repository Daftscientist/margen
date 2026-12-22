# text-box-edge and text-box-trim

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-text-box-trim`. Rank 80 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 4 (4 LayoutTests); the list is [tests/lt-text-box-trim.txt](tests/lt-text-box-trim.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2.5 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

The trim of the first and last line is computed from the font metrics of the text edge; the result is a few pixels off or not applied with an underline.

### Brief

1. Diff the 4 renders; fix the edge metrics.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/lt-text-box-trim.txt](tests/lt-text-box-trim.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/rendering/TextBoxTrimmer.h`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
