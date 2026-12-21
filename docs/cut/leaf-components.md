# Leaf components: encoding_rs, ICU4X, url and Fontations against what WebKit uses

Measured 2026-12-21. The decisions are in [DECISIONS.md](../DECISIONS.md) ("leaf libraries"); the code is [`webleaf`](../../crates/support/webleaf/README.md) and [`leaf-compare`](../../crates/internal/leaf-compare/README.md).

## The question

[DECISIONS.md](../DECISIONS.md) says Margen takes the best available component for each job, measured by general web compatibility. Four families of Rust libraries could do jobs that WebKit's C++ does today:

| Library | Version | Job | WebKit does it with |
|---|---|---|---|
| `encoding_rs` | 0.8.44 | Text decoding and encoding (Encoding Standard) | `TextCodec*` in PAL (about 3,800 lines; [TextCodecCJK](../../crates/internal/margen-wtf/native/Source/WebCore/PAL/pal/text/TextCodecCJK.cpp) and [TextCodecSingleByte](../../crates/internal/margen-wtf/native/Source/WebCore/PAL/pal/text/TextCodecSingleByte.cpp) are table driven; ICU converters for the rest) |
| `url` (with `idna`) | 2.5.9 (idna 1.1.0) | URL parsing (URL Standard) | `URLParser` in WTF (about 3,000 lines) |
| ICU4X (`icu_segmenter`, `icu_normalizer`, `icu_casemap`, `icu_properties`) and `unicode-bidi` | 2.4.0, 0.3.18 | Line, word, sentence and grapheme breaking, normalisation, case mapping, bidi | ICU 74.2 (Unicode 15.1), whose text headers 59 engine files include |
| Fontations (`skrifa`, `read-fonts`) | 0.50.0, 0.47.0 | Reading fonts: character map, advances, outlines, variations | FreeType 2.13.2, inside Skia ([margen-skia](../../crates/internal/margen-skia/README.md)); font discovery is fontconfig |

The rule is: adopt, on by default, only what is independent of the operating system and the processor and gives equal or better results; anything OS-specific is a host adapter's job. The user ruled out anything that makes a core crate OS- or architecture-dependent, and Taffy.

## How it was measured, and what that can and cannot say

A browser built from these libraries does not exist yet, so web-platform-tests cannot be run on the engine with a library swapped. Three things stand in for it:

1. **The standards' own test data**, which web-platform-tests are built from: the URL Standard's `urltestdata.json`, `setters_tests.json`, `toascii.json` and `IdnaTestV2.json` (the data of the `url/` tests); the Encoding Standard's index tables (the tables WPT's `encoding/` tests are generated from); the Unicode Consortium's conformance files. Each library and the code WebKit uses run the same data.
2. **WebKit's side measured with the engine's own code, as built here.** For URLs and text decoding that is [`webdata`](../../crates/internal/webdata/README.md), built on Depot against Ubuntu's ICU 74.2 (Unicode 15.1). For Unicode algorithms it is the system ICU 74.2 through the calls WebKit makes (`ubrk`, `unorm2`, `ubidi`, `u_strToUpper`). For fonts it is FreeType 2.13.2.
3. **web-platform-tests results of shipping browsers**, from wpt.fyi (run of 2026-12-18, web-platform-tests revision 378208ebc4): Safari Technology Preview 259 (WebKit with ICU), Servo 0.9.0, Firefox 163 beta and Chrome 159. Servo is the useful one: its `Cargo.lock` has `url`, `idna`, `encoding_rs`, `icu_segmenter`, `icu_normalizer`, `icu_casemap`, `unicode-bidi`, `skrifa` and `read-fonts` (and `freetype-sys`), so it is these libraries in a browser. Its numbers include the rest of its engine, so they are context, not a measure of one library.

What this cannot say: the effect on a WPT run of the whole engine, which only integration can measure (see "Integration"); hinted glyph rendering (only unhinted outlines and metrics were compared); shaping (HarfBuzz stays); speed.

Reproduce with `cargo test -p webleaf`, `scripts/margen-build leaf-compare webleaf` and [compare/run.sh](../../crates/support/webleaf/compare/run.sh).

## Results at a glance

| Component | Result against what WebKit uses | Independent of OS and processor | Licence | Decision |
|---|---|---|---|---|
| `encoding_rs` | Equal or better: all 107,991 index-table characters right (WebKit: 128 wrong, all ISO-8859-16, which WebKit does not decode); every label right | Yes (portable fallback behind SIMD fast paths) | (Apache-2.0 OR MIT) AND BSD-3-Clause | **On** |
| Fontations | Equal: same character map, advances and unhinted outlines as FreeType for 331,985 glyphs of 355 fonts but one header; closer than FreeType to HarfBuzz on variable fonts | Yes (`forbid(unsafe_code)`) | MIT OR Apache-2.0 | **On** |
| ICU4X normalisation | Equal (100% of 20,171 lines of NormalizationTest; ICU 100% of its 19,074) | Yes | Unicode-3.0 | **On** |
| ICU4X case mapping | Equal: 692,043 mappings of 138,387 characters under four language settings; the 32 that differ are 8 characters ICU 74 predates | Yes | Unicode-3.0 | **On** |
| `unicode-bidi` with ICU4X data | Better (91,706 of 91,707 lines of BidiCharacterTest; ICU 91,676) | Yes | MIT OR Apache-2.0, Unicode-3.0 | **On** |
| ICU4X word and sentence breaks | Word better (1,944 of 1,944 lines; ICU 1,811 of 1,826); sentence equal (512 of 512) | Yes | Unicode-3.0 | **On** |
| ICU4X line breaking | Behind (98.3% of its 19,346 lines; ICU 99.8% of its 10,274) | Yes | Unicode-3.0 | Off |
| ICU4X grapheme clusters | Behind (98.8% of 853; ICU 100% of 1,187) | Yes | Unicode-3.0 | Off |
| `url` | Behind WebKit's parser: constructor data 928 of 987 (WebKit 987); domain names 1,918 of 2,675 (WebKit 2,596) | Yes | MIT OR Apache-2.0 | Off |

"Off" means not the default of the `webleaf` crate and not used by anything; it is still built and tested, and the test that records its numbers fails when they change, so a new release is noticed and re-measured.

## Text encodings

**Data.** The Encoding Standard's table of 40 encodings and 228 labels, and its index tables (28 single-byte encodings, JIS X 0208 and 0212, KS X 1001, GBK/gb18030, gb18030's four-byte ranges, Big5). Every mapped character is decoded from its bytes and compared with the character the standard gives.

| Family | Characters | WebKit (`webdata::decode`) wrong | `encoding_rs` wrong |
|---|---|---|---|
| Single byte (28 encodings) | 3,342 | 128 | 0 |
| EUC-JP (JIS X 0208 and 0212) | 13,403 | 0 | 0 |
| Shift_JIS | 7,724 | 0 | 0 |
| EUC-KR | 17,048 | 0 | 0 |
| GBK | 23,940 | 0 | 0 |
| gb18030 (two-byte) | 23,940 | 0 | 0 |
| Big5 (with its four two-code-point pointers) | 18,594 | 0 | 0 |
| **Total** | **107,991** | **128** | **0** |

All 128 of WebKit's are ISO-8859-16: the engine names the encoding but has no converter for it (ICU has none), so every byte decodes to nothing. `encoding_rs` also passes the labels (684 spellings, case and whitespace variants), the malformed-input rules for UTF-8, byte order mark handling, and the encoder's numeric character references; and 621 sampled gb18030 four-byte codes. These are in [webleaf's tests](../../crates/support/webleaf/tests/wpt_encoding.rs) and [leaf-compare's](../../crates/internal/leaf-compare/tests/encoding.rs).

**WPT in browsers** (all of `encoding/`, about 1,152,000 subtests, 1,328 files):

| Safari | Servo | Firefox | Chrome |
|---|---|---|---|
| 1,152,123 of 1,152,142 | 1,151,890 of 1,152,121 | 1,151,949 of 1,152,142 | 1,151,932 of 1,152,142 |

All four are within 0.02% of each other: encoding is a solved area for every engine, so WebKit gains no compatibility from the swap and loses none.

**Size and independence.** 210 KB added to a release program (size-optimised, linked with LTO, stripped; [compare/size.sh](../../crates/support/webleaf/compare/size.sh)). `no_std` with `alloc`; builds for `thumbv7em-none-eabi`, `aarch64-unknown-none`, `wasm32-unknown-unknown`, Windows, macOS and big-endian `s390x`. It has per-processor fast paths (SSE2 and NEON, with run-time detection on x86), each with a portable fallback, so the answers cannot depend on the processor; it contains `unsafe` code, with a long fuzzing record in Firefox.

**Integration cost.** The 3,800 lines of PAL codecs live in `margen-wtf`, a finished crate, so they are not swapped now. Putting `encoding_rs` behind WebKit's `TextCodec` interface is a small shim (register a codec per label, a C function for decode and one for encode). The gain is removing ICU's converters from the text path and ISO-8859-16. New Rust code (host adapters, the bindings, anything that reads a response body) uses `webleaf::encoding` now.

**Decision.** Adopt, on by default.

## URLs

**Data.** `urltestdata.json` (987 cases), `setters_tests.json` (284), `toascii.json` (87) and `IdnaTestV2.json` (2,675 domain names), from web-platform-tests.

| Test | WebKit (`webdata::Url`, built here) | `url` crate | Safari TP in WPT (same data) |
|---|---|---|---|
| URL constructor: parses, and the same `href` | 987 of 987 | 928 of 987 | all pass |
| URL constructor, every attribute (`url` crate only; `webdata` does not give them serialized) | not measured | 928 of 987 | all pass |
| Setters (`url` crate only) | not measured | 263 of 284 | all pass |
| `toascii.json` (as a host) | 82 of 87 | 80 of 87 | 784 of 784 |
| `IdnaTestV2.json` | 2,596 of 2,675 | 1,918 of 2,675 | 2,669 of 2,676 |

Of the 987 constructor cases, WebKit passes 59 that `url` fails and `url` passes none that WebKit fails. The failures are in `file:` URLs (drive letters, empty hosts, extra slashes), opaque paths that end in spaces, `xn--` labels, and the extra slashes of special URLs relative to a base. In the domain-name data WebKit passes 757 that `url` fails and `url` passes 79 that WebKit fails; those 79 come from newer Unicode data (WebKit here uses ICU 74's, which is why Safari, with a newer ICU, scores 2,669). Servo, which uses this crate, scores 1,910 of 2,676 on the same data and 12,175 of 13,390 over all of `url/` against Safari's 13,173 of 13,183, Firefox's 12,741 and Chrome's 12,451.

**Size and independence.** 203 KB (it includes ICU4X normalisation data for domain names). `no_std` with `alloc`; builds on the same targets as above. Licence MIT OR Apache-2.0.

**Does any crate need URLs outside WebCore?** No. The Rust crates that touch URLs (`webdata`, `resload`, `cssparse`) all go through WebKit's parser. So nothing is waiting for this.

**Decision.** Not adopted: it is behind WebKit's parser on the URL Standard's own data. It stays behind the `url` feature so that a new release of `url` or `idna` can be measured by running `cargo test -p webleaf` and `leaf-compare`.

## Unicode algorithms

**Data.** The conformance files the Unicode Consortium publishes for each algorithm. Each library is measured against the file for its own Unicode version: ICU 74.2 against 15.1.0, ICU4X 2.4 (data generated from Unicode 18.0.0 and CLDR 49) against 18.0.0. The two libraries are also run on both sets of files (second columns), which shows what newer data does.

| Algorithm | Test file | ICU on 15.1 file | ICU4X on 15.1 file | ICU on 18.0 file | ICU4X on 18.0 file |
|---|---|---|---|---|---|
| Line breaking | LineBreakTest | 10,252 of 10,274 | 10,240 | 19,219 of 19,346 | 19,018 |
| Grapheme clusters | GraphemeBreakTest | 1,187 of 1,187 | 1,186 | 834 of 853 | 843 |
| Word breaks | WordBreakTest | 1,811 of 1,826 | 1,824 | 1,925 of 1,944 | 1,944 |
| Sentence breaks | SentenceBreakTest | 512 of 512 | 512 | 512 of 512 | 512 |
| Normalisation | NormalizationTest | 19,074 of 19,074 | 19,074 | 19,838 of 20,171 | 20,171 |
| Bidi | BidiCharacterTest | 91,676 of 91,707 | 91,706 | 91,676 of 91,707 | 91,706 |

Reading it: on a file of its own version ICU4X is better for word breaks and bidi, equal for sentences and normalisation, and behind for line breaking (98.3% against ICU's 99.8%) and grapheme clusters (98.8% against 100%). The 15.1 columns show the line-breaking gap is also there on the same file (12 lines), though some of it is rule changes after 15.1; the 18.0 columns show ICU 74 does not lag far behind on rules it predates, while ICU4X's stable line breaker (without the `unstable` cargo feature, which this crate does not use) does not yet implement all of 18.0's. The grapheme line that differs on the 15.1 file is U+2701 followed by a joiner, which is Extended_Pictographic in newer Unicode (data, not a defect); the ten on the 18.0 file are the Indic conjunct rule.

ICU on 15.1 file for line breaking is the same with the `lb=strict` locale keyword as without.

**Case mapping.** Every alphabetic character assigned in Unicode 15.1 (138,387) mapped to upper and lower case under four language settings (none, `tr`, `lt`, `el`), plus case folding with and without the Turkic rule, plus 27 strings that need context (final sigma, `i` with dot, Greek accents, ligatures): 692,043 results compared with ICU's `u_strToUpper`, `u_strToLower` and `u_strFoldCase`. 32 differ, all of one kind: U+019B, U+0264, U+0277, U+027C, U+A7D3, U+A7D5, U+AB4B and U+AB4C have an uppercase form in the Unicode version of ICU4X's data that ICU 74 predates (`019B` to `A7DC`, and so on).

**WPT in browsers**, for the areas these algorithms feed (subtests passed over all tests that ran in all four):

| Area | Safari | Servo | Firefox | Chrome |
|---|---|---|---|---|
| `css/css-text` line and word breaking (15 files) | 38 of 38 | 22 of 38 | 26 of 38 | 37 of 38 |
| `css/css-text/text-transform` (7 files, case mapping) | 75 of 187 | 186 of 187 | 16 of 187 | 128 of 187 |
| `css/css-writing-modes` (89 files) | 371 of 422 | 260 of 422 | 386 of 422 | 396 of 422 |
| Bidi, `dir` and `css-text/bidi` (204 files) | 1,490 of 1,660 | 1,524 of 1,660 | 1,626 of 1,660 | 1,604 of 1,660 |

These are layout tests; their differences come from layout code far more than from the Unicode library (Servo, which has ICU4X's case mapper among its dependencies, passes `text-transform` where Safari and Firefox do not, and passes fewer line-breaking tests than Safari). They show nothing that argues against the libraries, and nothing for the line breaker.

**Size and independence.** 2.6 MB added to a release program, nearly all of it ICU4X's compiled data (the segmenter's dictionaries and models for Chinese, Japanese, Thai, Lao, Khmer and Burmese are the largest part). For comparison the system ICU is 2.1 MB (`libicuuc`) plus 3.5 MB (`libicui18n`) plus 30.8 MB of data (`libicudata`); builds that filter ICU's data are smaller. ICU4X data can also be generated with fewer locales and scripts. `no_std` with `alloc`, no locale database of the system. Licences: Unicode-3.0 for ICU4X and its data, MIT OR Apache-2.0 for `unicode-bidi`. Upstream Skia already has an ICU4X backend for its text module (`modules/skunicode/src/SkUnicode_icu4x.cpp` in margen-skia).

**Integration cost.** ICU's text headers are included by 59 files (WTF string case mapping and `normalize`, WebCore's text break iterators, bidi character classes). Each swap is a C function that takes a string and returns breaks or a string; the cost per call is a copy of the string (UTF-16 in WebKit, UTF-8 in ICU4X; ICU4X also takes UTF-16 and Latin-1), which matters for line breaking in a layout loop and does not for case mapping. Finished crates are not swapped now.

**Decision.** Adopt normalisation, case mapping, bidi and word and sentence breaking (default on). Do not adopt line breaking and grapheme clusters yet: each is behind ICU on the standard's own data. Both stay behind features (`unicode-lines`, `unicode-graphemes`) and are re-measured by `cargo test -p webleaf`, whose recorded numbers change when ICU4X improves.

## Fonts

**Data.** For each font, face and variation position, FreeType and Fontations print the same text ([freetype_dump.cpp](../../crates/support/webleaf/compare/freetype_dump.cpp), [font_dump](../../crates/support/webleaf/tests/common/font_dump.rs)): units per em, header metrics, glyph count, the character map (every code point and glyph, hashed), and for every glyph its advance in font units, contour count, segment count and a hash of the unhinted outline's segments.

| Set | Fonts | Glyph lines | Differences |
|---|---|---|---|
| Test fonts checked in (Ahem, a two-face collection, TrueType and CFF, variable fonts at several positions; the tests compare against FreeType's output stored in [tests/data/fonts](../../crates/support/webleaf/tests/data/fonts)) | 7 files, 15 instances | 1,273 | 0 |
| Every `.ttf` and `.otf` under `/usr/share/fonts` (DejaVu, Liberation, Noto in 300 scripts, URW base 35 in CFF, JetBrains Mono, Ubuntu) at the default position | 355 | 331,985 | 1 |
| 9 variable fonts at 5 positions each (weight 100, 900, 640 with width 75, 350 with width 112, default) | 9 | 58,375 glyph instances | outlines: 0 |

The one difference is Noto Color Emoji's header: FreeType reports 0 units per em for a bitmap font, Fontations reads 2,048 from the `head` table. Advances at non-default variable positions: Fontations disagrees with HarfBuzz (which shapes text in the engine) in 45 of the 58,375 glyph instances (0.08%); FreeType disagrees with HarfBuzz in 105 (0.18%). So the font reading under the shaper is at least as faithful as FreeType's. Colour glyph tables (COLR, CBDT, SVG) and hinting were not compared.

**WPT in browsers**, `css/css-fonts` (179 files): Safari 8,538 of 8,728, Servo 6,037 of 8,705, Firefox 8,336 of 8,740, Chrome 8,395 of 8,743. Font matching, loading and fallback decide these results, not the file reader, and those stay in the engine.

**Size and independence.** 361 KB added to a release program. `no_std` (with `libm`), `forbid(unsafe_code)` in `skrifa` and `read-fonts`. Licence MIT OR Apache-2.0. Which fonts exist on a machine (fontconfig, DirectWrite, CoreText), rasterisation (Skia) and GPU glyph caches are not here and not planned for here: they belong in host adapters and in `margen-skia`.

**Integration cost.** FreeType is used only inside Skia. Skia's source in `margen-skia` already contains a Fontations typeface (`src/ports/SkTypeface_fontations.cpp`), so the swap is a Skia build option plus a Rust build step for its small bridge crate, not a change to WebCore. That is `margen-skia`'s decision once the build can carry it; `webleaf::fonts` is for Rust code that reads fonts itself (host adapters and tools).

**Decision.** Adopt, on by default.

## What was left out

- **Hinted rendering and shaping.** HarfBuzz and FreeType hinting are outside the question; only reading was compared.
- **Speed.** Not measured; ICU4X and `encoding_rs` are used in browsers for speed as well, and the string-copy cost across a C boundary (above) is the real question for line breaking.
- **ISO-2022-JP and the UTF-16 encodings** in the encoding tests beyond labels and BOMs: the decoders are stateful and are covered by WPT's own tests, which could only be run in an integrated engine.
- **Timing of the swaps.** Per [DECISIONS.md](../DECISIONS.md) finished crates are replaced only when the engine is complete and a rewrite is equal on WPT, reference pixels and differential fuzzing; this work provides the crate, the numbers and the differential tests (`leaf-compare`) for that day.
