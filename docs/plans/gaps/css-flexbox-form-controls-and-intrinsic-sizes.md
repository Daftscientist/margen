# Flexbox: aspect ratios, form controls and intrinsic sizes of items

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-flexbox-form-controls-and-intrinsic-sizes`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 14 (14 WPT reftests); the list is [tests/css-flexbox-form-controls-and-intrinsic-sizes.txt](tests/css-flexbox-form-controls-and-intrinsic-sizes.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `rendertree` |
| Effort estimate | 6 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

The size of a flex item comes from a width or height that is not the one of the specification:

- `checkbox-*`, `stretch-flex-item-*`: the theme gives checkboxes and radio buttons a fixed size that overrides the flexed or stretched one.
- `aspect-ratio-*`, `flex-item-aspect-ratio-svg-use-symbol-001`, `flex-minimum-width-flex-items-015`, `align-self-016`, `flexbox_align-items-stretch-3`: the size through the aspect ratio does not use the stretched or limited cross size.
- `flex-base-size-ignores-max-width`: the content size of an item comes from `computeIntrinsicLogicalWidthContributions`, where `max-width` is applied already; the flex base size must not have it.
- `flex-container-max-content-001`, `-min-content-001`: the intrinsic size of a column container does not wrap at its maximum height.
- `flex-item-min-block-size-intrinsic-max-block-size`: an intrinsic `max-height` does not limit the automatic minimum size.
- `content-height-with-scrollbars`: the height of a scrollbar is counted twice.

### Brief

1. Give the theme a way to say that a size is only the preferred one; three tests depend on it.
2. Split the intrinsic size of a box from its contribution with `min-width` and `max-width`, for the flex base size.

### Done when

- every test of [tests/css-flexbox-form-controls-and-intrinsic-sizes.txt](tests/css-flexbox-form-controls-and-intrinsic-sizes.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/formattingContexts/flex/`
- `webkit/Source/WebCore/layout/algorithms/g5/f/`
- `crates/rendertree/native/Source/WebCore/rendering/RenderFlexibleBox*`
