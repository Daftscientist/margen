# HTML parser: U+0000 and U+FFFD handling and the frameset-ok flag

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-html-nul-and-frameset-ok`. Rank 36 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 13 (13 WPT cases) (all pass now; the list file is removed) |
| First goal (stage) | document |
| Crates | `htmlparse`, `markdom` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The tokenizer replaces a NUL it meets in the data state with U+FFFD where the standard emits NUL and lets the tree builder drop it ("a&lt;\0b" must give "a&lt;b"), drops NUL where the tests expect U+FFFD to be kept (innerHTML in style, title, textarea, xmp, svg path, MathML), and a character reference to U+0000 or a replacement character does not clear frameset-ok, so a following &lt;frameset> is accepted.

### Brief

1. Compare each NUL path of the tokenizer with the table in plain-text-unsafe.dat and fix the state-by-state behaviour.
2. Clear frameset-ok for U+FFFD from a reference and for NUL replaced in foreign content (tests19.dat and the svg cases).

Note: 13 cases: plain-text-unsafe.dat (9) and tests19.dat (4). These .dat files hold raw NUL bytes; if the harness drops them somewhere before the parser, part of this group is a harness problem; check by printing the code points the parser receives.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done 2026-12-22 (`gap-parser-anim`). All 13 tests pass in the engine job, with no regression (web-platform-tests 17,567 to 17,593 of 19,302 together with the other groups of the package; "HTML parsing and serialization" is 1,941 of 1,941).

- The tokenizer's data and CDATA states buffer a NUL as NUL when the tree builder forces the replacement (foreign content), and drop it otherwise, so "a<\0b" gives "a<b" and svg or MathML text turns NUL into U+FFFD.
- A real U+FFFD clears frameset-ok (the old helper counted it with whitespace); NUL from foreign content does not.
- A fragment's context element (`style`, `title`, `textarea`, `xmp`, `iframe`, `noembed`, `noframes`, and `noscript` with scripting) now forces the replacement before the first token, which the tree builder used to set only after the first one. The same call sets whether CDATA sections are allowed, so an svg or MathML context takes `<![CDATA[` from the first token.

Files changed: `HTMLTokenizer.cpp` (htmlparse) and `HTMLTreeBuilder.cpp` (markdom).

### Done when

- every test of the group's list passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/htmlparse/native/Source/WebCore/html/parser/HTMLTokenizer.cpp`
- `crates/markdom/native/Source/WebCore/html/parser/HTMLTreeBuilder.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
