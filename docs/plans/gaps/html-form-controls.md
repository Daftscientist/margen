# Form controls: base appearance, customizable select, and empty controls

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-html-form-controls`. Group 213, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 50 (50 WPT reftests); the list is [tests/html-form-controls.txt](tests/html-form-controls.txt) |
| First goal (stage) | style |
| Crates | `cssstyle`, `boxlayout`, `paintcompose` |
| Effort estimate | 8 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 112 in the [conformance gap list](../conformance-gaps.md) |

### Cause

About half need `appearance: base` or `base-select`, which `CSSAppearanceBaseEnabled` leaves off. The others are the size of an empty list box, the display of options, and tests that ask for a difference Margen does not draw: `appearance: none` on `<meter>`, and the `switch` attribute of a checkbox.

Examples: `css/css-forms/button-base-appearance-rendering.html`, `html/rendering/widgets/input-checkbox-switch-states-checked.html`.

### Brief

1. Decide whether base appearance is in scope before the work; it is a style sheet and new pseudo-elements.
2. Fix `appearance: none` on `<meter>` and the empty list box first: both are small.

### Done when

- every test of [tests/html-form-controls.txt](tests/html-form-controls.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/Margen/Engine.cpp`
- `crates/cssstyle/native/Source/WebCore/style/theme/`
- tests next to the code you change, and this brief if the cause turns out to be different
