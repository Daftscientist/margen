# Hyphenation (hyphens: auto and soft hyphen rendering)

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-hyphenation`. Rank 66 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 9 (9 LayoutTests); the list is [tests/lt-hyphenation.txt](tests/lt-hyphenation.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `textshape` |
| Effort estimate | 4 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The port has no hyphenation library (it uses WebKit's no-hyphenation code, DECISIONS.md), so hyphens: auto breaks nothing.

### Brief

1. Add a hyphenation provider (a pattern-based one with the Liang patterns for English at least) behind the existing Hyphenation interface; or record the scope removal in docs/STUBS.md and skip the 9 tests.

Note: 9 tests.

### Done when

- every test of [tests/lt-hyphenation.txt](tests/lt-hyphenation.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/platform/text/Hyphenation.cpp`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `boxlayout-2 and g5-modern`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths
