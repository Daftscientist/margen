# font-size-adjust: from-font reads the fallback font in the WPT runner

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-web-font-in-runner`. Opened by the package `gap-style-builder` (2026-12-22) with three cases of [css-computed-value-keywords](css-computed-value-keywords.md), whose first cause (a computed value that keeps the keyword) was wrong.

| | |
|---|---|
| Tests in this group | 3 (3 WPT cases); the list is [tests/wpt-web-font-in-runner.txt](tests/wpt-web-font-in-runner.txt) |
| First goal (stage) | harness issue |
| Crates | none (the test runner or the test lists) |
| Effort estimate | 1.5 days |
| How sure the cause is | checked |
| Status | done (`gap-test-fonts`, 2026-12-22): 3 of 3 pass |

### Cause

`css/css-fonts/parsing/font-size-adjust-computed.html` declares `@font-face { font-family: ahem-ex-500; src: url(ahem-ex-500.otf) }`, sets `#target { font-family: ahem-ex-500 !important; font-size: 1000px }` and waits for `document.fonts.load("1000px ahem-ex-500")` before it checks that `font-size-adjust: from-font` computes to the font's own aspect value ("0.5"; "cap-height 0.5" for `cap-height from-font`). `margen_wpt` loads the page's markup and style sheets but starts no load for a font source (the crates install no resource loader, [STUBS.md](../../STUBS.md), "Loads started by style"), so the family falls back to the default font and `from-font` reads its metrics:

- `from-font`: computed "0.536", expected "0.5"
- `ex-height from-font`: computed "0.536", expected "0.5"
- `cap-height from-font`: computed "cap-height 0.714", expected "cap-height 0.5"

The engine's code for the value is right: it keeps `from-font` in the style and resolves it against the primary font when the value is read (`FontSizeAdjust::resolvedMetricValue`). The case `ic-height from-font`, which expects "ic-height 1" for a font without ideographic metrics, passes.

### Result

- `wpt_cases.py` reads each `document.fonts.load("...")` call of a page that has one literal argument, and gives the fonts to every case of the page. `margen_wpt` makes the same call on the document's font face set after it has loaded the page, and waits for the loads. The file provider of the runner already served the font file.
- `font-size-adjust-computed.html` is the only page of the subset that this changes.
- `ic-height from-font` passed before for the wrong reason: the default font has no ideograph, and the engine then answers 1. With the right font it gave 0.999998. Skia measures text above 256px at 64px and scales the result up, which loses two millionths. `textshape` now measures text without that error (`skiaGlyphAdvances`, with tests), and the case passes. The [decision](../../DECISIONS.md#2026-12-22-the-reference-tests-use-the-bundled-fonts-and-the-system-font-is-sans-serif) says what else that changed.
- The cases with a comparison function (`ch-width`, `ic-width`) are still left out: only JavaScript can run them.

### Brief

1. Let the runner give the engine the font: for a case whose page has an `@font-face` with a file source in the WPT checkout, read the file and register it with the document's font face set (the host side of `FontFace` loading, as a host program would), then run the case. Keep the order the test uses: the font is available before the first value is read.
2. Check the three values; they confirm that the OS/2 metrics of the font are read as the test expects (ex-height and cap-height 0.5em).
3. Other tests with a web font in the subset use the same path; list them in this brief when the run shows which.

### Done when

- every test of [tests/wpt-web-font-in-runner.txt](tests/wpt-web-font-in-runner.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/Margen/wpt.cpp`, `scripts/verify/wpt_cases.py`
- `tests/wpt/README.md`

### Read only

- [the conformance gap list](../conformance-gaps.md) and the engine result in `build/.margen-engine/result/`
- `crates/cssstyle/native/Source/WebCore/style/conversion/StyleFontSizeAdjust+Conversion.cpp`
