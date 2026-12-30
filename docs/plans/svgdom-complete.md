# Plan: finish `svgdom`

What was open about SVG when this package started (2026-12-28), why, and what became of it. How SVG is laid out and drawn is in [svgdom.md](svgdom.md).

## Numbers

Before: the engine workflow of `main` at `e7ecfbeb` (2026-12-25). After: run [52502567685](https://github.com/Daftscientist/margen/actions/runs/52502567685) (2026-12-29), on this branch merged with `main` at `5d58442e`, with its edits in other crates.

| Suite | Before | After |
|---|---:|---:|
| Web-platform-tests of the engine job, `svg/` (1,080) | 951 | 960 |
| WebKit LayoutTests, `svg/` (451) | 410 | 410 |
| Script tests, `svg/` without `svg/animations` (394 pages) | 875 of 3,608 | 2,832 of 3,832 |
| Script tests, `svg/animations` (274 enrolled) | 9 | 12 (SMIL is off by decision) |

No test that passed before fails, in `svg/` or anywhere else, and 14 pages outside `svg/` pass more tests than before. The row of the 394 pages counts every page that ran. The expected results in `tests/wpt/script/` leave out pages that do not test the engine, so their totals are a little smaller (2,758 of 3,709).

The 1,000 script results in `svg/` that are not a pass, by what stands in their way. A test that fails only because the one before it stopped is counted with that one. None is `svgdom`'s:

| Results | Cause | Owner |
|---:|---|---|
| 483 | The Window's Layout engine cannot lay out an `<svg>`: `getBBox()`, `getCTM()`, the text metrics, `getBoundingClientRect()` | `window-treelayout` |
| 237 | The CSS property `d` | off, as in WebKit; `crate-settings` |
| 74 | Tests that wait for a load, a navigation, a frame, a script or an event of the page | `loader-2`, `pagerun` |
| 61 | `attributeStyleMap` | `cssstyle` |
| 51 | What is at a point (`elementFromPoint()`) | `window-treelayout` |
| 35 | Computed `width` and `height` of an element without a box | `cssstyle` |
| 25 | Whether a point is inside a path | `paintcompose` |
| 15 | Need the clock of SMIL | off by decision |
| 8 | Focus and event attributes, the same for every element | `document-crates` |
| 7 | `transform` in the computed style | left out by decision |
| 4 | Values of `dominant-baseline` and `stroke` | `cssparse` |

Before this package there were 2,733. The biggest group then, 1,987, was that the SVG DOM was missing from the API of the five languages.

## Every open limit

"Result" is one of: fixed, belongs to another package, or left out by a decision.

| Limit | Where it was written | Cause | Result |
|---|---|---|---|
| The SVG DOM is missing from Rust, C, C++, Python and Bun | script tests, BINDINGS.md section 17 | `margen-bindgen` had no group for the SVG interfaces | **Fixed**: the `svg` group, in all five languages |
| Filter primitives build no effect without a render layer | crate README, STUBS | The effect classes draw, and live in `paintlist`, which `svgdom` may not use | Belongs to painting ([decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete)). `svgdom` is complete without it, see [below](#the-filter-primitives) |
| SMIL animations do not run | crate README, STUBS | Scope of the project | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete) |
| The CSS property `d` | crate README, engine and script tests | WebKit has it switched off | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete); the switch belongs to `crate-settings` |
| SVG documents by URL (`<use>`, gradients and patterns from another file) | STUBS, 7 engine tests | `CachedSVGDocument.cpp` is in no crate | `loader-2` |
| SVG through the `Window`: layout | STUBS, 167 script results | The Layout engine refuses `<svg>` | `window-treelayout` |
| SVG through the `Window`: drawing | STUBS | `record` is not on the `Window` | `paintcompose` |
| `<tref>` before its text | STUBS | DOM mutation events are off | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete); SVG 2 has no `<tref>` |
| SVG elements outside an `<svg>` take no part in animations | STUBS | They have no computed style there | `animtimeline` |
| `color-interpolation-filters` without the composer | STUBS | The value comes from the style layer | `stylecompose` |
| `param()` and `link-parameters` (23 engine tests) | svgdom.md | CSS values and functions that WebKit does not have | `cssparse` |
| SVG 2 text in lines (11 engine tests) | svgdom.md | WebKit does not have `inline-size` for SVG text | `boxlayout` |
| `<foreignObject>` as a stacking context, isolation at the outermost `<svg>` (13 engine tests) | svgdom.md | Decided where layers are made | `rendertree`, outside `rendering/svg` |
| `context-fill` and `context-stroke` (about 12) | svgdom.md | New CSS values, then the painters | `cssparse`, `paintcompose` |
| SVG images with a size of their own in `<image>` (5) | svgdom.md | Layout of the image | `boxlayout`, `paintcompose` |
| The path command `B` (3) | svgdom.md | The path parser does not know it | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete): no browser has it |
| `getPathData()`, `setPathData()`, `getPathSegmentAtLength()` (90 script results) | script tests | WebKit does not have them | **Fixed**: new code in `svgdom` |
| The parts of a link's address, `ping`, `download` and `referrerPolicy` of `<a>` (about 90) | script tests | WebKit does not have them | **Fixed**: the code of HTML's `<a>` |
| `referrerPolicy`, `fetchPriority` and `crossOrigin` of `<image>` and `<script>` (24) | script tests | WebKit does not have them | **Fixed** |
| A negative length where none is allowed, from the markup (29) or from a program (108); an invalid `tabindex` (24) | script tests | WebKit kept the wrong value, or the one before it | **Fixed**: the initial value, as SVG 2 says |
| A held item of a list went dead when the attribute changed (30); `animVal` of a list kept the old items (8) | script tests | Every change made new items | **Fixed**: the items stay and take the new values |
| Computed styles and lengths stayed old after a change through the SVG DOM, in a document without layout (2, and 20 of the lengths above) | script tests | The change did not count as one of the document | **Fixed** |
| Lengths in `em`, `ex` and `rem` stayed old after the font size changed, in a document without layout, and with them the length of a shape | review of this package; no web-platform-test shows it | A length took the last computed style without asking whether it still held | **Fixed**, with a test in Rust (`crates/margen/tests/svg.rs`, because `svgdom`'s own tests run without the style layer that `em` needs) and a case that all five languages run (`svg.lengths-follow-the-style`) |
| `SVGMatrix.multiply({ a: 2 })` (7), `side` of `<textPath>` (1) | script tests | WebKit does not have them | **Fixed**: both in the API |
| Angles too large for a number, and how angles are written (3) | script tests | A conversion could give infinity | **Fixed**: clamped, and written as CSS writes numbers |
| The viewport of elements in a `<symbol>` that no `<use>` shows (1), the length of a shape sized in percent (1), a point on a straight edge (1) | script tests | Small differences from SVG 2 | **Fixed** |
| A length with `var()` (9) | script tests | The parser refused it | **Fixed**: reads as 0 of unknown type |
| `href.baseVal` changed `href` and `xlink:href` (20) | script tests | Two attributes stand for one property | **Fixed** |
| `currentScale` and `currentTranslate` of an `<svg>` in a page (3) | script tests | WebKit has them for standalone documents only | **Fixed** |
| `text-overflow` and `white-space` as attributes (6) | script tests | Not in WebKit's list | **Fixed** |
| `transform`, `gradientTransform` and `patternTransform` in the computed style (5) | script tests | The renderer reads the attribute, not the style | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete) |
| `isPointInFill()` and `isPointInStroke()` in the `Window` (23) | STUBS, script tests | Only the drawing library knows | `paintcompose` |
| `attributeStyleMap` and other typed values (37); computed `width` and `height` of elements without a box (about 21) | script tests | CSSOM, not SVG | `cssstyle` |
| `oncut`, `oncopy`, `onpaste` and `oncontextmenu` belong to `SVGElement` and not to `Element` (4); the root element, iframes and players take the focus (4) | script tests | WebKit's DOM for every element | `document-crates` |
| Three old values of `dominant-baseline` are still accepted (3) | script tests | The CSS parser | `cssparse` |
| Loads, navigation, iframes, scripts, `@import` in `svg/` tests | script tests | Nothing is loaded and no script of the page runs | `loader-2`, `pagerun` |

## Every failing drawing test

Every test of `svg/` in the engine job that still fails, by cause. Test names leave out `svg/` and the ending. How each one fails was read from the two pictures it compares.

### Web-platform-tests (120 of 1,080)

| Tests | Which | Cause | Result |
|---:|---|---|---|
| 23 | `styling/css-linked-parameters/*` | CSS values passed into an SVG image; WebKit does not have them | `cssparse` |
| 11 | `text/reftests/text-inline-size-*` (8), `text-multiline-*` (3) | SVG 2 text in lines | `boxlayout` |
| 10 | `painting/reftests/paint-context-*` (5), `text/reftests/text-context-fill`, `painting/parsing/fill-valid` and `stroke-valid` (4) | The values `context-fill` and `context-stroke` | `cssparse`, then `paintcompose` |
| 10 | `embedded/image-preserveaspectratio-*` (5), `embedded/image-fractional-width-vertical-fidelity`, `as-image/sprite-sheet-fractional-size`, `painting/reftests/non-scaling-stroke-non-uniform-scale` and `non-scaling-stroke-with-none-preserve-aspect-ratio`, `linking/reftests/media-fragment-spatial-percent-viewbox-no-size` | An SVG file as an image: its own size and ratio, and a size with a fraction, which is rounded to whole pixels | `boxlayout` (size), `paintcompose` (drawing) |
| 8 | `extensibility/foreignObject/*` | `<foreignObject>` is no stacking context, so what has a layer inside it is drawn apart from it; its box for `clip-path` starts at 0, 0 and not at its `x` and `y` | `rendertree`, where layers are made |
| 5 | `render/reftests/blending-*` | Blending does not stop at the outermost `<svg>` (4); a line of one pixel differs at the edge (`blending-001`) | `rendertree` |
| 4 | `path/property/*` | The CSS property `d` | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete); the switch belongs to `crate-settings` |
| 3 | `path/bearing/*` | The path command `B` | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete) |
| 3 | `animations/*` | SMIL | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete) |
| 3 | `struct/reftests/use-external-resource-nested-image`, `-nested-symbol`, `-target-pseudo-002` | A file that `<use>` refers to and that refers to another file, or is styled by `:target` | `loader-2` |
| 3 | `struct/reftests/use-inheritance-001`, `-nth-child-of`, `-nth-last-child-of` | Which selectors match a copy that `<use>` makes: WebKit asks in the tree of the original, SVG 2 in the tree of the copy | `cssstyle` |
| 5 | `painting/parsing/stroke-linejoin-valid` (2), `stroke-dashoffset-valid`, `stroke-width-valid`, `text/reftests/textpath-pathlength-css-display-none` | `arcs` and `miter-clip`; `0` is written as `0px`; `path-length` in CSS | `cssparse` |
| 3 | `painting/reftests/text-shadow-*` | `text-shadow` on SVG text | `paintcompose` |
| 7 | `text/reftests/first-letter`, `rtl-text-path`, `text-bidi-controls-anchors-1` and `-2`, `text-positioning-list-combining-marks` and `-indexing`, `dominant-baseline-hanging-small-font-size` | Layout of SVG text: `::first-letter`, the direction of a `<textPath>`, positions of combining marks and of reordered letters, a baseline rounded at small sizes | `boxlayout` |
| 2 | `text/reftests/lang-attribute`, `xml-lang-attribute` | The language does not choose another font; the test fonts have one for all three languages | `fontcore` |
| 1 | `text/reftests/text-xml-space-001` | `xml:space` on a `<g>`: the browser's style sheet for SVG sets `white-space` on `<text>` again | `domtree`, which has the style sheet |
| 1 | `render/order/z-index` | `z-index` on SVG elements needs WebKit's newer SVG engine, which is off, as in WebKit | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete) |
| 1 | `painting/reftests/display-none-mask` | A mask that is missing or not displayed, on a `<foreignObject>` and on HTML inside it | `rendertree`, `paintcompose` |
| 1 | `struct/reftests/use-foreignObject` | `<use>` of a `<foreignObject>` | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete) |
| 1 | `text/reftests/text-unknown-element-not-rendered` | `<altGlyph>` shows its text | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete) |
| 1 | `linking/reftests/href-filter-element` | `href` on `<filter>` | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete) |
| 2 | `styling/nested-svg-sizing-viewport-units`, `-with-ICB` | `width` and `height` in the style of an inner `<svg>` | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete) |
| 12 | `coordinate-systems/viewBox-fractional-valid`, `geometry/reftests/percentage` and `percentage-attribute`, `painting/reftests/percentage`, `percentage-attribute` and `non-scaling-stroke-006`, `painting/marker-005` and `marker-006`, `pservers/reftests/pattern-opacity-01`, `struct/reftests/inner-svg-rotate-transform`, `text/reftests/opacity` and `textpath-shape-001` | The same picture. Smoothed edges differ, or a half-transparent colour by one step of 255 | `paintcompose`: the drawing library rounds |

### WebKit's LayoutTests (41 of 451)

| Tests | Which | Cause | Result |
|---:|---|---|---|
| 14 | `compositing/outermost-svg-*` (8), `compositing/segment-composited-with-z-index` and `svg-poster-circle`, `dom-paint-order/*` (2), `z-index/*` (2) | They ask for WebKit's newer SVG engine: SVG in 3D space, `z-index` on SVG elements. WebKit has it off | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete); [KI-15](../KNOWN-ISSUES.md) |
| 7 | `animations/animated-string-class-instances`, `animated-string-href`, `polygon-set`, `polyline-set`, `custom/href-svg-namespace-animate-target`, `stroke/animated-non-scaling-rxry`, `animated-non-scaling-stroke` | SMIL | Left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete) |
| 4 | `transforms/layout-tiny-elements-in-scaled-group`, `rotation-origin-in-small-units`, `rotation-tiny-element-in-group`, `translation-tiny-element` | Shapes smaller than 1/64 of a unit, scaled up. The area to paint is kept in 64ths and becomes empty. WebKit's ports fail them too | `paintcompose` (`PaintInfo`) |
| 4 | `filters/svg-gaussianblur-edgeMode-duplicate`, `gradients/spreadMethodClose2`, `stroke/non-scaling-stroke-gradient-text`, `text/alt-glyph-for-surrogate-pair` | WebKit's Linux ports list them as failing too: an edge of a blur, a gradient whose ends meet, a gradient on a stroke of text, a glyph chosen by `<altGlyph>` | `paintcompose` (3); `<altGlyph>` left out by [decision](../DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete) |
| 3 | `filters/feConvolveMatrix-zero-divisor`, `feDropShadow-negative-deviation`, `feGaussianBlur-negative-deviation` | The tests want no picture for a wrong value. Filter Effects 1 gives the value a meaning, and Margen follows it | Expected: [KI-32](../KNOWN-ISSUES.md), [KI-120](../KNOWN-ISSUES.md) |
| 1 | `transforms/svgsvgelement-transform` | The expected picture is that of an inner `<svg>` whose `transform` is ignored. SVG 2 applies it | Expected: [KI-120](../KNOWN-ISSUES.md) |
| 1 | `custom/conditional-processing-2` | Two of its four squares are MathML | Out of scope ([PROJECT.md](../PROJECT.md)) |
| 2 | `custom/position-fixed.html` and `.svg` | Two tests with one name. Each matches its own reference; the runner also compares it with the other's | the test runner (`scripts/verify/layouttests.py`) |
| 1 | `css/display` | Its reference shows a picture from `css2.1/`, a folder the job does not fetch | the test runner (`scripts/verify/fetch-suites.sh`) |
| 4 | `clip-path/clip-opacity` and `clip-opacity-translate`, `text/offset-square-svg-font`, `transforms/transformed-text-fill-gradient` | The same picture. Colours differ by one to four steps of 255, or eight pixels at an edge | `paintcompose`: the drawing library rounds |

### Fixed on the way

These were `svgdom`'s, or in the SVG renderers:

- **Text and dashes along a circle or an ellipse** sit where they do on the same arcs of a `<path>` (not with `vector-effect: non-scaling-stroke`, where the outline is still one ellipse) (`shapes/reftests/pathlength-002` and `-003`, `css/motion/offset-path-url-004`).
- **A gradient that refers to one inside `<text>`** inherits nothing from it and keeps its own stops (`pservers/reftests/gradient-inheritance-not-in-rendertree-01` and `-02`).
- **`width: min-content`** and the other keywords on `<image>` mean the size of the picture (`styling/image-sizing-min-content`).
- **A gradient or pattern on a stroke with `vector-effect: non-scaling-stroke`** follows the CSS transforms around the drawing once, not twice (`painting/reftests/non-scaling-stroke-paint-server-transform`).
- **`overflow: auto` on an inner `<svg>`** clips (`painting/inner-outer-svg-overflow-auto`).
- **The tolerance that a test declares** was not read in SVG files, where its element has a prefix (`<html:meta name="fuzzy">`), so the runner compared them exactly (`shapes/rect-03`, and six tests in `css/css-masking`).

## The filter primitives

`feBlend`, `feFlood` and the others do two things. They hold what the author wrote, and they build an effect that draws. The first is `svgdom`'s and is complete. The second is painting:

- The effect classes (`FEBlend` and the rest) work on image buffers and are in `paintlist`. `svgdom` is two layers below it.
- WebKit's `SVGFilterEffectBuilder.cpp` and Margen's `FilterPainting.cpp`, which make the effects, are in no crate yet. They go with the other painters to `paintcompose`.
- A change of an attribute reaches the effect: `svgdom` tells the render layer, which updates the effect or has it built again.

The evidence:

- The crate's test `filter_primitives_hold_what_an_effect_is_built_from` reads and changes the primitives through the API in a program without layout or painting.
- In the whole engine, where the effects are built, 303 of 313 web-platform-tests in `css/filter-effects` pass, and the filter tests of WebKit's own suite that are listed in `tests/layouttests/pass.txt`.

## What the SVG DOM has

The interfaces of SVG 2, from WebKit's `svg/` folder: all elements, their animated attributes, lengths, angles, points, transforms, matrices and the lists of them, in C (`margen/svg.h`), C++, Rust, Python and Bun. New besides WebKit's own:

- `getPathData()`, `setPathData()` and `getPathSegmentAtLength()`.
- `getTotalLength()` and `getPointAtLength()` answer for shapes that are not displayed.
- On `<a>` the parts of the address (`protocol`, `host`, `hash` and the rest), `download`, `ping` and `referrerPolicy`; on `<image>` and `<script>` `referrerPolicy` and `fetchPriority`.
- `side` of `<textPath>`, and `SVGMatrix.multiply()` with any object that has the numbers of a matrix.
- The items of a list stay the same objects when the attribute changes.

What needs layout (`getBBox()`, `getCTM()`, the text metrics) answers in a `Window` with the `Layout` engine, which lays out SVG since 2026-12-30, and is refused without it. Hit tests of a path (`isPointInFill()`) need the drawing library. Not in the API, by decision: the clock of SMIL, `decode()`, and what SVG 2 removed (`SVGPathSeg`, `SVGViewSpec`, `SVGFontElement`, `SVGTRefElement`).
