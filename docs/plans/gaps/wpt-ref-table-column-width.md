# min-width and max-width on table-column-group

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-table-column-width`. Rank 57 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 (6 WPT reftests); the list is [tests/wpt-ref-table-column-width.txt](tests/wpt-ref-table-column-width.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

min-width and max-width apply to table-column and table-column-group in the tests (they act as a constraint on the column width), and the table layout ignores them.

### Brief

1. Pass the column group's min/max width into the column width constraints in both fixed and auto table layout (see the six tests).

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done 2026-12-22 by `gap-flex-table-columns`: 6 of 6 pass. The cause was as above. `AutoTableLayout` and `FixedTableLayout` now limit the width of a column by the `min-width` and `max-width` of its `<col>` and `<colgroup>`. Both files are outside the package's paths, so the change is in the package's patch (`gap-flex-table-columns.needs-outside.patch`), and the tests stay in the list until it is applied.

### Done when

- every test of [tests/wpt-ref-table-column-width.txt](tests/wpt-ref-table-column-width.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/rendering/RenderTable.cpp`
- `webkit/Source/WebCore/rendering/AutoTableLayout.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
