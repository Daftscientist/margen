# Language-dependent font choice and shaping

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-locale-fonts`. Rank 50 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 12 (12 LayoutTests); the list is [tests/lt-locale-fonts.txt](tests/lt-locale-fonts.txt) |
| First goal (stage) | paint |
| Crates | `textshape` |
| Effort estimate | 3 days |
| How sure the cause is | checked (every test rendered next to its reference, and the tables of the fonts read; see the result below) |

### Cause

The tests need fonts that have other glyphs for a language, or the fonts and the settings of macOS. The first guess, that the font fallback has no list by language, was right for the tests that pass since the [test fonts](../../../tests/fonts/README.md#whole-engine-reference-tests); it is not the cause of the ones that are left.

### Brief

1. Nothing to build in the engine. A test passes when a font that has what it needs is among the test fonts, which needs a file that is not in the repository or the pinned suites.

Updated 2026-12-22 by the package `gap-font-strut`: `fast/text/ja-sans-serif.html` passes in the engine job since the default serif has the vertical metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), and left the list. Tests that remain: 11. The change was in the font, so the cause above still stands for them.

### Result

Closed on 2026-12-23 (package `gap-text-fonts-g`): 4 of 12 pass, all since the test fonts; the cause of each other test is checked. The engine passes the language to HarfBuzz, and a font with `locl` rules for it changes its glyphs.

| Test | Why it fails |
|---|---|
| `locale-shaping`, `locale-shaping-complex` | They compare text with and without `lang="lt"` and expect a difference. No font of the bundle or of the suite has Lithuanian (`LTH`) rules in its GSUB table, so there is none. |
| `bulgarian-system-language-shaping` | The test sets the system language in a header for WebKit's test runner (`language=bg`), and expects Bulgarian letter forms from the system font of macOS. No test font has Bulgarian rules. |
| `fallback-language-han-2` | Needs a Traditional Chinese font beside the Simplified one. The bundle has one Chinese and Japanese subset, without rules by language. |
| `international/system-language/han-quotes`, `jp-circled` | They set the system language in the same header, and expect the fonts macOS chooses for Chinese and Japanese. |
| `locale-shaping-3` | Expects `font-feature-settings: "locl" 0` to change nothing. The engine turns `locl` off, as the property says. |
| `line-break-with-locale` | The lines break in the right places. The reference has the height of three lines in a Japanese font of macOS written in: 76 pixels, where the test font gives 60. |

### Done when

- every test of [tests/lt-locale-fonts.txt](tests/lt-locale-fonts.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `fonts-determinism` owns part of the same paths; start after it merges or coordinate the paths
