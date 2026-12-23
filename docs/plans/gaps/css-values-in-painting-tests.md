# Newer CSS values that painting tests use

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-values-in-painting-tests`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 28 (28 WPT reftests); the list is [tests/css-values-in-painting-tests.txt](tests/css-values-in-painting-tests.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 9 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |

### Cause

The declarations are not parsed, or their computed value is the old one, so the pages are painted without them.

### Brief

Nothing to do in painting before these are there:

| Tests | What is missing |
|---|---|
| `cross-fade-*`, `image-color-cross-fade` (7) | `cross-fade()` with more than two images, with colours, and with optional percentages, as an image that is painted |
| `css-image-fallbacks-and-annotations*` (5) | `image()` with fallbacks and a colour |
| `object-view-box-*` (6) | the property `object-view-box` |
| `css-color-4-colors-with-calc-default-to-oklab-gradient`, `relative-color-default-to-oklab-gradient` | a gradient with a stop that is not a legacy colour is interpolated in Oklab by default |
| `conic-gradient-calc-angle-percentage`, `conic-gradient-math-function-percentage` | `calc()` that adds an angle and a percentage |
| `border-radius-side-shorthands-*` | `border-top-radius` and the other three |
| `clip-border-area-text` | `background-clip: border-area text` |
| `clip-path-polygon-014` | `polygon(round <length>, ...)` |
| `at-color-profile-001` | `@color-profile` |
| `deprecated-sameas-002` | the deprecated system colours are the same as the colours that replace them |

### Done when

- every test of [tests/css-values-in-painting-tests.txt](tests/css-values-in-painting-tests.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/`
- `crates/cssstyle/`
