# Where the test data comes from

Everything here is a copy of public standards test data or a small test font; nothing was edited. Each file is used by one or more tests in [../](..).

| Path | What | Source | Licence |
|---|---|---|---|
| `wpt/urltestdata.json`, `wpt/setters_tests.json`, `wpt/toascii.json`, `wpt/IdnaTestV2.json` | The URL Standard's test data (constructor, setters, domain names) | web-platform-tests `url/resources/`, revision 378208ebc46feee452369329e2c06599f1d27ac8 (2026-12-18) | 3-clause BSD (web-platform-tests) |
| `whatwg/encodings.json`, `whatwg/indexes.json` | The Encoding Standard's table of encodings and labels, and the index tables its legacy decoders use | https://encoding.spec.whatwg.org/, fetched 2026-12-21 | CC BY 4.0 (WHATWG); the web-platform-tests encoding tests are generated from the same tables |
| `unicode/*-18.0.0.txt.gz` | Unicode conformance files: line, grapheme, word and sentence breaks, normalization, bidirectional algorithm (compressed with `gzip -9`, otherwise unchanged) | https://www.unicode.org/Public/18.0.0/ucd/ (`auxiliary/` for the break tests) | Unicode License v3 |
| `fonts/Ahem.ttf`, `fonts/ahem.ttc` | The Ahem test font | web-platform-tests `fonts/Ahem.ttf`, `css/css-fonts/variations/resources/ahem.ttc` | Public domain (stated in the font) |
| `fonts/Inter.var.subset.ttf` | Subset of the Inter variable font | web-platform-tests `css/css-fonts/variations/resources/` | SIL Open Font License 1.1 |
| `fonts/variabletest_box.ttf`, `fonts/variabletest_matching.ttf` | Variable-font test fonts from Chromium | web-platform-tests `css/css-fonts/variations/resources/`, `css/css-fonts/matching/resources/` | 3-clause BSD (The Chromium Authors) |
| `fonts/Rochester.otf` | A font with CFF outlines | web-platform-tests `css/css-fonts/support/fonts/` | SIL Open Font License 1.1 |
| `fonts/NotoSansJP-kana_test-subset.otf` | Subset of Noto Sans JP | web-platform-tests `css/css-fonts/resources/` | SIL Open Font License 1.1 |
| `fonts/*.freetype.txt` | What FreeType 2.13.2 prints for each font, face and variation instance with [compare/freetype_dump.cpp](../../compare/freetype_dump.cpp) (unhinted, in font units) | Generated here | Same as the font |

The Unicode files are those of the Unicode version of the ICU4X data in use (18.0.0). To compare against a different Unicode version, run `compare/run.sh` with a directory of the plain-text files.
