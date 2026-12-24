# Vertical writing mode text

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-vertical-text`. Rank 68 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 (6 LayoutTests); the list is [tests/lt-vertical-text.txt](tests/lt-vertical-text.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `textshape` |
| Effort estimate | 3 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

Upright glyph orientation, multi-codeunit clusters, synthesized italic and decoration lines in vertical-rl text.

### Brief

1. Diff and triage the 6 tests one by one.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: `fast/text/international/synthesized-italic-vertical.html` passes in the engine job since the default serif has the vertical metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), and left the list. Tests that remain: 5. The page passes when a slanted glyph stays outside a fixed clip rectangle, and the new metrics moved the glyph; the drawing of synthesized italics is unchanged. Both pages are white, so the test does not join `tests/layouttests/pass.txt`.

### Result

Done on 2026-12-22 (package `gap-inline-floats`): 1 of 6 passes. Every test was rendered next to its reference. `synthesized-italic-vertical` matches on two white pages, which the runner does not count as a pass. The list keeps the tests that do not pass and that no other group has.

| Test | Cause | State |
|---|---|---|
| `decorating-box-vertical-rl` | `GraphicsContext::computeLineBoundsAndAntialiasingModeForText` rounds the device y coordinate up. In vertical text that is the direction of the line, so two pieces of an underline are 1px apart (100 pixels). | Passes since the merge of `gap-inline-floats`. |
| `cjk-multi-codepoint-cluster-vertical` | No font has the pair of characters, so two boxes for missing glyphs are drawn, below each other in the vertical text and side by side in the reference. | Fails, also in WebKit trunk. |
| `multiple-codeunit-vertical-upright`, `-2` | The upright glyph is offset from the glyph of the horizontal reference by the vertical origin of the font. | Fail, also in WebKit trunk ([211940](https://webkit.org/b/211940)). Moved to [group 160](lt-upright-vertical-origin.md) on 2026-12-23. |
| `text-underline-vertical-first-line-decoration` | The first line is too long for the page in the default font and wraps. The test decorates the first line only, the reference the whole sentence. Matches with Liberation Serif, whose letters are narrower. | Fails. The layout is right for this font. |

### Done when

- every test of [tests/lt-vertical-text.txt](tests/lt-vertical-text.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `boxlayout-2 and g5-modern`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths
