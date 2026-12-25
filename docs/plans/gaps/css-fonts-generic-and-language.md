# Generic families the test fonts do not have, and fonts by language

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-fonts-generic-and-language`. Group 181, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 17 (17 WPT reftests) when it was opened; 9 left in [tests/css-fonts-generic-and-language.txt](tests/css-fonts-generic-and-language.txt) |
| First goal (stage) | harness issue |
| Crates | `fontcore` |
| Effort estimate | 1 day |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Related groups | 2, 50, 97 in the [conformance gap list](../conformance-gaps.md) |

### Cause

These pages must differ from the same text in the default font: `ui-monospace`, `ui-serif`, `ui-rounded`, `system-ui` for Chinese, Japanese, Arabic and Urdu. The test fonts give the same face for both. `font-language-override` changes a ligature that the font does not have for that language.

Examples: `css/css-fonts/font-default-04.html`, `css/css-fonts/standard-font-family-14.html`.

### Brief

1. Decide for each generic family whether Margen maps it to a face of its own; `ui-monospace` to the monospace font is an easy one.
2. Record the others in `docs/STUBS.md` as fonts the tests need.

### Result (`gap-css-f`, 2026-12-24)

11 of 17 pass with the package's changes outside its paths, 6 without them.

The cause was half right: the test fonts do have a face for most of these pages, but the engine did not ask for it.

- **`cursive` and `fantasy`** were no font at all when the font that the settings name is not installed. A generic family always gives a font now: that of the settings, else the font that the system has for the family, else the standard font.
- **`ui-serif` and `ui-monospace`** are `serif` and `monospace`, and `ui-rounded` is the system font. No desktop has a setting for them.
- **`system-ui`** shows Arabic, Hebrew, Devanagari, Chinese, Japanese and Korean pages in the font the system has for that script, after its own face.

What is left:

| Test | Cause |
|---|---|
| `font-language-override-01`, `-02` | The value is read and computed, and shaping does not use it. Moved to group 270 ([font-language-override in shaping](css-font-language-override-shaping.md)) |
| `standard-font-family-11`, `-14` | The page wants `ui-serif` to look different from `serif`. The test fonts have one serif family, and both keywords give it, which the specification allows |
| `system-ui-ja-vs-zh` | Needs a Japanese and a Chinese drawing of the same characters. The bundled subset has one ([margen-fonts](../../../crates/support/margen-fonts/README.md)) |
| `font-unicode-PUA-primary-font` | Needs private-use characters in the page's first font. The test fonts that stand in for Arial and Times have none ([tests/fonts](../../../tests/fonts/README.md#what-changed-when-the-runners-stopped-using-the-machines-fonts)) |

### Done when

- every test of [tests/css-fonts-generic-and-language.txt](tests/css-fonts-generic-and-language.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/margen-fonts/`
- `crates/support/fontcore/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different
