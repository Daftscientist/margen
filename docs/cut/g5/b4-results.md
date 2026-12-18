# G5 B4: block-flow layout, floats, pagination and inline-layout driving

Package g5-b4, branch `agent/g5-b4`, base `main` 86c661ac (after B3, #118). The earlier wiring attempt (tag `wip/g5-b4`,
666c3668, from before the crate split) was read for its method classification; its empty stage files, counters and
layout-state family were not reused (see "What the split leaves undone").

**Status: done.** RenderBlockFlow is split like RenderBox (B1), RenderBoxModelObject (B2) and RenderBlock (B3): the tree
half keeps the box tree, the float list, the stored state and the forwarding members; the layout and paint bodies are in
their own translation units and are reached only through typed families. What other packages still have to do is under
"Handoffs"; what the split leaves undone is in docs/STUBS.md ("G5 B4").

## What moved

RenderBlockFlow is split by responsibility: layout bodies go to `layout/algorithms/g5/b4/`, paint bodies to
`paint/g5/b4/`, and the box tree with its stored state stays in `rendering/`. Every moved body is unchanged apart from
its name (below) and the selection-gap lines described under "Inline selection gaps"; no field, size or virtual slot
changed.

| File | Before | After | Holds |
|---|---:|---:|---|
| rendering/RenderBlockFlow.cpp | 5431 | 1691 | construction and destruction, rare data, the inline content cache, the float list (create, insert, remove, hand over to a new parent, the queries `containsFloat(s)`, `subtreeContainsFloat(s)`, `lowestFloatLogicalBottom`, `lowestInitialLetterLogicalBottom`, `hasOverhangingFloat`, `flipFloatForWritingModeForChild`), dirtiness (`dirtyForLayoutFromPercentageHeightDescendant(s)`, `markAllDescendantsWithFloatsForLayout`, `markSiblingsWithFloatsForLayout`, `dirtyLineFromChangedChild`, `invalidateLineLayout`, `detachLineLayout`, `setChildrenInline`), stored margins, widow and column state, multi-column flow creation (`willCreateColumns`, `requiresFragmentedFlow`), style change, `allowedLayoutOverflow`, `needsLayoutAfterFragmentRangeChange`, line queries (`lineCount`, `hasContentfulInline*`, `containsNonZeroBidiLevel`, `inlineContentTopAndBottomIncludingInkOverflow`), baselines, hit testing, positions for a point, `findClosestTextAtAbsolutePoint`, the selection-gap geometry, text autosizing (compiled out on this port) and debug output; the family lookup and the 25 forwarding members |
| layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp | - | 3955 | 79 RenderBlockFlow member bodies, the two `MarginInfo` constructors, the 17 file-local helpers, types and counters only they use, a copy of one shared helper, and the integrated layout family |
| paint/g5/b4/RenderBlockFlowPaint.cpp | - | 227 | 5 RenderBlockFlow member bodies, the two paint steps of the inline selection gaps, and the integrated paint family |
| paint/g5/b4/RenderBlockFlowStageRegistration.cpp | - | 16 | installs both families into every integrated render-stage context |
| rendering/stage/b4/RenderBlockFlowStageClients.h | - | 73 | the two family interfaces |
| rendering/stage/b4/RenderBlockFlowStageState.h | - | 31 | the per-context family handles |
| RenderBlockFlow.h (crates/svgdom/native) | 576 | 610 | unchanged members; the private `...Implementation` declarations and the two family friends |

**Layout half** (79 members): block-flow layout (`layoutBlock`, `layoutBlockWithNoChildren`, `layoutInFlowChildren`,
`layoutBlockChildren`, `layoutBlockChild`, `layoutBlockChildFromInlineLayout`, `layoutExcludedChildren`,
`simplifiedNormalFlowLayout`, `shiftForAlignContent`, `trimBlockEndChildrenMargins`, `performBlockStepSizing`,
`adjustOutOfFlowBlock`, `adjustFloatingBlock`, `determineLogicalLeftPositionForChild`, `setStaticInlinePositionForChild`,
`staticInlinePositionForOriginalDisplayInline`, `rebuildFloatingObjectSetFromIntrudingFloats`,
`previousSiblingWithOverhangingFloats`), margin collapsing and clearance (`marginValuesForChild`, `collapseMargins`,
`collapseMarginsWithChildInfo`, `selfCollapsingMarginBeforeWithClear`, `childrenPreventSelfCollapsing`,
`isChildEligibleForMarginTrim`, `clearFloatsIfNeeded`, `marginBeforeEstimateForChild`, `estimateLogicalTopPosition`,
`setCollapsedBottomMargin`, `handleAfterSideOfBlock`, `computedClearDeltaForChild`), float placement and the float
offsets for lines (`insertFloatingBoxAndMarkForLayout`, `logicalLeftOffsetForPositioningFloat`,
`logicalRightOffsetForPositioningFloat`, `computeLogicalLocationForFloat`, `adjustInitialLetterPosition`,
`positionNewFloats`, `clearFloats`, `logicalLeftFloatOffsetForLine`, `logicalRightFloatOffsetForLine`,
`nextFloatLogicalBottomBelow`, `nextFloatLogicalBottomBelowForBlock`, `addOverhangingFloats`, `addIntrudingFloats`,
`repaintOverhangingFloats`), pagination (`applyBeforeBreak`, `applyAfterBreak`, `adjustBlockChildForPagination`,
`computeLineAdjustmentForPagination`, `hasNextPage`, `adjustForUnsplittableChild`, `pushToNextPageWithMinimumLogicalHeight`,
`setPageBreak`, `updateMinimumPageHeight`, `nextPageLogicalTop`, `pageLogicalTopForOffset`, `pageLogicalHeightForOffset`,
`pageRemainingLogicalHeightForOffset`, `logicalHeightForChildForFragmentation`, `adjustSizeContainmentChildForPagination`,
`relayoutForPagination`, `checkForPaginationLogicalHeightChange`), the selection and execution of inline layout
(`computeAndSetLineLayoutPath`, `layoutInlineChildren`, `layoutInlineContent`, `markInlineContentDirtyForLayout`,
`layoutSimpleBlockContentInInline`, `setStaticPositionsForSimpleOutOfFlowContent`,
`updateLineClampStateAndLogicalHeightAfterLayout`, `updateRepaintTopAndBottomAfterLayout`), columns
(`computeColumnCountAndWidth`, `recomputeLogicalWidthAndColumnWidth`, `columnGap`), overflow (`computeInFlowOverflow`,
`addOverflowFromInFlowChildren`, `addOverflowFromInlineChildren`) and intrinsic widths (`computeIntrinsicLogicalWidths`,
`adjustIntrinsicLogicalWidthsForColumns`, `computeInlineIntrinsicLogicalWidths`,
`tryComputeIntrinsicLogicalWidthsUsingInlinePath`). With them go the `MarginInfo` constructors (margin-collapsing state;
the inline layout integration builds one through `LayoutIntegrationMarginInfo.h`, also layout code), the counter
`multicolBalancingDepth` and the file-local helpers only they use (`inNormalFlow`, `calculateMinimumPageHeight`,
`needsAppleMailPaginationQuirk`, `clearShouldBreakAtLineToAvoidWidowIfNeeded`, `enclosingFloatPaintingLayer`,
`hasSimpleStaticPositionForInlineLevelOutOfFlowChildrenByStyle`, `setFullRepaintOnParentInlineBoxLayerIfNeeded`,
`InlineMinMaxIterator`, `borderMarginOrPaddingWidth`, `getBorderPaddingMargin`, `stripTrailingSpace`,
`trailingRubyBaseAndAdjacentTextContent`, `hasTrailingSoftWrapOpportunity`, `maximumWidth`, `textIndentForBlockContainer`).
`isSkippedContentRootOrSkippedContent` (two lines) is used by both halves (`layoutBlockChildren` and the two float
dirtiness walks), so the tree half keeps it and the layout half has an identical copy.

**Paint half** (5 members): `paintColumnRules`, `paintFloats`, `clipOutFloatingBoxes` (the float clip-outs of the
selection gaps), `paintInlineChildren`, `paintBlockLevelContentInInline`.

**What stayed in the tree half and why**, where the choice was not obvious: the float list operations
(`insertFloatingBox`, `removeFloatingBox`, `createFloatingObjects`, `removeFloatingObjects`, `addFloatsToNewParent`) and
its queries are the set B3 kept in FloatingObjects.cpp seen from the block; the dirtiness walks only mark renderers
(`dirtyForLayoutFromPercentageHeightDescendant` is also called by RenderFlexibleBox); `setMaxMarginBeforeValues` and
`setMaxMarginAfterValues` store margins in the rare data; `inlineContentTopAndBottomIncludingInkOverflow` reads the laid-out
lines and is used by `invalidateLineLayout`; baselines, hit testing and positions stay as in B3. `RenderBlock::
s_canPropagateFloatIntoSibling` (declared in RenderBlock.h) stays defined in RenderBlockFlow.cpp: only the style-change
members use it.

**Helpers B4 owns** (docs/cut/G5-packages.md): BaselineAlignment.{cpp,h}, BaselineAlignmentInlines.h, BlockStepSizing.{cpp,h}
and RenderLayoutState.{cpp,h} hold layout algorithms and the state of a legacy layout pass, with no tree state and no
painting, so they are not split: they stay where they are and are classified boxlayout as whole files, as B3 did for
PositionedLayoutConstraints. Moving them would leave the central inventory docs/cut/G5-ownership.tsv (not this
package's) pointing at missing files.

**RenderBlockFlowInlines.h** keeps its inline accessors (the float list, float geometry and the line layout variant);
none of them calls a moved member.

## Typed dispatch

`rendering/stage/b4/RenderBlockFlowStageClients.h` declares two families, as B1, B2 and B3 do:

- `RenderBlockFlowLayoutClient` (boxlayout), 20 operations.
- `RenderBlockFlowPaintClient` (paint), 7 operations: the 5 paint members and the two paint steps of the inline
  selection gaps.

The members keep their signatures and are forwarders in RenderBlockFlow.cpp (`renderBlockFlowLayoutClient(*this).
layoutBlock(*this, ...)` and so on); the original bodies are the private `RenderBlockFlow::<name>Implementation` members,
called only by `IntegratedRenderBlockFlowLayout` and `IntegratedRenderBlockFlowPaint` (friends of RenderBlockFlow, defined
at the end of the two halves). The families are installed by `RenderBlockFlowStageRegistration.cpp`, compiled into the
Margen tools next to B1's, B2's and B3's registrars. The handles are shared per services context
(`RenderBlockFlowStageBundle`, held in RenderBlockFlow.cpp), so RenderBlockFlow keeps its size and no renderer allocates
anything.

Which members forward: every moved member that is virtual (RenderBlockFlow's vtable is emitted with the tree half) or that
any other file calls; the rest keep their names and are defined directly in their half, called only by it.

| Forwarded member | Why |
|---|---|
| `layoutBlock`, `simplifiedNormalFlowLayout`, `computeInFlowOverflow`, `addOverflowFromInFlowChildren`, `childrenPreventSelfCollapsing`, `computeIntrinsicLogicalWidths`, `isChildEligibleForMarginTrim`, `computeColumnCountAndWidth`, `layoutExcludedChildren`, `repaintOverhangingFloats`, `logicalLeftFloatOffsetForLine`, `logicalRightFloatOffsetForLine` | virtual |
| `paintColumnRules`, `paintFloats`, `clipOutFloatingBoxes`, `paintInlineChildren` | virtual |
| `rebuildFloatingObjectSetFromIntrudingFloats`, `layoutInlineChildren` | called by rendering/svg/RenderSVGText.cpp |
| `layoutBlockChildFromInlineLayout` | called by layout/integration/LayoutIntegrationFormattingContextLayout.cpp |
| `setStaticInlinePositionForChild`, `pageLogicalTopForOffset` | called by layout/integration/inline/LayoutIntegrationLineLayout.cpp |
| `computeLineAdjustmentForPagination`, `updateMinimumPageHeight` | called by layout/integration/inline/LayoutIntegrationPagination.cpp |
| `adjustSizeContainmentChildForPagination` | called by B3's layout family (layout/algorithms/g5/b3/RenderBlockLayout.cpp) |
| `paintBlockLevelContentInInline` | called by L3's inline content painter (paint/g5/l3/LayoutIntegrationLineLayoutPaint.cpp) |

Calls between moved bodies are unchanged, so a moved body that calls a forwarded member (for example `layoutInFlowChildren`
calling `layoutInlineChildren`) goes through the forwarder and the family, as in B3.

Missing capabilities: a layout or paint operation without its service stops with a capability assertion
(`RELEASE_ASSERT_WITH_MESSAGE`), as in A1, A2, B1, B2 and B3. None of the forwarded members runs while a tree is torn
down (they are layout, overflow, float-offset, pagination and paint operations), so unlike B3 no entry needs an answer
without a service. In the integrated engine every renderer has both services from construction until
`RenderObject::willBeDestroyed`, so this changes no behaviour there.

## Inline selection gaps

`inlineSelectionGaps` is selection geometry (it answers `selectionGapRectsForRepaint` through RenderBlock's
`selectionGaps`) and stays in RenderBlockFlow.cpp. When it is given a PaintInfo it also fills the gaps between selected
boxes of a line and skips lines outside the rect being painted; those two steps now go through the paint family, so the
tree half no longer needs PaintInfo's definition. The edited tree lines are the fill, now
`renderBlockFlowPaintClient(*this).fillInlineSelectionGap(*paintInfo, gapRect, color)`, and the paint-rect condition, now
`!paintInfo || renderBlockFlowPaintClient(*this).lineSelectionGapIntersectsPaintRect(*this, *paintInfo, physicalRect)`. In
the paint half the two steps are file-local functions whose statements are the original ones (`paintInfo->` became
`paintInfo.`, `isHorizontalWritingMode()` became `block.isHorizontalWritingMode()`).

## Includes

RenderBlockFlow.cpp drops the 20 includes only the moved code used: BlockStepSizing, LayoutRepainter, LegacyInlineTextBox,
LineClampUpdater, RenderCombineText, RenderCounter, RenderDeprecatedFlexibleBox, RenderLayer, RenderLayerScrollableArea,
RenderLayoutState, RenderLineBreak, RenderTableCellInlines, RenderTreeBuilder, StyleComputedValueAdapter,
StylePrimitiveNumericTypes+Evaluation, StyleSelfAlignmentData, TextBoxTrimmer, TextUtil, wtf/Scope.h and
wtf/unicode/CharacterNames.h. It adds the two stage headers and wtf/NeverDestroyed.h (the handle store). The two halves keep
the original file's include list, plus the stage clients header.

## Stage map and wiring

docs/cut/g5/b4-stages.tsv replaces the ten P0 baseline rows of B4's files ("mixed") and adds the five outputs listed in
docs/cut/g5/owned/b4.txt. The build insertions in docs/cut/g5/b4-wiring.txt are applied in this branch (this package
owns Sources.txt, Headers.cmake and webkit/Source/Margen).

## B3's handoffs to B4

- **The float queries in FloatingObjectsLayout.cpp** (`findNextFloatLogicalBottomBelow`,
  `findNextFloatLogicalBottomBelowForBlock`, `logicalLeftOffset`, `logicalRightOffset`,
  `logicalLeft/RightOffsetForPositioningFloat`, `shiftFloatsBy`) were called directly by RenderBlockFlow.cpp. All their
  callers moved to the layout half, and the tree half reaches them only through the typed layout family (the virtual
  `logicalLeft/RightFloatOffsetForLine` and the layout members that call them). The object check below shows that
  RenderBlockFlow.cpp references no symbol of FloatingObjectsLayout.cpp; the layout half references 7 (layout to layout).
- **`paintInfoForBlockChildren` and `paintChild`** (direct definitions in B3's paint half) are called by
  `paintBlockLevelContentInInline`, now in B4's paint half (paint to paint).
- **B3's forwarders** (`setLogicalTopForChild`, `layoutExcludedChildren`, ...) are called from both B4 halves, which is the
  allowed direction.
- **`RenderBlock::s_canPropagateFloatIntoSibling`** stays defined in RenderBlockFlow.cpp, next to its only users (the
  style-change members, tree half).

## G5 gate tooling

`python3 scripts/g5-native-includes.py --self-test`: GREEN. `python3 scripts/g5-audit-isolation.py --self-test`: GREEN.
`ownership()` on this tree stops, as on main, at the 23 files other packages added after the inventory was made
(`unclassified rendering/layout files: layout/formattingContexts/inline/InlineFormattingContextAdapter.cpp, ...`), none of
them B4's; `manifests()` passes.

Per-TU include scan, run on Depot with `scripts/margen-vendor --exec` against the configured tree, with the 23 files
classified temporarily in the job's private copy only (owner p0, stage mixed): `g5-native-includes.py`'s `includes()` with
`--build /cache/htmlcss --configured --report-only`, for package b4 and for all packages, before (main 86c661ac, same tool)
and after (9fb335c3). margen-vendor does not send docs/ to Depot, so the job first unpacks docs/ of the measured commit
from the repository's object store (`git archive <commit> docs`).

| | before | after |
|---|---|---|
| B4 files scanned (rendertree and boxlayout stages) | 10 | 13 |
| mixed inventory inputs | 10 | 0 |
| forbidden file/header pairs | 106 (L 81, B 25) | 118 (L 86, B 32) |
| rendering/RenderBlockFlow.cpp | 73 (L 63, B 10) | 71 (L 64, B 7) |
| rendering/RenderBlockFlowInlines.h | 24 (L 18, B 6) | 24 (L 18, B 6) |
| layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp | - | 10 (B 10) |
| rendering/RenderLayoutState.cpp | 9 (B 9) | 10 (L 1, B 9) |
| rendering/BaselineAlignment.cpp, BlockStepSizing.cpp | 0, 0 | 2 (L 2), 1 (L 1) |
| RenderBlockFlow.h, BaselineAlignment.h, BaselineAlignmentInlines.h, BlockStepSizing.h, RenderLayoutState.h, both stage headers | 0 | 0 |
| all packages: files, pairs, mixed inputs | 757, 4252, 448 | 760, 4332, 438 |

RenderBlockFlow.cpp lost PaintInfo, RegionContext and GraphicsLayerEnums (B) and gained one L pair, BaselineAlignment.h,
which it reaches through RenderFlexibleBox.h (F) now that BaselineAlignment is classified boxlayout. Its remaining 64 L
pairs nearly all come through LayoutIntegrationLineLayout.h and InlineContentCache.h: the renderer owns its inline layout
object and its content cache (`m_lineLayout`, `m_inlineContentCache`), so the tree half needs their definitions to destroy
them, and its line queries, hit testing and positions read the laid-out lines through `inlineLayout()` and the inline
iterators (STUBS.md "G5 B4"). Its 7 B pairs come through RenderView.h/RenderLayer.h (GraphicsContext and its state,
ImageBufferFormat, PaintPhase, the glyph display-list cache) and VisiblePosition.h. The new layout file has only B pairs,
all transitive: the moved bodies keep the original file's include list.

The other added pairs are the reclassification of B4's helpers. BaselineAlignment.cpp, BlockStepSizing.cpp and
RenderLayoutState.cpp are still listed in docs/cut/G5-native-rendertree.sources, so they are scanned as rendertree and
count their own headers (handoff to R). Across all packages the 80 added pairs are those three files' 4, the 1 in
RenderBlockFlow.cpp, the new layout file's 10, B3's 2 (RenderBlock.cpp and PositionedLayoutConstraints.cpp reach
BaselineAlignment.h) and 63 in files of other packages that include BaselineAlignment.h (mostly through
RenderFlexibleBox.h, RenderGrid.h and GridTrackSizingAlgorithm.h) or RenderLayoutState.h from their unsplit layout code;
the list is under "Handoffs".

`scripts/g5-gate.sh --report-only` is not run here: after the two self-tests above it runs the isolation audit, which
builds rendertree and boxlayout with Cargo and so compiles their WebKit C++ locally, and the link gate (seam counts and
plain bytes), which needs a complete parity build of the engine (build/g1 with libWebCore.a and Ninja's dependency log).
This package may run neither, so no seam or byte numbers are claimed; the object check below is the link-level evidence.

## Handoffs

| Owner | What |
|---|---|
| R (final manifests) | docs/cut/G5-native-rendertree.sources lists rendering/BaselineAlignment.cpp, BlockStepSizing.cpp and RenderLayoutState.cpp (and their headers) as rendertree; B4 classifies them boxlayout. They belong in G5-native-boxlayout.sources. |
| G5 inventory owner | docs/cut/G5-ownership.tsv and p0-stages.tsv lack the 23 files named above (unchanged since B3), so `ownership()` and every per-TU scan stop on a plain checkout. |
| F, G | RenderFlexibleBox.h includes BaselineAlignment.h, and RenderGrid.h, GridTrackSizingAlgorithm.h and GridBaselineAlignment.h reach it; every rendertree file that includes those headers (C1's form controls, C2's text controls, U's tree builders, A1, A2, B3, H, Q, T) gains an L pair until F and G keep the baseline-alignment state in their layout halves. RenderFlexibleBox.cpp, RenderDeprecatedFlexibleBox.cpp and RenderGrid.cpp include RenderLayoutState.h from their layout code. |
| B1, C1, E, I1, I2, M, S1A, S2A, T, V | RenderBox.cpp, RenderListBox.cpp, RenderReplaced.cpp, RenderInline.cpp, LegacyLineLayout.cpp, LegacyRootInlineBox.cpp, LineClampUpdater.h, RenderFragmentedFlow.cpp, RenderMultiColumnFlow.cpp, RenderSVGRoot.cpp, LegacyRenderSVGRoot.cpp, RenderTable.cpp, RenderTableRow.cpp, RenderTableSection.cpp, LocalFrameViewLayoutContext.cpp and RenderView.cpp include RenderLayoutState.h (boxlayout) for their layout code (layout-state scopes and the pagination offsets). |
| I2 / L3 (inline layout integration) | RenderBlockFlow owns its `LayoutIntegration::LineLayout`, legacy line layout and inline content cache, so its tree half includes the inline layout headers (STUBS.md "G5 B4"). |
| P0 (plumbing) | margen_g5_plumbing has no B4 check yet (STUBS.md "G5 B4"). |

## Verification

- Every non-blank line of the original RenderBlockFlow.cpp is in one of the three new files (multiset comparison of
  non-blank lines: none missing); the only edited lines are the renamed definition lines, the two selection-gap lines
  above and the include lists.
- Object check on Depot (`margen-vendor --exec`: RenderBlockFlow.cpp, RenderBlockFlowLayout.cpp, RenderBlockFlowPaint.cpp
  and B3's FloatingObjectsLayout.cpp compiled to objects with WebCore's compile command, then `nm`): the tree half
  (204 defined, 278 undefined symbols) references nothing defined in the layout or paint object or in
  FloatingObjectsLayout.cpp. The layout object references nothing defined in the paint object and the paint object
  nothing in the layout object. Both reference the tree half (26 and 2 symbols), which is the allowed direction; the
  layout object references 7 symbols of FloatingObjectsLayout.cpp (layout to layout).
- `scripts/margen-vendor --syntax-check` of RenderBlockFlow.cpp, RenderBlockFlowLayout.cpp, RenderBlockFlowPaint.cpp and
  RenderBlockFlowStageRegistration.cpp: all OK; again with `-Werror=undefined-inline -Werror=undefined-internal
  -Werror=missing-declarations -Werror=unused-function -UNDEBUG -DASSERT_ENABLED=1`: all OK.
- Whole-engine syntax check at 9fb335c3 (`scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore
  webkit/Source/Margen`): checked 3175 (B3's 3173 and the two new WebCore sources), failed 0, with the same 7 baseline files
  that already fail at 86c661ac (SnapshotSerialize, InsertListCommand, FrameDestructionObserver, LocalFrame, MarkedText,
  RenderLayerFilters, RenderView); no bundle's member list changed. RenderBlockFlowStageRegistration.cpp is compiled by the
  Margen tools, not from Sources.txt, so it is covered by the single-file checks above.
- `margen-build` of all 24 crates at 9fb335c3: every crate build=OK test=OK, with the same test counts as on main
  (RenderBlockFlow.h is in crates/svgdom/native; no crate compiles any other file this package changed).
- Not run here: the six Margen targets, check-quick and check-full, and the plumbing binaries. They need the whole-engine
  build, which this package may not run.
