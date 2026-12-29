# html-to-png

An example program: an HTML file in, a PNG picture of the page out, through the Margen crates one step at a time. It is the first path through the whole pipeline, made to find where the crates do not fit together yet.

```sh
cargo run -p html-to-png -- page.html page.png --width 800 --height 600
```

| | |
|---|---|
| ![An article with a header, a floated note, a quote and a footer](tests/reference/article.png) | ![Borders in every style, margins and padding](tests/reference/boxes.png) |
| [tests/pages/article.html](tests/pages/article.html) | [tests/pages/boxes.html](tests/pages/boxes.html) |

## The path

| Step | Crate | What happens |
|---|---|---|
| 1 | [`domtree`](../../crates/domtree/README.md), [`markdom`](../../crates/markdom/README.md) | The markup is parsed into a document |
| 2 | [`cssstyle`](../../crates/cssstyle/README.md) | The computed style of every element is resolved against the viewport |
| 3 | [`boxlayout`](../../crates/boxlayout/README.md) | Blocks, floats and lines of text are placed, without a render tree |
| 4 | [`boxpaint`](../../crates/boxpaint/README.md) | The boxes become drawing commands in CSS painting order |
| 5 | [`paintlist`](../../crates/paintlist/README.md), [`textshape`](../../crates/support/textshape/README.md) | The commands are recorded as a display list; text is shaped into glyphs by the `textshape` font backend, which the example installs |
| 6 | [`pixpaint`](../../crates/pixpaint/README.md) | The display list is replayed into pixels with Skia |
| 7 | this example | The pixels are written as a PNG file |

`render` in [src/lib.rs](src/lib.rs) is those steps in order, about thirty lines. The crates do not know each other's types on purpose, so the example holds the code between them:

| File | What it does |
|---|---|
| [src/lib.rs](src/lib.rs) | `render(html, &options)` gives a `Picture`; `display_list` stops before the pixels; `fonts_from(directory)` gives the fonts of a directory, to render with instead of the bundled ones |
| [src/scene.rs](src/scene.rs) | Walks the document once and fills `boxpaint`'s box tree from the DOM (the tree), `cssstyle` (computed values, as text) and `boxlayout` (boxes and line fragments); keeps the characters and font of each run of text |
| [src/style.rs](src/style.rs) | Reads computed values: colours in any colour space, lengths, border styles, font family lists |
| [src/record.rs](src/record.rs) | Makes each of `boxpaint`'s commands a call on a `paintlist` graphics context |
| [src/png.rs](src/png.rs) | A small PNG writer (the engine's own encoders are not reachable from Rust yet) |
| [src/main.rs](src/main.rs) | The command line |

## Using it

```sh
html-to-png [options] <page.html> <picture.png>

  --width <pixels>     viewport width in CSS pixels (default 800)
  --height <pixels>    viewport height in CSS pixels (default 600)
  --scale <number>     device pixels per CSS pixel (default 1)
  --fonts <directory>  draw text with the font files in this directory instead of the bundled fonts
  --transparent        leave the pixels the page does not paint transparent (default: white)
```

Text is drawn with the [bundled fonts](../../docs/FONTS.md), so a page looks the same on every machine. With `--fonts` it is drawn with the `.ttf`, `.otf`, `.ttc` and `.otc` files in the directory and its subdirectories, and with nothing else: text in a family that is not there gets one of the fonts that are.

The picture shows the viewport: the top of the page, as wide and as tall as asked. The program reads one file; style sheets must be in the page (`<style>` or `style` attributes), since nothing is fetched. Anything the page uses that is not painted yet is listed on standard error, so a picture that differs from a browser's says why.

As a library:

```rust
let page = "<!DOCTYPE html><h1 style='color: teal'>Hello</h1><p>From HTML to pixels.</p>";
let picture = html_to_png::render(page, &html_to_png::Options::default())?;
std::fs::write("hello.png", picture.to_png())?;

// The same with other fonts:
let fonts = html_to_png::fonts_from("my-fonts".as_ref())?;
let picture = fonts.run(|| html_to_png::render(page, &html_to_png::Options::default()))?;
```

## What works

Block layout with margins, padding and borders; headings and paragraphs; text in the bundled fonts, with weights and sizes; colours in any CSS colour space (shown in sRGB); backgrounds; borders in all eight styles; floats with text flowing around them; inline boxes with backgrounds and borders that break over lines; inline-blocks; underline, overline and line-through; relative and absolute positioning with `z-index`; `overflow: hidden`; any device scale.

## What does not work yet

The path is as wide as its narrowest crate. A page that needs one of these gets an error or a note, not a wrong picture where that can be told:

| Missing | What happens | Where it has to be added |
|---|---|---|
| Flex, grid, columns, form controls, sticky positioning, images without a width and a height, table captions and inline tables | `render` returns `Error::Layout` naming the element | `boxlayout` |
| What an `<img>`, a `<canvas>` or an `<iframe>` shows | The element's box is painted (background, border); what it shows is not drawn, and is listed in `Picture::not_painted` | `boxpaint` and this example, which loads nothing |
| Tables | Laid out since the second part of `boxlayout` (2026-12-22) and painted as the boxes they are made of: the background, border and text of the table and of each cell. No reference page checks a table yet, and collapsed borders are not tested in either crate | `boxlayout`, `boxpaint`, and a reference page here |
| `opacity` below 1 | `render` returns `Error::NotSupported` | `paintlist` (transparency layers in its Rust interface) |
| Background images and gradients, `border-radius`, `box-shadow`, `outline`, `text-shadow`, transforms, filters, list markers | Painted without them; each is listed in `Picture::not_painted` | `boxpaint`, until this example paints with WebKit's own painters ([`paintcompose`](../../crates/paintcompose/README.md)), which paint all of them but cannot be linked into a program yet |
| Style sheets, fonts and images in other files | Not loaded: the page must carry its style | This example. A `Window` can load them, with the `Load` engine ([LOADING.md](../../docs/LOADING.md)) |

[docs/STUBS.md](../../docs/STUBS.md) has the full list with what each waits for, under "First pixels".

## Tests

```sh
cargo test -p html-to-png             # here
scripts/margen-build html-to-png      # or on GitHub's runners
```

[tests/pages.rs](tests/pages.rs) renders the pages in [tests/pages](tests/pages) and checks each picture twice:

- against pixels whose colour follows from the page's CSS by arithmetic. Six pages are set in the Ahem test font, whose letters are solid squares, so the tests can say "the third word of the second line is these pixels, in this colour" and check the border joins, the collapsed margins, the float that covers the next paragraph's background but not its text, and which box is on top;
- against a reference picture in [tests/reference](tests/reference): exactly for the Ahem pages, and within a small tolerance for the two pages in a real font ([tests/fonts](tests/fonts/README.md)), whose glyph edges may differ between versions of the font libraries.

| Page | What it shows |
|---|---|
| [text](tests/pages/text.html) | Headings and paragraphs, line breaking, collapsed margins |
| [boxes](tests/pages/boxes.html) | Colours, every border style, diagonal joins, `background-clip`, margins and padding |
| [floats](tests/pages/floats.html) | Left and right floats, text beside them, `clear`, a float over a later paragraph |
| [stacking](tests/pages/stacking.html) | `z-index` positive, negative and absent; a stacking context that holds its child |
| [inline](tests/pages/inline.html) | Inline backgrounds and borders over line breaks, text decoration, an inline-block, mixed font sizes |
| [overflow](tests/pages/overflow.html) | `overflow: hidden` on blocks, text and positioned children |
| [article](tests/pages/article.html) | A small real page in Poppins: header, floated note, link, quote, footer |
| [fonts](tests/pages/fonts.html) | Sizes, weights, a fallback family, two fonts on one line |

[tests/cli.rs](tests/cli.rs) runs the program itself: the file it writes for a page decodes to the reference picture, `--fonts` draws with the fonts of the directory, and failures and notes go to standard error.

When a page test fails it prints the picture it painted, as a PNG file in hexadecimal, because a remote build only sends logs back; the top of [tests/pages.rs](tests/pages.rs) says how to turn that into a file, to look at it or to keep it as the new reference.

The pages were also opened in Chrome 400 pixels wide and compared by eye and by pixel when the references were made: every box is in the same place. The differences are where CSS leaves the choice to the engine (the pattern of dashes and dots, the shades of `groove` and `inset` borders) and in the smoothing of glyph edges.

The six Ahem pages are also the reference pages of WebKit's own painters. The engine job paints them on the whole engine through [`paintcompose`](../../crates/paintcompose/README.md) and applies the checks of [tests/pages.rs](tests/pages.rs) to the result; a test of that crate keeps its copies of the pages equal to the files here. All checks pass, with two adjusted to what WebKit paints: the shades of `groove`, `ridge`, `inset` and `outset` borders, and underlines and overlines, which WebKit stops short of the letters they would cross.

## License

`MIT OR Apache-2.0` ([LICENSE-MIT](LICENSE-MIT), [LICENSE-APACHE](LICENSE-APACHE)) for the example's own code. The crates it links keep their own licences ([LICENSE.md](../../LICENSE.md)). The fonts in `tests/fonts` have their own terms, in the README there.
