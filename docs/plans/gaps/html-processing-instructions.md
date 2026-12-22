# HTML parser: &lt;?...> makes a processing instruction, not a comment

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-html-processing-instructions`. Rank 11 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 88 (88 WPT cases); the list is [tests/html-processing-instructions.txt](tests/html-processing-instructions.txt) |
| First goal (stage) | document |
| Crates | `htmlparse`, `markdom`, `domtree` |
| Effort estimate | 3 days |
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

### Why this package could not finish

The cause is confirmed, but the fix needs a new token type, and the files that must change for that are outside this package's `owned_paths`. Nothing was changed in code, so the build is exactly as before. A follow-up package needs to own, besides the paths in "May edit":

- `crates/markdom/native/Source/WebCore/html/parser/AtomHTMLToken.h`: the constructor from `HTMLToken` switches over every token type and has no case for a processing instruction, so a new type there would reach `ASSERT_NOT_REACHED`; it also needs the target and the data.
- `crates/markdom/native/Source/WebCore/html/parser/HTMLConstructionSite.h`: the three `insertComment` functions need a processing-instruction counterpart (`attachLater` is private, so the tree builder cannot create the node itself).
- `crates/htmlparse/shim/htmlparse_ffi.cpp` and `crates/htmlparse/src/lib.rs`: the token list the Rust API returns switches over the token types; it needs a `Token::ProcessingInstruction { target, data }` (and a test and a line in the crate README, which lists the tokens).

Doing it without those files would mean hiding the node inside a comment token, which cannot be told apart from a real comment, so it was not done.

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

The list below is not enough; see "Why this package could not finish" above for the four more files the work needs.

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
