# rendertree, complete: every open limit, its cause and its result

This page lists every limit of [`rendertree`](../../crates/rendertree/README.md) that some document of the repository still named on 2026-12-29: the crate's README, [STUBS.md](../STUBS.md) (the "G5" sections about the tree builder and the renderers, "rendertree v1", and the rows of "stylecompose part 2" that ask for a change in `rendertree`), [KNOWN-ISSUES.md](../KNOWN-ISSUES.md) KI-31, KI-81 and KI-141, [plans/rendertree.md](rendertree.md), and the lists of known differences in `crates/stylecompose/tests/parity.rs`.

Each limit has one of these results:

- **fixed**: by this package, or found to be gone already when the code was read;
- **belongs to** another package, by name;
- **left out**: a decision in [DECISIONS.md](../DECISIONS.md) says why.

## Trees after a change

A tree that was updated must be the tree that a new document with the same content gets. `crates/stylecompose/tests/parity.rs` compares the two after random edits.

| Limit | Cause | Result |
|---|---|---|
| `::first-letter` after a change (31 of 100 series) | `RenderBlock::firstLetterAndContainer` stops at the first letter's box that is already there and does not ask whether a new tree would choose the same text | **fixed**: `updateMarkersAndFirstLettersAround` looks for the first letter again after each change and drops the box when a new tree would choose another text. The style comes from the block when the box around the text has none |
| A list marker in another box than in a new document (4 of 100 series) | The place of a marker is looked for with the marker and its old anonymous block still in the tree, and a counter in `::before` counts as nothing until its text is there | **fixed**: the place is looked for as if the marker was not in the tree, and a counter counts as the content it will be. Markers of nested items on one line are told apart |
| A counter that is one too high (1 of 100 series) | A counter node keeps its place in the tree of counters when the scope around it changes | **fixed**: the counters are numbered again when a node leaves and when the scope around them changes |
| A space that is missing after a block leaves (8 of 199 series) | A space gets no renderer after a block. When the block leaves, nothing looks at the space again | **fixed**: `RenderTreeWhiteSpace` looks at the white space after a box that comes, goes or leaves the flow |
| A floating or absolutely positioned box beside the text it belongs to (8 of 199 series, two pages) | The tree builder puts such a box beside the anonymous block of the text, where a new tree has it inside | **fixed**: `normalizeAround` puts it into the anonymous block of the text beside it |
| Texts on both sides of a block that begins to float stay on two lines (1 of 199 series) | `removeAnonymousWrappersForInlineChildrenIfNeeded` looks at the first child of each anonymous block only | **fixed**: the anonymous blocks on both sides are joined whatever they begin with |
| Two anonymous tables, rows or cells where a new document has one (3 of 100 series) | Anonymous table parts are joined when a cell leaves between them, and not when another box or a comment does | **fixed**: `joinAnonymousTableParts` runs whatever left between them |
| An anonymous cell and row around white space only (2 of 100 series) | Nothing removes an anonymous table part when the last thing that needed it leaves | **fixed**: the parts go with the last thing that needed them |

The new series of random edits, which also insert nodes between others, showed more causes that no document had named:

| Limit | Cause | Result |
|---|---|---|
| A box inserted before a text whose first letter has a box of its own came between the two | The place was taken from the rest of the text | **fixed** in `RenderTreeBuilder::attachInternal` |
| A white-space-only text was taken for the first letter | WebKit's search stops at the first text | **fixed** in `RenderBlock::firstLetterAndContainer` |
| Columns stayed when their content left | They were only made anew, never dropped, when a node left | **fixed** in `RenderTreeBuilder::MultiColumn` |
| Two anonymous ruby bases beside each other, or ruby text without a base | Ruby boxes were only right when children came in order | **fixed** in `RenderTreeBuilder::Ruby::normalizeBasesAround` |
| A quotation mark kept its level when a quote before it left | Quotes were only counted in a style update, and nothing gets a new style when a node just leaves | **fixed**: `RenderTreeTeardown` counts them again, as it does the counters |
| Content after an element with `display: contents` and an `::after` went before that `::after`, in new trees too | The builder took any `::after` at the end of an inline box for the box's own | **fixed** in `RenderTreeBuilder::Inline` |
| New children of a `<button>` with columns went beside the columns | The form controls' builder did not know that the box inside a button can have them | **fixed** in `RenderTreeBuilder::FormControls` |
| A column set stayed that no content needed any more | Only the boxes that span the columns were looked at | **fixed** in `RenderTreeBuilder::MultiColumn` |
| A positioned box between two texts of a grid or flex box did not divide them | The builder put it at the edge of the texts' item | **fixed** in `RenderTreeBuilder::Block` |
| White space before a table row got a cell of its own | It was put into the anonymous table that was made for the row | **fixed** in `RenderTreeBuilder::attachInternal` |
| The content of a ruby box that is a block changed its order around a ruby element inside it, in new trees too | All text went into the first anonymous ruby box | **fixed** in `RenderTreeBuilder::Ruby`: the content goes into the box beside it |
| Content put before a table row inside an anonymous cell went into that inner table | The builder expected the row to be a part of the outer table | **fixed** in `RenderTreeBuilder::Table` |
| Content added to nested elements with `display: contents` went after the `::after` of the outer one | The iterator over the document gives a wrong depth after nested elements (`domtree`) | **fixed** in `RenderTreePosition`, which does not use the depth any more |
| `::first-line` of a block was missing in the blocks and inline boxes inside it, in a tree without a composer | `RenderTree::build` resolved the rules of each element only | **fixed** in the crate's updater; `Renderer::first_line_style()` answers it |
| Reversed counters kept their numbers when their scope changed: in a list of three, removing the last item left 3, 2 | The start is the sum of the steps in the scope. It was calculated again only when a counter was read, and removing the last element makes nobody read one | **fixed** in `RenderCounter`: each update calculates the starts of changed scopes again and updates the counters whose number changed. List markers follow too (`tests/list_markers.rs`) |
| A new element that counts and shows no number did not change the numbers after it, reversed or not | Its counter node was made only when a counter asked, and those after it had their nodes already | **fixed** in `RenderCounter`: an update makes the nodes that are missing |
| Elements that counted in a scope lost their place when the scope ended | Their nodes went away with the scope, and only the ones that show a number were made again | **fixed** by the same change |
| A counter that became reversed, or stopped, without another integer (`counter-reset: n` to `reversed(n)`) was not numbered again | The comparison of the styles sees the integer only | **fixed** in `RenderElement::styleDidChange`, which compares `counter-reset` too |
| Counters kept their numbers when `contain: style` came or went | Only quotes were counted again | **fixed** in the same function |
| An element that began a counter after others were numbered did not take the numbers that follow it from the counter before it | A new counter node took only nodes that had no counter around them | **fixed** in `makeCounterNode`: nodes of the scope that ends there are made again |
| The numbers after two elements beside each other that both reset a counter were counted in the first of the two, in new trees too | The search for the place of a node took the first reset it met for the parent of the second | **fixed** in `findPlaceForCounter` |
| The markers and `counter(list-item)` of a list kept their numbers when `start` or `reversed` changed | These attributes change no style | **fixed**: `RenderListItem::updateItemValuesForOrderedList` updates the counters too |
| The text of an element with `display: contents` loses the style it inherits when the box around it is made again: in `<span>b<ol>w</ol><li style="display:contents">w</li></span>`, after `display: contents` on the `<ol>`. Only with the composer; `RenderTree::update` is right | `RenderTreeUpdater` in `stylecompose` makes the text again without the inline box that holds the style, because the text has no update of its own | **belongs to** `stylecompose`: open, and a row of [STUBS.md](../STUBS.md). The fix is written and waits in the package's patch for files outside its paths |

Four leftovers of an earlier state remain. The comparison leaves them out. Random edits that compared one of them at a time showed that each can still happen:

| Limit | Cause | Result |
|---|---|---|
| An anonymous block stays although it is alone in its container | Its content is laid out already, and the block that needed it left or became inline | **left out** by decision: nothing on the page changes |
| A floating or absolutely positioned box is first in an anonymous block instead of just before it (1 of about 1,700 series) | A table cell without a table was put before it. The content beside the cell is looked at again, and not the content beside the table made for the cell | **left out** by the same decision: the box comes before the first line either way |
| White space at the start or end of a line keeps its renderer when `white-space` changes and it does not show any more | Only a change of the boxes beside it looks at it again | **left out** by the same decision |
| A text stays a text fragment after its first letter had a box of its own | The kind of a renderer cannot change | **left out** by the same decision |

## The crate's own interface

| Limit | Cause | Result |
|---|---|---|
| `RenderTree::update()` has the style of the cascade only | The crate has no composer: animations, transitions, view transitions, anchor positions and size container queries need `stylecompose`, and most of them a layout | **left out** by decision: the documentation of `update()` names each and points to `Composer` |
| `RenderTree::update()` visits the whole document | It has no list of what changed; the composer has one | **left out** by decision, the same one |
| No tree from a `Window` | [BINDINGS.md](../BINDINGS.md#the-public-api-decided-2026-12-21) has the output function `boxes(window)`, and no second one for the tree without its geometry | **left out** by decision: the tree is a Rust API of its crate |
| A tree with no stage installed tells no stage | It is the rule for a tree that is only built, read and edited | **left out** by decision |
| No mock scrollbars in the dump program | WebKit's test runner draws scrollbars of its own, which are no part of the engine | **left out** by decision |
| 393 of WebKit's render tree dump tests are left out | They need a script, a frame, a plugin, a server or a setting of WebKit's test runner | **left out** by decision |

## Scrolling without a page

| Limit | Cause | Result |
|---|---|---|
| KI-141: setting `scrollTop` on a box ended the program in a document that `boxlayout::TreeLayout` laid out | `RenderLayerScrollableArea::scrollTo` told the page about the scroll, and there is none. Five more places in the scrollable area, the layer and the list box did the same | **fixed**: each asks whether there is a page. `tests/scrolling.rs` scrolls boxes and form controls and reads the positions back |
| `scrollIntoView()` did nothing there | Only the page's code did the scrolling, because it knows the frames | **fixed** in `RenderDOMServices`: without a page the boxes around the element scroll |
| A smooth scroll never arrived there | The page moves the animation on | **fixed** in `useSmoothScrolling`: without a page the box goes there at once |
| The viewport does not scroll there | Every position is given from the start of the document | **left out** by decision |

## Pages of the crate's own test

| Limit | Cause | Result |
|---|---|---|
| `fast/text/international/001.html` (EUC-JP) and `wrap-CJK-001.html` (Shift_JIS) are left out | The test gave its pages to `Margen::Page::loadHTML`, which takes UTF-8 text | **fixed**: the test gives the bytes to `Page::loadBytes`; 95 of 95 pages have the expected tree |
| The test drops a byte order mark itself | The same | **fixed**: `loadBytes` drops it as a browser does |
| `fast/block/positioning/fixed-position-stacking-context.html` is left out | WebKitGTK fails it too ([webkit.org/b/160119](https://webkit.org/b/160119)) | **left out** by decision: there is no expected tree to compare with |
| KI-31, KI-81: some dumps have the same tree and other sizes | The sizes follow CSS Text and CSS Text Decoration, as the web-platform-tests ask. The trees are the same | **left out**: recorded as expected in [KNOWN-ISSUES.md](../KNOWN-ISSUES.md) |

## What the split of the renderers left behind

The twelve "G5" sections of [STUBS.md](../STUBS.md) list 81 rows, 5 of them already done. They were written while each renderer was split into a tree half, a layout half and a paint half inside `webkit/`. Since then every half moved into its own crate, and most rows describe a state that is gone. Each row in STUBS now says so itself; this table groups them by cause.

| Limits | Cause | Result |
|---|---|---|
| The gate tool does not know a package's name; files listed under the wrong stage; files classified and not moved (8 rows) | The tool and its lists described files under `webkit/` | **fixed**: each crate's `native/sources.txt` and its own build decide what belongs to it |
| Tree halves and layout halves keep the include lists of the original files; the tree reaches layout headers (12 rows) | The bodies were moved with their old includes | **fixed**: a crate compiles against itself and the crates below it only, and `crates/rendertree/tests/boundary.rs` checks it |
| Moved members without a forwarder (7 rows) | Only their own half calls them | **fixed**: every test program of `rendertree` except `tests/scrolling.rs` and `tests/list_markers.rs` links without `boxlayout` and `paintcompose`, so a wrong call would not link |
| No plumbing check for a family, or one that was never run (12 rows) | The packages could not run the engine build | **fixed**: `g5_family_plumbing.cpp` checks grids, layers, blocks, flex boxes, tables and controls; for the others the crates' own links are the check |
| A function or header on the wrong side: `renderSubtreeToContext`, `SVGContainerLayout.h`, `clipContextToCSSClippingArea`, `isEmptyInline`, the text attribute builder of SVG, the queries of `Layout::Box`, `TableLayout`, the line iterators, `EventRegionContext`, the frame view's layout context (12 rows) | Two halves in one source tree | **fixed**: each is in the crate that needs it, or below both |
| A renderer holds what layout computed: lines, flex items, scroll dimensions, collapsed borders, SVG shapes, legacy line boxes (6 rows) | WebKit's renderers are one object with their results | **left out** by decision: a renderer is the place of its results, and the stage alone makes them |
| Operations that do nothing, or stop, without a layout stage; the compositing family that waits for painting (5 rows) | A tree may have no stage | **left out** by decision: it is the rule for such a tree |
| The widths of the options of a `<select>` are measured in the tree (1 row) | They need fonts and no layout | **left out** by decision |
| `RenderVTTCue`, text autosizing (3 rows) | Not built in Margen's one configuration | **left out** by the decision "OS-agnostic core, part 2" |
| Compositing has no crate; paint bodies ask the theme and the compositor (3 rows) | They paint | **belongs to** `paintcompose`, where they are now |
| `RenderFlexibleBox::computeGap` is removed (1 row) | Nobody called it | **left out**: a removal on purpose, recorded in its row |
| Facts that were written down as limits: the legacy SVG engine is split too, resources find their family through a renderer, the dump reads layers (6 rows) | | nothing to do |
