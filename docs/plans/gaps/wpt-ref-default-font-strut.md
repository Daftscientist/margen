# Inline content sits one pixel low with the default serif font

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-default-font-strut`. Rank 16 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 38 (38 WPT reftests); the list is [tests/wpt-ref-default-font-strut.txt](tests/wpt-ref-default-font-strut.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `textshape` |
| Effort estimate | 2 days |
| How sure the cause is | checked (the metrics measured, the fix verified in the engine job; see Result) |

### Cause

In the 35 tests the blocks use the browser default font; on the CI machine its ascent is 17px where the tests were made with 16px or less, so every inline-block and image in the line lands one pixel lower than its reference (a 1px shift of a 32px square: 64 or 128 pixels differ).

### Brief

1. Wait for the fonts-determinism package (bundled fonts); re-run the 35 tests. Tests that still fail after it are layout bugs and get their own triage line.
2. If the shift stays, compare the line-box strut with WebKit's: the strut uses the rounded ascent and descent of the primary font, and a rounding difference of one pixel is possible with the metrics from the bundled font.

Note: 35 tests: white-space-applies-to-001..015 (13), white-space-processing (18) and the four replaced-height-002 tests. Cause: the width of the diff and the 1px shift were measured; the font ascent value is the probable reason, not proved. The effort is for the check, not for a fix of the font choice.

Added 2026-12-22 (from group 77, [wpt-ref-inherited-em-lengths](wpt-ref-inherited-em-lengths.md)): margin-em-inherit-001, margin-percentage-inherit-001 and padding-em-inherit-001 of `css/CSS2/margin-padding-clear/`. They fail by the same font, in the other direction of the line box: the box's height contains an inline image in a block with a 16 to 40px font, and the green box ends one or two pixel rows too low (the descent of the strut is that of Noto Serif, the CI machine's `serif`, not of a Times-like font). The pixel rows and the check that the inherited lengths themselves are right are in that brief's Result. They are re-run with the other 35 after fonts-determinism.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done on 2026-12-22 (package `gap-font-strut`). The cause above is right, and it is the font, not the strut code: `RenderBlockFlow` and the line layout are unchanged.

**The metrics.** The default font and `serif` are Noto Serif, in the bundle and on the CI machine. At 16px its rounded ascent is 17px and its descent 5px. The tests are made with Times: an ascent of 14px and a line of 18px. With 17px of ascent, a 15px image (`inline-replaced-height-002`) sits 2px below the top of its line where the reference has it at the top, and a 16px inline-block in the white-space tests sits 1px low. At 40px the line under a 100px image should be 100 + 10 = 110px (`margin-em-inherit-001`); Noto Serif gives 112px.

**The fix.** Noto Serif stays the default serif, with its glyphs, widths and kerning, and is laid out with the vertical metrics of Times (`VerticalMetrics` in `SkiaFontBackend.h`, `SkiaFontFace::metrics`). The line gap of Times is counted in the descent, so a line stays as tall as the content area of its text. This holds for the default font and `serif` only: a page that names `Noto Serif`, and a host's own font that answers `serif`, keep the metrics of the file. The whole-engine build asks fontconfig for Noto Serif by name, so the choice does not depend on how the machine maps `serif`. Tests in `textshape` pin all of this.

**The engine job.** All 38 tests pass. Web-platform-tests go from 17,567 to 17,613 of 19,302 with no regression: the 38, and 8 more of the same kind. LayoutTests (non-blank passes) go from 1,135 to 1,162 of 1,385: 31 start to pass and 4 stop. The four are in [group 97](lt-default-font-metrics.md) with their cause. Twelve of the new passes were listed in other groups and left their lists, as did `fast/text/international/synthesized-italic-vertical`, which now passes on two white pages and is not counted here.

**Alternatives measured.** The table in [DECISIONS.md](../../DECISIONS.md#2026-12-22-the-default-serif-has-the-vertical-metrics-of-times) compares five variants, among them Liberation Serif, which this package tried first.

### Done when

- every test of [tests/wpt-ref-default-font-strut.txt](tests/wpt-ref-default-font-strut.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- `webkit/Source/WebCore/rendering/RenderBlockFlow.cpp`
- `tests/wpt/README.md`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `boxlayout-2 and g5-modern`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths
