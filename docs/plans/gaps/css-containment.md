# Containment: counters, skipped content, and will-change

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-containment`. Group 204, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 16 (16 WPT reftests) when it was opened; 15 left in [tests/css-containment.txt](tests/css-containment.txt) |
| First goal (stage) | style |
| Crates | `stylecompose`, `rendertree` |
| Effort estimate | 2 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

With `contain: style`, a counter that the element sets on itself should be seen by its own generated content, and is not (6 tests). The others are the sizes of skipped content and boxes that `will-change` should position.

Examples: `css/css-contain/contain-layout-baseline-006.html`, `css/css-contain/content-visibility/content-visibility-auto-svg-text.html`.

### Brief

1. Keep the scope of a contained counter at the element, not its first child.
2. Then take the other ten one by one.

### Result (`gap-css-f`, 2026-12-24)

13 of 16 pass with the package's changes outside its paths, 0 without them.

The cause of the counter tests was not quite right, and the others had causes of their own.

- **Counters** (6 tests): an element with style containment starts a scope of its own for what is counted inside it, but the counter around it can still be seen there. It is the value as long as nothing inside has counted, and the outer level of `counters()`.
- **`content-visibility: auto`** (3 tests): the engine never looked which of these elements are near the viewport, so their contents stayed hidden for ever. The test programs do now, when a page has settled. A page that is built again after its web fonts have arrived hides the contents first; their style said that they were shown and their boxes that they were not, and they got no layout.
- **`will-change`** (3 tests): `filter` and `backdrop-filter` make an inline element a containing block; `z-index` makes a stacking context only on a box that it applies to.
- **`contain-size-scrollbars-003`**: the baseline of a flexbox or grid that scrolls stays inside its border box.

What is left:

| Test | Cause |
|---|---|
| `contain-layout-baseline-006` | The boxes are the same; the reference is one text and the test is three. Moved to group 44 ([text that begins on another fraction of a pixel](wpt-ref-subpixel-text-offset.md)) |
| `contain-size-flexbox-002` | The page is written for scrollbars that take at least 14 pixels of room. The engine's take none |
| `contain-layout-select-001.tentative` | The page shows a `<button>` and a `<select>`, the reference two buttons. The engine's style sheet gives a `<select>` rounded corners and a white background, also with `appearance: none`, so the pages cannot be the same. The two also stand at different heights, which is a real difference: with layout containment the `<select>` stands on the line with its margin box, and the `<button>` with its content box (KI-90 in [KNOWN-ISSUES.md](../../KNOWN-ISSUES.md)) |

### Done when

- every test of [tests/css-containment.txt](tests/css-containment.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/stylecompose/native/Source/WebCore/stylecompose/`
- `crates/rendertree/native/Source/WebCore/rendering/`
- tests next to the code you change, and this brief if the cause turns out to be different
