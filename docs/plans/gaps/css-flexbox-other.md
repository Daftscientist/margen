# Flexbox: safe alignment, paint order, vertical -webkit-box and text at fractions of a pixel

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-flexbox-other`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 9 (9 WPT reftests); the list is [tests/css-flexbox-other.txt](tests/css-flexbox-other.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `boxpaint` |
| Effort estimate | 4 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

Four causes:

- `abspos/flex-abspos-align-self-safe-outer-cb-*`: `safe` alignment of an absolutely positioned child looks at the flex container only, and must also look at the containing block outside it.
- `flexbox-paint-ordering-002`, `order/order-abs-children-painting-order`: layers are sorted in document order, and `order` must come first.
- `webkit-box-vertical-writing-mode`: `-webkit-box` in a vertical writing mode lays its text out horizontally.
- `css-box-justify-content`, `fieldset-baseline-alignment`, `flexbox-baseline-align-self-baseline-horiz-001`: text starts at a different fraction of a pixel than in the reference and has other edge pixels, as in [group 44](wpt-ref-subpixel-text-offset.md).

### Brief

1. Take the paint order first: collect the layers of a flex or grid container in the order of `order`.

### Done when

- every test of [tests/css-flexbox-other.txt](tests/css-flexbox-other.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`
- `crates/rendertree/native/Source/WebCore/rendering/RenderLayer.cpp`
