# margen-fonts

Margen's [default fonts](../../../docs/FONTS.md) and the ordered list a program can supply instead. This crate uses `core` and `alloc`. Its only dependency is [margen-platform](../../internal/margen-platform/README.md).

`FontList::default()` holds the bundle. Start with `FontList::empty()` to choose every source yourself. Add bytes with `add_bytes`, faces from a host catalogue with `add_file` or `add_directory`, and the bundle at any position with `add_bundled`. Only `add_system` requests all the installed faces. A file in a collection can supply several faces.

[Textshape](../textshape/README.md) opens a snapshot for matching and shaping. The [C builder](include/margen/fonts.h) takes the same sources. Neither Cargo nor the engine downloads fonts.

## The default font

The default font and the generic family `serif` are Noto Serif, laid out with the vertical metrics of Times. At 16px the ascent is 14px and the descent 4px, so a line of default text is 18px tall. The file's own metrics would make it 22px. Web pages and the CSS tests expect a default font as tall as Times: with a taller one, images and inline blocks in a line of default text land a pixel or more too low.

[Textshape](../textshape/README.md) applies these metrics; the font file is unchanged. A page that names `Noto Serif` gets the metrics of the file. So does a host's own font that answers `serif` because its list has no Noto Serif.

## Where the files came from

The eight Noto subsets come from the following OpenType files.

- [Noto hinted TrueType families](https://github.com/notofonts/noto-fonts/tree/main/hinted/ttf), each family's regular weight. Use `Family/Family-Regular.ttf` and save it as `Family.ttf`. The versions are Sans 2.008, Serif and Sans Mono 2.007, Sans Arabic 2.009, Sans Hebrew 3.000 and Sans Devanagari 2.002.
- [Noto Sans CJK SC Regular 2.004](https://github.com/notofonts/noto-cjk/blob/main/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Regular.otf), saved as `NotoSansCJK.otf`.
- [Noto Emoji 3.002](https://github.com/google/fonts/tree/main/ofl/notoemoji), the variable weight font, saved as `NotoEmoji.ttf`.

To rebuild the subsets with fontTools 4.60.1, run `python3 subset.py DIRECTORY` here with the originals in that directory. The [script](subset.py) checks their [digests](sources.sha256), removes hints, keeps the shaping tables for the selected characters and fixes emoji at weight 400. The CJK subset uses one regional design with vertical forms.

The two Poppins weights and the named Ahem reference face are unchanged copies of the [page fixtures](../../../examples/html-to-png/tests/fonts/README.md). See the [font notices and licences](../../../LICENSES/README.md).
