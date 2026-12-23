# Masks, clip paths, reference boxes and 3D transforms of SVG elements

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-svg-mask-and-clip-path`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 40 (39 WPT reftests and 1 LayoutTest); the list is [tests/svg-mask-and-clip-path.txt](tests/svg-mask-and-clip-path.txt) |
| First goal (stage) | paint |
| Crates | `paintcompose`, `rendertree`, `svgdom` |
| Effort estimate | 6 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |

### Cause

WebKit's default SVG engine takes only the first mask layer, and only when it is a `<mask>` element: images, `mask-repeat`, `mask-position`, `mask-clip` and `mask-composite` have no effect on SVG elements. The basic shapes of `clip-path` ignore the transform and the `viewBox` of the element they clip, and 3D transforms are drawn flat.

### Brief

Belongs to the package `svg-render`.

1. Masks: when an SVG element has a mask that is not exactly one `<mask>` reference, paint its mask layers with `BackgroundPainter` over the element's reference box, as boxes do. This also fixes `mask-image-3f`, `-3g`, `-3i` and `mask-composite-2d`, whose references mask an SVG element.
2. Clip paths: `clipContextToCSSClippingArea` has to map the shape by the element's own coordinate system, and `foreignObject` and text need a reference box.
3. `clip-path: url()` to another document or a `data:` URL needs the resource to be loaded first.
4. `transform-box: stroke-box` counts the stroke.
5. 3D transforms: a child of an SVG element with `perspective` is seen in it. WebKit's layer-based SVG engine does this (`LayerBasedSVGEngineEnabled`, off by default); the default engine draws SVG flat. The LayoutTest `svg/compositing/svg-poster-circle.html` compares such an SVG with the same scene in HTML. It passed while both were flat.

### Done when

- every test of [tests/svg-mask-and-clip-path.txt](tests/svg-mask-and-clip-path.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/paintcompose/native/Source/WebCore/paint/g5/svg-geo/`
- `crates/rendertree/native/Source/WebCore/rendering/svg/`
