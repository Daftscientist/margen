# Positioning: fractions of a pixel, and sticky boxes in right-to-left scrollers

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-position-other`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 5 (5 WPT reftests); the list is [tests/css-position-other.txt](tests/css-position-other.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxpaint` |
| Effort estimate | 3 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

Three causes:

- `position-absolute-center-001`, `-002`, `-006`: an absolutely positioned box that is wider than its flex container is centred at the static position, and the result is off by the part that overflows.
- `position-sticky-rtl`: a right-to-left flex container that scrolls starts at the wrong end, so the sticky box is measured from there.
- `position-sticky-table-pixel-rounding`: sticky cells at a fraction of a pixel are rounded alone and leave a gap.

### Brief

1. Take the three causes one at a time.

### Done when

- every test of [tests/css-position-other.txt](tests/css-position-other.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`
- `crates/rendertree/native/Source/WebCore/rendering/RenderBoxModelObject.cpp`
