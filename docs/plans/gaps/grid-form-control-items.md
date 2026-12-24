# Form controls as grid and flex items: fixed theme sizes, button text colour, overflow of text fields

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-grid-form-control-items`. Opened by the package `gap-grid-lanes` (2026-12-22) with tests of `css/css-grid` that were in no group.

| | |
|---|---|
| Tests in this group | 9 (9 WPT reftests); the list is [tests/grid-form-control-items.txt](tests/grid-form-control-items.txt) |
| First goal (stage) | style |
| Crates | `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (the test, its reference and the engine code were read) |

### Cause

The built-in theme writes a fixed size into the style of a check box, so it cannot stretch; its button text is dark grey where the tests expect black; and text fields still honour `overflow`.

### Brief

Three causes, none in the grid code:

| Tests | Cause |
|---|---|
| `stretch-grid-item-checkbox-input`, `stretch-grid-item-radio-input`; since 2026-12-23, from group 117, `stretch-flex-item-checkbox-input`, `stretch-flex-item-radio-input`, `checkbox-aspect-ratio-calc-height-in-flex` | `StyleThemeAdwaita::controlSize` replaces an `auto` width and height by 12px in the computed style. Layout then sees a fixed size, which does not stretch. The default size has to be the natural size of the control instead. |
| `subgrid-button`, `column-subgrid-button`, `row-subgrid-button` | The system colour `ButtonText` of the theme is `rgb(41, 41, 41)`; the references use black. The boxes are the same. |
| `stretch-grid-item-text-input-overflow` | The HTML standard gives text fields `overflow: clip !important`, so `overflow: auto` on one does not make it a scroll container, and its automatic minimum size stays that of its content. Ours becomes a scroll container and shrinks to its grid area. |

Do the three separately. For the button colour, decide first whether the theme should change: the tests assume a colour that no specification fixes.

### Done when

- every test of [tests/grid-form-control-items.txt](tests/grid-form-control-items.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/cssstyle/native/Source/WebCore/style/theme/`
- `webkit/Source/WebCore/css/html.css`
