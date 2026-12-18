# G5 H: RenderLayer's layout, paint and compositing halves

Package g5-h, branch `agent/g5-h`, base `main` 1ccf4681 (after B4, #119).

**Status: done.** RenderLayer is split like RenderBox (B1), RenderBoxModelObject (B2), RenderBlock (B3) and
RenderBlockFlow (B4), with a third half: the tree half keeps the layer tree, its stored state and the forwarding members;
the layout, paint and compositing bodies are in their own translation units and are reached only through typed families.
Compositing is a stage of its own, not paint (DECISIONS.md, "compositing is a stage of its own, below no crate yet").
What other packages still have to do is under "Handoffs"; what the split leaves undone is in docs/STUBS.md ("G5 H").

## What moved

The bodies moved unchanged (multiset comparison of non-blank lines, under "Verification"); only their definition lines
were renamed where a member became a forwarder.

| File | Stage | Contents |
|---|---|---|
| rendering/RenderLayer.cpp (7072 lines, now 5374) | rendertree | Layer creation and destruction, the layer tree (children, z-order and normal-flow lists, stacking contexts, top layer), dirty bits and descendant-dependent flags, transforms and perspective, clip rects, bounding boxes, repaint rects, fragments, hit testing, reflections, the filter object and the scrollable area it owns, event regions, `setBackingProviderLayer`, `compositedWithOwnBackingStore`, `enclosingCompositingLayer(ForRepaint)`, the tree dumps; the 23 forwarders. |
| rendering/RenderLayerSVGAdditions.cpp (now 502 lines) | rendertree | SVG layer state, the DOM-order child lists, segmentation, `computeRendererTransformForSVG` and SVG hit testing. |
| layout/algorithms/g5/h/RenderLayerLayout.cpp (772 lines) | boxlayout | The layer position update after layout, style change, overflow scroll and document scroll: `updateLayerPositionsAfter*`, `recursiveUpdateLayerPositions(AfterScroll)`, `ancestorLayerPositionStateChanged`, `flagsForUpdateLayerPositions`, `willUpdateLayerPositions`, `updatePagination`, `updateLayerPosition`, `computeLayerPositionAndIntegralSize` and the position-update counters and assertions. |
| paint/g5/h/RenderLayerPaint.cpp (1320 lines) | paint | `paint`, `paintLayer(WithEffects)`, `paintLayerContents(AndReflection)`, `paintLayerByApplyingTransform`, `paintList`, transparency layers, clipping and border-radius clips, clip paths, filters for painting, font subpixel quantization, the per-fragment phases (background, foreground, outline, mask, child clipping mask, overflow controls, event and accessibility regions), transformed layers in fragments. |
| paint/g5/h/RenderLayerSVGAdditionsPaint.cpp (488 lines) | paint | `paintResourceLayerForSVG`, the SVG clip path, the SVG paint-order children (negative z-order, foreground, non-layer children, DOM order), transformed SVG renderers. |
| paint/g5/h/RenderLayerCompositing.cpp (374 lines) | compositing (counted as paint) | `ensureBacking`, `clearBacking`, `removeSelfFromCompositor`, `removeDescendantsFromCompositor`, `disconnectFromBackingProviderLayer`, `contentChanged`, `setBackingNeedsRepaint(InRect)`, `canRender3DTransforms`, `willCompositeClipPath`, `hasCompositedMask`, `isBitmapOnly`, `allowsDynamicContentScaling`, `simulateFrequentPaint`, the front/back buffer test hooks. |
| paint/g5/h/RenderLayerStageRegistration.cpp | integration | Installs the three families (compiled into the Margen tools, not from Sources.txt). |
| rendering/stage/h/RenderLayerStageClients.h, RenderLayerStageState.h | rendertree | The family interfaces and the per-context handle bundle. |

H's other files are classified whole (docs/cut/g5/h-stages.tsv): RenderLayer.h, RenderLayerInlines.h,
RenderLayerSVGAdditions.h, RenderLayerSVGAdditionsInlines.h, OverlapTestRequestClient.h (an interface renderers
implement) and PaintFrequencyTracker.h (timestamps a layer holds) are rendertree; LayerOverlapMap.{cpp,h}, used only by
RenderLayerCompositor, is compositing.

Two tree-half helpers that were file-static are now declared in the stage header, because both the tree and a half call
them: `nextScrollingScope()` (layer creation and the position update must share one counter) and
`transparencyClipBox()` with its two enums (hit testing and transparency layers). They stay defined in RenderLayer.cpp.

## Typed dispatch

`rendering/stage/h/RenderLayerStageClients.h` declares three families:

- `RenderLayerLayoutClient` (boxlayout), 4 operations: the four `updateLayerPositionsAfter*` entry points.
- `RenderLayerPaintClient` (paint), 6 operations: `paint`, `paintLayer`, `paintLayerWithEffects`,
  `paintLayerByApplyingTransform`, `paintLayerContents`, `paintResourceLayerForSVG`.
- `RenderLayerCompositingClient` (compositing), 13 operations: the compositing members above except the test hooks and
  `simulateFrequentPaint`, which only the compositing half calls.

A member forwards when code outside its half calls it (other renderers, the frame view, the compositor, the tree half);
members called only from inside their half (`paintList`, the per-fragment phases, `recursiveUpdateLayerPositions`, ...)
moved without a forwarder. The forwarders keep the original signatures (`renderLayerPaintClient(*this).paintLayer(*this,
...)`); the original bodies are private `RenderLayer::<name>Implementation` members, called only by
`IntegratedRenderLayerLayout`, `IntegratedRenderLayerPaint` and `IntegratedRenderLayerCompositing` (friends of
RenderLayer, defined at the end of the halves). The handles are shared per services context (`RenderLayerStageBundle`,
held in RenderLayer.cpp), so RenderLayer keeps its size. An operation without its service stops with the capability
assertion B1 to B4 use.

The compositing family is installed with `RenderStageKind::Paint`: the integrated engine installs no compositing service
(margen_g5_plumbing checks that it does not), and a compositor needs the paint service of its context. The layer is
destroyed by `RenderLayerModelObject::willBeDestroyed` before `RenderObject::willBeDestroyed` detaches the services, so
the destructor's `clearBacking` still has its family.

## Includes

RenderLayer.cpp drops GraphicsContext.h, GraphicsLayer.h, BitmapImage.h, TransformPaintScope.h,
AccessibilityRegionContext.h and OverlapTestRequestClient.h, and adds the two stage headers and wtf/NeverDestroyed.h.
RenderLayerSVGAdditions.cpp drops TransformPaintScope.h; CSSFilterRenderer.h and RenderLayerFilters.h stay (the tree half
still creates the filter object). The halves keep the original files' include lists plus the stage clients header.

Compiled (WebCore's compile command, `nm` of the objects), the symbols the files leave undefined:

| | undefined | RenderLayerBacking:: | RenderLayerCompositor:: | GraphicsLayer | GraphicsContext | RenderLayerFilters:: |
|---|---|---|---|---|---|---|
| RenderLayer.cpp before | 305 | 14 | 9 | 3 | 9 | 10 |
| RenderLayer.cpp after | 255 | 4 | 4 | 0 | 0 | 5 |
| RenderLayerSVGAdditions.cpp before | 58 | 0 | 0 | 0 | 4 | 0 |
| RenderLayerSVGAdditions.cpp after | 42 | 0 | 0 | 0 | 0 | 0 |
| RenderLayerLayout.cpp | 41 | 1 | 2 | 0 | 0 | 0 |
| RenderLayerPaint.cpp | 91 | 1 | 0 | 0 | 14 | 5 |
| RenderLayerSVGAdditionsPaint.cpp | 34 | 0 | 0 | 0 | 4 | 0 |
| RenderLayerCompositing.cpp | 35 | 11 | 4 | 3 | 0 | 0 |

The tree half's remaining backing, compositor and filter symbols are the queries and notifications listed in STUBS.md
("G5 H"): it still owns `m_backing` and `m_filters`.

## Stage map and wiring

docs/cut/g5/h-stages.tsv replaces the ten P0 baseline rows of H's files ("mixed") and adds the seven outputs listed in
docs/cut/g5/owned/h.txt. The gate tool accepts no `compositing` stage, so the compositing half and LayerOverlapMap are
counted as `paint` with "stage compositing" in their evidence (handoff below). The build insertions in
docs/cut/g5/h-wiring.txt are applied in this branch (this package owns Sources.txt, Headers.cmake and
webkit/Source/Margen); the four new WebCore sources are `@no-unify`.

## G5 gate tooling

`python3 scripts/g5-native-includes.py --self-test`: GREEN. `python3 scripts/g5-audit-isolation.py --self-test`: GREEN.
`ownership()` on this tree stops, as on main, at the 23 files other packages added after the inventory was made, none of
them H's; `manifests()` passes. With those 23 classified temporarily (owner p0, stage mixed), `ownership()` passes and
gives H's 17 files the stages of h-stages.tsv.

Per-TU include scan, run on Depot with `scripts/margen-vendor --exec` against the configured tree, the 23 files
classified temporarily in the job's private copy only: `g5-native-includes.py --build /cache/htmlcss --configured
--report-only`, for package h and for all packages. "After" is e574a790. "Before" is the same tree with H's ten rows
removed from h-stages.tsv, so H's original files fall back to their P0 rows (mixed); the scanned files are the same, and
RenderLayer.cpp and RenderLayerSVGAdditions.cpp are compared at 1ccf4681 in the symbol table above.

| | before (P0 rows) | after |
|---|---|---|
| H files scanned (rendertree and boxlayout stages) | 13 | 13 |
| mixed inventory inputs | 10 | 0 |
| forbidden file/header pairs | 158 (B 112, L 44, compose 2) | 155 (B 109, L 44, compose 2) |
| rendering/RenderLayer.cpp | 50 (B 25, L 24, compose 1) | 47 (B 22, L 24, compose 1) |
| rendering/RenderLayerSVGAdditions.cpp | 41 (B 21, L 20) | 40 (B 20, L 20) |
| layout/algorithms/g5/h/RenderLayerLayout.cpp | 26 (B 25, compose 1) | 26 (B 25, compose 1) |
| rendering/LayerOverlapMap.cpp | 8 (B 8) | 9 (B 9) |
| RenderLayer.h, RenderLayerInlines.h, RenderLayerSVGAdditionsInlines.h, RenderLayerStageClients.h | 8 each (B) | 8 each (B) |
| RenderLayerSVGAdditions.h | 1 (B) | 1 (B) |
| LayerOverlapMap.h, OverlapTestRequestClient.h, PaintFrequencyTracker.h, RenderLayerStageState.h | 0 | 0 |
| all packages: files, pairs, mixed inputs | 763, 4366, 438 | 763, 4363, 428 |

The scan is per file with its whole header closure, so dropping a direct include removes a pair only when no other
include reaches the header. RenderLayer.cpp's B pairs are mostly reached through RenderLayer.h itself (GraphicsContext
state, GraphicsLayer enums, ImageBuffer, PaintInfo, RegionContext) and through RenderLayerBacking.h,
RenderLayerCompositor.h and RenderLayerFilters.h, which the tree half still needs (STUBS.md "G5 H"); its 24 L pairs come
through the inline iterators and the flex and inline layout headers that the renderer headers it includes reach (the
F, G and I2/L3 handoffs of B4). LayerOverlapMap.cpp's scan counts one more pair (RegionContext.h) because it is now scanned
as a classified file (`paint`, the compositing count), not as a mixed input; its includes did not change.

Not run: `scripts/g5-gate.sh` and the link gate (seams and bytes), which need the whole-engine build.

## Handoffs

| Owner | What |
|---|---|
| Gate tooling (scripts/) | scripts/g5-native-includes.py accepts the stages rendertree, boxlayout, paint, compose, support and mixed. It should accept `compositing` (counted as B, like paint), so that h-stages.tsv can name the stage of RenderLayerCompositing.cpp and LayerOverlapMap. |
| R (final manifests) | docs/cut/G5-native-rendertree.sources lists rendering/LayerOverlapMap.{cpp,h} (compositing) and PaintFrequencyTracker.h (now rendertree, correctly there); LayerOverlapMap belongs with the compositor's files, not with rendertree's. |
| G6 (compositing) | RenderLayerBacking and RenderLayerCompositor call the forwarders (`ensureBacking`, `clearBacking`, `contentChanged`, `setBackingNeedsRepaint*`, the paint entry points); the tree half's queries over `m_backing` and its compositor notifications wait for the compositing attachment (STUBS.md "G5 H"). |
| paintcompose | The paint half calls `backing()` and `compositor()` directly; the other split paint bodies ask `PaintCompositingClient`. |
| Q (scrolling) | RenderLayerScrollableArea calls `updateLayerPositionsAfterOverflowScroll` and the paint forwarders; unchanged signatures, nothing to do. |
| P0 (plumbing) | margen_g5_plumbing has no H check yet (STUBS.md "G5 H"). |
| G5 inventory owner | docs/cut/G5-ownership.tsv and p0-stages.tsv lack the 23 files named in B4's results (unchanged). |

## Verification

- Every non-blank line of the original RenderLayer.cpp and RenderLayerSVGAdditions.cpp is in one of the new files
  (multiset comparison of non-blank lines). The edited lines are the renamed definition lines, the two helpers made
  non-static (`nextScrollingScope`, `transparencyClipBox`) with the enums and forward declaration that moved to the stage
  header, and the include lists.
- Object check on Depot (`margen-vendor --exec`: the six files compiled to objects with WebCore's compile command, then
  `nm`): the tree objects (RenderLayer.cpp 332 defined, 254 undefined; RenderLayerSVGAdditions.cpp 32, 42) reference no
  symbol defined in the layout, paint, SVG paint or compositing objects. The layout, paint and compositing objects never
  reference each other. Each references the tree (layout 15 symbols, paint 29 plus 2 of the SVG additions, SVG paint 2
  plus 3, compositing 8), the allowed direction; the paint and SVG paint objects reference each other (5 and 3 symbols,
  paint to paint).
- `scripts/margen-vendor --syntax-check` of RenderLayer.cpp, RenderLayerSVGAdditions.cpp and the five new sources: all OK.
  Again with `-Werror=undefined-inline -Werror=undefined-internal -Werror=missing-declarations -Werror=unused-function
  -UNDEBUG -DASSERT_ENABLED=1`: all OK except RenderLayer.cpp, whose one error (`no member named 'frame' in
  'WebCore::RenderLayerModelObject'`, in the unchanged tree dump code) is the same at 1ccf4681 with the same flags.
- Whole-engine syntax check at e574a790 (`scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore
  webkit/Source/Margen`): checked 3179 (B4's 3175 and the four new WebCore sources), failed 0, with the same 7 baseline
  files that already fail at 1ccf4681 (SnapshotSerialize, InsertListCommand, FrameDestructionObserver, LocalFrame,
  MarkedText, RenderLayerFilters, RenderView); no bundle's member list changed.
- `margen-build` of all 24 crates at e574a790: every crate build=OK test=OK (490 tests passed in all). No crate
  compiles a file this package changed (OverlapTestRequestClient.h, in crates/svgdom/native, is unchanged).
- Not run here: the six Margen targets, check-quick and check-full, and the plumbing binaries. They need the whole-engine
  build, which this package may not run.
