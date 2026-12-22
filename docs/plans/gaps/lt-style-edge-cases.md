# Style singletons

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-style-edge-cases`. Rank 71 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 4 (4 LayoutTests); the list is [tests/lt-style-edge-cases.txt](tests/lt-style-edge-cases.txt) |
| First goal (stage) | style |
| Crates | `cssstyle`, `domtree` |
| Effort estimate | 2 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

First-line style for ::before and ::after content, style sharing with :focus-within, the cascade order of box-shadow against -webkit-box-shadow, and the open popover disabled state.

### Brief

1. Triage the 4 tests.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: since the default serif is Liberation Serif, which has the metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), `fast/css/first-line-style-for-before-after-content.html` passes in the engine job and left the list; 3 tests remain. The change was in the font, so the cause above still stands for the rest.

### Done when

- every test of [tests/lt-style-edge-cases.txt](tests/lt-style-edge-cases.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssstyle/native/Source/WebCore/style/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
