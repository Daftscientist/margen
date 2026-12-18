# G5 B3: block algorithms, floats and positioning

Package g5-b3, branch `agent/g5-b3`, base `main` 2a5ef462 (after the crate split, #71). The older attempt from before the
split (tag `wip/g5-b3`) was read for its method classification; its code was not merged (see "What is not done").

**Status: partial, first step.** The source split is done; the typed layout and paint dispatch that B1 and B2 have is
not, because it needs RenderBlock.h, which this package does not own since #71 (see "What is not done"). So the first
done criterion of g5-b3 is met only for the move of the bodies, and RenderBlock is not yet split "like B1/B2". The
dispatch needs a follow-up package that owns crates/svgdom/native/Source/WebCore/rendering/RenderBlock.h (or a wider
g5-b3); until it lands, g5-b3 should not be counted as complete.

## What moved

RenderBlock, FloatingObjects and PositionedLayoutConstraints are split by responsibility, the way B1 and B2 split
RenderBox and RenderBoxModelObject: layout bodies go to `layout/algorithms/g5/b3/`, paint bodies to `paint/g5/b3/`, and
the box tree with its stored geometry stays in `rendering/`. Every moved definition is byte-identical to the original
except the four lines named below; no member signature, field, size or virtual slot changed, and RenderBlock.h is not
touched.

| File | Before | After | Holds |
|---|---:|---:|---|
| rendering/RenderBlock.cpp | 3567 | 1527 | construction and destruction, style change, rare data (pagination strut, page offset, fieldset intrinsic border and margin, fragmented-flow cache), formatting-context queries, content and border geometry, box-sizing adjustments, collapsed margins and quirks, baselines, first letter, hit testing, position for point, selection-gap geometry, text runs, debug names |
| layout/algorithms/g5/b3/RenderBlockLayout.cpp | - | 1658 | 55 RenderBlock members and the 9 file-local helpers and maps only they use (below) |
| paint/g5/b3/RenderBlockPaint.cpp | - | 563 | 14 RenderBlock members, and the two drawing steps of the selection-gap geometry |
| rendering/FloatingObjects.cpp | 544 | 220 | the float records (`FloatingObject`) and the set that owns them: add, remove, clear, counts, keeping the placed-float tree in step |
| layout/algorithms/g5/b3/FloatingObjectsLayout.cpp | - | 368 | the float-offset queries over the placed-float interval tree (float positioning, line offsets, next float bottom) with their adapter classes, the lazy construction of that tree, and `shiftFloatsBy` |
| rendering/stage/b3/RenderBlockPaintOperations.h | - | 24 | declarations of `clipOutOutOfFlowBoxes` and `fillSelectionGap` |

**Layout half of RenderBlock** (55 members): `layout`, `layoutBlock`, `preparePaginationBeforeBlockLayout`,
`recomputeLogicalWidth`, `computeInFlowOverflow`, `addOverflowFromOutOfFlowBoxes`, `setLogicalLeftForChild`,
`setLogicalTopForChild`, `updateBlockChildDirtyBitsBeforeLayout`, `simplifiedNormalFlowLayout`, `canPerformSimplifiedLayout`,
`simplifiedLayout`, `markFixedPositionBoxForLayoutIfNeeded`, `intrinsicLogicalMarginStartAndEnd`, `layoutOutOfFlowBox`,
`layoutOutOfFlowBoxes`, `markOutOfFlowBoxesForLayout`, `markForPaginationRelayoutIfNeeded`, `outOfFlowBoxes`,
`addOutOfFlowBox`, `removeOutOfFlowBox`, `removeOutOfFlowBoxes`, `addPercentHeightDescendant`,
`removePercentHeightDescendant`, `percentHeightDescendants`, `hasPercentHeightContainerMap`,
`clearPercentHeightDescendantsFrom`, `childrenPreventSelfCollapsing`, `isSelfCollapsingBlock`,
`beginUpdateScrollInfoAfterLayoutTransaction`, `endAndCommitUpdateScrollInfoAfterLayoutTransaction`,
`updateScrollInfoAfterLayout`, `relayoutRenderBlockForScrollbarChange`, `adjustLogicalLeftOffsetForLine`,
`adjustLogicalRightOffsetForLine`, `willStretchItem`, `computeIntrinsicLogicalWidths`,
`computeIntrinsicLogicalWidthContributions`, `computeBlockIntrinsicLogicalWidths`, `computeChildIntrinsicLogicalWidths`,
`offsetFromLogicalTopOfFirstPage`, `fragmentAtBlockOffset`, `childBoxIsUnsplittableForFragmentation`,
`computeFragmentRangeForBoxChild`, `estimateFragmentRangeForBoxChild`, `updateFragmentRangeForBoxChild`,
`hasDefiniteLogicalHeight`, `hasDefiniteLogicalHeightForPercentageResolutionFromStyle`,
`availableLogicalHeightForPercentageComputation`, `layoutExcludedChildren`, `computeIntrinsicLogicalWidthsForFieldsetLegend`,
`intrinsicSize`, `layoutOverflowLogicalBottom`, `updateInFlowDescendantTransformsAfterLayout`,
`updateOutOfFlowDescendantTransformsAfterLayout`. With them go the algorithm-only state and helpers nothing else
uses: the percentage-height descendant and container maps with `insertIntoTrackedRendererMaps` and
`removeFromTrackedRendererMaps`, `OutOfFlowDescendantsMap` and its accessor, `isDelayingUpdateScrollInfoAfterLayout`,
`sizesAffectedByScrollbarsForSubtreeRoot`, `canContainDescendantScrollbarChanges`, `markRendererAndParentForLayout` and
`canComputeFragmentRangeForBox`.

**Paint half of RenderBlock** (14 members): `paint`, `paintObject`, `paintContents`, `paintChildren`, `paintChild`,
`paintInfoForBlockChildren`, `paintCarets`, `paintCaret`, `paintSelection`, `paintDebugBoxShadowIfApplicable`,
`paintExcludedChildrenInBorder`, `adjustBorderBoxRectForPainting`, `paintRectToClipOutFromBorder`,
`addVisualOverflowFromTheme` (theme repaint extent; classified with paint as in the older attempt).

**Selection gaps.** `selectionGaps` and the gap rectangles are geometry (they answer `selectionGapRectsForRepaint`) and
stay in RenderBlock.cpp. When called with a PaintInfo they also clip and fill. The clip, the static
`clipOutOutOfFlowBoxes`, moved unchanged to the paint file and lost its `static`; the three identical fills became one
function `fillSelectionGap(paintInfo, gapRect, block, selectionRenderer)` with the same body. These are the only edited
lines: one `static` removed and three call sites, each `paintInfo->context().fillRect(snapRectToDevicePixels(gapRect,
protect(document())->deviceScaleFactor()), X.selectionBackgroundColor())` replaced by `fillSelectionGap(*paintInfo,
gapRect, *this, X)`.

**PositionedLayoutConstraints** is a positioned-layout algorithm from end to end (no tree state, no painting), so it is
not split: rendering/PositionedLayoutConstraints.{h,cpp} stay where they are and are classified boxlayout as whole
files. Moving them would leave the central inventory docs/cut/G5-ownership.tsv (not this package's) pointing at
missing files.

**RenderBlockInlines.h** keeps its inline line-offset and margin helpers (geometry wrappers over the members above).

## Includes

RenderBlock.cpp drops the 23 includes only the moved code used: GraphicsContext, ImageBuffer, PaintInfo,
PaintInfoInlines, OutlinePainter, BorderShape, EventRegion, RenderTheme, RenderTextControl, Settings, Logging (paint);
PositionedLayoutConstraints, LayoutScope, RelayoutScopeForScrollbarChange, ScrollbarUpdateScope, RenderLayoutState,
LayoutRepainter, AnchorPositionEvaluator, G4AnchorScrollSnapshots, StyleComputedValueAdapter, StackStats,
NeverDestroyed, SetForScope (layout). It adds RenderBlockPaintOperations.h. In the G5 tables those removed headers are
paint (PaintInfo, PaintInfoInlines, OutlinePainter: G6), boxlayout (LayoutScope, RelayoutScopeForScrollbarChange: V),
compose (RenderTheme: G4 P7) or mixed (EventRegion: D, RenderLayoutState: B4, RenderTextControl: C2,
PositionedLayoutConstraints: B3), or platform graphics.

## Stage map and wiring

docs/cut/g5/b3-stages.tsv replaces the seven P0 baseline rows of B3's files ("mixed") and adds the four new outputs
listed in docs/cut/g5/owned/b3.txt. The build insertions in docs/cut/g5/b3-wiring.txt are applied in this branch
(this package owns Sources.txt and Headers.cmake): the three new .cpp files are non-unified sources, the new header is
a private WebCore header.

## What is not done

**Typed dispatch.** B1 and B2 went one step further: the RenderBox and RenderBoxModelObject members that stay in the
tree file are forwarders that call a typed layout or paint client found through the stage services, and the original
bodies are private `...Implementation` members reached through friend classes, so the tree half does not reference
the layout and paint halves at link time. That needs new private declarations and two friend classes in
RenderBlock.h, which since #71 lives in crates/svgdom/native/Source/WebCore/rendering/RenderBlock.h, outside this
package's paths. So here the moved members keep their names and are defined directly in the layout and paint files:
the source split is complete, but RenderBlock's vtable and the tree code's calls still reach those definitions
directly. Recorded in docs/STUBS.md ("G5 B3"). The older attempt (`wip/g5-b3`, commit 88f20ed4 onward) has the
complete client interfaces (53 layout and 9 paint operations), the header declarations and a plumbing fixture; it can
be ported once the header may be edited.

**FloatingObjects** has no dispatch for the same reason; its moved queries are non-virtual members that
RenderBlockFlow (B4) and the legacy line layout (I2) call.

## Handoffs

| Owner | What |
|---|---|
| svgdom crate owner / lead | RenderBlock.h: the private declarations and friend classes for the typed dispatch (see above). |
| B4 | RenderBlockFlow calls `paintInfoForBlockChildren` and `paintChild` from its own paint code, and the float queries now in FloatingObjectsLayout.cpp from its layout code; when B4 splits, those callers belong in the matching halves. `RenderBlock::s_canPropagateFloatIntoSibling` is declared in RenderBlock.h but defined and used only by RenderBlockFlow. |
| F, G | RenderFlexibleBox and RenderGrid call `paintChild` from their paint code. |
| E, G4 | rendering/RenderReplaced.cpp and rendering/anchors/G4Anchor{Geometry,ScrollSnapshots}.cpp include PositionedLayoutConstraints.h, now classified boxlayout. |
| P0 tooling owner | The G5 gate tools predate #71 and cannot run (below). |

## Verification

- Every line of the original RenderBlock.cpp and FloatingObjects.cpp is in exactly one of the new files, apart from the
  four edited lines above (checked by comparing the multisets of non-blank lines).
- `scripts/margen-vendor --syntax-check` of the five changed translation units: all OK.
- `scripts/margen-vendor --syntax-check-built --bundles` of the changed files and the new directories, with
  `-Werror=undefined-inline -Werror=undefined-internal -Werror=missing-declarations`: 8 checked (the three new files,
  the two changed rendering files, PositionedLayoutConstraints.cpp and the three unified rendering bundles that held
  them), 0 failed.
- Whole-engine syntax check, `scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore
  webkit/Source/Margen` at 525164a6: checked 3173, failed 0 (292 s), and again at 155c408f (the last code change is
  525164a6; only docs changed after it): checked 3173, failed 0 (289 s); the 7 files of scripts/native/syntax-baseline.txt
  fail at the base commit as before (SnapshotSerialize.cpp, InsertListCommand.cpp, FrameDestructionObserver.cpp,
  LocalFrame.cpp, MarkedText.cpp, RenderLayerFilters.cpp, RenderView.cpp). No bundle's member list changed.
- `margen-build` of all 24 crates, at 525164a6 and again at 155c408f: every crate build=OK test=OK, with the same test
  counts as main (the crates do not compile any file this package changed).
- G5 gate tooling, run as the packages above did:
  - `BUILD_DIR=build/g1 scripts/g5-gate.sh --report-only`: exit 2, `ERROR: [Errno 2] No such file or directory:
    'clang++-20'` (its self-test needs the old build container's compiler; there is no build/g1 here either).
  - `python3 scripts/g5-native-includes.py --package b3 --report-only`: exit 2, `ERROR: invalid/missing native input:
    rendering/BreakablePositions.cpp`. The same error on main: the tool reads the pre-#71 webkit/ tree and stops at
    the first file that has since moved into a crate.
  - `python3 scripts/g5-audit-isolation.py --self-test`: exit 1, the same missing `clang++-20`.
  - The stage fragment itself checks out: run on one tree reassembled from webkit/ and every crates/*/native/ (as the
    syntax check does), the tool's `ownership()` accepts all eleven b3 rows and owned/b3.txt (owner, fragment, stage
    name, no duplicate claim), then stops at 23 files other packages added after the inventory was made
    (`unclassified rendering/layout files: layout/formattingContexts/inline/InlineFormattingContextAdapter.cpp, ...`),
    none of them B3's.
  No G5 seam or byte numbers could be measured; the include change above is the per-TU evidence.
