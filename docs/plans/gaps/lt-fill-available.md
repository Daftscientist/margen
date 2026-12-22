# width: -webkit-fill-available and height: fill-available

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-fill-available`. Rank 75 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 3 (3 LayoutTests); the list is [tests/lt-fill-available.txt](tests/lt-fill-available.txt) |
| First goal (stage) | layout |
| Crates | `cssparse`, `boxlayout` |
| Effort estimate | 1.5 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

The tests rely on the old -webkit-fill-available keyword, or on fill-available with a percentage height in quirks mode; the keyword is now stretch and the engine treats it as auto.

### Brief

1. Map -webkit-fill-available to stretch and resolve a percentage height against the containing block in quirks mode.

Note: 3 tests.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/lt-fill-available.txt](tests/lt-fill-available.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSValueKeywords.in`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/block/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `boxlayout-2 and g5-modern` own part of the same paths; start after they merge or coordinate the paths
