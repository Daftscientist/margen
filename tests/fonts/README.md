# Font references

[This page](page.html) is the fixture for [the two-host test](../../crates/support/textshape/tests/determinism.rs). Run `cargo test -p textshape --test determinism`. The fixture lives with the crate so the remote builder receives it.

Two fresh processes install `margen-host-test`. One has an empty font directory and one has a small Inter face. Inter is the page's first CSS choice. The test passes the page's font description and each paragraph's text and direction to the shaper. It compares every font name, glyph ID and advance bit for both hosts. A second lookup opts into installed fonts and checks that only the populated host can select Inter.

The [font set tests](../../crates/support/textshape/tests/font_sets.rs) cover all three generic families, fallback order and switching between snapshots. The [PNG references](../../examples/html-to-png/tests/pages.rs) use the bundled Ahem and Poppins bytes.

Run `python3 tests/fonts/check.py` from the repository root with Python 3.11 or later and Fontconfig's `fc-list` and `fc-match`. It checks the licence mapping, the byte count in the guide, the three original reference files and the font catalogue below.

## Whole-engine reference tests

The [WPT runner](../../scripts/run-reftests.py) and [LayoutTests runner](../../scripts/verify/layouttests.py) still include the system Fontconfig configuration. To use the bundle, replace that include in each generated configuration with the absolute path to [fonts.conf](fonts.conf). Keep the runner's private cache directory. This file locates the bundle relative to itself, so include it in place.

The bundle already supplies Ahem. Keep WPT's CSSTest faces and the named Ahem variants in a separate directory. Continue excluding the five variants named after CSS generic families. The check opens the bundle on its own and then adds a test face to verify that named requests work and the generic families still select Noto.
