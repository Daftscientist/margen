# textshape

WebKit's font descriptions, CSS face matching, font cascades and text shaping. Layout uses the widths it measures. Drawing sends the same runs through [paintlist](../../paintlist/README.md) to a recorder or a backend such as [pixpaint](../../pixpaint/README.md).

## Choosing fonts

By default every cascade uses the [bundled fonts](../../../docs/FONTS.md), even on a machine with no installed fonts. The CSS family list says what the page asks for. A `FontList` says which faces the page can use, in fallback order.

```rust
use textshape::{Family, FontCascade, FontDescription, FontList, FontSet};

let mut style = FontDescription::new();
style.set_families(&[Family::Generic("-webkit-sans-serif".into())]);
style.set_size(16.0, 16.0);
let text = FontCascade::new(&style);
assert_eq!(text.primary_font().family, "Noto Sans");
assert_eq!(text.glyph('ש').unwrap().family, "Noto Sans Hebrew");

// Explicitly allow installed fonts after the bundle.
let mut sources = FontList::default();
sources.add_system();
let fonts = FontSet::new(&sources);
let width = fonts.run(|| FontCascade::new(&style).width("Hello"));
assert!(width > 0.0);
```

Open one `FontSet` for repeated work. `FontSet::run` selects it for an engine job, including calls from other crates. Each Rust cascade keeps the set it started with. For one cascade use `FontCascade::with_fonts(&style, &sources)`. `installed_family` checks the active set. The [C example](../../../docs/FONTS.md#c) shows how a binding selects a set.

## What it measures

| Input | Result |
|---|---|
| A weight, width and slope, and the faces of a family | The face CSS matching picks |
| A BCP 47 locale and generic family settings | The script and the family for a generic name |
| A description and a font set | The primary font and its metrics, then a font and glyph for each character |
| Text and a cascade | A width, shaped glyphs, advances, UTF-16 offsets and font names |

The [Rust API](src/lib.rs) runs on the [engine thread](../../internal/margen-wtf/README.md#the-engine-thread). WebCore selects the simple shaper or HarfBuzz. The simple shaper can include a zero-width entry for a trailing UTF-16 surrogate.

## Build and test

```bash
cargo test -p textshape
```

See [setup](../../../CONTRIBUTING.md#setup). The [Cargo build](tests/cargo/build.rs) uses WebCore's [native sources](native/sources.txt) with the [in-memory Skia manager](src/MemoryFonts.cpp). It uses [margen-fonts](../margen-fonts/README.md), [margen-skia](../../internal/margen-skia/README.md), [gfxtypes](../../internal/gfxtypes/README.md), [webnames](../../internal/webnames/README.md), [resload](../resload/README.md), paintlist and margen-wtf. Skia still links fontconfig. Textshape ignores `FONTCONFIG_FILE`.

[Two-host tests](tests/determinism.rs) compare glyphs and advances for a multilingual page. [Font set tests](tests/font_sets.rs) alternate live cascades. [Shaping tests](tests/fonts.rs) use a private list of [two faces](tests/data/README.md) to check exact metrics, conjuncts and recorded glyphs. [Boundary tests](tests/boundary.rs) check source ownership and includes.
