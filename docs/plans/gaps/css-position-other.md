# Positioning: fractions of a pixel, and sticky boxes in right-to-left scrollers

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-position-other`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 4 (4 WPT reftests), of 5 at the start; the list is [tests/css-position-other.txt](tests/css-position-other.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxpaint` |
| Effort estimate | 3 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Result | Done. 4 of 4 pass (`gap-layout-f`, 2026-12-23). The fifth test moved to [group 44](wpt-ref-subpixel-text-offset.md). |

### Cause

Three causes:

- `position-absolute-center-001`, `-002`, `-006`: an absolutely positioned box that is wider than its flex container is centred at the static position, and the result is off by the part that overflows.
- `position-sticky-rtl`: a right-to-left flex container that scrolls starts at the wrong end, so the sticky box is measured from there.
- `position-sticky-table-pixel-rounding`: sticky cells at a fraction of a pixel seemed to be rounded alone and to leave a gap. That was wrong, see below.

### Brief

1. Take the three causes one at a time.

### What was done

- `position-absolute-center-*`: a positioned box is centred at its static position also when it is wider than the container, and an absolutely positioned table with an automatic width fits its content between two insets.
- `position-sticky-rtl`: the visible part of the scroller is compared with the sticky box in the same coordinates. The scroll origin was missing, which is not zero when content overflows to the left or the top.
- `position-sticky-table-pixel-rounding`: there is no gap between the cells. Only the edge pixels of the text differ, so the test moved to [group 44](wpt-ref-subpixel-text-offset.md).

### Done when

- every test of [tests/css-position-other.txt](tests/css-position-other.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`
- `crates/rendertree/native/Source/WebCore/rendering/RenderBoxModelObject.cpp`
