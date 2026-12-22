# HTML parser: &lt;?...> makes a processing instruction, not a comment

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-html-processing-instructions`. Rank 11 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 88 (88 WPT cases); the list is [tests/html-processing-instructions.txt](tests/html-processing-instructions.txt) |
| First goal (stage) | document |
| Crates | `htmlparse`, `markdom`, `domtree` |
| Effort estimate | 3 days |
| Status | done (2026-12-22) |
| How sure the cause is | checked (the expected trees of all 88 cases read against the tokenizer and tree builder; the rule below is derived from them) |

### Cause

The expected trees contain a processing-instruction node for markup such as "&lt;?something>" or "&lt;body>&lt;?a-b-c data>"; the engine turns it into a comment (a bogus comment), as the older HTML parsing algorithm does.

### The rule the tests expect

Worked out from every case in `processing-instructions.dat`, `tests1.dat` and `html5test-com.dat` (the WPT copy is newer than the one WebKit imports, and no spec text was available offline, so this is derived from the expected trees):

1. After `&lt;?` the tokenizer reads a *target*: an ASCII letter or `_`, then any run of ASCII letters, digits, `-` and `_`.
2. The target must end at white space (tab, line feed, form feed, space), at `?` or at `>`. Any other character (`$`, `:`, `.`, `@`, a non-ASCII character, and so on) means the markup is not a processing instruction: it stays a bogus comment, with the data `?` followed by everything up to `>` (`&lt;?a$>` gives the comment `?a$`).
3. A target that does not start with a letter or `_` (`&lt;?1st-place>`, `&lt;?-x>`, `&lt;? >`) is a bogus comment too.
4. A target that begins with `xml` in any letter case (`xml`, `XML-stylesheet`, `xML`) is a bogus comment: names starting with `xml` are reserved in XML.
5. Otherwise it is a processing instruction. The *data* is everything after the target up to the first `>`, with leading white space dropped and one trailing `?` dropped if the data ends with it. So `&lt;?hey   there?>` has the data `there`, `&lt;?hey?there>` has `?there`, `&lt;?good?>` has an empty data, `&lt;?t d > ?>` has the data `d ` (the trailing space stays) followed by the text ` ?>`.
6. The end of the input inside a processing instruction, or right after `&lt;?`, drops the markup: no node at all (`&lt;body>&lt;?start data` gives an empty body). A `&lt;?` followed by white space and then the end of the input is still the bogus comment.
7. Inside `&lt;script>`, `&lt;style>`, `&lt;textarea>` and `&lt;title>` the text is unchanged, as before.

The tree builder inserts the node wherever it inserts a comment today: after `&lt;html>`, in `&lt;head>`, in tables, in templates (into the content fragment), after `&lt;/body>` and `&lt;/html>`, and before the root element in the initial modes.

### What was done

Status: done on 2026-12-22. All 88 tests pass in the engine job (web-platform-tests 14,345 to 14,433 of 16,146; LayoutTests unchanged at 926 of 1,108; no regression). The cause was confirmed first by reading the expected trees against the tokenizer; the 88 cases are the 84 of `processing-instructions.dat` that failed plus 4 in `html5test-com.dat` and `tests1.dat`.

- **Tokenizer** (`HTMLTokenizer.cpp`, `HTMLToken.h`): "<?" starts a `ProcessingInstruction` token. It is read inside the bogus comment state, with the token's type telling the two apart, because the list of tokenizer states is in `HTMLTokenizer.h`, which this package did not own. Markup that is not a processing instruction is turned into the bogus comment it used to be, with the text read so far, so the comment text is exactly what the old rule gave.
- **Tree builder** (`AtomHTMLToken.h`, `HTMLConstructionSite`, `HTMLTreeBuilder.cpp`): the token goes where a comment goes, in every insertion mode and in foreign content; the three `insertComment` functions of the construction site take both token types.
- **htmlparse** (`htmlparse_ffi.cpp`, `lib.rs`): `Token::ProcessingInstruction { target, data }`, with tests and a line in the crate's README. The shim also had a bug that mattered here: it never gave the tokenizer the end-of-file marker that the document parser appends, so any markup cut off by the end of the input (an unfinished comment, tag or processing instruction) was lost instead of finished or dropped by its rule. It now appends the marker.
- **`wpt.cpp`** already printed the node as `<?target data?>`; `ProcessingInstruction.cpp` needed no change (a target starting with `xml` never reaches it, so `xml-stylesheet` is not handled in HTML).

One thing in the rule the tests do not decide: a target that starts with `xml` is a bogus comment from its third letter on, so `<?xml` followed by the end of the input gives a comment, while `<?xm` followed by the end gives nothing. See [DECISIONS.md](../../DECISIONS.md#2026-12-22-html-processing-instructions-are-nodes-and-targets-starting-with-xml-stay-comments).

### Brief

1. Read processing-instructions.dat to get the exact rule for where the target ends and what the data is, including "&lt;?" followed by end of file (tests1.dat).
2. Add a processing-instruction token to the tokenizer and have the tree builder insert a ProcessingInstruction in every insertion mode that currently inserts the bogus comment.
3. Check the html5lib printer in wpt.cpp prints the node as "&lt;?target data?>".

Note: 84 of the cases are in processing-instructions.dat, 4 in html5test-com.dat and tests1.dat. The expectations follow a newer rule than WebKit 2.54.3; no upstream expectation file lists them because WebKit imports an older copy of the tests.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/html-processing-instructions.txt](tests/html-processing-instructions.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

Before the work, these files, and four more that the first attempt could not edit (`AtomHTMLToken.h`, `HTMLConstructionSite.h`, `htmlparse_ffi.cpp`, `htmlparse/src/lib.rs`):

- `crates/htmlparse/native/Source/WebCore/html/parser/HTMLTokenizer.cpp`
- `crates/htmlparse/native/Source/WebCore/html/parser/HTMLToken.h`
- `crates/markdom/native/Source/WebCore/html/parser/HTMLTreeBuilder.cpp`
- `crates/markdom/native/Source/WebCore/html/parser/HTMLConstructionSite.cpp`
- `crates/domtree/native/Source/WebCore/dom/ProcessingInstruction.cpp`
- `webkit/Source/Margen/wpt.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
