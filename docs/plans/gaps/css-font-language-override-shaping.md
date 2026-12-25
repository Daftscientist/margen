# font-language-override in shaping

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-font-language-override-shaping`. Group 270, opened 2026-12-24 by the package `gap-css-f`.

| | |
|---|---|
| Tests in this group | 2 (2 WPT reftests); the list is [tests/css-font-language-override-shaping.txt](tests/css-font-language-override-shaping.txt) |
| First goal (stage) | paint |
| Crates | `fontcore`, `cssstyle`, `textshape` |
| Effort estimate | 1 day |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Related groups | 14 ([the property itself](css-font-language-override.md)), 181 ([fonts by language](css-fonts-generic-and-language.md)) |

### Cause

`font-language-override` is read, computed, inherited and animated, and no glyph changes. The first test asks for Turkish on an English page, and then `f` and `i` must stay apart; the second asks for German on a Turkish page, and then they must join.

The value is in the computed style and not in the font description, so the shaper (`SkiaFontFace::shape` in `textshape`) never sees it. It shapes with the language of the page only.

### Brief

1. Move the value into `FontDescription`, with its hash and its comparison, so that text that differs only in this property gets its own font and its own cached widths.
2. Give HarfBuzz the tag as the language of the buffer (`hb_ot_tag_to_language`). The tag comes from the page: it is four printable ASCII characters at most, and the parser checks that.
3. Take the row out of [STUBS.md](../../STUBS.md#css-values-kept-for-the-computed-value-only-2026-12-22).

### Done when

- every test of [tests/css-font-language-override-shaping.txt](tests/css-font-language-override-shaping.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/fontcore/native/Source/WebCore/platform/graphics/`
- `crates/support/textshape/native/Source/WebCore/platform/graphics/skia/`
- `crates/cssstyle/native/Source/WebCore/style/`
- tests next to the code you change, and this brief if the cause turns out to be different
