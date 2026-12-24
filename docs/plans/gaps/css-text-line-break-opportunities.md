# Line breaks beside inline boxes, keep-all, break-all and auto-phrase

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-line-break-opportunities`. Group 182, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 57 (57 WPT reftests) when it was opened; 21 left in [tests/css-text-line-break-opportunities.txt](tests/css-text-line-break-opportunities.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `cssstyle` |
| Effort estimate | 4 days |
| How sure the cause is | checked (tests, rendered pages and engine code read; see the result) |
| Related groups | 49, 101 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Three causes. A joiner or other glue character beside an inline block should stop the break, and does not (22 tests). `word-break: keep-all` and `break-all` differ at spaces and brackets. `word-break: auto-phrase` is behind `CSSWordBreakAutoPhraseEnabled`, which is off, so the value is dropped.

Examples: `css/css-text/i18n/css3-text-line-break-opclns-201.html`, `css/css-text/line-breaking/line-breaking-atomic-026.html`.

### Brief

1. Ask the line breaking rules with the characters on both sides of an inline block.
2. Check `keep-all` at U+3000 and `break-all` at opening brackets.
3. Turn `auto-phrase` on with ICU's phrase breaking, or treat it as `normal` and say so.

### Done when

- every test of [tests/css-text-line-break-opportunities.txt](tests/css-text-line-break-opportunities.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineItemsBuilder.cpp`
- `crates/boxlayout/native/Source/WebCore/rendering/BreakablePositions.h`
- `webkit/Source/Margen/Engine.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Result (`gap-text-layout`, 2026-12-24)

36 of 57 pass.

Checked causes, and what was done:

- **No break between an inline block and a character that glues** (Unicode classes GL, WJ and ZWJ), except U+00A0, which has always allowed one.
- **`word-break: keep-all`** takes breaks away between letters only, and `manual` those that need a dictionary. `break-all` leaves the rules for punctuation alone.
- **U+2028, U+2029 and U+0085 end a line** with every value of `white-space`; form feeds and other control characters do not.
- **The line breaking rules follow the language** of the text and `line-break`.
- **An absolutely positioned box in front of a word goes to the next line with it**, when its place is worked out from the text.

What is left:

| Tests | Cause |
|---|---|
| `word-break-auto-phrase-001.html`, `word-break-auto-phrase-003.html`, `word-break-auto-phrase-004.html`, `word-break-auto-phrase-005.html`, `word-break-auto-phrase-006.html`, `word-break-auto-phrase-intrinsic-001.html`, `word-break-auto-phrase-overflow-001.html`, `word-break-auto-phrase-wbr-nobr-001.html`, `word-break-auto-phrase-wbr-nobr-002.html` | `word-break: auto-phrase` is behind the setting `CSSWordBreakAutoPhraseEnabled`, which is off, and needs ICU's phrase data |
| `line-break-shaping-001.html`, `overflow-wrap-shaping-001.html`, `overflow-wrap-shaping-002.html` | Arabic letters keep their joined shapes across a line break. That needs the shaping of the whole word, group 222 |
| `css3-text-line-break-opclns-201.html`, `line-break-loose-hyphens-001.html` | The break tables of `BreakablePositions` (U+0E5B, and U+2010 with `line-break: loose`), outside the package's paths |
| `line-break-anywhere-overrides-uax-behavior-013.html`, `line-break-anywhere-overrides-uax-behavior-014.html` | The test fonts have no U+2011, and the fallback font has another width |
| `line-breaking-017.html` | The page contradicts WebKit's LayoutTest `float-prevents-adjacent-content-on-zero-width-line`, which passes |
| `line-breaking-022.html` | The page writes `&#x0085;`, which the HTML standard turns into U+2026, so there is no control character left to break at |
| `overflow-wrap-normal-keep-all-001.html` | The test is optional, and wants breaks that `keep-all` forbids when nothing else fits |
| `word-break-break-all-inline-007.tentative.html` | Tentative. It wants `break-all` of one box to count at its edge; CSS Text gives that to the nearest box around both characters |
| `word-break-keep-all-003.html` | The page wants no dictionary breaks in Thai with `keep-all`. CSS Text 4 exempts them from what `keep-all` takes away, and `manual` is the value for this |
