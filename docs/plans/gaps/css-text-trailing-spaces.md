# Ideographic and other wide spaces at the end of a line

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-trailing-spaces`. Group 175, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 62 (62 WPT reftests) when it was opened; 17 left in [tests/css-text-trailing-spaces.txt](tests/css-text-trailing-spaces.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 3 days |
| How sure the cause is | checked (tests, rendered pages and engine code read; see the result) |

### Cause

U+3000 and the other space separators should hang at the end of a line, so they do not cause a break and are not counted in the width. The line builder treats them as text. With `white-space: break-spaces` they should take part and offer a break after each. Five tests are about `text-wrap: balance` beside floats.

Examples: `css/css-text/hanging-punctuation/hanging-punctuation-last-001.xht`, `css/css-text/white-space/trailing-ideographic-space-011.html`.

### Brief

1. Let the spaces of category Zs, and U+1680, hang as the white space rules of CSS Text say.
2. Give `break-spaces` a break after each of them.
3. Leave the `text-wrap: balance` tests to a second step.

### Done when

- every test of [tests/css-text-trailing-spaces.txt](tests/css-text-trailing-spaces.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineLine.cpp`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/text/TextUtil.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Result (`gap-text-layout`, 2026-12-24)

45 of 62 pass.

Checked causes, and what was done:

- **Other space separators hang** at the end of a line: U+1680, U+2000 to U+200A, U+202F, U+205F and U+3000 (`OtherSpaceSeparators.h`). With `white-space: break-spaces` they take room, and there is a break after each except U+2007 and U+202F, which never allow one.
- **A collapsible space within a sequence that hangs hangs too**, and does not end the line.
- **A carriage return is treated like a space**, as CSS Text says.
- **`white-space-trim: discard-inner`** removes the white space at both ends of a block.

What is left:

| Tests | Cause |
|---|---|
| `text-wrap-balance-float-001.html`, `text-wrap-balance-float-002.html`, `text-wrap-balance-float-003.html`, `text-wrap-balance-float-004.html`, `text-wrap-balance-float-005.html` | `text-wrap: balance` beside floats: the lines have different widths, and `InlineContentConstrainer` knows one width for all. It leaves such text unbalanced |
| `trailing-other-space-separators-001.html`, `trailing-other-space-separators-003.html`, `trailing-other-space-separators-004.html` | The spaces hang as they should. The background of the Ahem text is one pixel higher than in the reference, because the space comes from another font |
| `hanging-punctuation-last-001.xht` | The page wants a closing bracket to hang at the end of the first line. In CSS Text `last` is about the last line of a block only |
| `textarea-always-preserves-spaces-001.tentative.html`, `textarea-pre-wrap-012.html`, `trailing-space-and-text-alignment-rtl-004.html` | `<textarea>`: the style adjuster changes its `white-space`, and the inner editor scrolls and has a width of its own |
| `white-space-collapse-discard-001.xht` | `white-space-collapse: discard` is not in the property's grammar yet (`cssparse`, `cssstyle`) |
| `white-space-collapse-preserve-breaks-001.xht` | A fault of the page: the line feed at the start of its `<span>` is preserved, so it is a line break, and the reference has none |
| `tab-stop-threshold-007.html`, `white-space-zero-fontsize-002.html` | The width of a tab when the font size is 0 or the tab ends close to the next stop is worked out in `fontcore` |
| `white-space-pre-wrap-trailing-spaces-021.html` | 77 pixels: in the box that can scroll, the background of the spaces begins one pixel higher than in the reference |
