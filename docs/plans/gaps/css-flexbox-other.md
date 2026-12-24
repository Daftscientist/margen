# Flexbox: safe alignment, paint order, vertical -webkit-box and text at fractions of a pixel

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-flexbox-other`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 3 (3 WPT reftests), of 9 at the start; the list is [tests/css-flexbox-other.txt](tests/css-flexbox-other.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `boxpaint` |
| Effort estimate | 4 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Result | Done. 3 of 3 pass (`gap-layout-f`, 2026-12-23). The other six tests moved to the groups that own their cause. |

### Cause

Two causes:

- `abspos/flex-abspos-align-self-safe-outer-cb-*`: `safe` alignment of an absolutely positioned child looks at the flex container only, and must also look at the containing block outside it.
- `flexbox-paint-ordering-002`, `order/order-abs-children-painting-order`: layers are sorted in document order, and `order` must come first.

### Brief

1. Take the paint order first: collect the layers of a flex or grid container in the order of `order`.

### What was done

- `flexbox-paint-ordering-002`, `order/order-abs-children-painting-order`: `RenderLayer` sorts the layers of the children of a flex or grid container by `order` before their place in the document.
- `abspos/flex-abspos-align-self-safe-outer-cb-003`: `safe` alignment looks at the containing block outside of the flex container too.

Six tests are in other groups now:

| Tests | Cause | Group |
|---|---|---|
| `abspos/flex-abspos-align-self-safe-outer-cb-001`, `-002` | The reference applies `safe` to the wrong axis in its two containers with vertical text. | [114](grid-tests-against-reference.md) |
| `css-box-justify-content`, `fieldset-baseline-alignment`, `flexbox-baseline-align-self-baseline-horiz-001` | Text at another fraction of a pixel. | [44](wpt-ref-subpixel-text-offset.md) |
| `webkit-box-vertical-writing-mode` | The style of a `-webkit-box` is set back to horizontal text. | [152](css-webkit-box-vertical.md) |

### Done when

- every test of [tests/css-flexbox-other.txt](tests/css-flexbox-other.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`
- `crates/rendertree/native/Source/WebCore/rendering/RenderLayer.cpp`
