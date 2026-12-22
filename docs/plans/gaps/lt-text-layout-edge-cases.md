# Text layout singletons

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-text-layout-edge-cases`. Rank 62 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 10 (10 LayoutTests); the list is [tests/lt-text-layout-edge-cases.txt](tests/lt-text-layout-edge-cases.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `textshape` |
| Effort estimate | 4 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

Ten unrelated differences: all-small-caps with whitespace, combining marks, empty shadow, trailing content trimming, bidi image alt text (2), the baseline of nested inline boxes, a line break between text nodes, space width and keep-all.

### Brief

1. Triage each; split into packages by cause.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: `fast/text/empty-trailing-content-trimming.html`, `fast/text/image-alt-text-bidi.html`, `fast/text/incorrect-baseline-with-nested-inline-box.html` pass in the engine job since the default serif has the vertical metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), and left the list. Tests that remain: 7. The change was in the font, so the cause above still stands for them.

### Result

Done on 2026-12-22 (package `gap-inline-floats`): 3 of 10 pass. Every test was rendered next to its reference. The list keeps the 7 tests that do not pass in this tree.

| Test | Cause | State |
|---|---|---|
| `empty-trailing-content-trimming`, `image-alt-text-bidi`, `incorrect-baseline-with-nested-inline-box` | The vertical metrics of the default font. | Pass since group 16. |
| `all-small-caps-whitespace` | Needs Avenir Next, a font of macOS. | Fails, also in WebKit trunk ([177936](https://webkit.org/b/177936)). |
| `combining-mark-paint` | The mark is drawn, but at 1000px the glyph of Noto Serif does not cover the whole box as the font of the test does. | Fails, also in WebKit trunk ([160248](https://webkit.org/b/160248)). |
| `empty-shadow` | 723 pixels differ by at most 2 levels; the test allows 1. Paint, not layout. | Fails. |
| `image-alt-text-bidi-2` | Anti-aliasing of the same glyphs: 203 pixels differ, the test allows 187. | Fails, also in WebKit trunk ([223416](https://webkit.org/b/223416)). |
| `line-break-between-text-nodes-latin1` | The word with a soft hyphen fits into 100px in the default font, so it does not break; the reference has the break written in. Passes with Liberation Serif. | Fails. The layout is right for this font. |
| `space-width` | The letter with the combining accent is drawn in another font than the rest, which changes its width and the height of the line; the reference has the precomposed letter. | Fails. Font fallback, not layout. |
| `word-break-keep-all` | The machine has no font with these Korean syllables. The boxes for missing glyphs are narrower than the syllables, so the lines break elsewhere. | Fails, also in WebKit trunk ([146724](https://webkit.org/b/146724)). |

### Done when

- every test of [tests/lt-text-layout-edge-cases.txt](tests/lt-text-layout-edge-cases.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `boxlayout-2 and g5-modern`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths
