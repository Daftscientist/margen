# webleaf

Small, well-tested libraries from the Rust ecosystem for the jobs at the edge of a browser engine: decoding text, parsing URLs, Unicode text algorithms and reading fonts.

A support crate. Nothing in the engine uses it yet: the engine's own C++ does these jobs today. It exists so that each library is measured against what WebKit uses, adopted only where it is at least as good, and ready for the day a crate is rewritten in Rust ([DECISIONS.md](../../../docs/DECISIONS.md), "leaf libraries"). The numbers are in [docs/cut/leaf-components.md](../../../docs/cut/leaf-components.md).

## What it is

Every library here is pure Rust, `no_std` with `alloc`, and has no operating system or processor-specific code: no system font lookup, no system converters, no threads, no files. The crate builds for bare-metal ARM and 64-bit targets and for WebAssembly. Anything that needs the operating system (finding fonts on the machine, rasterising, accessibility) belongs in a host adapter, not here.

Each library is a cargo feature. **On by default** means it was measured on the standards' own test data and found at least as good as what WebKit uses; **off** means it was found behind, and stays buildable and tested so a later release can be measured again.

| Feature | Library | WebKit uses | Default |
|---|---|---|---|
| `encoding` | [encoding_rs](https://crates.io/crates/encoding_rs): WHATWG text encodings | Its own table-driven codecs, ICU converters for the rest | on |
| `fonts` | [skrifa](https://crates.io/crates/skrifa) (Fontations): font tables, character map, advances, outlines, variations | FreeType | on |
| `unicode-normalization` | [icu_normalizer](https://crates.io/crates/icu_normalizer) (ICU4X): NFC, NFD, NFKC, NFKD | ICU | on |
| `unicode-case` | [icu_casemap](https://crates.io/crates/icu_casemap) (ICU4X): upper, lower and fold, with language rules | ICU | on |
| `unicode-bidi` | [unicode-bidi](https://crates.io/crates/unicode-bidi) with ICU4X's character data: the bidirectional algorithm | ICU character data, WebKit's own resolver | on |
| `unicode-words` | [icu_segmenter](https://crates.io/crates/icu_segmenter) (ICU4X): word and sentence boundaries | ICU | on |
| `unicode-lines` | icu_segmenter: line breaking with the CSS `line-break` and `word-break` options | ICU | off |
| `unicode-graphemes` | icu_segmenter: grapheme cluster boundaries | ICU | off |
| `url` | [url](https://crates.io/crates/url): the WHATWG URL parser | WTF's `URLParser` | off |

`experimental` turns on the three that are off.

## Rust API

One module per area, in [src/](src/): `encoding` (`Encoding::for_label`, `decode`, `encode`), `fonts` (`Font`, `Variation`, `PathCommand`), `unicode` (`line_breaks`, `grapheme_boundaries`, `word_boundaries`, `sentence_boundaries`, `normalize`, `to_uppercase`, `to_lowercase`, `case_fold`, `bidi_paragraphs`, `bidi_class`) and `url` (`Url`, shaped like the web's `URL` object).

```rust
use webleaf::{encoding::Encoding, unicode::{normalize, to_uppercase, Normalization}};

let shift_jis = Encoding::for_label("sjis").unwrap();
assert_eq!(shift_jis.decode(b"\x82\xa0").text, "\u{3042}");
assert_eq!(normalize("e\u{301}", Normalization::Nfc), "\u{e9}");
assert_eq!(to_uppercase("istanbul", Some("tr")), "\u{130}STANBUL");
```

## Where each library stands

- **encoding_rs** decodes every character of every legacy encoding exactly as the Encoding Standard's tables say (about 110,000 checked in the tests). WebKit's decoders do the same except that ISO-8859-16 decodes to nothing ([the comparison](../../../docs/cut/leaf-components.md#text-encodings)).
- **Fontations** gives the same character map, advances and unhinted outlines as FreeType for 331,985 glyphs of 355 fonts (TrueType, CFF, variable), apart from one colour-bitmap font's header. For glyph advances at non-default positions of variable fonts it agrees with HarfBuzz more often than FreeType does.
- **ICU4X** matches ICU on normalization and case mapping, is better on word breaks and bidi, level on sentence breaks, and behind on line breaks and grapheme clusters; those two are off.
- **url** is behind WebKit's parser on the URL Standard's own test data, mostly on international domain names; off.

## Crates it pulls in

None of the engine's. The libraries above, and for tests `serde_json` and `flate2`. [`leaf-compare`](../../internal/leaf-compare/README.md) runs the same test data through this crate and through `webdata` (WebKit's parsers).

## Test data

The standards' test data is checked in under [tests/data](tests/data) so the tests need no network: [PROVENANCE.md](tests/data/PROVENANCE.md) says where each file came from and under which licence. [compare/](compare) has the small C++ programs that print what the system ICU and FreeType give, in the same format as the Rust side, for comparing the two; `compare/run.sh` runs them.

## Build and test

```bash
cargo test -p webleaf                       # every feature, including the ones that are off by default
cargo check -p webleaf --no-default-features --features encoding   # one library alone
compare/size.sh                             # what each feature adds to a program
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup).
