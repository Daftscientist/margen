# Test fonts

The page tests install these fonts, and only these, through a fontconfig configuration they write when they start (`html_to_png::use_fonts_from`), so the pictures do not depend on the fonts of the machine that runs them.

- `Ahem.ttf` is the Ahem test font of the CSS working group and web-platform-tests, the same file as `crates/boxlayout/tests/data/Ahem.ttf`. Every letter is a solid square one em wide (ascent 0.8 em, descent 0.2 em), except a few made to show the baseline: `p` only has the part below it. Text set in Ahem is blocks of colour with exact edges, so tests can say what colour each pixel must have. Its terms are those in the web-platform-tests repository (`fonts/Ahem.ttf` and its README there).
- `Poppins_400Regular.ttf` and `Poppins_700Bold.ttf` are the regular and bold weights of Poppins, the same files as in `docs/assets/brand/fonts/poppins/`. They are licensed under the SIL Open Font License 1.1, in `OFL.txt` next to them. They stand for the fonts real pages use: letters with smoothed edges, in two weights.
