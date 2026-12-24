# Flexbox: aspect ratios, form controls and intrinsic sizes of items

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-flexbox-form-controls-and-intrinsic-sizes`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 6 (6 WPT reftests), of 12 at the start; the list is [tests/css-flexbox-form-controls-and-intrinsic-sizes.txt](tests/css-flexbox-form-controls-and-intrinsic-sizes.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `rendertree` |
| Effort estimate | 6 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Result | Done. 6 of 6 pass (`gap-layout-f`, 2026-12-23). The other six tests moved to the groups that own their cause. |

### Cause

The size of a flex item comes from a width or height that is not the one of the specification:

- `aspect-ratio-*`, `flex-minimum-width-flex-items-015`, `align-self-016`, `flexbox_align-items-stretch-3`: the size through the aspect ratio does not use the stretched or limited cross size.
- `flex-base-size-ignores-max-width`: the content size of an item comes from `computeIntrinsicLogicalWidthContributions`, where `max-width` is applied already; the flex base size must not have it.
- `flex-item-min-block-size-intrinsic-max-block-size`: an intrinsic `max-height` does not limit the automatic minimum size.

### Brief

1. Split the intrinsic size of a box from its contribution with `min-width` and `max-width`, for the flex base size.

### What was done

The six tests of the list pass: the size through an aspect ratio uses the stretched or limited cross size, the flex base size no longer has `max-width` in it, and an intrinsic `max-height` limits the automatic minimum size.

Six tests are in other groups now:

| Tests | Cause | Group |
|---|---|---|
| `checkbox-aspect-ratio-calc-height-in-flex`, `stretch-flex-item-checkbox-input`, `stretch-flex-item-radio-input` | The theme writes a fixed size into the style of the control, before layout. | [112](grid-form-control-items.md) |
| `flex-container-max-content-001`, `-min-content-001` | The standard counts an item with the larger of its content and its set width; WebKit and Chrome use the set width. The first guess, about wrapping in a column container, was wrong. | [150](css-flexbox-content-contributions.md) |
| `content-height-with-scrollbars` | The test needs scroll bars that take up space, and ours lie over the content. The height of a scroll bar is not counted twice, as the first guess said. | [151](tests-with-classic-scrollbars.md) |

### Done when

- every test of [tests/css-flexbox-form-controls-and-intrinsic-sizes.txt](tests/css-flexbox-form-controls-and-intrinsic-sizes.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/formattingContexts/flex/`
- `webkit/Source/WebCore/layout/algorithms/g5/f/`
- `crates/rendertree/native/Source/WebCore/rendering/RenderFlexibleBox*`
