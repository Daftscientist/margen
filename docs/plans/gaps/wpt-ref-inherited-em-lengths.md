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
