# Text layout singletons

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-text-layout-edge-cases`. Rank 62 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 10 (10 LayoutTests); the list is [tests/lt-text-layout-edge-cases.txt](tests/lt-text-layout-edge-cases.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `textshape` |
| Effort estimate | 4 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

Ten unrelated differences: all-small-caps with whitespace, combining marks, empty shadow, trailing content trimming, bidi image alt text (2), the baseline of nested inline boxes, a line break between text nodes, space width and keep-all.

### Brief

1. Triage each; split into packages by cause.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: since the default serif is Liberation Serif, which has the metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), `fast/text/empty-trailing-content-trimming.html`, `fast/text/image-alt-text-bidi.html`, `fast/text/incorrect-baseline-with-nested-inline-box.html`, `fast/text/line-break-between-text-nodes-latin1.html` pass in the engine job and left the list; 6 tests remain. The change was in the font, so the cause above still stands for the rest.

### Done when

- every test of [tests/lt-text-layout-edge-cases.txt](tests/lt-text-layout-edge-cases.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `boxlayout-2 and g5-modern`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths
