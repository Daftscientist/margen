# Test fonts

The pictures of the page tests use these two families, so they do not depend on the fonts of the machine that runs them. The text engine takes them from its [bundled copies](../../../../docs/FONTS.md); the files here are the same fonts. (The tests still write a fontconfig configuration that lists this folder, which `textshape` does not read.)

- `Ahem.ttf` is the Ahem test font of the CSS working group and web-platform-tests, the same file as `crates/boxlayout/tests/data/Ahem.ttf`. Every letter is a solid square one em wide (ascent 0.8 em, descent 0.2 em), except a few made to show the baseline: `p` only has the part below it. Text set in Ahem is blocks of colour with exact edges, so tests can say what colour each pixel must have. Its terms are those in the web-platform-tests repository (`fonts/Ahem.ttf` and its README there).
- `Poppins_400Regular.ttf` and `Poppins_700Bold.ttf` are the regular and bold weights of Poppins, the same files as in `docs/assets/brand/fonts/poppins/`. They are licensed under the SIL Open Font License 1.1, in `OFL.txt` next to them. They stand for the fonts real pages use: letters with smoothed edges, in two weights.
