# G5 B3 results

Author model: GPT-6.1 Sol (Codex). Base: rust-workspace 22e0a4fd; requested two-parent merge point: 44ee8511. B2 and G4 R implementation files are untouched.

B3 audits seven owned existing source/header files and extracts the three original TUs into three layout TUs, one paint TU, an upper registrar and two typed family headers. RenderBlock exposes 62 typed operations: 53 layout and 9 paint. Existing public and virtual signatures remain available; lower execution entries dispatch through weak per-services handles. The block size assertion is unchanged.

FloatingObject(s) and PositionedLayoutConstraints keep their complete algorithms and state in boxlayout. Their original configured TUs are empty additive-wiring stubs. The float bodies are unchanged apart from replacing unused concrete includes with a LegacyRootInlineBox declaration; the positioning namespace body is identical. Published header geometry remains usable by existing callers.

RenderBlock retains tree operations, hit testing, published box/selection/caret geometry and rare geometry data. Layout owns sizing, overflow computation, fragmentation, scroll-layout transactions and positioned/percentage-height tracking. Paint owns drawing, selection clipping/fills, border painting and theme overflow. Selection geometry only invokes paint when the original PaintInfo argument is non-null.

## Body and lifetime audit

The original 156 ordinary out-of-line RenderBlock definitions have zero missing entries: 142 are body-identical after whitespace and Implementation suffix normalization. Fourteen adaptations are deliberate: layoutBlock names its previously unused parameters; five selection methods split optional clip/fill operations or use the existing flex-kind predicate; six tracking methods select the state of the bound services context; firstLetterAndContainer uses the existing menu-list predicate; intrinsicSize calls the existing G4 P7 lower Adwaita control-size calculation with the original arguments. The two constructors and destructor remain low; no algorithm state is introduced into their execution.

The weak renderer-keyed tracking maps are owned by IntegratedRenderBlockLayout of each services context. A weak registry only locates those states. The renderer never owns an upper object. Context shutdown releases the layout maps above rendertree; dead registry entries are removed on installation. Rare data retains pagination strut/page offset, intrinsic fieldset borders/margins and a weak fragmented-flow cache. Its destructor releases geometry and weak references only.

Stage bundles contain weak contexts and revocable typed family handles. Required execution after layout or paint removal asserts. Tracking notifications on a tree that never had layout truthfully return no state; explicit service detachment is distinguished and asserts. Rebinding resolves the new context. The integrated fixture checks a second real layout family has independent tracker maps, then restores the original context and its positioned-child list.

The original inline geometry helpers remain low. All FloatingObjects/PositionedLayoutConstraints out-of-line constructors, destructors and helpers move together with their state; their geometry-only inline accessors stay in the published headers. Five static layout helpers and the tracking map helpers move with their algorithms. clipOutOutOfFlowBoxes moves with painting. The only new static initializer is the upper registrar, directly compiled into Margen targets, which installs both families. No registration is added to Engine.cpp.

Every original ordinary RenderBlock method is mapped below. A lower forwarding method and its upper Implementation are intentionally separate definitions; upper-only paint helpers preserve their original symbol for foreign paint callers.

## Shared commits and caller handoffs

- 34470efe, P0b: B3 wiring: additive Sources.txt/Headers.cmake entries and the direct upper registrar. No algorithm implementation.
- 030f8173, P0b: B3 plumbing wiring: adds the package test TU to the existing target. No algorithm implementation.
- 95665f74 is the single mechanical caller handoff: P0-owned Source/Margen/g5_plumbing.cpp declares and invokes the complete B3 check. Existing checks and every protection guard remain.
- dfb2382f separately regenerates svgdom with scripts/vendor-crates.sh svgdom after the RenderBlock.h change.
- 2174b847/c1856a74 reconcile the merged G3 Z2 hit-test rename in the stale baseline inventory; 17961c42 reserves its six added headers to G3. These metadata repairs change no foreign implementation or gate rule.

Required owner handoffs, preserving the old signatures in this branch:

| Owner | Caller/contract |
| --- | --- |
| B4 | RenderBlockFlow paintChildren/paintContents callers of RenderBlock::paintInfoForBlockChildren and paintChild must remain in paint when B4 is split. |
| F | RenderFlexibleBox paintChild caller belongs in paint. |
| G | RenderGrid paintChild caller belongs in paint. |
| G6 | InlineContentPainter paintInfoForBlockChildren caller remains upper. |
| B1 | RenderBoxLayout hasPercentHeightContainerMap and clearPercentHeightDescendantsFrom already execute in boxlayout; signatures are preserved. |
| B4 | RenderBlock::s_canPropagateFloatIntoSibling is declared in the inherited header but defined and used only by RenderBlockFlow; B4 owns its eventual algorithm-state relocation. |
| G7 L4 | The single named upper installRenderBlockStages registrar can move to the composition bootstrap. |

## Plumbing and mutation evidence

build/b3-all-plumbing.log records all 13 plumbing binaries passing. The B3 fixture checks a 211x103 relative block, a 43x29 float at y=0, abspos (67,31), fixed (97,53), sticky height 11 and a collapsed margin of 31. It paints the real page and checks the positioned-child list.

The explicit fake family returns available height 731, moves a child to x=137 through a lower entry, and returns paint rectangles (23,29,31,37) and (11,13,17,19). It checks detach counts, revoked layout/paint capability failures and integrated rebind. Unrequested fake operations abort.

A temporary production mutation replaced the lower availableLogicalHeightForPercentageComputation switch with a direct call to its integrated Implementation. The mutation build passed; the probe exited 1:

```text
B3 FAIL line 201: block.availableLogicalHeightForPercentageComputation() == LayoutUnit(731)
```

The mutation was restored without committing it, all six targets and plumbing targets were rebuilt, and every plumbing executable passed. build/b3-mutation-{build,probe}.{log,exit}, build/b3-final-build.{log,exit} and build/b3-all-plumbing.{log,exit} retain the evidence. Assertion/tree-debug syntax checks also passed for the substantive B3 TUs.

## Verification and B3-only measurements

FINAL_EVIDENCE_PENDING

## Complete ordinary RenderBlock method map

| Original method | Final definitions |
| --- | --- |
| RenderBlock | rendertree |
| absoluteQuads | rendertree |
| addOutOfFlowBox | rendertree, boxlayout (Implementation) |
| addOverflowFromOutOfFlowBoxes | rendertree, boxlayout (Implementation) |
| addPercentHeightDescendant | rendertree, boxlayout (Implementation) |
| addVisualOverflowFromTheme | rendertree, paint (Implementation) |
| adjustBorderBoxLogicalHeightForBoxSizing | rendertree |
| adjustBorderBoxRectForPainting | rendertree, paint (Implementation) |
| adjustContentBoxLogicalHeightForBoxSizing | rendertree |
| adjustIntrinsicLogicalHeightForBoxSizing | rendertree |
| adjustLogicalLeftOffsetForLine | rendertree, boxlayout (Implementation) |
| adjustLogicalRightOffsetForLine | rendertree, boxlayout (Implementation) |
| availableLogicalHeightForPercentageComputation | rendertree, boxlayout (Implementation) |
| beginUpdateScrollInfoAfterLayoutTransaction | rendertree, boxlayout (Implementation) |
| blockRareData | rendertree |
| blockSelectionGap | rendertree |
| blockSelectionGaps | rendertree |
| borderBefore | rendertree |
| borderBottom | rendertree |
| borderLeft | rendertree |
| borderRight | rendertree |
| borderTop | rendertree |
| borderWidths | rendertree |
| boundingRects | rendertree |
| cachedEnclosingFragmentedFlow | rendertree |
| cachedEnclosingFragmentedFlowNeedsUpdate | rendertree |
| canPerformSimplifiedLayout | rendertree, boxlayout (Implementation) |
| childBoxIsUnsplittableForFragmentation | rendertree, boxlayout (Implementation) |
| childrenPreventSelfCollapsing | rendertree, boxlayout (Implementation) |
| clearLayoutOverflow | rendertree |
| clearPercentHeightDescendantsFrom | rendertree, boxlayout (Implementation) |
| clipSelectionGaps | paint (Implementation) |
| collapsedMarginAfterForChild | rendertree |
| collapsedMarginBeforeForChild | rendertree |
| computeBlockIntrinsicLogicalWidths | rendertree, boxlayout (Implementation) |
| computeChildIntrinsicLogicalWidths | rendertree, boxlayout (Implementation) |
| computeFragmentRangeForBoxChild | rendertree, boxlayout (Implementation) |
| computeInFlowOverflow | rendertree, boxlayout (Implementation) |
| computeIntrinsicLogicalWidthContributions | rendertree, boxlayout (Implementation) |
| computeIntrinsicLogicalWidths | rendertree, boxlayout (Implementation) |
| computeIntrinsicLogicalWidthsForFieldsetLegend | rendertree, boxlayout (Implementation) |
| constructTextRun | rendertree |
| contentBoxLogicalWidthChanged | rendertree |
| createsNewFormattingContext | rendertree |
| debugDescription | rendertree |
| endAndCommitUpdateScrollInfoAfterLayoutTransaction | rendertree, boxlayout (Implementation) |
| ensureBlockRareData | rendertree |
| establishesIndependentFormattingContext | rendertree |
| establishesIndependentFormattingContextIgnoringDisplayType | rendertree |
| estimateFragmentRangeForBoxChild | rendertree, boxlayout (Implementation) |
| fillSelectionGap | paint (Implementation) |
| findFieldsetLegend | rendertree |
| firstLetterAndContainer | rendertree |
| firstLineBaseline | rendertree |
| fragmentAtBlockOffset | rendertree, boxlayout (Implementation) |
| getSelectionGapInfo | rendertree |
| hasDefiniteLogicalHeight | rendertree, boxlayout (Implementation) |
| hasDefiniteLogicalHeightForPercentageResolutionFromStyle | rendertree, boxlayout (Implementation) |
| hasLineIfEmpty | rendertree |
| hasMarginAfterQuirk | rendertree |
| hasMarginBeforeQuirk | rendertree |
| hasPercentHeightContainerMap | boxlayout |
| hitTestChildren | rendertree |
| hitTestContents | rendertree |
| hitTestExcludedChildrenInBorder | rendertree |
| inlineSelectionGaps | rendertree |
| intrinsicBorderForFieldset | rendertree |
| intrinsicLogicalMarginStartAndEnd | rendertree, boxlayout (Implementation) |
| intrinsicMarginBeforeForFieldset | rendertree |
| intrinsicSize | rendertree, boxlayout (Implementation) |
| isContainingBlockAncestorFor | rendertree |
| isPointInOverflowControl | rendertree |
| isSelectionRoot | rendertree |
| isSelfCollapsingBlock | rendertree, boxlayout (Implementation) |
| lastLineBaseline | rendertree |
| layout | rendertree, boxlayout (Implementation) |
| layoutBlock | rendertree, boxlayout (Implementation) |
| layoutExcludedChildren | rendertree, boxlayout (Implementation) |
| layoutOutOfFlowBox | rendertree, boxlayout (Implementation) |
| layoutOutOfFlowBoxes | rendertree, boxlayout (Implementation) |
| layoutOverflowLogicalBottom | boxlayout |
| locateEnclosingFragmentedFlow | rendertree |
| logicalLeftOffsetForContent | rendertree |
| logicalLeftSelectionGap | rendertree |
| logicalLeftSelectionOffset | rendertree |
| logicalRectToPhysicalRect | rendertree |
| logicalRightOffsetForContent | rendertree |
| logicalRightSelectionGap | rendertree |
| logicalRightSelectionOffset | rendertree |
| marginBefore | rendertree |
| markFixedPositionBoxForLayoutIfNeeded | rendertree, boxlayout (Implementation) |
| markForPaginationRelayoutIfNeeded | rendertree, boxlayout (Implementation) |
| markOutOfFlowBoxesForLayout | rendertree, boxlayout (Implementation) |
| nodeAtPoint | rendertree |
| nodeForHitTest | rendertree |
| offsetForContents | rendertree |
| offsetFromLogicalTopOfFirstPage | rendertree, boxlayout (Implementation) |
| outOfFlowBoxes | rendertree, boxlayout (Implementation) |
| outlineStyleForRepaint | rendertree |
| paddingBoxLogicalHeightChanged | rendertree |
| pageLogicalOffset | rendertree |
| paginationStrut | rendertree |
| paint | rendertree, paint (Implementation) |
| paintCaret | paint |
| paintCarets | paint |
| paintChild | paint |
| paintChildren | rendertree, paint (Implementation) |
| paintContents | paint |
| paintDebugBoxShadowIfApplicable | paint |
| paintExcludedChildrenInBorder | rendertree, paint (Implementation) |
| paintInfoForBlockChildren | paint |
| paintObject | rendertree, paint (Implementation) |
| paintRectToClipOutFromBorder | rendertree, paint (Implementation) |
| paintSelection | paint |
| percentHeightDescendants | rendertree, boxlayout (Implementation) |
| positionForPoint | rendertree |
| positionForPointWithInlineChildren | rendertree |
| preparePaginationBeforeBlockLayout | rendertree, boxlayout (Implementation) |
| recomputeLogicalWidth | rendertree, boxlayout (Implementation) |
| rectWithOutlineForRepaint | rendertree |
| relayoutRenderBlockForScrollbarChange | rendertree, boxlayout (Implementation) |
| removeOutOfFlowBox | rendertree, boxlayout (Implementation) |
| removeOutOfFlowBoxes | rendertree, boxlayout (Implementation) |
| removePercentHeightDescendant | rendertree, boxlayout (Implementation) |
| renderName | rendertree |
| resetEnclosingFragmentedFlowAndChildInfoIncludingDescendants | rendertree |
| scrollbarWidthDidChange | rendertree |
| selectionGapRectsForRepaint | rendertree |
| selectionGaps | rendertree |
| setCachedEnclosingFragmentedFlowNeedsUpdate | rendertree |
| setIntrinsicBorderForFieldset | rendertree |
| setIntrinsicMarginBeforeForFieldset | rendertree |
| setLogicalLeftForChild | rendertree, boxlayout (Implementation) |
| setLogicalTopForChild | rendertree, boxlayout (Implementation) |
| setPageLogicalOffset | rendertree |
| setPaginationStrut | rendertree |
| setTrimmedMarginForChild | rendertree |
| shouldPaintSelectionGaps | rendertree |
| simplifiedLayout | rendertree, boxlayout (Implementation) |
| simplifiedNormalFlowLayout | rendertree, boxlayout (Implementation) |
| styleDidChange | rendertree |
| styleWillChange | rendertree |
| textIndentOffset | rendertree |
| updateBlockChildDirtyBitsBeforeLayout | rendertree, boxlayout (Implementation) |
| updateCachedEnclosingFragmentedFlow | rendertree |
| updateFragmentRangeForBoxChild | rendertree, boxlayout (Implementation) |
| updateInFlowDescendantTransformsAfterLayout | rendertree, boxlayout (Implementation) |
| updateOutOfFlowDescendantTransformsAfterLayout | rendertree, boxlayout (Implementation) |
| updateScrollInfoAfterLayout | rendertree, boxlayout (Implementation) |
| updateSecurityDiscCharacters | rendertree |
| willStretchItem | rendertree, boxlayout (Implementation) |
