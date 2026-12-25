# CSS Gap Decorations: rules in the gaps of grid, flex and grid lanes

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-gap-decorations`. Group 171, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 493 (493 WPT reftests) when it was opened; 10 left in [tests/css-gap-decorations.txt](tests/css-gap-decorations.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `boxlayout`, `paintcompose` |
| Effort estimate | 12 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

The module is missing. The properties `row-rule`, `rule`, `row-rule-inset`, `column-rule-inset`, `rule-break`, `rule-visibility-items`, `rule-overlap` and their longhands are not in `CSSProperties.json`, and `column-rule` is drawn between the columns of a multi-column box only.

Examples: `css/css-gaps/flex/flex-gap-decorations-001.html`, `css/css-gaps/grid-lanes/row-gap-decorations-aligned-spanners.html`.

### Brief

1. Add the properties, with lists and `repeat()` for the width, style and colour, to `CSSProperties.json` and the computed style.
2. Have grid, flex, grid lanes and multi-column layout report their gaps: the segments, and the places where gaps cross.
3. Paint the rules between the background and the items, in the order the property names, with the insets and breaks applied.

### Done when

- every test of [tests/css-gap-decorations.txt](tests/css-gap-decorations.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- the implementations of grid and flex layout in `webkit/Source/WebCore/layout/algorithms/g5/g/` and `webkit/Source/WebCore/layout/algorithms/g5/f/`
- `crates/paintcompose/native/Source/WebCore/rendering/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Result (`gap-decorations`, 2026-12-24)

477 of 493 pass. 6 moved to group 183, [flex containers that break between columns](css-break-flex.md), and 10 are left.

The cause was right. The rules of all four kinds of container come from one description of their gaps ([DECISIONS.md](../../DECISIONS.md), "CSS Gap Decorations: one description of the gaps for every kind of container"). They are worked out in layout and painted between the background and the items. Rows of grids and lines of flex containers now also start at the top of a column when the gap before them is where the column ends, which fixed tests of groups 183 and 217 as well.

Moved to group 183, because their cause is how a flex container breaks and not its rules. `flex/fragmentation/flex-gap-decorations-fragmentation-`:

| Test | Cause |
|---|---|
| `008` | `break-before: column` on flex items has no effect |
| `009`, `013` | An item whose first line does not fit is cut at the end of the column, where the reference moves it to the next one |
| `012`, `014`, `021` | An item that cannot be split (`contain: size`) and is taller than the column is cut, and its rule with it. The reference lets both overflow the column |

What is left:

| Test | Cause |
|---|---|
| `flex/fragmentation/flex-gap-decorations-fragmentation-001.html` | A rule with a negative inset reaches 1 pixel past the end of its column. The engine clips each column there, as it does for all content |
| `flex/fragmentation/flex-gap-decorations-fragmentation-020.html` | One rule is 1 pixel further left. The reference puts it at 298.5, which rounds up; the columns are 119.1875 pixels wide in the engine's units of 1/64 pixel, and the real position is 298.46 |
| `flex/fragmentation/flex-gap-decorations-fragmentation-034.html` | In the second column the reference has one of the three rules, as two of the four items end in the first column. The initial value of `rule-visibility-items` is `normal`, which means `all` in a flex container and paints rules without looking at the items |
| `flex/webkit-box.tentative.html` | `-webkit-box` has an old layout of its own in WebKit, without `gap`. The specification does not speak of it |
| `grid/grid-gap-decorations-016.html`, `017` | The references draw the rules as borders. WebKit's painter of borders places dots and dashes, and splits the thickness of `groove`, a little differently from its painter of `column-rule`, which the rules use so that existing pages look the same |
| `grid/subgrid/fragmentation/subgrid-gap-decorations-fragmentation-017.html` | The reference puts the item of the last row over the gap before that row. In the test the item starts after the gap |
| `multicol/multicol-gap-decorations-006.html` | `box-decoration-break: clone` does not work on blocks that are split between columns ([group 107](css-multicol-decoration-clone.md)) |
| `multicol/multicol-gap-decorations-007.html` | After a spanner the reference has a row of columns with its full height. In `multicol-gap-decorations-002.html`, which passes, the rows stay where they were without the spanner, as CSS Multicol 2 says. Chrome 159 fails this test too |
| `multicol/multicol-gap-decorations-026.html` | The reference has rules beside 3 of 14 columns. `multicol-gap-decorations-032.html`, which passes, has them between all columns that have content |
