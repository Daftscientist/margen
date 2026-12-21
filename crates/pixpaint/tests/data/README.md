# Test data

- `Ahem.ttf` is the Ahem test font of the CSS working group and web-platform-tests, the same file as `crates/support/textshape/tests/data/Ahem.ttf` (whose README gives its source and terms). Its letters are solid boxes one em wide, from 0.8 em above the baseline to 0.2 em below it, so at whole-pixel sizes and positions every pixel of a drawn glyph is fully covered or not at all. `tests/text.rs` installs it, and only it, through a fontconfig configuration written at run time.
- `interlaced-8x8.png` is a copy of `crates/support/imgcodec/tests/data/interlaced-8x8.png`, written by that crate's `tests/data/make-samples.py`. `tests/image.rs` decodes it with `imgcodec` and draws it.
