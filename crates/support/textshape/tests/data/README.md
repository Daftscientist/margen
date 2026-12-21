# Test fonts

The font tests install these fonts, and only these, through a fontconfig configuration they write at run time and name in `FONTCONFIG_FILE`, so the results do not depend on the fonts of the machine that runs them.

- `Ahem.ttf` is the Ahem test font of the CSS working group and web-platform-tests, the same file as `tests/samples/resources/Ahem.ttf` at the root of the repository and `crates/internal/margen-skia/tests/data/Ahem.ttf`. Its glyphs are boxes with exact metrics (an em of 1000 units, every advance one em, ascent 800, descent 200), so widths measured with it do not depend on font design or hinting. It covers Latin, not Devanagari. Its terms are those in the web-platform-tests repository (`fonts/Ahem.ttf` and its README there).
- `NotoSansDevanagari-Regular.ttf` is Noto Sans Devanagari 2.001 (Debian's `fonts-noto-core` 20201225), Google's font for the Devanagari script, with the OpenType tables HarfBuzz needs to form conjuncts and place vowel signs. It has no Latin letters, so a run mixing the two scripts needs both fonts. It is licensed under the SIL Open Font License 1.1, in [OFL.txt](OFL.txt).
