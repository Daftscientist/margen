# Render trees of WebKit LayoutTests pages, laid out by the whole engine

[`tests/render_trees.rs`](../../render_trees.rs) lays out each page of [`tests.txt`](tests.txt) with `boxlayout::TreeLayout` at
800 by 600 and compares the result with the page's `-expected.txt` line by line: every renderer with its position and size, every
piece of text on every line, every layer with its scroll size.

- **The pages** are from WebKit's LayoutTests, at the revision in
  [`tests/layouttests/WEBKIT_REV`](../../../../../tests/layouttests/WEBKIT_REV). [`make.py`](make.py) prepares them: scripts are
  dropped (nothing here runs one), linked style sheets are put into the page, and a style sheet is added that measures all text in
  the Ahem font, makes the scrollbars of boxes 15 pixels wide and gives the viewport none.
- **The expected results** are not typed or edited. The whole engine wrote them: `margen_treedump`
  ([`treedump.cpp`](../../../../../webkit/Source/Margen/treedump.cpp)) loaded the same prepared pages, on 2026-12-24, built from
  `main` before the renderers' layout code moved into this crate. They are not WebKit's own `-expected.txt` files, which hold the
  widths of other fonts.

## Which pages

All `.html` pages directly in `fast/css-grid-layout`, and the pages of `fast/flexbox`, `fast/table`, `fast/multicol` and `fast/replaced`
that WebKit tests with a render tree dump and the engine job passes
([`tests/layouttests/dumps/pass.txt`](../../../../../tests/layouttests/dumps/pass.txt)). Left out are the pages that need what the
test does not load (an image, a frame, a plugin, an imported style sheet), the pages that write themselves with a script, and
`fast/css-grid-layout/crash-large-positions.html`: the whole engine's `margen_treedump` gave no result for it.

## Making them again

```bash
python3 make.py pages LAYOUTTESTS_DIR        # writes the pages
python3 make.py list > list.tsv              # the input of margen_treedump
margen_treedump --root . --text screen < list.tsv > dumps.tsv
python3 make.py dumps dumps.tsv              # writes the -expected.txt files
```

`margen_treedump` is a program of the whole engine (`scripts/margen-engine --targets margen_treedump`), and has to find the Ahem font
([`Ahem.ttf`](../Ahem.ttf)).
