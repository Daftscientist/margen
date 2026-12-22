# G5 S1A and S2A: modern and legacy SVG geometry and containers

Package g5-svg-geo, branch `agent/g5-svg-geo`, base `main` a8876ee36 (after G5 S1B, S2B and S1C, #149).

**Status: done.** S1A (modern, layer-based SVG geometry and containers: 46 inventory rows) and S2A (legacy: 26 rows) are
one package. The package definition's done criteria name flex layout; that is a copy of family F's wording, so this
package does what its brief says (families S1A and S2A), as C and U and D did.

The split follows A1, A2, V, B1 to B4, H, I1, C, F, G, T, U, D and E, M, Q. Each of 14 renderer files (and the two helper
classes SVGRenderSupport and SVGRenderingContext) keeps its tree state and gives the layout and paint bodies to a half;
the original member is a forwarder with the same name and arguments when it is virtual or called from outside its half.
Both engines use the same two typed families, so the 72 inventory rows become one stage map (docs/cut/g5/svg-geo-stages.tsv).

## What moved

The bodies moved unchanged (multiset comparison of non-blank lines, under "Verification"). Line counts of the tree files,
before and after (the SVG renderer files of rendering/svg/ and rendering/svg/legacy/ that moved a member):

| Tree file | Before, after | Layout half | Paint half |
|---|---|---|---|
| RenderSVGContainer | 269, 163 | `layout`, `layoutChildren` | `paint` |
| RenderSVGEllipse | 179, 171 | | `fillShape`, `strokeShape` |
| RenderSVGForeignObject | 137, 100 | `updateLogicalWidth`, `computeLogicalHeight`, `layout` | `paint` |
| RenderSVGHiddenContainer | 60, 58 | `layout` | |
| RenderSVGImage | 428, 239 | `layout`, `updateImageViewport` | `paint`, `paintIntoRect`, `paintForeground`, `bufferForeground` |
| RenderSVGModelObject | 393, 388 | | `paintSVGOutline` |
| RenderSVGPath | 306, 221 | | `strokeShape`, `drawMarkers`, `strokeZeroLengthSubpaths` |
| RenderSVGRect | 211, 186 | | `fillShape`, `strokeShape` |
| RenderSVGRoot | 679, 436 | replaced width and height, `layout`, `updateLayoutSizeIfNeeded`, `layoutChildren` | `paint`, `paintObject`, `paintContents` |
| RenderSVGShape | 465, 355 | `layout` | `fillShape`, `strokeShape`, `paint`, the stroke context, the markers |
| RenderSVGViewportContainer | 227, 223 | `updateLayoutSizeIfNeeded` | |
| SVGRenderSupport | 722, 637 | `layoutChildren` and its two helpers | |
| SVGRenderingContext | 315, 91 | | the move constructor, destructor, `prepareToRenderSVGContent`, `renderSubtreeToContext`, `clipToImageBuffer`, `bufferForeground` |
| SVGContainerLayout.cpp | 240, moved whole | the whole class (`git mv`) | |
| LegacyRenderSVGContainer | 288, 180 | `layout` | `paint` |
| LegacyRenderSVGEllipse, Rect | 178, 170; 208, 184 | | `fillShape`, `strokeShape` |
| LegacyRenderSVGForeignObject | 198, 117 | sizing and `layout` | `paint` |
| LegacyRenderSVGHiddenContainer | 64, 63 | `layout` | |
| LegacyRenderSVGImage | 317, 206 | `layout`, `updateImageViewport` | `paint`, `paintForeground` |
| LegacyRenderSVGPath | 324, 243 | | `strokeShape`, `drawMarkers`, `strokeZeroLengthSubpaths` |
| LegacyRenderSVGRoot | 617, 435 | replaced sizes, `layout` | `paintReplaced` |
| LegacyRenderSVGShape | 562, 418 | `layout` | `fillShape`, `strokeShape`, `paint`, the stroke context, the markers |
| LegacyRenderSVGViewportContainer | 110, 97 | `determineIfLayoutSizeChanged`, `calcViewport` | `applyViewportClip`, `paint` |

New in rendering/stage/svg-geo/ (rendertree): `SvgGeometryStageClients.h` (the two families), `SvgGeometryStageState.h`
and `SvgGeometryStages.cpp` (the handles of one services context), and `SvgGeometryShared.h` (see below). New in
layout/algorithms/g5/svg-geo/: 14 `*Layout.cpp` halves, `SVGRenderSupportLayout.cpp`, `SVGContainerLayout.cpp` and the
family (17 files, 1912 lines). New in paint/g5/svg-geo/: 18 `*Paint.cpp` halves (9 modern, 9 legacy), `SVGRenderingContextPaint.cpp`,
the family and the registrar (21 files, 2500 lines). The registrar installs both families for the integrated engine and is compiled into the Margen
tools, not from Sources.txt, like the other registrars. All new .cpp files are `@no-unify`.

Left in the tree on purpose, with the reason in docs/cut/g5/svg-geo-stages.tsv: RenderSVGBlock, RenderSVGTSpan,
RenderSVGTransformableContainer, LegacyRenderSVGModelObject, LegacyRenderSVGTransformableContainer (tree state and
geometry only), SVGBoundingBoxComputation and SVGPathFromElement (geometry that answers for a tree no one laid out),
and the legacy hidden container's empty `paint`.

## Typed dispatch and the no-layout rule

- `SvgGeometryLayoutClient` (boxlayout), 26 operations (13 per engine): container, foreignObject, hidden container, image,
  root (also the replaced width and height), shape and viewport container layout.
- `SvgGeometryPaintClient` (paint), 29 operations (14 modern, 15 legacy): container, shape (and ellipse, rect, path), root,
  foreignObject, image and viewport container painting, fill, stroke and markers.

Both are used by the two engines (the operation takes the renderer class as its first argument). A request that finds no
service stops with `RELEASE_ASSERT_WITH_MESSAGE`, as the other families do. Queries that need no layout engine and no
painter stay in the tree half and keep working with no service: `updateShapeFromElement`, `strokeBoundingBox`,
`isPointInFill`, `isPointInStroke`, `getTotalLength`, `getPointAtLength`, the coordinate mapping, repaint rectangles and
`SVGBoundingBoxComputation`.

Constants and inline helpers that a tree file and a half both used (file-local statics in the original files) are declared
once in rendering/stage/svg-geo/SvgGeometryShared.h: the default width and height of an outermost svg element (300 and
150, which the two engines defined separately), the two `markerForType` overloads and `currentContentTransformation`.

## Includes

The 11 tree files whose bodies moved drop the headers only those bodies used: LayoutRepainter.h (10 files), the container
layout and transform updater headers, SVGRenderingContext.h (5 legacy files), GraphicsContext.h, ImageQualityController.h,
RenderLayoutState.h, BorderShape.h and the resource headers of SVGRenderingContext.cpp; the tree files that had no
forwarder add no stage header. RenderSVGTransformableContainer.cpp and RenderSVGViewportContainer.cpp drop an unused
SVGContainerLayout.h. SVGRenderingContext.cpp keeps RenderLayer.h (the coordinate-system queries read a layer). The halves
keep the original files' include lists (STUBS.md "G5 S1A and S2A").

Compiled with WebCore's compile command on Depot and read with `nm`, the objects of the three groups (24 tree objects: the 23
split files and the stage file; 17 layout; 21 paint):

| | objects | defined symbols | undefined symbols |
|---|---|---|---|
| tree | 24 | 965 | 595 |
| layout | 17 | 118 | 127 |
| paint | 21 | 186 | 189 |

No tree object references a symbol that a layout or paint object defines. The layout and the paint objects reference 31
symbols each that the tree objects define (the allowed direction); the paint objects reference no layout symbol except the
layout family's install function in the registrar. One other object in the SVG directory references a paint half symbol: RenderSVGDOMUpdates.o (owner G3) calls
`SVGRenderingContext::renderSubtreeToContext`. After the rebase onto the merged resource and text package (g5-svg-res,
b71c303e5) the resource renderers, RenderSVGText and the legacy clipper, masker and pattern no longer do: their painting
moved to paint/g5/svg-res/, which calls the helper from the paint side. It is a handoff (below). No object of any package references a layout symbol of this package outside the layout files and the
tree forwarders.

## Stage map and wiring

docs/cut/g5/svg-geo-stages.tsv replaces the 72 P0 baseline rows of S1A and S2A (all "mixed": 46 S1A, 26 S2A; SVGContainerLayout.cpp
is listed at its new path) and adds the outputs listed in docs/cut/g5/owned/svg-geo.txt (4 stage files, 17 layout, 21 paint = 42). The build
insertions in docs/cut/g5/svg-geo-wiring.txt are applied in this branch: new `@no-unify` WebCore sources, four private
headers, the registrar in webkit/Source/Margen/CMakeLists.txt, and the SVGContainerLayout.cpp line moved to its new path.

| Stage | Rows |
|---|---|
| rendertree | 73 (the tree files and headers, and the 4 stage files) |
| boxlayout | 19 (the 17 layout files, SVGContainerLayout.h, SVGLayerTransformUpdater.h) |
| paint | 21 |

## G5 gate tooling

`python3 scripts/g5-native-includes.py --self-test` and `python3 scripts/g5-audit-isolation.py --self-test`: both GREEN
(see "Verification"). `ownership()` stops on this tree, as on main, at the combined package name (the inventory knows `s1a`
and `s2a`; the tool requires a stage fragment, its rows and the output manifest to carry one inventory name, so
`svg-geo-stages.tsv` and `owned/svg-geo.txt` fail, like `ud` and `c`) and at the 23 files other packages added after the
inventory was made (no owner row). `scripts/check-one-owner.py` passes.

Per-TU include scan, run on Depot with `scripts/margen-vendor --exec` against the configured tree:
`g5-native-includes.py --build /cache/htmlcss --configured --report-only` (package `svg-geo`). The private copy on Depot
got temporary changes, never committed: the 23 unclassified files classified (owner p0, stage mixed), S1A and S2A renamed
`svg-geo` in G5-ownership.tsv and p0-stages.tsv, C1 and C2 `c`, U and D `ud`, and SVGContainerLayout.cpp dropped from
G5-native-rendertree.sources (it is boxlayout now). "Before" is main 186563b47 (the base of the first run of this package) with its own docs, packages `s1a` and `s2a`; "after" is this branch on main a8876ee36, with every combined package's inventory names renamed to its fragment.

| | before (s1a + s2a) | after (svg-geo) |
|---|---|---|
| files scanned | 46 + 26 = 72 | 92 (the 73 rendertree and 19 boxlayout rows of svg-geo-stages.tsv; paint files are not scanned) |
| mixed inventory inputs | 72 | 0 |
| forbidden file/header pairs | 578 (B 476, L 102) | 701 (B 632, L 69) |

The pairs grow because the scan now counts the halves, which keep the original include lists: each half carries the
closure of the headers the original file listed (B pairs reach PaintInfo.h, GraphicsContext.h and RegionContext.h through
RenderLayer.h and RenderView.h). The L pairs fall from 102 to 69 (60 before the rebase onto the merged resource and text
package, whose header changes added 9 L and 4 B pairs): the tree files no longer include the container layout
and the layout repainter headers. Pairs are counted per file with its whole header closure.

## Handoffs

| Owner | What |
|---|---|
| Gate tooling and the inventory (scripts/, docs/cut/G5-ownership.tsv, p0-stages.tsv) | Accept combined packages: `svg-geo` (and `ud`, `c`), or split this package's outputs by `s1a` and `s2a`. Until then the gate fails on `svg-geo-stages.tsv` and `owned/svg-geo.txt`. This package could not change either file (outside its paths). The 23 files other packages added since the inventory was made still have no owner row. |
| G3 (RenderSVGDOMUpdates.cpp) | Its subtree buffer calls `SVGRenderingContext::renderSubtreeToContext`, now in paint/g5/svg-geo/; route it through a paint family. |
| g5-svg-res (RenderSVGResourceMasker.cpp) | Still includes SVGContainerLayout.h without calling the class (it moved to layout/algorithms/g5/svg-geo/). |
| R (final manifests) | docs/cut/G5-native-rendertree.sources lists the SVG files (rendertree, correct); the new layout and paint files and SVGContainerLayout.cpp's new path are in no manifest, and SVGContainerLayout.h should move next to its definition. |
| P0 (plumbing) | margen_g5_plumbing has no S1A or S2A check yet. |

## Verification

- Every non-blank line of the 25 original files (the renderer files, SVGRenderSupport, SVGRenderingContext and
  SVGContainerLayout.cpp, read from main) is in one of the new files, except 19 lines, all expected (multiset comparison
  of non-blank lines, base against the tree files and the halves; no `#include` line is lost): the renamed definition
  lines (`computeLogicalHeight` of the two foreignObject renderers and the four legacy `paint(PaintInfo&, const LayoutPoint&)`
  definitions, which gained a named parameter in the half), and the file-local statics now in SvgGeometryShared.h (the root
  default size constants and the lines using them, the two `markerForType` definitions and `currentContentTransformation`).
- Object check on Depot (`margen-vendor --exec`; the 62 files compiled to objects with WebCore's compile command, then
  `nm`; table under "Includes"): no tree object references a symbol defined in a layout or paint object; no layout object
  references a paint or tree-forwarder symbol of the other half; the paint objects reference the layout family's install
  function in the registrar only. Other tree objects of the SVG directory that call a paint half symbol: RenderSVGDOMUpdates.o.
- `scripts/margen-vendor --syntax-check` of the 63 touched and new .cpp files: all OK, also with `-Werror=undefined-inline
  -Werror=undefined-internal -Werror=missing-declarations -Werror=unused-function -UNDEBUG -DASSERT_ENABLED=1`.
- `margen-vendor --syntax-check-built --bundles webkit/Source/WebCore webkit/Source/Margen` (after rebasing onto a8876ee36):
  3315 checked, 0 failed; the seven baseline failures (SnapshotSerialize, InsertListCommand, FrameDestructionObserver,
  LocalFrame, MarkedText, RenderLayerFilters, RenderView) are the same as at the base commit.
- Engine job (`scripts/margen-engine`, on Depot, after rebasing onto main a8876ee36): build OK, plumbing 15 of 15, feature
  tests 29 of 29, WPT subset 13951 of 15548 and LayoutTests 903 of 1074, both with no regression against their baselines.
- `margen-build` on rendertree, svgdom, boxlayout, boxpaint, paintlist, domtree and cssstyle: all green, tests unchanged
  (16, 5, 32, 52, 25, 15, 60). The other crates (animtimeline, cssparse, docshot, htmlparse, markdom, pixpaint) were built
  green before the rebase and none of them includes a file this package touched.
- `scripts/check-one-owner.py` and `scripts/check-doc-links.py` pass.
