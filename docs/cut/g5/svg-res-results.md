# G5 S1B, S2B and S1C: the SVG resource and SVG text renderers' layout and paint halves

Package g5-svg-res, branch `agent/g5-svg-res`, base `main` 2015faed (after U and D, #143, and E, M and Q, #145). One package covers three
families of docs/cut/G5-packages.md: S1B (modern SVG resources, masks and filters), S2B (legacy SVG resources and
effects) and S1C (SVG text and glyph geometry, without SVGTextBoxPainter).

**Status: done.** RenderSVGText and the modern and legacy resource renderers are split like RenderBox (B1), RenderGrid
(G) and the table renderers (T): the tree half keeps the resource tree, the text tree and the forwarding members; the
layout and paint bodies are in their own translation units and are reached only through typed families. What other
packages still have to do is under "Handoffs"; what the split leaves undone is in docs/STUBS.md ("G5 S1B, S2B and
S1C").

## What moved

The bodies moved unchanged (multiset comparison of non-blank lines, under "Verification"). No field, size or virtual
slot of any renderer changed; the class headers gained only private declarations and friend classes.

SVG text (S1C):

| File | Before | After | Stage | Holds |
|---|---:|---:|---|---|
| rendering/svg/RenderSVGText.cpp | 1077 | 427 | rendertree | the layout attribute lists, local transform, bounding boxes, positions, hit testing and the dump; 7 forwarders |
| layout/algorithms/g5/svg-res/RenderSVGTextLayout.cpp | - | 650 | boxlayout | text layout: collecting and checking the layout attributes, the per-character layout, laying out the character boxes, the child boxes and the root box, the value list reordering, position and overflow, and the upkeep of the attributes when the subtree changes |
| paint/g5/svg-res/RenderSVGTextPaint.cpp | - | 222 | paint | text paint and the paint of the inline children |

SVG resources (S1B and S2B). The tree files keep the resource tree: the id and registration, the client lists and
their invalidation, the gradient and pattern attributes, geometry queries, bounding boxes, hit testing and the caches.

| Renderer | Tree file before, after | Layout half | Paint half |
|---|---|---|---|
| RenderSVGResourceContainer | 131, 135 | layout (54) | |
| RenderSVGResourceMarker | 169, 163 | layout, layout size check, `computeViewport` (73) | |
| RenderSVGGradientStop | 85, 90 | layout (52) | |
| RenderSVGResourceClipper | 322, 193 | | path clipping, mask clipping and the clipping mode state (197) |
| RenderSVGResourceMasker | 210, 87 | | applying a mask, the mask image buffer, drawing the mask content (173) |
| RenderSVGResourceGradient | 141, 58 | | colour stops, preparing a fill or a stroke (138) |
| RenderSVGResourceLinearGradient, RenderSVGResourceRadialGradient | 73, 67 and 76, 67 | | `createGradient` (57, 61) |
| RenderSVGResourcePattern | 221, 104 | | building the pattern and its tile image, preparing a fill or a stroke (180) |
| LegacyRenderSVGResourceContainer | 265, 267 | layout (59) | |
| LegacyRenderSVGResourceMarker | 151, 129 | layout, `calcViewport` (68) | `applyViewportClip`, `draw` (62) |
| LegacyRenderSVGResourceClipper | 400, 180 | | applying a clip, the clip path and mask, drawing the clip mask (291) |
| LegacyRenderSVGResourceFilter | 292, 157 | | applying and finishing a filter (203) |
| LegacyRenderSVGResourceGradient | 396, 80 | | the gradient data, the fill, stroke and text appliers, colour stops (377) |
| LegacyRenderSVGResourceLinearGradient, LegacyRenderSVGResourceRadialGradient | 65, 66 and 75, 76 | | `buildGradient` (47, 47) |
| LegacyRenderSVGResourceMasker | 211, 106 | | applying a mask and drawing its content (160) |
| LegacyRenderSVGResourcePattern | 284, 104 | | building the pattern and its tile image, applying it (246) |
| LegacyRenderSVGResourceSolidColor | 85, 57 | | applying a solid colour (86) |
| LegacyRenderSVGResource | 274, 243 | | `fillAndStrokePathOrShape` (87) |
| SVGResources | 795, 768 | layout of the resources of a different SVG root (102) | |

Each half is named `<Class>Layout.cpp` or `<Class>Paint.cpp` in layout/algorithms/g5/svg-res/ and paint/g5/svg-res/.
The other new files: `SVGResourceLayoutFamily.cpp`, `SVGResourcePaintFamily.cpp`, `SVGTextLayoutFamily.cpp` and
`SVGTextPaintFamily.cpp` (the integrated families), `paint/g5/svg-res/SVGStageRegistration.cpp` (installs the four families
into every integrated render-stage context; compiled into the Margen tools, not from Sources.txt), and in
rendering/stage/svg-res/ the family interfaces (`SVGResourceStageClients.h`, `SVGTextStageClients.h`), the per-context
handles (`SVGResourceStageState.h`, `SVGTextStageState.h`) and `SVGStages.cpp` (the bundle and lookups).

The other files of the three families are classified whole (docs/cut/g5/svg-res-stages.tsv):

- **rendertree**: RenderSVGInline, RenderSVGInlineText, RenderSVGTextPath, SVGInlineFlowBox, SVGInlineTextBox,
  SVGRootInlineBox, SVGTextQuery, SVGTextLayoutAttributes, SVGTextMetrics, SVGTextFragment.h and SVGRenderTreeAsText (text
  boxes, metrics, published fragments and queries); RenderSVGResourceFilter, RenderSVGResourceFilterPrimitive,
  RenderSVGResourcePaintServer, LegacyRenderSVGResourceFilterPrimitive, SVGResourcesCache and SVGResourcesCycleSolver (the
  resource tree and its caches); every class header and inline header.
- **boxlayout**: SVGTextMetricsBuilder, SVGTextLayoutAttributesBuilder, SVGTextLayoutEngine (with Baseline and Spacing),
  SVGTextChunk and SVGTextChunkBuilder. They are layout algorithms with no tree or paint code, so they are not split, as
  G did for GridTrackSizingAlgorithm and T for TableLayout.
- **paint**: SVGPaintServerHandling.h and SVGPaintServerHandlingInlines.h (helpers that pick the painting resource of
  a shape), no code moved.

## Typed dispatch

`rendering/stage/svg-res/SVGResourceStageClients.h` declares two families that serve all the resource renderers, modern
and legacy (an operation is overloaded on the renderer it runs on):

- `SVGResourceLayoutClient` (boxlayout), 8 operations: `layout` for RenderSVGResourceContainer, RenderSVGResourceMarker,
  RenderSVGGradientStop, LegacyRenderSVGResourceContainer and LegacyRenderSVGResourceMarker; `updateLayoutSizeIfNeeded`
  (modern marker); `calcViewport` (legacy marker); `layoutDifferentRootIfNeeded` (SVGResources).
- `SVGResourcePaintClient` (paint), 20 operations: `shouldApplyPathClipping` (modern clipper); `prepareFillOperation` and
  `prepareStrokeOperation` (modern gradient and pattern); `createGradient` (modern linear and radial); `applyViewportClip`
  (legacy marker); `applyResource` (legacy clipper, filter, gradient, masker, pattern and solid colour);
  `postApplyResource` (legacy filter, gradient, pattern and solid colour); `buildGradient` (legacy linear and radial).

`rendering/stage/svg-res/SVGTextStageClients.h` declares `SVGTextLayoutClient` (5 operations: the three
`subtreeChild...` hooks, `subtreeTextDidChange` and `layout`) and `SVGTextPaintClient` (2: `paint` and
`paintInlineChildren`) for RenderSVGText.

The 35 operations (13 layout, 22 paint) are virtual members of the renderers, or non-virtual members that tree code
or other non-paint code calls (`shouldApplyPathClipping` is read by RenderLayerInlines.h, `layoutDifferentRootIfNeeded` by
SVGRenderSupport.cpp). They keep their signatures as forwarders (`svgResourcePaintClient(renderer).applyResource(*this,
renderer, style, context, resourceMode)`); the original bodies are the private `<name>Implementation` members, called
only by `IntegratedSVGResourceLayout`, `IntegratedSVGResourcePaint`, `IntegratedSVGTextLayout` and
`IntegratedSVGTextPaint` (friends of the renderers, defined in the family files). The handles are shared per services
context (`SVGResourceStageBundle`, `SVGTextStageBundle`, in SVGStages.cpp), so no renderer grew. An operation without its
service stops with the capability assertion the other families use.

The legacy resources `LegacyRenderSVGResource`, `LegacyRenderSVGResourceSolidColor` and `SVGResources` are not
renderers and have no services of their own, so their forwarders find the families through the renderer they act on: the
element a resource is applied to, or the client whose resources are laid out.

The other moved members have no forwarder because every caller is layout or paint code: `applyPathClipping`,
`applyMaskClipping`, `applyMask` and `applyClippingToContext` are called only from RenderLayerPaint.cpp,
RenderLayerSVGAdditionsPaint.cpp and RenderElementPaint.cpp (paint halves); the masker's `drawContentIntoContext` from
SVGResourceImage.cpp; the legacy marker's `draw` from LegacyRenderSVGPath; the text layout phases only from the text
layout half. No tree-half member calls a forwarder-less moved member.

## Includes

The tree files and the halves keep the original files' include lists, plus the stage headers they call. Cutting them to
what each half uses was not done (docs/STUBS.md "G5 S1B, S2B and S1C").

## Stage map and wiring

docs/cut/g5/svg-res-stages.tsv replaces the 112 P0 baseline rows of S1B (35), S1C (39) and S2B (38) ("mixed") and adds
the 34 outputs listed in docs/cut/g5/owned/svg-res.txt (9 layout, 20 paint, 5 stage files). Of the 112 inherited files, 96
are rendertree, 14 boxlayout and 2 paint. The build insertions in docs/cut/g5/svg-res-wiring.txt are applied in this
branch (this package owns Sources.txt, Headers.cmake and webkit/Source/Margen): the 29 new WebCore sources are
`@no-unify`, the four private headers are in Headers.cmake, the registrar is part of margen_COMMON_SOURCES.

## G5 gate tooling

- `python3 scripts/g5-native-includes.py --self-test`: GREEN. `python3 scripts/g5-audit-isolation.py --self-test`:
  GREEN.
- `python3 scripts/check-one-owner.py`: matches g7-partition.py crate_sources() (2118 TUs in 18 crates).
- `ownership()` of g5-native-includes.py stops on this tree, as on main, at the combined package name: the inventory
  (G5-ownership.tsv, p0-stages.tsv) knows `s1b`, `s1c` and `s2b`, the tool requires a stage fragment, its rows and the
  output manifest to carry one inventory name, so `svg-res-stages.tsv` and `owned/svg-res.txt` fail the same check that
  already fails for `c` and `ud` (see Handoffs). This package could not change the tool or the inventory.
- Not run: `scripts/g5-gate.sh` and the link gate (seams and bytes), which need the whole-engine build the gate drives,
  and the per-TU include scan, which needs the combined name accepted.

## Handoffs

| Owner | What |
|---|---|
| Gate tooling and the inventory (scripts/, docs/cut/G5-ownership.tsv, p0-stages.tsv) | Accept combined packages: `svg-res` (like `ud` and `c`), or split this package's outputs by `s1b`, `s1c` and `s2b`. Until then the gate fails on `svg-res-stages.tsv` and `owned/svg-res.txt`. This package could not change either file (outside its paths). |
| R (final manifests) | docs/cut/G5-native-rendertree.sources lists the SVG text layout helpers (SVGTextMetricsBuilder, SVGTextLayoutAttributesBuilder, SVGTextLayoutEngine and its two companions, SVGTextChunk, SVGTextChunkBuilder) as rendertree; this package classifies them boxlayout. The new layout and paint files are in no manifest. |
| S2A (g5-svg-geo, split at the same time) | LegacyRenderSVGPath and LegacyRenderSVGShape call `LegacyRenderSVGResourceMarker::draw` and `applyResource` and `postApplyResource` (forwarders); `draw` is now defined in the paint half, so those files must stay paint-side when they are split. |
| L3 and the boxlayout crate | The tree half still owns `SVGTextLayoutAttributesBuilder` as a member of RenderSVGText (STUBS.md). |
| P0 (plumbing) | margen_g5_plumbing has no check of these families (STUBS.md "G5 S1B, S2B and S1C"). |

## Verification

- Every non-blank line of the 22 original tree files (4,779 lines) is in one of the new files; the only lines missing are
  six definition lines of the legacy `applyResource` and `postApplyResource` members, renamed or re-spelled by the
  split, plus renamed definition lines and the include lists (multiset comparison of non-blank lines, base against the
  tree files and the halves).
- Object check on Depot (`margen-vendor --exec`: the 52 touched or new sources compiled to objects with WebCore's compile
  command, then `nm`): no tree object references a symbol defined in a layout or paint object. The layout halves
  reference the tree (4 symbols) and the paint halves reference the tree (15 symbols), the allowed direction; no layout
  object references a paint object or the other way; the registrar references only the family install functions.
- `scripts/margen-vendor --syntax-check` of every touched and new source (the 22 tree files, 24 half sources, the family
  files, SVGStages.cpp and the registrar): all OK.
- Engine job (`scripts/margen-engine`, on Depot, on this branch rebased onto main 2015faed): the whole engine builds and
  links (315 steps); plumbing 15 of 15, feature tests 29 of 29, WPT subset 13594 of 15175 and LayoutTests 903 of 1074,
  both with no regression against their baselines (run before the rebase onto E, M and Q's merge: 11142 of 12465, same
  result). That is the first link of the new files together with the tree files
  that call the forward-less moved members (RenderLayerPaint.cpp, RenderElementPaint.cpp, SVGResourceImage.cpp,
  LegacyRenderSVGPath.cpp).
- Whole-engine syntax check (`scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore
  webkit/Source/Margen`): checked 3,278, failed 0; the same 7 baseline files as before (SnapshotSerialize,
  InsertListCommand, FrameDestructionObserver, LocalFrame, MarkedText, RenderLayerFilters, RenderView) are the only
  failures, and no bundle's member list differs from main's.
- `margen-build` of the twelve crates that are packages (animtimeline, boxlayout, boxpaint, cssparse, cssstyle, domtree,
  htmlparse, markdom, paintlist, pixpaint, rendertree, svgdom): every crate build=OK test=OK, 255 tests passed in
  total. No crate compiles a file this package changed.
- Not run here: the six Margen targets beyond what the engine job builds, check-quick and check-full. No runtime parity
  result beyond the engine job is claimed.
