# Painting tests that fail before painting: style, layout and SVG images

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-style-and-layout-in-painting-tests`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 9 (9 WPT reftests); the list is [tests/style-and-layout-in-painting-tests.txt](tests/style-and-layout-in-painting-tests.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `cssstyle` |
| Effort estimate | 4 days |
| How sure the cause is | probable (the tests were rendered next to their references) |

### Cause

Singletons whose cause is in style, layout or the document of an SVG image.

### Brief

| Tests | Cause | Owner |
|---|---|---|
| `inline-opacity-float-child` | A float inside an inline with `opacity` is not painted with the inline's layer. | `rendertree` |
| `currentcolor-003` | `currentcolor` on the box decorations of an inline ignores the colour of `::first-line`. | `cssstyle` |
| `color-svg-visited` | `currentcolor` in the filters and gradients of an SVG in a link takes the wrong one of the `:link` and `:visited` colours. | `cssstyle` |
| `border-image-color-scheme` | An SVG image does not take the `color-scheme` of the element that shows it. | `svg-render` |
| `first-letter-space-not-selected` | `::first-letter` takes a space that is not collapsed as its letter. | `rendertree` |
| `mix-blend-mode-in-svg-image` | Blending inside an SVG that is used as an image has no effect. | `svg-render` |
| `object-fit-none-svg-*` | An SVG image with only one of its sizes gets the size of its box and not the default 300 by 150. | `rendertree` |

### Done when

- every test of [tests/style-and-layout-in-painting-tests.txt](tests/style-and-layout-in-painting-tests.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/`
- `crates/cssstyle/native/`
