# G5 G: RenderGrid's layout and paint halves

Package g5-g, branch `agent/g5-g`, base `main` ea5834e8 (after H, #120). The older attempt named in the package
definition (tag `wip/g5-b3`, from before the crate split) does not touch a grid file, so nothing of it is reused.

**Status: done.** RenderGrid is split like RenderBox (B1), RenderBoxModelObject (B2), RenderBlock (B3),
RenderBlockFlow (B4) and RenderLayer (H): the tree half keeps the box tree, the placement a grid stores and the
forwarding members; the layout and paint bodies are in their own translation units and are reached only through typed
families. What other packages still have to do is under "Handoffs"; what the split leaves undone is in docs/STUBS.md
("G5 G").

## What moved

The bodies moved unchanged (multiset comparison of non-blank lines, under "Verification"); only the definition lines of
the eight members that became forwarders were renamed. No field, size or virtual slot of RenderGrid changed.

| File | Before | After | Stage | Holds |
|---|---:|---:|---|---|
| rendering/RenderGrid.cpp | 2733 | 636 | rendertree | construction and destruction, style changes and what they dirty, `setNeedsItemPlacement`, the subgrid and masonry relations (`isSubgrid*`, `isMasonry`), the stored placement (`currentGrid`, `numTracks`, `gridSpanForGridItem`, the spans of out-of-flow items), the published track list (`trackSizesForComputedStyle`, `setResolvedTrackSizes`), `isExtrinsicallySized`, `selfAlignmentForGridItem`, `allowedLayoutOverflow`, hit testing, `renderName`; the family lookup and the 8 forwarding members |
| layout/algorithms/g5/g/RenderGridLayout.cpp | - | 2281 | boxlayout | 77 RenderGrid member bodies (grid and masonry layout, placing the items on the grid, track sizing and the positions of the grid lines, content and self alignment, stretching, baselines, gaps and gutters, intrinsic widths, the grid areas of out-of-flow items, the resolved track list), the 8 file-local helper functions only they use, and the integrated layout family |
| paint/g5/g/RenderGridPaint.cpp | - | 64 | paint | `paintChildren` (the items in `order`-modified document order) and the integrated paint family |
| paint/g5/g/RenderGridStageRegistration.cpp | - | 16 | integration | installs both families into every integrated render-stage context (compiled into the Margen tools, not from Sources.txt) |
| rendering/stage/g/RenderGridStageClients.h | - | 49 | rendertree | the two family interfaces |
| rendering/stage/g/RenderGridStageState.h | - | 31 | rendertree | the per-context family handles |
| rendering/GridLayoutFunctions.cpp | 424 | 72 | rendertree | the six relations between the writing modes and directions of a grid and its items: `isOrthogonalGridItem`, `isOrthogonalParent`, `flowAwareDirectionForGridItem`, `flowAwareDirectionForParent`, `isFlippedDirection`, `isSubgridReversedDirection` |
| layout/algorithms/g5/g/GridLayoutFunctionsLayout.cpp | - | 396 | boxlayout | the other 21 functions and their 4 file-local helpers: item margins with the extra margins of ancestor subgrids, the sizes grid layout overrides on its items, the stretch and second-pass queries, auto margins, the track size a style gives a track |
| rendering/RenderGrid.h | 342 | 359 | rendertree | unchanged members; the 8 private `...Implementation` declarations and the two family friends |
| rendering/GridLayoutFunctions.h | 108 | 112 | rendertree | unchanged declarations; a comment says which file defines which |

GridLayoutFunctions is split the way B3 split FloatingObjects: the six relations stay low because the tree half, Grid,
AncestorSubgridIterator and the grid positions resolver (rendering/grid/G4GridPositionsResolver.cpp) call them; every
other caller of the namespace is grid layout code.

G's other files are classified whole (docs/cut/g5/g-stages.tsv):

- **rendertree**: Grid.{cpp,h} (the placement a grid stores: cells, item areas, the order of the items, the auto-repeat
  and explicit-grid bookkeeping, and its iterator) and AncestorSubgridIterator.{cpp,h} (a walk up the subgrid ancestors
  of an item).
- **boxlayout**: GridTrackSizingAlgorithm.{cpp,h}, GridMasonryLayout.{cpp,h}, GridBaselineAlignment.{cpp,h} and
  RenderGridLayoutState.{cpp,h}. They are layout algorithms and the state of one layout pass with no tree or paint code,
  so they are not split, as B3 did for PositionedLayoutConstraints and B4 for BaselineAlignment.

## Typed dispatch

`rendering/stage/g/RenderGridStageClients.h` declares two families:

- `RenderGridLayoutClient` (boxlayout), 7 operations: `layoutBlock`, `computeIntrinsicLogicalWidths`,
  `layoutOutOfFlowBox`, `willStretchItem`, `isChildEligibleForMarginTrim`, `firstLineBaseline`, `lastLineBaseline`.
- `RenderGridPaintClient` (paint), 1 operation: `paintChildren`.

These eight are the virtual members of RenderGrid whose bodies moved. They keep their signatures and their vtable slots
as forwarders in RenderGrid.cpp (`renderGridLayoutClient(*this).layoutBlock(*this, ...)`); the original bodies are the
private `RenderGrid::<name>Implementation` members, called only by `IntegratedRenderGridLayout` and
`IntegratedRenderGridPaint` (friends of RenderGrid, defined at the end of the halves). The handles are shared per
services context (`RenderGridStageBundle`, held in RenderGrid.cpp), so RenderGrid keeps its size.

The other 70 moved members keep their names and have no forwarder: every caller is layout code (the layout half itself,
GridTrackSizingAlgorithm, GridMasonryLayout, the grid formatting context and its integration, and
PositionedLayoutConstraints for `gridAreaRangeForOutOfFlow`). No tree-half member calls a forwarder, and none calls a
moved member.

**Without a layout service.** `firstLineBaseline` and `lastLineBaseline` answer "no baseline" in a context that never
had a layout service: a grid nobody laid out has no placed items, which is the answer the layout half itself gives for an
empty grid (the B1 rule; not a new decision). A context whose layout service was detached stops with an assertion, as in
B1 and B3. The other six operations stop with the capability assertion B1 to B4 use: they are layout and paint entry
points, which nothing in the tree half calls.

## Includes and symbols

RenderGrid.cpp drops the 16 includes only the moved code used (BaselineAlignmentInlines.h, GridMasonryLayout.h,
GridTrackSizingAlgorithm.h, LayoutIntegrationGridCoverage.h, LayoutIntegrationGridLayout.h, LayoutRange.h,
LayoutRepainter.h, RenderLayer.h, RenderLayoutState.h, RenderTreeBuilder.h, RenderView.h,
StylePrimitiveNumericTypes+Evaluation.h, `<ranges>`, wtf/Range.h, wtf/Scope.h, wtf/SetForScope.h) and adds the two stage
headers and wtf/NeverDestroyed.h. The layout half keeps the original include list plus the stage clients header.

Compiled on Depot (WebCore's compile command, `nm` of the objects): the external symbols each file defines, and the
symbols it leaves undefined, in all and by what they name:

| | defined | undefined | GridTrackSizingAlgorithm | GridMasonryLayout | GridLayoutFunctions:: | baseline alignment | RenderGridLayoutState | RenderLayoutState | Layout:: and LayoutIntegration:: |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| RenderGrid.cpp before | 240 | 339 | 12 | 2 | 14 | 3 | 3 | 2 | 7 |
| RenderGrid.cpp after | 146 | 219 | 2 | 0 | 3 | 0 | 0 | 0 | 0 |
| RenderGridLayout.cpp | 134 | 181 | 12 | 2 | 13 | 3 | 3 | 2 | 7 |
| RenderGridPaint.cpp | 15 | 8 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| GridLayoutFunctions.cpp before | 33 | 30 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| GridLayoutFunctions.cpp after | 8 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| GridLayoutFunctionsLayout.cpp | 27 | 32 | 0 | 0 | 2 | 0 | 0 | 0 | 0 |

The tree half's 3 `GridLayoutFunctions::` symbols are three of the six relations that stayed low. Its 2
`GridTrackSizingAlgorithm` symbols are the constructor and the destructor: RenderGrid still holds the track sizing
algorithm (and the masonry layout, whose constructor is inline) by value (STUBS.md "G5 G"). It also names `PaintInfo` in
6 symbols: the paint members it inherits from RenderBlock and RenderBox, which its vtable lists and which B1 and B3
already made forwarders.

## Stage map and wiring

docs/cut/g5/g-stages.tsv replaces the sixteen P0 baseline rows of G's files ("mixed") and adds the six outputs listed in
docs/cut/g5/owned/g.txt: 10 rendertree, 10 boxlayout and 2 paint rows. The build insertions in docs/cut/g5/g-wiring.txt
are applied in this branch (this package owns Sources.txt, Headers.cmake and webkit/Source/Margen); the three new
WebCore sources are `@no-unify`. Packages F and T are split at the same time and add lines next to these.

## G5 gate tooling

`python3 scripts/g5-native-includes.py --self-test`: GREEN. `python3 scripts/g5-audit-isolation.py --self-test`: GREEN.
`ownership()` on this tree stops, as on main, at the 23 files other packages added after the inventory was made
(`unclassified rendering/layout files: layout/formattingContexts/inline/InlineFormattingContextAdapter.cpp, ...`), none
of them G's; `manifests()` passes (517 rendertree and 217 boxlayout entries). With those 23 classified temporarily (owner
p0, stage mixed), `ownership()` passes and gives G's 22 files the stages of g-stages.tsv.

Per-TU include scan, run on Depot with `scripts/margen-vendor --exec` against the configured tree, the 23 files
classified temporarily in the job's private copy only: `g5-native-includes.py --build /cache/htmlcss --configured
--report-only`, for package g and for all packages. margen-vendor does not send docs/ to Depot, so the job first unpacks
docs/ of the measured commit from the repository's object store. "After" is e2b895cd. "Before" is the same job with
RenderGrid.{cpp,h} and GridLayoutFunctions.{cpp,h} put back as they are at ea5834e8 and G's sixteen rows removed from
g-stages.tsv, so the original files fall back to their P0 rows (mixed); the six new files are left out of the "before"
numbers.

| | before (ea5834e8) | after |
|---|---|---|
| G files scanned | 16 | 20 (the two paint files are not scanned) |
| mixed inventory inputs | 16 | 0 |
| forbidden file/header pairs | 80 (B 58, L 22) | 133 (B 73, L 60) |
| rendering/RenderGrid.cpp | 18 (B 8, L 10) | 10 (B 5, L 5) |
| layout/algorithms/g5/g/RenderGridLayout.cpp | - | 8 (B 8) |
| layout/algorithms/g5/g/GridLayoutFunctionsLayout.cpp | - | 5 (B 5) |
| rendering/stage/g/RenderGridStageClients.h | - | 10 (B 5, L 5) |
| rendering/RenderGrid.h, GridLayoutFunctions.cpp, Grid.cpp, AncestorSubgridIterator.{cpp,h} | 6 each (B 5, L 1) | 10 each (B 5, L 5) |
| rendering/GridTrackSizingAlgorithm.cpp, GridMasonryLayout.cpp | 6 each (B 5, L 1) | 10 each (B 5, L 5) |
| rendering/GridBaselineAlignment.cpp | 7 (B 5, L 2) | 11 (B 5, L 6) |
| rendering/GridTrackSizingAlgorithm.h, GridMasonryLayout.h | 6 each (B 5, L 1) | 8 (B 5, L 3), 9 (B 5, L 4) |
| rendering/GridBaselineAlignment.h, RenderGridLayoutState.cpp | 1 (L 1), 0 | 1 (L 1), 1 (L 1) |
| Grid.h, GridLayoutFunctions.h, RenderGridLayoutState.h, RenderGridStageState.h | 0 | 0 |
| all packages: files, pairs, mixed inputs | 763, 4363, 428 | 767, 4440, 412 |

Read with care: the scan counts more pairs after the split, and the reason is the classification, not new includes.

- **RenderGrid.cpp** lost 12 pairs: the grid formatting context and its integration, the layout tree and layout state
  headers (7 L), RenderLayoutState.h and BaselineAlignmentInlines.h (2 L), PaintInfo.h, RegionContext.h and
  GraphicsLayerEnums.h (3 B). It gained 4 L pairs, described next.
- **Four headers are now boxlayout**: GridTrackSizingAlgorithm.h, GridMasonryLayout.h, GridBaselineAlignment.h and
  RenderGridLayoutState.h. RenderGrid.h includes the first two (it holds both objects by value) and they include the
  other two, so every rendertree file whose header closure reaches RenderGrid.h counts 4 more L pairs: nine of G's
  original files, the new stage clients header and 6 files of other packages (A1 RenderObject.cpp, A2
  RenderElement.cpp, B3 RenderBlock.cpp and PositionedLayoutConstraints.cpp, T AutoTableLayout.cpp, U
  RenderTreeBuilder.cpp; 24 pairs in those six). The includes themselves are as they were; before the split the same
  headers were "mixed" and not counted. They go away when RenderGrid stops holding the two objects (STUBS.md "G5 G").
- **Four boxlayout files are still scanned as rendertree**: GridTrackSizingAlgorithm.cpp, GridMasonryLayout.cpp,
  GridBaselineAlignment.cpp and RenderGridLayoutState.cpp are listed in docs/cut/G5-native-rendertree.sources, so the
  scan counts their own headers against them (handoff to R, as for B4's helpers).
- **The remaining pairs of the tree half** (RenderGrid.cpp: B 5, L 5) all come through RenderGrid.h: the four headers
  above and BaselineAlignment.h (L, reached through GridBaselineAlignment.h; B4's handoff to F and G), and
  GraphicsContext.h with its state headers, ImageBufferFormat.h and PaintPhase.h (B), which RenderBlock.h and RenderBox.h
  reach.
- **The layout files** have only B pairs, all transitive: the moved bodies keep the original include list (PaintInfo.h,
  RegionContext.h and GraphicsLayerEnums.h through RenderLayer.h and RenderView.h).
- Across all packages the 77 added pairs are G's 53 and the 24 in the six files named above. The bundles with inputs of
  more than one stage stay at 41.

`scripts/g5-gate.sh --report-only` is not run here: after the two self-tests above it runs the isolation audit, which
builds rendertree and boxlayout with Cargo and so compiles their WebKit C++ locally, and the link gate (seam counts and
plain bytes), which needs a complete parity build of the engine. This package may run neither, so no seam or byte
numbers are claimed; the object check below is the link-level evidence.

## Handoffs

| Owner | What |
|---|---|
| R (final manifests) | docs/cut/G5-native-rendertree.sources lists rendering/GridTrackSizingAlgorithm.{cpp,h}, GridMasonryLayout.{cpp,h}, GridBaselineAlignment.{cpp,h} and RenderGridLayoutState.{cpp,h} as rendertree; G classifies them boxlayout. They belong in G5-native-boxlayout.sources, with the two new files of layout/algorithms/g5/g/. |
| boxlayout crate (layout attachment, G5-design S2/S3) | RenderGrid holds `m_trackSizingAlgorithm` and `m_masonryLayout` by value, so RenderGrid.h includes their headers and the tree half links the track sizing algorithm's constructor and destructor (STUBS.md "G5 G"). Moving both behind the layout service removes the 4 L pairs from every file that includes RenderGrid.h. |
| A1, A2, B3, T, U | RenderObject.cpp, RenderElement.cpp, RenderBlock.cpp, PositionedLayoutConstraints.cpp, AutoTableLayout.cpp and RenderTreeBuilder.cpp count 4 more L pairs each, through RenderGrid.h (above). Nothing to do in those files. |
| B3 | RenderGrid's paint half calls `RenderBlock::paintChild` from paint code now (STUBS.md "G5 B3", first row; F is the last caller to split). |
| L1 (grid formatting context) | The layout half runs `LayoutIntegration::GridLayout` for the grids the formatting context covers (`layoutUsingGridFormattingContext`, 7 `Layout::` and `LayoutIntegration::` symbols); unchanged, and now in a boxlayout file. |
| F, T (split at the same time) | They add lines next to G's in Sources.txt, Headers.cmake, Margen/CMakeLists.txt, STUBS.md and the plans; the hub keeps all of them. |
| P0 (plumbing) | margen_g5_plumbing has no G check yet (STUBS.md "G5 G"). |
| G5 inventory owner | docs/cut/G5-ownership.tsv and p0-stages.tsv lack the 23 files named in B4's results (unchanged). |

## Verification

- Every non-blank line of the original RenderGrid.cpp and GridLayoutFunctions.cpp is in one of the new files (multiset
  comparison of non-blank lines: none missing from GridLayoutFunctions.cpp; one from RenderGrid.cpp, the definition line
  of `layoutBlock`, whose forwarder names its second parameter). The only other edits are the renamed definition lines
  and the include lists.
- Object check on Depot (`margen-vendor --exec`: the eleven G sources compiled to objects with WebCore's compile
  command, then `nm`). The tree objects (RenderGrid.cpp, GridLayoutFunctions.cpp, Grid.cpp, AncestorSubgridIterator.cpp)
  reference no symbol defined in RenderGridLayout.cpp, GridLayoutFunctionsLayout.cpp, GridMasonryLayout.cpp,
  GridBaselineAlignment.cpp, RenderGridLayoutState.cpp or the paint object. The one upward reference is RenderGrid.cpp's
  to the constructor and destructor of GridTrackSizingAlgorithm (above). The layout objects reference nothing in the
  paint object and the paint object nothing in the layout objects. Both reference the tree, the allowed direction:
  RenderGridLayout.cpp 40 symbols (13 of RenderGrid.cpp, 24 of Grid.cpp, 3 relations), GridLayoutFunctionsLayout.cpp 13,
  GridTrackSizingAlgorithm.cpp 28, GridMasonryLayout.cpp 7, GridBaselineAlignment.cpp 6, the paint object 1.
- `scripts/margen-vendor --syntax-check` of RenderGrid.cpp, GridLayoutFunctions.cpp, RenderGridLayout.cpp,
  GridLayoutFunctionsLayout.cpp, RenderGridPaint.cpp and RenderGridStageRegistration.cpp: all OK; again with
  `-Werror=undefined-inline -Werror=undefined-internal -Werror=missing-declarations -Werror=unused-function -UNDEBUG
  -DASSERT_ENABLED=1`: all OK.
- Whole-engine syntax check at e2b895cd (`scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore
  webkit/Source/Margen`): checked 3182 (H's 3179 and the three new WebCore sources), failed 0, with the same 7 baseline
  files that already fail at ea5834e8 (SnapshotSerialize, InsertListCommand, FrameDestructionObserver, LocalFrame,
  MarkedText, RenderLayerFilters, RenderView); no bundle's member list changed. The sweep does not select
  RenderGridStageRegistration.cpp (it is compiled by the Margen tools from outside their directory); the per-file
  check above covers it.
- `margen-build` of all 24 crates at e2b895cd: every crate build=OK test=OK (490 tests passed in all, as at ea5834e8).
  No crate compiles a file this package changed.
- Not run here: the six Margen targets, check-quick and check-full, and the plumbing binaries. They need the
  whole-engine build, which this package may not run.
- Run again on 2026-12-21 at 63266bae (e2b895cd plus the documents), with the same results: the per-file syntax check of
  the six files above and of Grid.cpp, AncestorSubgridIterator.cpp, GridTrackSizingAlgorithm.cpp, GridMasonryLayout.cpp,
  GridBaselineAlignment.cpp and RenderGridLayoutState.cpp (12 OK); the whole-engine syntax check (checked 3182, failed 0,
  the same 7 baseline files, no bundle's member list changed); `margen-build` of the 24 crates (all OK, 490 tests); the two
  gate self-tests; the include scan (package g: 20 files, 133 pairs, 0 mixed; all packages: 767, 4440, 412); and the
  object check (the tree objects' only reference to the other halves is the track sizing algorithm's constructor and
  destructor).
