# Generic families the test fonts do not have, and fonts by language

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-fonts-generic-and-language`. Group 181, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 17 (17 WPT reftests); the list is [tests/css-fonts-generic-and-language.txt](tests/css-fonts-generic-and-language.txt) |
| First goal (stage) | harness issue |
| Crates | `fontcore` |
| Effort estimate | 1 day |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 2, 50, 97 in the [conformance gap list](../conformance-gaps.md) |

### Cause

These pages must differ from the same text in the default font: `ui-monospace`, `ui-serif`, `ui-rounded`, `system-ui` for Chinese, Japanese, Arabic and Urdu. The test fonts give the same face for both. `font-language-override` changes a ligature that the font does not have for that language.

Examples: `css/css-fonts/font-default-04.html`, `css/css-fonts/standard-font-family-14.html`.

### Brief

1. Decide for each generic family whether Margen maps it to a face of its own; `ui-monospace` to the monospace font is an easy one.
2. Record the others in `docs/STUBS.md` as fonts the tests need.

### Done when

- every test of [tests/css-fonts-generic-and-language.txt](tests/css-fonts-generic-and-language.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/margen-fonts/`
- `crates/support/fontcore/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different
