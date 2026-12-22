# Test font

The layout tests rely on the bundled Ahem, picked by name, so text widths do not depend on the fonts of the machine that runs them. This file is the reference copy of that font.

- `Ahem.ttf` is the Ahem test font of the CSS working group and web-platform-tests, the same file as `crates/support/textshape/tests/data/Ahem.ttf` and `tests/samples/resources/Ahem.ttf` at the root of the repository. Its glyphs are boxes with exact metrics (an em of 1000 units, every advance one em, ascent 800, descent 200), so a line of Ahem text is exactly as wide as its font size times its number of characters. Its terms are those in the web-platform-tests repository (`fonts/Ahem.ttf` and its README there).
