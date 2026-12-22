# white-space: mixed collapse and preserve in one block

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-white-space-mixed`. Rank 82 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 3 (3 WPT reftests); the list is [tests/wpt-ref-white-space-mixed.txt](tests/wpt-ref-white-space-mixed.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

Not yet found. The tests combine white-space values with bidi text or inline boxes; the render differs from the reference by whole characters or a line break.

### Brief

1. Diff the three renders against their references (use the render tool, scripts/margen-engine --steps wpt with the single test) and name the rule at fault; then split this group.

Note: Three tests: white-space-processing-048, white-space-mixed-001 and -002.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: `css/CSS2/text/white-space-mixed-002.xht` passes in the engine job since the default serif has the vertical metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), and left the list. Tests that remain: 2. The change was in the font, so the cause above still stands for them.

### Result

Done on 2026-12-22 (package `gap-inline-floats`): 1 of 3 passes, 1 more with the patch. The first guess (collapsing in mixed blocks) is wrong: the white space is laid out right. The list keeps the 2 tests that do not pass in this tree.

| Test | Cause | State |
|---|---|---|
| `white-space-mixed-002` | The vertical metrics of the default font. | Passes since group 16. |
| `white-space-mixed-001` | A page that overflows paints the corner between two scrollbars although it is empty, which leaves one pixel at the top left. | Passes with `gap-inline-floats.needs-outside.patch`. |
| `white-space-processing-048` | The test wants no break between a float and the text after it. WebKit's `fast/inline/float-prevents-adjacent-content-on-zero-width-line.html` needs that break. | Fails. Kept as WebKit has it ([DECISIONS.md](../../DECISIONS.md#2026-12-22-inline-layout-and-floats-where-a-test-disagrees-with-webkits-own-tests)). |

### Done when

- every test of [tests/wpt-ref-white-space-mixed.txt](tests/wpt-ref-white-space-mixed.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- `webkit/Source/WebCore/rendering/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
