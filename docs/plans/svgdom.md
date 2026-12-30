# Plan: `svgdom` and drawing SVG

This page is about SVG in Margen as a whole: the elements ([`svgdom`](../../crates/svgdom/README.md)), their renderers and layout ([`rendertree`](../../crates/rendertree/README.md) and files still in `webkit/`) and their painters ([`paintcompose`](../../crates/paintcompose/README.md)).

**Since 2026-12-28 the SVG DOM is complete** and in all five languages, and no limit of `svgdom` is open without a decision or an owner. The list is in [svgdom-complete.md](svgdom-complete.md). What is left on this page is about drawing and belongs to other crates.

## Status 2026-12-22 (package svg-render): SVG is laid out and painted in the whole engine; not yet through the `margen` crate's `Window`

Since 2026-12-30 a `Window` with the `Layout` engine lays SVG out, so `getBBox()`, `getCTM()` and the text measures answer there. Drawing from a `Window` is still to come.

SVG draws in the whole-engine build, with WebKit's own SVG code: an `<svg>` in an HTML page, an SVG file opened as a document, and SVG as an image or a CSS background. It did so before this package, but nothing measured it. This package measured it, fixed what was wrong, and put SVG in the engine job.

| Suite | Before | After |
|---|---:|---:|
| Web-platform-tests, area "SVG" (1,064 tests, new in the job) | 845 | 911 |
| All enrolled web-platform-tests (22,820) | 20,829 | 20,895 |

**Not reached:** a program that uses the crates cannot draw SVG. `record` is not on the `margen` crate's `Window`, and `paintcompose` does not compile the painters in its own build (`rendertree` has built the renderers since 2026-12-22; [plans/paintcompose.md](paintcompose.md), "Order from here"). SVG needs nothing extra for that step: it goes through the same recording as the rest of the page.

### What works

- **Shapes, paths, text, groups and `use`**, with `transform`, `viewBox` and `preserveAspectRatio`.
- **Paint**: fill and stroke, dashes, gradients, patterns, markers, `paint-order`, opacity, blending.
- **Clip paths, masks and filters.**
- **`<foreignObject>`** (HTML inside a drawing) and nested images.
- **Style sheets** in and on SVG, and CSS animations and transitions of SVG elements.
- **Links into a drawing**: `drawing.svg#view`, `#svgView(...)` and `#xywh=x,y,w,h`.

Fixed in this package:

- **Markers.** Each marker sits on a point of the path data as it is written, turned the way SVG 2 says, also on closed subpaths, on arcs and on segments without length.
- **Text on a path.** `<textPath>` takes a path in its own `path` attribute, and `side="right"`.
- **Views.** `#svgView(...)` and `#xywh=` are read as their specifications say, and a wrong one is ignored as a whole. A `<view>` with a wrong `viewBox` leaves the drawing's own.
- **`<svg>`**, the outermost one and one inside a drawing, takes a `transform` attribute.
- **`visibility: collapse`** hides shapes and images.
- **Gradients and patterns** with an empty transform attribute still inherit the one of the element they refer to.
- **`clipPath`, `mask` and `pattern`** work whatever their conditional attributes (`systemLanguage`, `requiredExtensions`) say.
- **References** (`href`) may have white space around them.

### What does not work

**SMIL, by decision.** `<animate>`, `<set>`, `<animateTransform>` and `<animateMotion>` do not run: a drawing that has them shows its state without the animation. The scope says "SMIL: no" ([PROJECT.md](../PROJECT.md), section 4.1). WebKit's code for it is in the crate and one condition keeps it still; see "SMIL: what turning it on would take" below.

**`<tref>` to a text further down.** WebKit's `<tref>` hears of changes to the text it repeats through DOM mutation events, and those are off by default, in WebKitGTK as in Margen. So a `<tref>` that stands before its text stays empty, and one after it works. SVG 2 has dropped the element.

**Failing tests.** 120 web-platform-tests and 41 of WebKit's LayoutTests in `svg/`, each with its cause and owner in [svgdom-complete.md](svgdom-complete.md#every-failing-drawing-test). The largest groups are `link-parameters` (23), SVG 2 text in lines (11), `context-fill` and `context-stroke` (10), SVG files as images (10) and `<foreignObject>` (8).

### In the engine job

The area "SVG" of [`scripts/verify/wpt.py`](../../scripts/verify/wpt.py) holds the reference tests of `svg/` and the parsing and computed-value tests of SVG's own properties (`svg/*/parsing/`). Tests are chosen by directory and by the rules every area uses, never by result.

## SMIL: what turning it on would take

The owner's scope says no (2026-11-19), and [`tests/wpt/scope.tsv`](../../tests/wpt/scope.tsv) still counts the 327 tests of `svg/animations` as applicable, because three of them are enrolled, so the rest lower the coverage figure. This section is for the case that the scope changes.

Turning it on is small: `SMILTimeContainer` starts no timeline when the process has no ordinary page, and every page of Margen counts as a utility page. Commit `c1d1a04c0` (in the history of the pull request) has the change (the test becomes "does the document have a page") and `706019d0b` takes it out. It was measured while it was on: 2 more web-platform-tests, 6 more reference tests of WebKit and 35 more of its render tree dumps, with no regression.

## Order from here

1. `<foreignObject>` as a stacking context, and isolation at the outermost `<svg>` (13 tests): both are decided where layers are made, in `rendertree`.
2. SVG images with a size of their own in `<image>` (5 tests): the layout half is in `webkit/Source/WebCore/layout/algorithms/g5/svg-geo/`, the paint half in `paintcompose`.
3. `context-fill` and `context-stroke` (about 8): the values in `cssparse`, then the painters.
4. References to other files (7): `loader-2`, which gives `CachedSVGDocument.cpp` a crate.
5. `record` on the `Window`, which is `paintcompose`'s plan.

## Changes in the files of other packages

Handed over as a patch and applied with this package:

- **`transform` on an inner `<svg>`** and **`visibility: collapse`** on shapes and images: 5 web-platform-tests. The paint halves are `paintcompose`'s; the tree halves go with them, because one without the other clips the content in the wrong place.
- **A test that a recorded display list of an SVG drawing is the engine's picture**, pixel for pixel, for an `<svg>` in a page, one `<svg>` element and an SVG document (`paintcompose_plumbing.cpp`).
- **WebKit's own SVG tests in the engine job**: the directory `svg` of LayoutTests, with 451 reference tests (400 pass) and 725 render tree dumps (676 exact). The W3C pages of that suite are laid out at 480 by 360, as WebKit's runner does. Of the 49 dumps that differ, 35 are of pages with SMIL animations, and WebKitGTK does not pass 8 of the others either. The patch gives the cause of each. The new list also takes in 285 dump tests of the painting directories, which `main` fetches but had not listed yet (283 are exact).
- **Figures** in [TESTING.md](../TESTING.md), [STATUS.md](../STATUS.md) and [ROADMAP.md](../ROADMAP.md).
