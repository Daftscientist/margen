# Root element: display none on html, and margin collapsing through the root

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-root-element`. Rank 86 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 2 (2 WPT reftests); the list is [tests/wpt-ref-root-element.txt](tests/wpt-ref-root-element.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `cssstyle` |
| Effort estimate | 1.5 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

With html { display: none } the body background must still propagate to the canvas (root-box-003), and margin-collapse-020 expects the root's margin not to collapse with its first child.

### Brief

1. Handle the missing root renderer in the background propagation; fix the root margin rule.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/wpt-ref-root-element.txt](tests/wpt-ref-root-element.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/page/FrameView.cpp`
- `crates/cssstyle/native/Source/WebCore/style/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `boxlayout-2 and g5-modern`, `cssom-live` own part of the same paths; start after they merge or coordinate the paths
