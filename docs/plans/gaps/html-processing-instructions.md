# HTML parser: &lt;?...> makes a processing instruction, not a comment

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-html-processing-instructions`. Rank 11 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 88 (88 WPT cases); the list is [tests/html-processing-instructions.txt](tests/html-processing-instructions.txt) |
| First goal (stage) | document |
| Crates | `htmlparse`, `markdom`, `domtree` |
| Effort estimate | 3 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

The expected trees contain a processing-instruction node for markup such as "&lt;?something>" or "&lt;body>&lt;?a-b-c data>"; the engine turns it into a comment (a bogus comment), as the older HTML parsing algorithm does.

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
