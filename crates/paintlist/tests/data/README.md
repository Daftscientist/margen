# Test data

- `Ahem.ttf` is the Ahem test font of the CSS working group and web-platform-tests, the same file as `crates/support/textshape/tests/data/Ahem.ttf` (whose README gives its source and terms). Its glyphs are boxes with exact metrics, so the glyph advances the text tests check do not depend on font design or hinting. `tests/text.rs` installs it, and only it, through a fontconfig configuration written at run time.
- `interlaced-8x8.png` is a copy of `crates/support/imgcodec/tests/data/interlaced-8x8.png`, written by that crate's `tests/data/make-samples.py`. `tests/image.rs` decodes it with `imgcodec` and draws it.
- `display_list.txt` is the expected text dump of the list `tests/display_list.rs` records in `the_dump_of_a_list_is_the_engines`. If the engine changes how items print, check the new dump by hand before replacing the file.
