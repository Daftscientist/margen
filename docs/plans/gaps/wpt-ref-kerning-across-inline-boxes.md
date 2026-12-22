# Kerning across inline boxes: generated quotes and markers

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-kerning-across-inline-boxes`. Opened by the package `gap-font-strut` (2026-12-22) with tests that passed with Noto Serif and fail since the default serif is Liberation Serif ([group 16](wpt-ref-default-font-strut.md#result)).

| | |
|---|---|
| Tests in this group | 14 (14 WPT reftests); the list is [tests/wpt-ref-kerning-across-inline-boxes.txt](tests/wpt-ref-kerning-across-inline-boxes.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` (inline layout), `fontcore` (shaping) |
| Effort estimate | 4 days |
| How sure the cause is | checked (rendered with and without kerning in the engine job) |

### Cause

Liberation Serif kerns pairs such as a closing quote followed by a space or a letter. Each test makes one side of the pair in generated content (`::before`, `::after`, `::marker`, an inline block in `::first-line`) and the reference writes the same characters in one text node. The inline layout shapes each inline box's text on its own, so the test's pair is not kerned and the reference's is: the text after the pair sits a fraction of a pixel to a pixel further right. With `font-kerning: none` added to both pages, `quotes-005`, `-018`, `-023`, `marker-text-matches-upper-latin` and `first-line-with-inline-block` render the same. The other nine tests are of the same kind, and were read but not rendered without kerning. The Phase 1 investigation found the same cause in 17 other tests and classed it as WebKit's own behaviour ([KI-5](../../ki/KI-5.md)).

The tests are `css/css-content/quotes-005`, `-006`, `-007`, `-012`, `-014`, `-017` to `-020`, `-023`, `-025`, `-027`, `css/css-lists/content-property/marker-text-matches-upper-latin` and `css/css-pseudo/first-line-with-inline-block`.

### Brief

1. Confirm the cause for the nine tests that were only read: add `font-kerning: none` to the test and its reference, and check that they match. Then check whether newer WebKit revisions shape across inline boxes, so that the change can be taken from there.
2. If the tests are to pass, shape a run of adjacent inline items that share a font and shaping style as one text, then split the glyphs back to the items (the inline layout's text run construction, and `ComplexTextController` in fontcore for the shaping).
3. Keep the boundary where the style changes something that affects shaping (font, letter-spacing, word-spacing, font features).

### Done when

- every test of [tests/wpt-ref-kerning-across-inline-boxes.txt](tests/wpt-ref-kerning-across-inline-boxes.txt) passes in the engine job, or the ones that cannot are named here with the reason
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- the inline layout's text run construction (`boxlayout`)
- `crates/support/fontcore/native/Source/WebCore/platform/graphics/ComplexTextController.cpp` and the backend files next to it
- tests next to the code you change, and this brief

### Read only

- [group 16](wpt-ref-default-font-strut.md) and the default font choice in [margen-fonts](../../../crates/support/margen-fonts/README.md#the-default-font)
