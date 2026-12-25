# Font references

[This page](page.html) is the fixture for [the two-host test](../../crates/support/textshape/tests/determinism.rs). Run `cargo test -p textshape --test determinism`. The fixture lives with the crate so the remote builder receives it.

Two fresh processes install `margen-host-test`. One has an empty font directory and one has a small Inter face. Inter is the page's first CSS choice. The test passes the page's font description and each paragraph's text and direction to the shaper. It compares every font name, glyph ID and advance bit for both hosts. A second lookup opts into installed fonts and checks that only the populated host can select Inter.

The [font set tests](../../crates/support/textshape/tests/font_sets.rs) cover all three generic families, fallback order and switching between snapshots. The [PNG references](../../examples/html-to-png/tests/pages.rs) use the bundled Ahem and Poppins bytes.

Run `python3 tests/fonts/check.py` from the repository root with Python 3.11 or later and Fontconfig's `fc-list`, `fc-match` and `fc-pattern`. It checks the licence mapping, the byte count in the guide, the three original reference files and the font configuration below.

## Whole-engine reference tests

The whole engine finds fonts through Fontconfig. The [WPT runner](../../scripts/run-reftests.py) and the [LayoutTests runner](../../scripts/verify/layouttests.py) never read the machine's configuration, so their results do not depend on the fonts installed. [runner_fonts.py](runner_fonts.py) writes the configuration of a run from three parts.

| Part | Fonts |
|---|---|
| [fonts.conf](fonts.conf) | The [bundle](../../docs/FONTS.md), its generic families and its fallback order |
| [extra/](extra/) | Five faces that Margen does not ship and some pages need |
| The suite's own | WPT: the CSSTest faces and the named Ahem variants, except the five named after CSS generic families. LayoutTests: the fonts of [WebKit's test runner](../layouttests/README.md#how-they-are-compared) |

The faces in `extra/` are unchanged files of the Noto fonts (SIL Open Font License 1.1), from the Debian package `fonts-noto-core` 20201225.

- **Noto Sans Bold, Noto Serif Bold, Noto Sans Mono Bold.** The bundle has regular weights only, and the engine makes a bold by thickening the outlines of the regular. Pages that set `font-synthesis: none`, or compare text split over several boxes, need a real bold face. So the reference tests draw bold text from a file, and a program with only the bundle draws a synthetic bold.
- **Noto Serif Ahom and Noto Sans Grantha.** Two LayoutTests check the shaping of these scripts.

A family that is not installed must stay unanswered in the configuration. Skia takes a substitute with a strong binding as the family it asked for, and the rest of the page's `font-family` list is then never tried. The check covers this.

The feature tests ([run-features.sh](../../scripts/run-features.sh)) still read the machine's configuration.

### What changed when the runners stopped using the machine's fonts

Measured on 2026-12-22. The tests that pass because of an engine or runner change made at the same time ([group 40](../../docs/plans/gaps/lt-system-font-keywords.md), [group 93](../../docs/plans/gaps/wpt-web-font-in-runner.md)) are not counted.

| Suite | Gained | Lost |
|---|---:|---:|
| WPT subset | 1 | 1 |
| LayoutTests, not counting blank pages | 25 | 0 |
| All 18,596 WPT reftests (run by hand, no baseline in CI) | 28 | 16 |

The LayoutTests gained the emoji, Japanese, Chinese and Vietnamese pages for which the CI image had no font. Four LayoutTests that passed with both pages blank now draw text and fail: `emoji-gender-5`, `-8` and `-9`, and `international/synthesized-italic-vertical`. Those passes were wrong, and WebKit lists all four as failing.

The one page the WPT subset lost is `css/css-flexbox/css-flexbox-test1.html`. Its old pass was wrong: the image had no font for the full-width digits it is about, and both pages showed the same missing-glyph boxes. The digits are drawn now. The last digit of a box reaches one pixel into the next box. A flex item paints its background over the item before it and covers that pixel, where the reference paints all backgrounds first.

The other 15 of the full run are not in the subset:

- **The old pass was wrong (3).** `white-space/trailing-ideographic-space-003`, `-006` and `-008` showed missing-glyph boxes for Japanese text. With the text drawn, the line breaks before the space that should hang.
- **No font for the text (8).** Three more in the subset are like these: `standard-font-family-11` and `-14` want a second serif for `ui-serif`, and `system-ui-ja-vs-zh` a Japanese and a Chinese drawing of the same characters. `CSS2/fonts/font-family-013` and `fonts-013` need Times New Roman, Arial and Courier New. `font-feature-settings-tibetan`, `css3-text-line-break-opclns-201` and `letter-spacing-ligatures-004` need Tibetan or Khmer, `font-variant-emoji-1` a colour emoji font next to a text one, `matching/font-unicode-PUA-primary-font` an Arial, and `font-variant-ligatures-11` the Arabic presentation forms that the bundled Arabic subset leaves out.
- **A small difference with the new font (4).** The causes were found on 2026-12-23:
  - `tab-size-inheritance-001` puts an empty 20px box after a tab in 20px `monospace`. The ascent of Noto Sans Mono is 21px, so the box sits one pixel lower than the plain block of the reference. The layout is right; the test passes with a font whose ascent is at most its size.
  - `white-space-pre-wrap-trailing-spaces-021` has 32px `monospace` in lines of 40px. The text area of Noto Sans Mono is 44px tall, so the background of the text covers a pixel of the border. The reference clips its content. The layout is right for this font.
  - `css3-counter-styles-016` and `text-combine-upright-rtl-002` measured Hebrew text in another direction than they painted it, so the width had the kerning of other pairs of letters. That was a fault of the engine, fixed on 2026-12-23.

Of the 28 gained, 8 are counter styles in scripts such as Georgian and Myanmar. The bundle has no font for them, so both pages show missing-glyph boxes: these passes say little.
