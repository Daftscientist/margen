# Auto margins on a block box, and max-height separating margins

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-block-width-margin-edge`. Rank 85 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 2 (2 WPT reftests); the list is [tests/wpt-ref-block-width-margin-edge.txt](tests/wpt-ref-block-width-margin-edge.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 1.5 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

Not yet found; margin-auto-on-block-box (centered block with auto margins) and max-height-separates-margin (a max-height that clips the box so its margin no longer collapses with the child) both differ by block margin.

### Brief

1. Diff the two renders and name the rule.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done on 2026-12-22 (package `gap-block-floats`): 1 of 2 passes.

| Test | Cause | State |
|---|---|---|
| `margin-auto-on-block-box` | `margin-left: auto` became negative when the box and its other margin were wider than the container, and ignored a negative `margin-right` when the box alone was. It is now the free space or 0 (CSS 2.2, 10.3.3; `RenderBox::computeInlineDirectionMargins`). | Passes. |
| `max-height-separates-margin` | Wants the bottom margin of the last child to stay inside a box that `max-height` made shorter. `css/CSS2/margin-padding-clear/margin-collapse-038.xht` wants the opposite for the same boxes, and passes. Only one of the two can pass. | Fails. WebKit trunk, Chrome and Firefox pass this one and fail the other; changing over is one operator ([DECISIONS.md](../../DECISIONS.md#2026-12-22-block-layout-next-to-floats-gap-block-floats)). |

### Done when

- every test of [tests/wpt-ref-block-width-margin-edge.txt](tests/wpt-ref-block-width-margin-edge.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/block/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
