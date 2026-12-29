# Ruby: rb, rtc and pairing by position

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-html-ruby-pairing`. Group 190, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 57 (57 WPT reftests); the list is [tests/html-ruby-pairing.txt](tests/html-ruby-pairing.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `stylecompose` |
| Effort estimate | 5 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

Each of these pages must differ from pictures of ruby that is paired wrongly, and looks exactly like one of them. The engine pairs an annotation with the text directly before it. It has no ruby text container (`<rtc>`) and does not treat `<rb>` as a base, so in a ruby that lists its bases first and its annotations after, all the annotations go to the last base.

Examples: `html-ruby-extensions/html-ruby-005.html`, `html-ruby-extensions/html-ruby-312.html`.

**The parser's part is done** (checked 2026-12-25 by `document-crates`). The tree builder closes `<rb>`, `<rt>`, `<rp>` and `<rtc>` as the HTML Standard says, so the document has the right elements in the right place; `htmlparse` and `markdom` have nothing to change. What is left is the boxes and the pairing, in `stylecompose` and `boxlayout`.

### Brief

1. Build base and annotation containers for `<rb>`, `<rt>` and `<rtc>`, as the CSS Ruby box model says.
2. Pair the bases and the annotations by position, and span an annotation when it has more bases.
3. Ignore `<rp>` while pairing.

### Done when

- every test of [tests/html-ruby-pairing.txt](tests/html-ruby-pairing.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/ruby/RubyFormattingContext.cpp`
- `crates/stylecompose/native/Source/WebCore/stylecompose/`
- tests next to the code you change, and this brief if the cause turns out to be different
