# line-clamp: auto, the ellipsis string, and boxes after the clamp point

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-line-clamp-layout`. Group 172, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 209 (209 WPT reftests) when it was opened; 170 left in [tests/css-line-clamp-layout.txt](tests/css-line-clamp-layout.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `rendertree` |
| Effort estimate | 6 days |
| How sure the cause is | checked (tests, rendered pages and engine code read; see the result) |
| Related groups | 90 in the [conformance gap list](../conformance-gaps.md) |

### Cause

The properties parse, but layout only knows a number of lines. `LineClampUpdater` starts a clamp when `max-lines` has a number, so `line-clamp: auto`, which clamps by the height of the box, does nothing; a string in `block-ellipsis` is measured and placed with errors; and absolutely positioned boxes, floats and lines after the clamp point are still shown.

Examples: `css/css-inline/text-box-trim/text-box-trim-line-clamp-001.html`, `css/css-overflow/line-clamp/line-clamp-auto-045.html`.

### Brief

1. Clamp by the block size when `continue` discards or collapses and `max-lines` is `auto`.
2. Lay out the ellipsis with the text of the line: its font, its direction, and the string of `block-ellipsis`.
3. Hide what comes after the clamp point: floats, positioned boxes, and blocks with a formatting context of their own.

### Done when

- every test of [tests/css-line-clamp-layout.txt](tests/css-line-clamp-layout.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/rendering/LineClampUpdater.h`
- `crates/boxlayout/native/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineFormattingUtils.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Result (`gap-text-layout`, 2026-12-24)

95 of 209 pass with the package's changes outside its paths (`gap-text-layout.needs-outside.patch`), 39 without them.

Checked causes, and what was done:

- **The ellipsis gets its room while the line is built.** The line builder used to fill the last visible line, and the ellipsis was then drawn over its end. Now the line ends at the last wrap opportunity after which the ellipsis fits, and when there is none the ellipsis has the line for itself.
- **Alignment, `text-wrap: balance`, `text-overflow` and right-to-left lines count the ellipsis.** Balancing works with the number of visible lines and the width of the ellipsis.
- **White space at the end does not count as content.** A space inside unbreakable text, or in front of the end of an inline box, no longer decides whether a word or an ellipsis fits.
- **An ellipsis string that is wider than the line** is cut by `text-overflow`, in the visual order of its characters.
- **`hanging-punctuation: last`** lets the last character of the string hang.
- **`-webkit-line-clamp` in a `-webkit-box` keeps the ellipsis over the end of the line.** WebKit's own tests hold this down, and the web-platform-tests ask for the opposite, see the table.
- **Whether content follows the clamped text** is something only the render tree knows. The engine tells inline layout in the package's patch; without it, inline layout assumes that something follows. Text that ends exactly on the last visible line then gets an ellipsis even when nothing follows, and can lose its last word to make room for it (`line-clamp-003.html`, `line-clamp-037.html`, `block-ellipsis-011.html`).

Pass with the package's patch and wait for it: `block-ellipsis-007.html`, `block-ellipsis-008.html`, `block-ellipsis-009.html`, `block-ellipsis-011.html`, `block-ellipsis-020.html`, `block-ellipsis-029.html`, `block-ellipsis-033.html`, `block-ellipsis-037.html`, `continue-001.html`, `line-clamp-003.html`, `line-clamp-007.html`, `line-clamp-015.html`, `line-clamp-037.html`, `line-clamp-038.html`, `line-clamp-auto-001.html`, `line-clamp-auto-002.tentative.html`, `line-clamp-auto-003.tentative.html`, `line-clamp-auto-004.html`, `line-clamp-auto-005.html`, `line-clamp-auto-009.html`, `line-clamp-auto-011.html`, `line-clamp-auto-013.html`, `line-clamp-auto-014.html`, `line-clamp-auto-017.html`, `line-clamp-auto-018.html`, `line-clamp-auto-019.html`, `line-clamp-auto-020.html`, `line-clamp-auto-025.html`, `line-clamp-auto-037.html`, `line-clamp-auto-041.html`, `line-clamp-auto-043.html`, `line-clamp-auto-046.html`, `line-clamp-auto-058.html`, `line-clamp-auto-059.html`, `line-clamp-auto-060.html`, `line-clamp-auto-061.html`, `line-clamp-auto-062.html`, `line-clamp-auto-068.html`, `line-clamp-auto-069.html`, `line-clamp-auto-with-ruby-001.html`, `line-clamp-auto-with-ruby-002.html`, `line-clamp-auto-with-ruby-003.html`, `line-clamp-auto-with-ruby-004.html`, `line-clamp-balance-004.html`, `line-clamp-balance-005.html`, `line-clamp-balance-007.html`, `line-clamp-balance-008.html`, `line-clamp-balance-009.html`, `line-clamp-balance-012.html`, `line-clamp-baseline-001.html`, `line-clamp-outside-list-marker-001.html`, `line-clamp-with-abspos-010.html`, `line-clamp-with-fixed-pos-010.html`, `line-clamp-with-text-overflow-first-line-001.html`, `line-clamp-with-text-overflow-string-006.html`, `text-wrap-balance-line-clamp-012.html`.

What is left:

| Tests | Cause |
|---|---|
| `text-box-trim-line-clamp-auto-001.html`, `text-box-trim-line-clamp-auto-002.html`, `text-box-trim-line-clamp-auto-block-in-inline-001.html`, `text-box-trim-line-clamp-auto-block-in-inline-002.html`, `line-clamp-041.html`, `line-clamp-auto-015.html`, `line-clamp-auto-016.html`, `line-clamp-auto-021.html`, `line-clamp-auto-022.html`, `line-clamp-auto-023.html`, `line-clamp-auto-024.html`, `line-clamp-auto-027.html`, `line-clamp-auto-028.html`, `line-clamp-auto-029.html`, `line-clamp-auto-030.html`, `line-clamp-auto-031.html`, `line-clamp-auto-032.html`, `line-clamp-auto-033.html`, `line-clamp-auto-034.html`, `line-clamp-auto-035.html`, `line-clamp-auto-036.html`, `line-clamp-auto-039.html`, `line-clamp-auto-040.html`, `line-clamp-auto-042.html`, `line-clamp-auto-044.html`, `line-clamp-auto-045.html`, `line-clamp-auto-047.html`, `line-clamp-auto-048.html`, `line-clamp-auto-063.html`, `line-clamp-auto-064.html`, `line-clamp-auto-065.html`, `line-clamp-auto-066.html`, `line-clamp-auto-067.html`, `line-clamp-auto-alt-writingmode-001.html`, `line-clamp-auto-alt-writingmode-002.html`, `line-clamp-auto-alt-writingmode-003.html`, `line-clamp-auto-with-ruby-005.tentative.html`, `line-clamp-balance-003.html`, `line-clamp-balance-006.html`, `line-clamp-balance-010.html`, `line-clamp-balance-011.html`, `line-clamp-with-abspos-020.html`, `line-clamp-with-abspos-021.html`, `line-clamp-with-abspos-023.html`, `line-clamp-with-fixed-pos-015.html`, `line-clamp-with-fixed-pos-016.html`, `line-clamp-with-floats-011.html` | `auto` clamps where the content overflows the height of the box. On main nothing does that. The package's patch lays the box out twice and clamps after the last line that fits. That is not enough where a clamp point is not behind a line: inside a box with a height of its own, between two boxes, in another writing mode, next to margins that collapse through the box, or behind boxes that stay visible. `line-clamp-auto-015` and `-016` have a float between the lines and are not clamped with the patch either; what stops it there was not looked into further |
| `line-clamp-019.html`, `webkit-line-clamp-040.html` | `continue: collapse`, or `-webkit-line-clamp` on a box that shows its overflow: the lines after the clamp point have to be hidden, and they are laid out and painted |
| `line-clamp-016.html`, `line-clamp-017.html`, `line-clamp-018.html`, `line-clamp-bfc.html`, `line-clamp-form-button-001.tentative.html`, `line-clamp-form-select-001.tentative.html`, `webkit-line-clamp-045.html` | A box with `line-clamp` has to become a block container that is a formatting context of its own, also when it is a `-webkit-box`, a button or a list box. The style adjuster and the render tree builder do not do that, so another kind of layout runs, or the clamp does not start |
| `line-clamp-034.html` | The page sets `line-clamp: 4` and then `-webkit-line-clamp: 4`. The second has to replace the first, because both are shorthands of the same properties. Here `-webkit-line-clamp` is a property of its own (`cssparse`, `cssstyle`), so `line-clamp` stays and layout clamps the box |
| `line-clamp-050.html`, `line-clamp-with-abspos-011.html`, `line-clamp-with-abspos-012.html`, `line-clamp-with-abspos-015.html`, `line-clamp-with-abspos-017.html`, `line-clamp-with-abspos-022.html`, `line-clamp-with-abspos-025.html`, `line-clamp-with-fixed-pos-011.html`, `line-clamp-with-fixed-pos-012.html`, `line-clamp-with-fixed-pos-017.html` | Positioned boxes after the clamp point stay visible, or are hidden although their containing block is outside of the clamped box. Nothing marks what comes after the clamp point |
| `line-clamp-with-floats-004.html`, `line-clamp-with-floats-005.html`, `line-clamp-with-floats-006.html`, `line-clamp-with-floats-007.html`, `line-clamp-with-floats-008.html`, `line-clamp-with-floats-009.html`, `line-clamp-with-floats-012.html`, `line-clamp-with-floats-017.html` | Floats after the clamp point stay visible and add to the height of the box |
| `discard-multicol-001.html`, `discard-multicol-002.html`, `discard-multicol-003.html`, `discard-multicol-004.html` | `continue: discard` in a multi-column container has to drop what comes after the last column; columns do not read it |
| `line-clamp-030.html`, `line-clamp-form-fieldset-003.tentative.html`, `line-clamp-form-fieldset-004.tentative.html`, `line-clamp-with-block-in-inline-001.html`, `webkit-line-clamp-008.html`, `webkit-line-clamp-011.html`, `webkit-line-clamp-012.html`, `webkit-line-clamp-013.html`, `webkit-line-clamp-029.html` | Which lines count: those of a child with a formatting context of its own do not, and those of a block inside an inline box do. The legacy count in `RenderBlockFlowLayout.cpp` and `RenderDeprecatedFlexibleBoxLayout.cpp`, and the line count of an inline formatting context with blocks in it, do not know the difference |
| `text-box-trim-line-clamp-001.html`, `text-box-trim-line-clamp-002.html`, `block-ellipsis-021.html`, `line-clamp-008.html`, `line-clamp-009.html`, `line-clamp-024.html`, `line-clamp-025.html`, `line-clamp-033.html`, `line-clamp-036.html`, `line-clamp-045.html`, `webkit-line-clamp-050.html`, `text-wrap-balance-line-clamp-007.html` | Blocks, images, borders and margins after the clamp point still take part in the height and the `text-box-trim` of the box, and are painted. `LineClampUpdater` stops counting lines and hides no boxes |
| `line-clamp-with-text-overflow-string-007.html`, `webkit-line-clamp-024.html`, `webkit-line-clamp-035.html`, `webkit-line-clamp-036.html`, `webkit-line-clamp-051.html`, `webkit-line-clamp-052.html`, `webkit-line-clamp-053.html` | They want `-webkit-line-clamp` in a `-webkit-box` to end the line at a wrap opportunity and to align the text together with the ellipsis. WebKit's LayoutTests `fast/inline/line-clamp-with-text-align.html`, `fast/inline/line-clamp-with-max-height-overflow.html`, `fast/flexbox/line-clamp-with-float.html` and `fast/block/zero-width-block-with-line-clamp-multiple-lines.html` want the ellipsis over the last letters. Both cannot pass. One line of `LineBuilder::blockEllipsisWidthForLine` decides |
| `block-ellipsis-004.html` | The inline box that holds the clamped text has to stay open at the side of the ellipsis; the line is closed there and gets its end border |
| `block-ellipsis-030.html` | The width of U+1680 at the end of the line is taken away, its glyph is still drawn. Text painting would have to know that the character hangs |
| `block-ellipsis-032.html` | White space that hangs before the ellipsis has to be removed. `Line` has no call that does it, and `InlineLine.h` is outside the package's paths |
| `block-ellipsis-bidi-002.html`, `block-ellipsis-bidi-003.html` | The Arabic fallback font of the tests is narrower than the page expects, so one more word fits on the line |
| `block-ellipsis-vertical-001.html`, `line-clamp-empty-line-001.tentative.html` | In vertical text the ellipsis is painted without the rotation of its line. `EllipsisBoxPainter` draws horizontal text only |
