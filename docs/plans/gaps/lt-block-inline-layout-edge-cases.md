# Block and inline layout singletons

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-block-inline-layout-edge-cases`. Rank 79 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 5 (5 LayoutTests); the list is [tests/lt-block-inline-layout-edge-cases.txt](tests/lt-block-inline-layout-edge-cases.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 3 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

Five unrelated cases: relayout after a border change, a marker inside a container with a margin, a static position of an out-of-flow box in an inline formatting context, a collapse with an absolutely positioned child with a negative margin, and baseline alignment in a rowspan.

### Brief

1. Triage each one.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: `fast/css/margin-collapse-abspos-negmargin.htm` passes in the engine job since the default serif has the vertical metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), and left the list. Tests that remain: 4. The change was in the font, so the cause above still stands for them.

### Result

Done on 2026-12-22 (package `gap-block-floats`): 3 of 5 pass. Two of them (`margin-collapse-abspos-negmargin`, `out-of-flow-with-static-position-in-ifc`) passed before this package. The list keeps the 2 tests that do not pass.

| Test | Cause | State |
|---|---|---|
| `list-marker-inside-container-with-margin` | The marker of a list item whose text is in a flex container is placed from the position of the flex item, which is not known in the first layout. The marker stood 30px too far right. It is now placed from the start of the container then (`BoxGeometryUpdater::setListMarkerOffsetForMarkerOutside`). | Passes. |
| `border-change-relayout-test` | The page changes the border from an `onload` attribute, and the suite runs pages without scripts. The rule that leaves out pages with scripts looks for `<script>` only. | Fails. Not an engine problem: the page belongs on the list of tests that need a script. |
| `vertical-align-baseline-rowspan-010` | The baseline of a table row with a cell that spans rows ([52185](https://webkit.org/b/52185)). | Fails, also in WebKit trunk. Table layout. |

### Done when

- every test of [tests/lt-block-inline-layout-edge-cases.txt](tests/lt-block-inline-layout-edge-cases.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
