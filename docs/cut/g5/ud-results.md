# G5 U and D: render tree construction, hit testing, selection geometry and diagnostics

Package g5-ud, branch `agent/g5-ud`, base `main` b5cfc576 (after C #125, F #127, T #130 and the cssstyle part 2 merge).

**Status: done.** U (rendering/updating/RenderTreeBuilder*, RenderTreePosition: 24 files) and D (hit testing, selection and
caret geometry, regions, the render tree dump, pure geometry and data headers: 41 inventory rows) are one package. The
package definition's done criteria name flex layout; that is a copy of family F's wording, so this package does what its
brief says (families U and D), as C did.

Both families turned out to be tree code almost entirely. The audit read every owned file for layout algorithms, painting
and compositing (body inventory hints, include lists, and the call sites that touch the line layout, the compositor and
the painters) and found three places that belong to another stage. Those three moved; the other 62 inventory rows are
classified `rendertree` as whole files with the reason recorded per file in docs/cut/g5/ud-stages.tsv. Where a family
had no layout or paint body, nothing was split off for the sake of the pattern.

## What moved

The bodies moved unchanged (multiset comparison of non-blank lines, under "Verification").

| Source | Lines before, after | Moved to | Reached through |
|---|---|---|---|
| rendering/updating/RenderTreeBuilder.cpp: `invalidateLineLayout`, the update of a block's inline layout after a renderer was inserted or before it is removed | 1151, 1130 | layout/algorithms/g5/ud/RenderTreeBuilderLayout.cpp (boxlayout) | `RenderTreeBuilderLayoutClient::invalidateLineLayoutAfterTreeMutation` |
| rendering/RenderTreeAsText.cpp: the statement that describes a composited layer's backing (reasons, bounds, draws content, paints into ancestor) | 894, 892 | paint/g5/ud/RenderTreeAsTextPaint.cpp (paint) | `RenderTreeDumpPaintClient::writeCompositedLayerState` |
| rendering/EventRegion.cpp: `EventRegionContext`, the collector the painters and the compositor feed, with the interaction regions it derives | 906, 517 | paint/g5/ud/EventRegionContextPaint.cpp (paint, 439 lines) | direct (every caller is paint or compositing code) |

New in rendering/stage/ud/ (rendertree): `TreeBuilderStageClients.h` and `TreeDumpStageClients.h` (the two families),
`TreeStageState.h` and `TreeStages.cpp` (the handles of one services context, shared so no renderer grows). The registrar
paint/g5/ud/TreeStageRegistration.cpp installs both families for the integrated engine (compiled into the Margen tools,
not from Sources.txt, like the other registrars).

## Typed dispatch and the no-layout rule

- `RenderTreeBuilderLayoutClient` (boxlayout), 1 operation. The builder called `invalidateLineLayout` after attaching and
  before detaching a renderer; it finds the block that holds the renderer, asks the inline layout whether the lines stay
  valid and otherwise drops them. That reads and edits the line layout's own structures, so it is a layout operation.
  The tree half keeps a four-line forwarder with the original name and arguments.
- `RenderTreeDumpPaintClient` (paint), 1 operation. The dump asks it only for a layer that is composited, and a layer is
  composited only by a paint service, so the family is always there when it is asked.

The rule from the design (building, editing, traversing and destroying a tree works with no layout engine, no painter and
no Page) holds for both: a tree whose context never had a layout service has no lines (only layout makes them), so the
builder returns without asking (`layoutServiceNeverInstalled`, the I1 helper, applied to the renderer's parent: the lines belong to the block that holds it, and new text without a layout service can join a block that has lines, which then drops them) and nothing asserts; the dump asks for the
compositor line only for a composited layer. Detaching a layout service after it had run leaves lines in the blocks, so
the request then needs the service and stops with the capability assertion, as I1's text operations do (STUBS.md
"G5 U and D").

## Files classified without a split

| File or group | Why it stays whole |
|---|---|
| RenderTreeBuilder.cpp and its eleven helper files, RenderTreePosition | Creation, attachment, detachment, reparenting, anonymous wrappers (block, table, ruby, first-letter, form controls, SVG, multi-column, list) and teardown. They set dirty bits (`setNeedsLayout...`, `repaint()`), which are tree state and invalidation. First-letter picks a font size from cap heights, which is style arithmetic. |
| HitTestResult, HitTestLocation, HitTestingTransformState, HitTestRequestStyle, PointerEventsHitRules, ClipRect, TransformOperationData | Geometric results and pure geometry and data. They read published geometry; none runs layout or paints. |
| RenderSelection, RenderSelectionGeometry | Selection start and end, selection rectangles, the repaint request when it changes. |
| CaretRectComputation | Caret rectangles from published line geometry (inline iterators), read only. |
| EventRegion | The regions and their queries; only the context moved. |
| RenderTreeAsText | The dump of geometry, style, dirty bits and layers; only the compositor line moved. |
| TextAutoSizing | Configured out on this port; rewrites computed styles. |
| CSSValueKey, CompositingPolicy, CompositingTriggerFlags, GapRects, LayerFragment, LayoutType, Pagination, RenderBoxFragmentInfo, RenderOverflow, RepaintRectCalculation, VisibleRectContext, TextBoxSelectableRange, and the four headers other crates also list (HitTestRequest, HitTestSource, ScrollRectToVisibleOptions, TransformOperationData) | Plain data and geometry; no file edited. |

## Includes

RenderTreeBuilder.cpp drops LayoutIntegrationLineLayout.h; RenderTreeAsText.cpp drops GraphicsLayer.h and
RenderLayerBacking.h; EventRegion.cpp drops Path.h, PathUtilities.h and RenderAncestorIterator.h (only the context used
them). The three files add the stage headers they call. The moved bodies keep the original files' include lists for what
they use (the layout file lists the line layout and text headers; the event region paint file keeps EventRegion.cpp's
whole list). `EventRegion.h` (a header of crates/svgdom) is unchanged.

Compiled with WebCore's compile command on Depot (`nm`), undefined symbols the tree files leave:

| | undefined | `LayoutIntegration::LineLayout::` | `RenderLayerBacking::` | `RenderLayerCompositor::` |
|---|---|---|---|---|
| RenderTreeBuilder.cpp before, after | 115, 112 | 4, 0 | 0, 0 | 0, 0 |
| RenderTreeAsText.cpp before, after | 115, 110 | 0, 0 | 1, 0 | 1, 0 |
| EventRegion.cpp before, after | 18, 9 | 0, 0 | 0, 0 | 0, 0 |

EventRegion.cpp defined 5 `EventRegionContext::` symbols before and none now (they are in the paint object).

## Stage map and wiring

docs/cut/g5/ud-stages.tsv replaces the 65 P0 baseline rows of U and D ("mixed": 24 U, 41 D) and adds the eight outputs
listed in docs/cut/g5/owned/ud.txt (1 layout, 3 paint, 4 stage files). The build insertions in docs/cut/g5/ud-wiring.txt
are applied in this branch: 4 new `@no-unify` WebCore sources, three private headers and the registrar in
webkit/Source/Margen/CMakeLists.txt.

## G5 gate tooling

`python3 scripts/g5-native-includes.py --self-test` and `python3 scripts/g5-audit-isolation.py --self-test`: see
"Verification". `ownership()` stops on this tree, as on main, at the 23 files other packages added after the inventory was
made (no owner row) and at the combined package names: the inventory knows `u`, `d`, `c1` and `c2`, the tool requires a
stage fragment, its rows and the output manifest to carry one inventory name, so `ud-stages.tsv`, `owned/ud.txt` and
C's `c` fail (see Handoffs). `scripts/check-one-owner.py` passes.

Per-TU include scan, run on Depot with `scripts/margen-vendor --exec` against the configured tree:
`g5-native-includes.py --build /cache/htmlcss --configured --report-only` (package `ud`, then all packages). The private
copy on Depot got temporary changes, never committed: the 23 unclassified files classified (owner p0, stage mixed), U and
D renamed `ud` and C1 and C2 renamed `c` in G5-ownership.tsv and p0-stages.tsv. "Before" is main's sources
(RenderTreeBuilder.cpp, RenderTreeAsText.cpp and EventRegion.cpp restored from 9165068a, main when the work began; the
three commits that landed on main since do not touch them) with main's docs, packages `u` and `d`. Paint files are not scanned (the gate counts paint as the upper side).

| | before (U, D) | after (ud) |
|---|---|---|
| files scanned (rendertree and boxlayout stages) | 24 + 37 = 61 | 70 (the 61, the 4 headers other crates also list, which were mixed rows in no manifest and so not scanned before, the layout file and the 4 stage files) |
| mixed inventory inputs | 24 + 37 = 61 | 0 |
| forbidden file/header pairs | 162 (L 103, B 59) + 168 (L 122, B 46) = 330 | 306 (L 192, B 114) |
| rendering/updating/RenderTreeBuilder.cpp | 68 (L 58, B 10) | 35 (L 25, B 10) |
| rendering/RenderTreeAsText.cpp | 38 (L 23, B 15) | 33 (L 23, B 10) |
| rendering/EventRegion.cpp | 6 (B 6) | 6 (B 6) |
| layout/algorithms/g5/ud/RenderTreeBuilderLayout.cpp | | 6 (B 6) |
| rendering/stage/ud/TreeStages.cpp | | 8 (B 8) |
| CaretRectComputation.cpp, HitTestResult.cpp, RenderTreeBuilderSVG.cpp, RenderTreeBuilderFirstLetter.cpp | 64, 32, 28, 23 | unchanged |
| all packages: files, pairs, mixed inputs | 809, 4306, 329 | 818, 4282, 268 |

Pairs are counted per file with its whole header closure, so dropping a direct include removes a pair only when no other
include reaches the header. The 192 L pairs are almost all the tree files reaching inline layout headers through the
block and inline renderer headers (what remains is under "Handoffs" and in STUBS.md). TreeStages.cpp's 8 B pairs are the closure of RenderLayer.h (it includes it to reach a layer's renderer), the layout
file's 6 the closure of the block flow headers.

## Handoffs

| Owner | What |
|---|---|
| Gate tooling and the inventory (scripts/, docs/cut/G5-ownership.tsv, p0-stages.tsv) | Accept combined packages: `ud` (and `c`), or split this package's outputs by `u` and `d`. Until then the gate fails on `ud-stages.tsv` and `owned/ud.txt`. This package could not change either file (outside its paths). The 23 files other packages added since the inventory was made still have no owner row. |
| B4, I2, L3 (inline layout) | RenderBlockFlow owns the line layout, so the builder's and the dump's files keep the block headers that name it (STUBS.md "G5 U and D"). |
| V (frame view) | The builder's "layout is running" assertion and deferred-destruction list read LocalFrameViewLayoutContext. |
| L3 (published geometry) | CaretRectComputation and HitTestResult read inline iterators and line boxes. |
| R (final manifests) | docs/cut/G5-native-rendertree.sources lists the builder files, hit testing and the dump (all rendertree, correct); the new layout and paint files are in no manifest. EventRegionContext's declaration should move to a paint header. |
| P0 (plumbing) | margen_g5_plumbing has no U or D check yet. |

## Verification

- Every non-blank line of the three original files is in one of the new files except one: the `IsRemoval` enum line of
  RenderTreeBuilder.cpp, now in rendering/stage/ud/TreeBuilderStageClients.h (multiset comparison of non-blank lines, base
  against the new files; the layout and paint files and the three tree files).
- Object check on Depot (`margen-vendor --exec`; the eight files compiled to objects with WebCore's compile command, then
  `nm`): the tree objects (RenderTreeBuilder, RenderTreeAsText, EventRegion, TreeStages) reference no symbol defined in the
  layout object or in the two paint objects; the layout object references nothing of the paint or tree objects; the paint
  objects reference the tree half's `EventRegion::unite` (the allowed direction) and, in the registrar only, the layout
  family's install function.
- `scripts/margen-vendor --syntax-check` of the eight files: all OK; again with `-Werror=undefined-inline
  -Werror=undefined-internal -Werror=missing-declarations -Werror=unused-function -UNDEBUG -DASSERT_ENABLED=1`: all OK.
- Engine job (`scripts/margen-engine`, on Depot, after rebasing onto main 7672eccaa): plumbing 15 of 15, feature tests 29 of 29,
  WPT subset 11142 of 12465 and LayoutTests 903 of 1074, both with no regression against their baselines. A first run
  failed one B2 plumbing check (`margen_g5_plumbing`, line 1065, text without a layout service attached to a block that has
  lines): the builder had asked the new text's own services instead of its parent's, so the block kept stale lines. Fixed
  in `invalidateLineLayout` (it now asks the parent's services) and the job passes.
- `margen-vendor --syntax-check-built` on rendering/, paint/g5/ud, layout/algorithms/g5/ud and Margen: 333 checked, 0 failed
  (the four files already failing at the base commit are not counted). `margen-build` on the ten crates that are packages:
  all green, tests unchanged.
