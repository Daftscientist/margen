# Render tree dumps of WebKit LayoutTests pages

The pages here and their `-expected.txt` files are copies of WebKit's own LayoutTests, unchanged, at the revision in
[`tests/layouttests/WEBKIT_REV`](../../../../../../tests/layouttests/WEBKIT_REV) (the `webkitgtk-2.54.3` release, the one
Margen's code comes from). An `-expected.txt` file is WebKit's render tree dump of its page: every renderer, its node and
its geometry, as `RenderTreeAsText` writes it. Each is the one WebKitGTK compares against: the file in
`LayoutTests/platform/gtk/` if there is one, else the one in `LayoutTests/platform/glib/`, else the page's own (33 of the
93 come from `platform/glib` or `platform/gtk`).

The render tree's engine test (`margen_g5_plumbing`, [`g5_plumbing.cpp`](../g5_plumbing.cpp), `checkRenderTreeDumps`)
loads each page of [`tests.txt`](tests.txt) at WebKit's test size, 800 by 600, lays it out, dumps its render tree with
the same `RenderTreeAsText`, and compares the renderer tree of the two dumps line by line: each renderer's name and flags
(`RenderBlock (anonymous)`, `RenderBlock (floating) {DIV}`), its z-index, its node, each layer, and the nesting. The
geometry is not compared: it is the layout engine's answer, not the render tree's, and it depends on the fonts.

## Which pages

Every page of the LayoutTests directories the engine job fetches (`fast/block`, `fast/inline`, `fast/css`,
`fast/selectors`, `fast/text`, `fast/css-generated-content`, `fast/lists`, `fast/dynamic`) whose expected result is a
render tree dump, except pages that use a script (WebKit's test controller needs one) or load another file (an image, a
style sheet, a frame or a plugin). That is 96 pages. Three are left out:

- `fast/text/international/001.html` and `fast/text/international/wrap-CJK-001.html` are EUC-JP and Shift_JIS text, and
  the engine's `loadHTML` takes UTF-8.
- `fast/block/positioning/fixed-position-stacking-context.html`: WebKitGTK fails it too (`platform/gtk/TestExpectations`,
  webkit.org/b/160119). Its expected dump stacks the fixed-position boxes as the macOS port does, and the page says that
  the result differs between ports.

The rule looks only at the files and at WebKitGTK's own expectations.
