# Script tests of CSS syntax, the CSSOM and CSS parsing: what is left

Groups 410 to 424 of the [conformance gap list](../conformance-gaps.md#script-tests-of-css-syntax-the-cssom-and-css-parsing). Opened by the package `document-crates` on 2026-12-25.

The [script tests](../../TESTING.md#running-a-page-under-bun) of `css/css-syntax/`, `css/cssom/` and of every `parsing/` directory under `css/` ask the engine to read a value, a selector or a rule and to write it again. This page puts every one of them that fails into one group, with the cause and whose it is. "Whose" is the crate or package that has the code to change.

## The groups

<!-- groups:begin -->
| Group | What | Whose | Tests failing |
|---|---|---|---|
| [410](#410) | Style sheets that are loaded: `<link>`, `@import`, `@charset` | `loader-2` | 93 |
| [411](#411) | `adoptedStyleSheets` and `CSSStyleSheet.replace()` | C interface | 83 |
| [412](#412) | Interfaces and members of the CSSOM that are not in the C interface | C interface | 35 |
| [413](#413) | Values that `getComputedStyle()` takes from the layout | layout | 300 |
| [414](#414) | Gap decorations: lists, insets, breaks and visibility of rules | done: `gap-decorations` | 0 |
| [415](#415) | Border radius of a side, `border-clip`, `border-shape`, longhands of `box-shadow` | not in WebKit 2.54.3 | 234 |
| [416](#416) | `color-layers()` | `crate-settings` | 170 |
| [417](#417) | Colours: the last digits of a conversion | `gfxtypes` | 15 |
| [418](#418) | Properties and keywords that WebKit's property table does not have | `cssparse` and `cssstyle` | 324 |
| [419](#419) | `::scroll-button()`, `::column`, `::search-text`, `::marker` of generated content | `cssparse` and `cssstyle` | 63 |
| [420](#420) | Shape functions: `polygon(round)`, `path()` and `shape()` in `shape-outside` | `cssparse` and `cssstyle` | 61 |
| [421](#421) | Computed values that `cssstyle` writes in another way | `cssstyle` | 70 |
| [422](#422) | Container units in `calc()` with `sign()` | `cssstyle` ([group 52](css-math-container-units.md)) | 24 |
| [423](#423) | How a value or a selector is written | `cssparse` | 45 |
| [424](#424) | Frames, `matchMedia`, other realms and SVG pages under Bun | test layer | 34 |
| | **All** | | **1,551** |
<!-- groups:end -->

The table is made by [script-document-groups.py](script-document-groups.py) (area `css`) from the results of the engine workflow (artifact `script-test-results`). Run it again with a newer result and `--write`; it fails when a failure is in no group. `--list 418` prints the tests of a group.

### 410

**Style sheets that are loaded.** The pages have a `<link>`, an `@import` or a sheet with its own `@charset`, and a page under Bun loads no other file. The parser's part works: it reports the address and the conditions of an `@import`, and finds the encoding of a sheet from its bytes. The package `loader-2` gives pages their files.

### 411

**`adoptedStyleSheets` and `CSSStyleSheet.replace()`.** The engine has both. The C interface has no call that sets the list of a document or a shadow root, and `replace()` answers with a promise that only a call into the event loop can settle.

### 412

**Interfaces that the C interface does not have.** The descriptors of an `@page` rule are a `CSSPageDescriptors` in the tests and a plain `CSSStyleDeclaration` in Margen; the maps of `@font-feature-values`, the indexed getter of `CSSKeyframesRule` and the descriptors of `@font-face` as attributes are missing. The rules themselves are read and written correctly.

### 413

**Values that come from the layout.** `getComputedStyle()` gives the used value for `width`, `inset`, grid tracks, `transform` and some others, and `caretPositionFromPoint()` asks where text is. The script tests have a window without boxes for most of these pages.

### 414

**Gap decorations.** CSS Gaps 1: lists and `repeat()` in `column-rule` and `row-rule`, their insets, breaks and visibility. WebKit 2.54.3 has only `column-rule` for multi-column boxes. **Done:** the package `gap-decorations` built the rest ([group 171](../wpt-coverage.md)), and none of the 1,392 tests that were here fails any more.

### 415

**New border and shadow properties.** `border-top-radius` and the other shorthands for one side, `border-clip`, `border-shape`, and `box-shadow` as a shorthand of `box-shadow-color`, `-offset`, `-blur`, `-spread` and `-position`. None is in WebKit 2.54.3. All need new rows in the table of properties (`webkit/Source/WebCore/css/CSSProperties.json`), storage in the style and a painter, so the parser alone cannot make them work; `border-shape` is [group 131](../conformance-gaps.md).

### 416

**`color-layers()`.** The parser reads it when `colorLayersEnabled` is on. WebKit has it off, and so has Margen. Which features are on by default is one list for all crates, and the package `crate-settings` owns it.

### 417

**Colours.** What is left are the digits of a converted colour: the tests compute with doubles, the engine converts with floats and keeps `rgb()` in 8 bits as WebKit does.

### 418

**Properties and keywords that are not in WebKit's table.** The parser is made from `CSSProperties.json`, and a value that it takes must have a place in the computed style. Each of these is a small feature through `cssparse` and `cssstyle`:

| Where | What is missing |
|---|---|
| Inline layout | `alignment-baseline`, `dominant-baseline`, `baseline-shift` and `baseline-source` with the values of CSS Inline 3; `vertical-align` as their shorthand |
| Images | `image-resolution`, `object-fit: contain scale-down`, more keywords of `image-rendering`, `image()` |
| Text | `text-size-adjust`, `text-decoration-skip-spaces`, percentages in `text-decoration-inset`, `text-emphasis-position: auto` |
| Generated content | `symbols()` and counters in alternative text, `quotes: match-parent` |
| Fragmentation | `avoid-region` in `break-*`, `columns: 2 / 100px`, `column-fill: balance-all`, `column-span: auto` |
| Sizing | `stretch(<length>)`, `frame-sizing` |
| Grid lanes | The `grid-lanes` shorthand as the draft of 2026 writes it; `inline grid-lanes` is written as `inline-grid-lanes` |
| View transitions | `view-transition-group` |
| Others | `forced-color-adjust`, `ruby-merge`, percentages in `shape-image-threshold`, `outline-color: invert`, `ascent-override` and its relatives and `font-width: auto` in `@font-face`, `color-mix()` in `@font-palette-values`, `sibling-index()` in a keyframe selector |

### 419

**Newer pseudo-elements.** `::scroll-button()`, `::column`, `::search-text`, and `::marker` or `::checkmark` after another pseudo-element. The names come from `webkit/Source/WebCore/css/CSSPseudoSelectors.json`, and each needs a box or a highlight to be more than a name.

### 420

**Shape functions.** `polygon(round 1em, ...)` needs corners in the path builder of `cssstyle`. `path()` and `shape()` in `shape-outside` need `boxlayout` to wrap text around a path. One radius in `ellipse()`: `clip-path-valid.html` wants it and `ellipse-function-invalid.html` forbids it, so WebKit's grammar with two or none stays. And four tests want `arc ... of 10px 10px` back as it was written, while `of 10px` is the same radius twice and the shortest form, which is what the engine writes.

### 421

**Computed values that `cssstyle` writes in another way.** The computed `mask` repeats parts that are initial (29 tests), `display: -webkit-box` with `-webkit-line-clamp` stays as written, `vertical-align: 0` is not `baseline`, `line-height: 2` is not a length, `min-width: auto` is `auto` on boxes that are not flex items.

### 422

**Container units with `sign()`.** The cause is that of [group 52](css-math-container-units.md): a container unit inside `sign()` is resolved before its container has a size.

### 423

**How a value is written.** Left on purpose, each with its reason in [DECISIONS.md](../../DECISIONS.md):

- `scaleX(7)` keeps its capital. Ten tests want `scalex(7)`, `skewx(90deg)` and the like, while the same page wants `translateX(-4px)` as it is.
- `flex: 0` is written `0 1 0%`; one test wants `0px`. The percentage is WebKit's: in a column without a definite height such an item is as tall as its content, and with a length it would have no height.
- A custom property is written from its tokens, not from its source text (3 tests): the engine does not keep the text of every value.
- `perspective(1000)` in `transform` is taken as pixels and written as it was given (3 tests). The standard takes a number in `-webkit-transform` only, and that name is an alias: the parser no longer knows which of the two was written.
- `inline grid-lanes` is written `inline-grid-lanes`, as `inline-grid` is.
- `margin-inline` is written as one where `margin-block` stands between its two sides. The CSSOM standard asks for the parts only where the declaration between can override one of them, and these cannot.
- A font family has the name it has in WebKit: there is no `generic(fangsong)`, `"system-ui"` in quotes is the same family as without, and `-webkit-body` is computed to the standard font of the settings, which is empty in a `Window` (3 tests).
- An angle in radians has six decimals (`90.00021deg`), where one test wants four.

### 424

**The test layer.** Pages that ask for a frame's document, `matchMedia()`, a second realm, or that are an SVG document themselves.
