# Fonts

A plain [textshape](../crates/support/textshape/README.md) cascade works without a font installation. The same build uses the same bytes and fallback order on a laptop and a bare server. Changing the system font directory has no effect unless the program asks for those fonts.

## What ships

The [bundle](../crates/support/margen-fonts/README.md) takes **3,276,636 bytes** (3.12 MiB) before compression. The ten text faces use the SIL Open Font License 1.1. A separate public-domain test face accounts for 21,768 of those bytes. See the [notices](../crates/support/margen-fonts/notices/README.md).

| Faces in fallback order | Coverage | Bytes |
|---|---|---:|
| Noto Sans, Noto Serif, Noto Sans Mono | Latin, Greek and Cyrillic in each face | 765,712 |
| Noto Sans Arabic | Arabic and contextual forms | 105,796 |
| Noto Sans Hebrew | Hebrew and marks | 15,028 |
| Noto Sans Devanagari | Devanagari and conjuncts | 139,544 |
| Noto Sans CJK SC | 7,846 characters including common Han, kana and Hangul | 1,478,376 |
| Noto Emoji | 708 mapped characters, monochrome | 438,228 |
| Poppins regular and bold | The two weights used in the PNG references | 312,184 |
| Ahem | Named requests only, for exact reference metrics | 21,768 |

The Noto faces are regular weight. WebCore can synthesise bold and oblique. CJK uses one regional design and emoji covers a selection of symbols and sequences. Supply additional fonts for missing characters. An unsupported character can show the missing glyph.

## Matching and fallback

WebCore tries the CSS families first. The bundled generic families `sans-serif`, `serif` and `monospace` select Noto Sans, Noto Serif and Noto Sans Mono. Skia matches the width and the slant within a family, and the weight is chosen in the order that CSS gives. When a cluster needs fallback, the first face covering the cluster wins. If none covers it, the first face covering the base and the most marks wins. A list without a requested generic uses the first available family as a last resort. An empty list stays empty.

## Rust

```rust
use textshape::{FontCascade, FontDescription, FontList, FontSet};

fn measure(style: &FontDescription, bytes: Vec<u8>) -> f32 {
    let mut list = FontList::empty();
    list.add_bytes(bytes);
    list.add_bundled();
    let fonts = FontSet::new(&list);
    fonts.run(|| FontCascade::new(style).width("Hello नमस्ते"))
}
```

- `FontList::default()` starts with the bundle. `add_system()` opts into all readable faces from the installed [platform host](../crates/internal/margen-platform/README.md).
- `add_file(service, locator)` selects an exact host locator. `add_directory(service, directory)` selects descendants in a path-based catalogue. The service implements `margen_platform::Fonts`. A host can supply a private catalogue such as `margen_host_std::fonts::SystemFonts::with_directories`. The core never walks a directory. For an uncatalogued file the host supplies bytes.
- Within one host source, entries sort by locator and collection index. A missing file adds no faces. Byte sources take OpenType or TrueType data, including collections in file order. Skia ignores unreadable faces. A snapshot holds its own data, so later changes to the list have no effect.
- `FontSet::run` selects the snapshot on the engine thread and restores the previous one on return or unwind. Use the same set for every job on a document: switching sets clears the font and cascade caches (on switch and on restore), so per-call switching costs time. Rust cascades remember their set for later measurement and drawing. Call `textshape::install()` before the first font is made; the default set needs nothing else. A cascade over an explicit list is `FontCascade::with_fonts` (from `FontCascadeExt`), or `FontCascade::new` inside `FontSet::run`.

## C

Use [margen/fonts.h](../crates/support/margen-fonts/include/margen/fonts.h) to build the list, `margen_textshape_font_set_open` in [margen/textshape.h](../crates/support/textshape/include/margen/textshape.h) to open it, and the font set functions of [margen/fontcore.h](../crates/support/fontcore/include/margen/fontcore.h) to select it. C file and directory functions accept UTF-8 paths in the installed host's catalogue. The byte function copies its input. Install the backend first (`margen_textshape_install`). Run the following on the engine thread with the name tables initialised.

```c
#include <margen/fonts.h>
#include <margen/fontcore.h>
#include <margen/textshape.h>

void with_fonts(const uint8_t* data, size_t length, void (*layout)(void))
{
    margen_fonts_list* list = margen_fonts_new();
    margen_fonts_add_bytes(list, data, length);
    margen_fonts_add_bundled(list);
    margen_fontcore_font_set* fonts = margen_textshape_font_set_open(list);
    margen_fonts_free(list);

    margen_fontcore_font_set* previous = margen_fontcore_font_set_exchange(fonts);
    layout();
    margen_fontcore_font_set_free(margen_fontcore_font_set_exchange(previous));
    margen_fontcore_font_set_free(previous);
    margen_fontcore_font_set_free(fonts);
}
```

Keep a set across jobs by retaining its handle. Restore the previous set on every exit. The list supplies no network access. A `Window` uses the bundled fonts, and loads a page's `@font-face` fonts through its [`Load`](LOADING.md) engine. Choosing other fonts on a `Window` is [not built yet](STUBS.md#bindings-on-the-real-engine-2026-12-22). Scripts remain inert.

## Reference tests

The [two-host comparison](../tests/fonts/README.md) checks glyph identifiers, families and advance bits. The Rust layout, paint and PNG tests also use the bundle. The WPT and LayoutTests runners give the whole engine the same fonts through a [private Fontconfig file](../tests/fonts/README.md#whole-engine-reference-tests), and never read the fonts of the machine. A change to a subset or a shaping library can change glyph numbers or metrics, so review reference output when updating either.
