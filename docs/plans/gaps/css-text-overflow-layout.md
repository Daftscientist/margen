# text-overflow: strings, clip and two values

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-overflow-layout`. Group 179, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 35 (35 WPT reftests) when it was opened; 9 left in [tests/css-text-overflow-layout.txt](tests/css-text-overflow-layout.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `cssstyle` |
| Effort estimate | 2 days |
| Status | started (2026-12-23, `gap-css-e`): 23 of 35 pass in the engine job with that package's patch to files outside its paths (`gap-css-e.needs-outside.patch`), which lays out a string in place of the ellipsis; without it none changes. Of the other 12, three have a line feed between Chinese or Japanese characters in the string, which has to vanish and becomes a space (`text-overflow-string-024` to `-026`), and one needs the direction that `unicode-bidi: plaintext` gives the line (`-008`). The rest, not looked at yet, are ellipses on first, indented and vertical lines, ruby and `<textarea>`. No test of the list has two values |
| How sure the cause is | checked (tests, rendered pages and engine code read; see the result) |
| Related groups | 56 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Inline layout reads `text-overflow: ellipsis` and nothing else (`InlineFormattingUtils.cpp`). A string, and a second value for the start edge, are not used.

Examples: `css/css-overflow/text-overflow-ellipsis-first-line.html`, `css/css-overflow/text-overflow-string-012.html`.

### Brief

1. Lay out the string where the ellipsis goes, with the font and the direction of the block.
2. Use the value of the start edge when the line is cut there.

### Done when

- every test of [tests/css-text-overflow-layout.txt](tests/css-text-overflow-layout.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineFormattingUtils.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Result (`gap-text-layout`, 2026-12-24)

27 of 35 pass with the package's changes outside its paths (`gap-text-layout.needs-outside.patch`), 26 without them.

Checked causes, and what was done:

- **The direction of the line** decides where the marker goes, not the one of the block (`unicode-bidi: plaintext`).
- **Text that is as wide as its box is not cut any more** because of rounding to layout units.
- **Line feeds in the string** disappear between East Asian characters, and other control characters that break lines become spaces.

Pass with the package's patch and wait for it: `text-overflow-string-008.html`.

What is left:

| Tests | Cause |
|---|---|
| `text-overflow-ellipsis-first-line.html` | The ellipsis of `text-overflow` keeps the style of `::first-line` here. The test wants the one of the block, and `text-overflow-ellipsis-multiline-001.html`, which passes, wants the colour of the first line |
| `text-overflow-ellipsis-indent-001.html` | 48 pixels, at the edges of the letters: the indented text starts at another fraction of a pixel than in the reference |
| `text-overflow-ellipsis-vertical-001.html`, `text-overflow-ellipsis-vertical-rtl-001.html` | In vertical text the ellipsis is painted without the rotation of its line. `EllipsisBoxPainter` draws horizontal text only |
| `text-overflow-in-textarea.html`, `text-overflow-string-in-textarea-field-sizing-content.html`, `text-overflow-string-in-textarea-multiline.html` | `text-overflow` in a `<textarea>` does not reach its inner editor (`HTMLTextAreaElement` in `domtree`) |
| `text-overflow-ruby.html` | Needs `rb` to behave as a ruby base. WebKit's `html.css` leaves it an ordinary inline element; group 190 |
