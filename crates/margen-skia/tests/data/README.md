# Test fonts

`Ahem.ttf` is the Ahem test font of the CSS working group and web-platform-tests, the same file as `tests/samples/resources/Ahem.ttf` at the root of the repository. Its glyphs are boxes with exact metrics (an em of 1000 units, ascent 800, descent 200), so measurements made with it do not depend on font design or hinting. Its terms are those in the web-platform-tests repository (`fonts/Ahem.ttf` and its README there).

The font tests install it, and only it, through a fontconfig configuration they write at run time and name in `FONTCONFIG_FILE`.
