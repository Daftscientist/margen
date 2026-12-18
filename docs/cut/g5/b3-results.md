# G5 B3: block algorithms, floats and positioning

Package g5-b3, branch `agent/g5-b3`, base `main` 2a5ef462 (after the crate split, #71). Done in two passes: the first moved
the bodies (525164a6); the second, once the package was given RenderBlock.h, added the typed dispatch (4872312a) and made
the G5 gate tools run again (cb913184). The older attempt from before the split (tag `wip/g5-b3`) was read for its method
classification and its client interfaces; its code was not merged.

**Status: done.** RenderBlock is split like RenderBox (B1) and RenderBoxModelObject (B2): the tree half keeps the box
tree, the stored geometry and the forwarding members; the layout and paint bodies are in their own translation units and
are reached only through typed families. What other packages still have to do is under "Handoffs"; what the split leaves
undone is in docs/STUBS.md ("G5 B3").

## What moved

RenderBlock, FloatingObjects and PositionedLayoutConstraints are split by responsibility: layout bodies go to
`layout/algorithms/g5/b3/`, paint bodies to `paint/g5/b3/`, and the box tree with its stored geometry stays in
`rendering/`. Every moved body is unchanged apart from its name (below) and the selection-gap lines described under
"Selection gaps"; no field, size or virtual slot changed.

| File | Before | After | Holds |
|---|---:|---:|---|
| rendering/RenderBlock.cpp | 3567 | 1900 | construction and destruction, style change, rare data (pagination strut, page offset, fieldset intrinsic border and margin, fragmented-flow cache), formatting-context queries, content and border geometry, box-sizing adjustments, collapsed margins and quirks, baselines, first letter, hit testing, position for point, selection-gap geometry, text runs, debug names; the family lookup and the 57 forwarding members |
| layout/algorithms/g5/b3/RenderBlockLayout.cpp | - | 1729 | 55 RenderBlock member bodies, the 9 file-local helpers and maps only they use, and the integrated layout family |
| paint/g5/b3/RenderBlockPaint.cpp | - | 592 | 14 RenderBlock member bodies, the two drawing steps of the selection gaps, and the integrated paint family |
| paint/g5/b3/RenderBlockStageRegistration.cpp | - | 16 | installs both families into every integrated render-stage context |
| rendering/stage/b3/RenderBlockStageClients.h | - | 107 | the two family interfaces |
| rendering/stage/b3/RenderBlockStageState.h | - | 31 | the per-context family handles |
| rendering/FloatingObjects.cpp | 544 | 220 | the float records (`FloatingObject`) and the set that owns them: add, remove, clear, counts, keeping the placed-float tree in step |
| layout/algorithms/g5/b3/FloatingObjectsLayout.cpp | - | 368 | the float-offset queries over the placed-float interval tree (float positioning, line offsets, next float bottom) with their adapter classes, the lazy construction of that tree, and `shiftFloatsBy` |
| RenderBlock.h (crates/svgdom/native) | 418 | 484 | unchanged members; the private `...Implementation` declarations and the two family friends |

**Layout half** (55 members): `layout`, `layoutBlock`, `preparePaginationBeforeBlockLayout`, `recomputeLogicalWidth`,
`computeInFlowOverflow`, `addOverflowFromOutOfFlowBoxes`, `setLogicalLeftForChild`, `setLogicalTopForChild`,
`updateBlockChildDirtyBitsBeforeLayout`, `simplifiedNormalFlowLayout`, `canPerformSimplifiedLayout`, `simplifiedLayout`,
`markFixedPositionBoxForLayoutIfNeeded`, `intrinsicLogicalMarginStartAndEnd`, `layoutOutOfFlowBox`, `layoutOutOfFlowBoxes`,
`markOutOfFlowBoxesForLayout`, `markForPaginationRelayoutIfNeeded`, `outOfFlowBoxes`, `addOutOfFlowBox`,
`removeOutOfFlowBox`, `removeOutOfFlowBoxes`, `addPercentHeightDescendant`, `removePercentHeightDescendant`,
`percentHeightDescendants`, `hasPercentHeightContainerMap`, `clearPercentHeightDescendantsFrom`,
`childrenPreventSelfCollapsing`, `isSelfCollapsingBlock`, `beginUpdateScrollInfoAfterLayoutTransaction`,
`endAndCommitUpdateScrollInfoAfterLayoutTransaction`, `updateScrollInfoAfterLayout`, `relayoutRenderBlockForScrollbarChange`,
`adjustLogicalLeftOffsetForLine`, `adjustLogicalRightOffsetForLine`, `willStretchItem`, `computeIntrinsicLogicalWidths`,
`computeIntrinsicLogicalWidthContributions`, `computeBlockIntrinsicLogicalWidths`, `computeChildIntrinsicLogicalWidths`,
`offsetFromLogicalTopOfFirstPage`, `fragmentAtBlockOffset`, `childBoxIsUnsplittableForFragmentation`,
`computeFragmentRangeForBoxChild`, `estimateFragmentRangeForBoxChild`, `updateFragmentRangeForBoxChild`,
`hasDefiniteLogicalHeight`, `hasDefiniteLogicalHeightForPercentageResolutionFromStyle`,
`availableLogicalHeightForPercentageComputation`, `layoutExcludedChildren`, `computeIntrinsicLogicalWidthsForFieldsetLegend`,
`intrinsicSize`, `layoutOverflowLogicalBottom`, `updateInFlowDescendantTransformsAfterLayout`,
`updateOutOfFlowDescendantTransformsAfterLayout`. With them go the algorithm-only state and helpers nothing else uses:
the percentage-height descendant and container maps with `insertIntoTrackedRendererMaps` and
`removeFromTrackedRendererMaps`, `OutOfFlowDescendantsMap` and its accessor, `isDelayingUpdateScrollInfoAfterLayout`,
`sizesAffectedByScrollbarsForSubtreeRoot`, `canContainDescendantScrollbarChanges`, `markRendererAndParentForLayout` and
`canComputeFragmentRangeForBox`.

**Paint half** (14 members): `paint`, `paintObject`, `paintContents`, `paintChildren`, `paintChild`,
`paintInfoForBlockChildren`, `paintCarets`, `paintCaret`, `paintSelection`, `paintDebugBoxShadowIfApplicable`,
`paintExcludedChildrenInBorder`, `adjustBorderBoxRectForPainting`, `paintRectToClipOutFromBorder`,
`addVisualOverflowFromTheme` (the theme's repaint extent; classified with paint as in the older attempt).

**PositionedLayoutConstraints** is a positioned-layout algorithm from end to end (no tree state, no painting), so it is
not split: rendering/PositionedLayoutConstraints.{h,cpp} stay where they are and are classified boxlayout as whole files.
Moving them would leave the central inventory docs/cut/G5-ownership.tsv (not this package's) pointing at missing files.

**RenderBlockInlines.h** keeps its inline line-offset and margin helpers; the ones that need the layout half
(`adjustLogical*OffsetForLine`, `intrinsicLogicalMarginStartAndEnd`) call forwarders.

## Typed dispatch

`rendering/stage/b3/RenderBlockStageClients.h` declares two families, as B1 and B2 do:

- `RenderBlockLayoutClient` (boxlayout), 51 operations: every moved layout member except the four named below.
- `RenderBlockPaintClient` (paint), 8 operations: `paint`, `paintObject`, `paintChildren`, `adjustBorderBoxRectForPainting`,
  `paintRectToClipOutFromBorder`, `addVisualOverflowFromTheme`, and the selection gaps' `clipOutOutOfFlowBoxes` and
  `fillSelectionGap`.

The members keep their signatures and are forwarders in RenderBlock.cpp (`renderBlockLayoutClient(*this).layout(*this)`
and so on); the original bodies are the private `RenderBlock::<name>Implementation` members, called only by
`IntegratedRenderBlockLayout` and `IntegratedRenderBlockPaint` (friends of RenderBlock, defined at the end of the two
halves). The static members (`removeOutOfFlowBox`, `removePercentHeightDescendant`, `clearPercentHeightDescendantsFrom`,
`relayoutRenderBlockForScrollbarChange`) find the services through the renderer they are given. The families are
installed by `RenderBlockStageRegistration.cpp`, compiled into the Margen tools next to B1's and B2's registrars. The
handles are shared per services context (`RenderBlockStageBundle`, held in RenderBlock.cpp), so RenderBlock keeps its
size (`SameSizeAsRenderBlock`) and no renderer allocates anything.

Which members forward: every moved member that is virtual (RenderBlock's vtable is emitted with the tree half) or that
any other file calls. The exceptions, each called only by code of its own stage:

| Member | Why it is a direct definition |
|---|---|
| `paintChild` | its `PaintBlockType` parameter is a protected type the family interface cannot name; the callers are the paint code of RenderBlockFlow (B4), RenderFlexibleBox (F) and RenderGrid (G) |
| `paintInfoForBlockChildren` | returns a `PaintInfo` by value, so a forwarder would put the paint header back into the tree half; the callers are RenderBlockFlow's paint code and the inline content painter |
| `hasPercentHeightContainerMap` | static with no renderer to find the services from; its only caller is B1's layout family |
| `markFixedPositionBoxForLayoutIfNeeded`, `computeFragmentRangeForBoxChild`, `layoutOverflowLogicalBottom`, `paintContents`, `paintCarets`, `paintCaret`, `paintSelection`, `paintDebugBoxShadowIfApplicable`, `paintExcludedChildrenInBorder` | only their own half calls them |

Missing capabilities: a layout or paint operation without its service stops with a capability assertion
(`RELEASE_ASSERT_WITH_MESSAGE`), as in A1, A2, B1 and B2. The out-of-flow and percentage-height descendant lists are
layout state that exists only where a layout service has run, and their queries and removals also run while a tree is
torn down, so five entries answer truthfully without a layout service: `outOfFlowBoxes` and `percentHeightDescendants`
return none; `removeOutOfFlowBox`, `removePercentHeightDescendant` and `clearPercentHeightDescendantsFrom` have nothing to
remove. If the layout service was detached while the tree lives they stop instead (`wasDetached(Layout)`), exactly as
B1's `removeFloatingOrOutOfFlowChildFromBlockLists` does. In the integrated engine every renderer has both services from
construction until `RenderObject::willBeDestroyed`, so this changes no behaviour there.

## Selection gaps

`selectionGaps` and the gap rectangles are geometry (they answer `selectionGapRectsForRepaint`) and stay in
RenderBlock.cpp. When called with a PaintInfo they also clip and fill; those two steps now go through the paint family.
In the paint half, `clipOutOutOfFlowBoxes` is the original static function, unchanged, and the three identical fills
became one static function `fillSelectionGap(paintInfo, gapRect, block, selectionRenderer)` with the same body. The
edited tree lines are the two clip calls and the three fills, now `renderBlockPaintClient(*this).clipOutOutOfFlowBoxes(...)`
and `renderBlockPaintClient(*this).fillSelectionGap(*this, *paintInfo, gapRect, X)`. The first pass's
`rendering/stage/b3/RenderBlockPaintOperations.h` is gone.

## Includes

RenderBlock.cpp drops the 23 includes only the moved code used: GraphicsContext, ImageBuffer, PaintInfo,
PaintInfoInlines, OutlinePainter, BorderShape, EventRegion, RenderTheme, RenderTextControl, Settings, Logging (paint);
PositionedLayoutConstraints, LayoutScope, RelayoutScopeForScrollbarChange, ScrollbarUpdateScope, RenderLayoutState,
LayoutRepainter, AnchorPositionEvaluator, G4AnchorScrollSnapshots, StyleComputedValueAdapter, StackStats,
NeverDestroyed, SetForScope (layout). The dispatch brings back two of them, both allowed in the tree half:
ScrollbarUpdateScope.h (V classified it rendertree; the `updateScrollInfoAfterLayout` forwarder returns one) and
wtf/NeverDestroyed.h (the handle store); and it adds the two stage headers.

## Stage map and wiring

docs/cut/g5/b3-stages.tsv replaces the seven P0 baseline rows of B3's files ("mixed") and adds the six outputs listed in
docs/cut/g5/owned/b3.txt. The build insertions in docs/cut/g5/b3-wiring.txt are applied in this branch (this package
owns Sources.txt, Headers.cmake and webkit/Source/Margen).

## G5 gate tooling

The tools predated #71 and the current machines and could not run (first pass: `clang++-20` missing, and
`invalid/missing native input: rendering/BreakablePositions.cpp` because they read only webkit/). cb913184 fixes that:

- the self-tests find clang++ as the first of clang++-20, clang++-18, clang++, and the Rust toolchain as
  scripts/rust-env.sh does;
- g5-native-includes.py reads WebCore files from every directory scripts/engine_tree.py names (the crates'
  native/Source/WebCore and webkit/; webkit/ first, so margen-vendor's reassembled tree reads as before);
- `--configured` runs the per-TU include scan against a configured tree that was never built (margen-vendor's on Depot):
  each object's C++ inputs come from the compile commands and the unified bundles' includes, since Ninja's dependency
  log is empty there. The link gate refuses it.

Results:

- `python3 scripts/g5-native-includes.py --self-test`: GREEN (now also covering crate directories and configured-tree
  records). `python3 scripts/g5-audit-isolation.py --self-test`: GREEN.
- `ownership()` on this tree still stops at 23 files that other packages added after the inventory was made
  (`unclassified rendering/layout files: layout/formattingContexts/inline/InlineFormattingContextAdapter.cpp, ...`), none
  of them B3's; classifying them is the inventory owner's (docs/cut/G5-ownership.tsv). `manifests()` now passes
  (517 rendertree and 217 boxlayout inputs).
- Per-TU include scan, run on Depot with `scripts/margen-vendor --exec` against the configured tree, with the 23 files
  classified temporarily in the job's private copy only (owner p0, stage mixed): `g5-native-includes.py --build
  /cache/htmlcss --configured --package b3 --report-only`, before (main 2a5ef462, same tool) and after (4872312a):

  | | before | after |
  |---|---|---|
  | B3 files scanned (rendertree and boxlayout stages) | 7 | 11 |
  | mixed inventory inputs | 7 | 0 |
  | forbidden file/header pairs | 102 (L 64, B 38) | 111 (L 63, B 48) |
  | rendering/RenderBlock.cpp | 42 (L 24, B 18) | 33 (L 22, B 11) |
  | layout/algorithms/g5/b3/RenderBlockLayout.cpp | - | 11 (B 11) |
  | layout/algorithms/g5/b3/FloatingObjectsLayout.cpp | - | 6 (B 6) |
  | rendering/PositionedLayoutConstraints.cpp | 31 | 32 |
  | FloatingObjects.cpp, RenderBlockInlines.h | 24, 5 | 24, 5 |
  | RenderBlock.h, FloatingObjects.h, PositionedLayoutConstraints.h, both stage headers | 0 | 0 |
  | all packages: files, pairs, mixed inputs | 753, 4242, 455 | 757, 4252, 448 |

  RenderBlock.cpp lost ImageBuffer (four headers), AccessibilityRegionContext, OutlinePainter, PaintInfoInlines,
  LayoutScope and RelayoutScopeForScrollbarChange; its remaining 33 pairs all come through headers of other owners
  (RenderBlockFlow.h, RenderLayer.h, the inline iterators, LocalFrameViewBase.h). The two new layout files have only
  B pairs, all transitive (GraphicsContext and its state, ImageBufferFormat, PaintPhase, PaintInfo, RegionContext,
  VisiblePosition, the glyph display-list cache): the moved bodies keep the original file's include list. The one added
  pair is `PositionedLayoutConstraints.cpp -> PositionedLayoutConstraints.h` (L): the .cpp is still listed in
  docs/cut/G5-native-rendertree.sources while B3 classifies both files boxlayout (handoff to R below); E's
  RenderReplaced.cpp gains the same pair for the same reason.
- `scripts/g5-gate.sh --report-only` (exit 2): both self-tests GREEN, then the isolation audit of crates/rendertree
  stopped copying the workspace at a link in margen-skia's vendored Skia that points outside the vendored tree
  (`src/ports/fontations/Cargo.toml`); the audit now copies links as links. Past that, the audit builds rendertree and
  boxlayout with Cargo, which compiles their WebKit C++ locally, and the link gate (seam counts and plain bytes) needs a
  complete parity build of the engine (build/g1 with libWebCore.a and Ninja's dependency log). This package may run
  neither, so no seam or byte numbers are claimed; the object check below is the link-level evidence.

## Handoffs

| Owner | What |
|---|---|
| R (final manifests) | docs/cut/G5-native-rendertree.sources lists rendering/PositionedLayoutConstraints.cpp as rendertree; B3 classifies it (and its header) boxlayout. It belongs in G5-native-boxlayout.sources. |
| G5 inventory owner | docs/cut/G5-ownership.tsv and p0-stages.tsv lack the 23 files named above, so `ownership()` and every per-TU scan stop on a plain checkout. |
| B4 | RenderBlockFlow calls `paintInfoForBlockChildren` and `paintChild` from its paint code (direct definitions in B3's paint half), the float queries now in FloatingObjectsLayout.cpp from its layout code, and forwarders (`setLogicalTopForChild`, `layoutExcludedChildren`, ...) from both. `RenderBlock::s_canPropagateFloatIntoSibling` is declared in RenderBlock.h but defined and used only by RenderBlockFlow. |
| F, G | RenderFlexibleBox and RenderGrid call `paintChild` from their paint code. |
| B1 | RenderBoxLayout.cpp's layout family calls `RenderBlock::hasPercentHeightContainerMap`, a direct definition in B3's layout half (layout to layout). |
| E, G4 | rendering/RenderReplaced.cpp and rendering/anchors/G4Anchor{Geometry,ScrollSnapshots}.cpp include PositionedLayoutConstraints.h, now classified boxlayout. |
| P0 (plumbing) | margen_g5_plumbing has no B3 check yet (STUBS.md "G5 B3"). |

## Verification

- Every line of the original RenderBlock.cpp and FloatingObjects.cpp is in exactly one of the new files, apart from the
  selection-gap lines above and the renamed definition lines (first pass: multiset comparison of non-blank lines).
- Object check on Depot (`margen-vendor --exec`: the three files compiled to objects with WebCore's compile command, then
  `nm`): the tree half (RenderBlock.cpp) has 203 undefined symbols and none of them is defined in the layout or paint
  object; the layout and paint objects reference nothing defined in each other. They reference the tree half (21 and 6
  symbols), which is the allowed direction.
- `scripts/margen-vendor --syntax-check` of RenderBlock.cpp, RenderBlockLayout.cpp, RenderBlockPaint.cpp and
  RenderBlockStageRegistration.cpp: all OK; again with `-Werror=undefined-inline -Werror=undefined-internal
  -Werror=missing-declarations -Werror=unused-function`, and with assertions on (`-UNDEBUG -DASSERT_ENABLED=1`): all OK.
- Whole-engine syntax check at cb913184 (`scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore
  webkit/Source/Margen`): checked 3173, failed 0, with the same 7 baseline files that already fail at 2a5ef462
  (SnapshotSerialize, InsertListCommand, FrameDestructionObserver, LocalFrame, MarkedText, RenderLayerFilters,
  RenderView). RenderBlockStageRegistration.cpp is compiled by the Margen tools, not from Sources.txt, so it is covered
  by the single-file check above.
- `margen-build` of all 24 crates at 4872312a: every crate build=OK test=OK (RenderBlock.h is in crates/svgdom/native;
  no crate compiles any other file this package changed).
- Not run here: the six Margen targets, check-quick and check-full, and the plumbing binaries. They need the whole-engine
  build, which this package may not run.
