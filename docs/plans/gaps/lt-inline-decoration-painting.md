# Inline box decorations: box-decoration-break: clone, background-clip: text

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-inline-decoration-painting`. Rank 81 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 3 (3 LayoutTests); the list is [tests/lt-inline-decoration-painting.txt](tests/lt-inline-decoration-painting.txt) |
| First goal (stage) | paint |
| Crates | `boxpaint` |
| Effort estimate | 2 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

Painting of the box decoration of a split inline differs by padding at the end of the fragment or the clip text across lines.

### Brief

1. Triage the 3 tests.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/lt-inline-decoration-painting.txt](tests/lt-inline-decoration-painting.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxpaint/native/Source/WebCore/rendering/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `g5-modern` owns part of the same paths; start after it merges or coordinate the paths
