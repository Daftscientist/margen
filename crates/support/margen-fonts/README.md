# margen-fonts

Margen's [default fonts](../../../docs/FONTS.md) and the ordered list a program can supply instead. This crate uses `core` and `alloc`. Its only dependency is [margen-platform](../../internal/margen-platform/README.md).

`FontList::default()` holds the bundle. Start with `FontList::empty()` to choose every source yourself. Add bytes with `add_bytes`, faces from a host catalogue with `add_file` or `add_directory`, and the bundle at any position with `add_bundled`. Only `add_system` requests all the installed faces. A file in a collection can supply several faces.

[Textshape](../textshape/README.md) opens a snapshot for matching and shaping. The [C builder](include/margen/fonts.h) takes the same sources. Neither Cargo nor the engine downloads fonts.

## The default font

The default font and the generic family `serif` are Liberation Serif, a face with the metrics of Times. At 16px its ascent is 14px, its descent 3px and its line gap 1px, so a line of default text is 18px tall. Browsers use the same metrics for their default serif (Times, or Liberation Serif in its place on Linux), and the CSS tests are made with them: with a taller default font, images and inline blocks in a default-font line land lower than in the reference. `sans-serif` and `monospace` stay Noto Sans and Noto Sans Mono.

Liberation Serif comes last in the fallback order, so it only supplies the characters that no Noto face has (some symbols, box drawing and phonetic letters).

## Where the files came from

The seven Noto subsets come from the following OpenType files.

- [Noto hinted TrueType families](https://github.com/notofonts/noto-fonts/tree/main/hinted/ttf), each family's regular weight. Use `Family/Family-Regular.ttf` and save it as `Family.ttf`. The versions are Sans 2.008, Sans Mono 2.007, Sans Arabic 2.009, Sans Hebrew 3.000 and Sans Devanagari 2.002.
- [Noto Sans CJK SC Regular 2.004](https://github.com/notofonts/noto-cjk/blob/main/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Regular.otf), saved as `NotoSansCJK.otf`.
- [Noto Emoji 3.002](https://github.com/google/fonts/tree/main/ofl/notoemoji), the variable weight font, saved as `NotoEmoji.ttf`.

To rebuild the subsets with fontTools 4.60.1, run `python3 subset.py DIRECTORY` here with the originals in that directory. The [script](subset.py) checks their [digests](sources.sha256), removes hints, keeps the shaping tables for the selected characters and fixes emoji at weight 400. The CJK subset uses one regional design with vertical forms.

`LiberationSerif.ttf` is [Liberation Serif](https://github.com/liberationfonts/liberation-fonts) 2.1.5 Regular, unchanged: the file `LiberationSerif-Regular.ttf` of Ubuntu 24.04's `fonts-liberation` package (1:2.1.5-3), SHA-256 `705903ae1382f0150f115d6f10a30f5b2f3d6ade649c474afe6366c39174fb65`. It is not subset, because its licence reserves the name Liberation for unmodified copies.

The two Poppins weights and the named Ahem reference face are unchanged copies of the [page fixtures](../../../examples/html-to-png/tests/fonts/README.md). See the [font notices and licences](../../../LICENSES/README.md).
