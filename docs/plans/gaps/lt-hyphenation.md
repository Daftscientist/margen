# Hyphenation (hyphens: auto and soft hyphen rendering)

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-hyphenation`. Rank 66 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 9 (9 LayoutTests); the list is [tests/lt-hyphenation.txt](tests/lt-hyphenation.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `textshape` |
| Effort estimate | 4 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

The tests that are left have the line breaks of another dictionary or another font written into the reference. English text is hyphenated with the TeX patterns for American English, built into `Hyphenation.cpp`. The group was opened because nothing was hyphenated; that is fixed.

### Brief

1. British English needs the TeX patterns `hyph-en-gb`, which are not in the repository or the pinned suites. Adding them needs the file with a licence that allows shipping it, and a table by language in `Hyphenation.cpp`. It would make no test of this group pass; it is one of two differences in the dump test `hyphenate-locale`.

### Result

Done on 2026-12-22 (package `gap-inline-floats`): 3 of 9 pass. The cause was right. `Hyphenation.cpp` now has the TeX patterns for American English ([DECISIONS.md](../../DECISIONS.md#2026-12-22-hyphenation-with-the-tex-patterns-for-english-built-in)); other languages are still not hyphenated ([STUBS.md](../../STUBS.md#hyphenation-2026-12-22)). The 3 tests that pass without a patch left the list; 6 remain.

| Test | Cause | State |
|---|---|---|
| `hyphenation-when-overflow-wrap-is-break-word`, `min-content-width-with-hypens`, `overflowing-content-with-hypens` | No hyphenation. | Pass. |
| `simple-line-hyphens-with-word-letter-spacing` | The line breaks are written into the reference and depend on the widths of the font. Passes with Liberation Serif. | Fails. The layout is right for this font. |
| `simple-line-hyphens-with-text-align` | As above. The test also asks for a minimum difference (1,099 pixels), which an engine that renders both pages alike does not have. | Fails. |
| `simple-line-layout-hyphen-limit-before`, `-limit-lines`, `simple-line-layout-hyphenation-constrains` | The reference has the breaks of the dictionary of macOS written in: "ses-quipedalian", "lumi-nescent", "locu-tion". The TeX patterns give "sesquipedalian", "lu-minescent", "lo-cution". | Fail, also in WebKit trunk. |
| `simple-line-layout-hyphen-limit-after` | The same. | Fails. |

Looked at again on 2026-12-23 with the test fonts (package `gap-text-fonts-g`): the causes are the same, and no test moved.

#### Render tree dump tests

Seven [render tree dump tests](../../../tests/layouttests/dumps/README.md) use `hyphens: auto` too. They are not in the list of this group. They set `-webkit-locale: 'en_US'`, with an underscore, and at first were not hyphenated: `canHyphenate` compared that name with `equalLettersIgnoringASCIICase`, which sets the lower-case bit of every character and so can never match an underscore. `en` and `en-US` worked. It uses `equalIgnoringASCIICase` for that name now, and 5 of the 7 are exact.

| Test | State |
|---|---|
| `hyphenate-avoid-orphaned-word`, `hyphenate-character`, `hyphenate-first-word`, `hyphenate-limit-before-after`, `hyphens` | Exact. |
| `hyphenate-locale` | Same tree only. `en_US` is hyphenated, but WebKit's dictionaries give "reciproc-ity" and the TeX exceptions "reci-procity". The lines in `en_GB` are not hyphenated, because there are no British patterns. |
| `hyphenate-limit-lines` | Same tree only. Margen breaks "Re-public", as TeX does. libhyphen does not match the capital, so WebKitGTK leaves "Republic" whole there. With that behaviour tried in Margen, the test was exact; it is not kept, because it hyphenates capitalized words worse ([DECISIONS.md](../../DECISIONS.md#2026-12-22-hyphenation-with-the-tex-patterns-for-english-built-in)). |

### Done when

- every test of [tests/lt-hyphenation.txt](tests/lt-hyphenation.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/platform/text/Hyphenation.cpp`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `boxlayout-2 and g5-modern`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths
