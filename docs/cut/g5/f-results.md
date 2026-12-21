# G5 F: the layout and paint halves of RenderFlexibleBox and RenderDeprecatedFlexibleBox

Package g5-f, branch `agent/g5-f`, base `main` fa6b1e6f (after G, #121, and I1, #123). The older attempt named in the
package definition (`origin/g5-b3`, from before the crate split) does not touch a flex file, so nothing of it is reused.

**Status: done.** The flex container (`display: flex`, RenderFlexibleBox) and the old box model (`display: -webkit-box`,
RenderDeprecatedFlexibleBox) are split like RenderBox (B1), RenderBoxModelObject (B2), RenderBlock (B3), RenderBlockFlow
(B4), RenderLayer (H) and RenderGrid (G): the tree halves keep the box tree, the stored state and the forwarding members;
the layout and paint bodies are in their own translation units and are reached only through typed families. Two things go
beyond moving bodies, both to keep layout code out of the tree half: the flex container no longer holds its layout
integration object, and an unused proxy was removed (below, and DECISIONS.md 2026-12-21). What other packages still have
to do is under "Handoffs"; what the split leaves undone is in docs/STUBS.md ("G5 F").

## What moved

Every moved body is unchanged apart from the definition lines of the forwarded members and four lines of the flex layout
half that named the removed member (under "The integration object"); no virtual slot changed.

| File | Before | After | Holds |
|---|---:|---:|---|
| rendering/RenderFlexibleBox.cpp | 979 | 365 | construction, the renderer name, style change (marks the items whose stretching changed), hit testing over the flex item list, the overflow allowance of start-aligned content (`allowedLayoutOverflow`), the sizes cached per flex item (`flexItemContentLogicalHeight`, `setFlexItemContentLogicalHeightIfNeeded`, `cacheFlexItemContentLogicalHeightIfAllowed`, `invalidateBlockAxisSizeForFlexItem`, `flexItemWillBeRemoved`); the family lookup and the 18 forwarding members |
| rendering/RenderFlexibleBox.h | 233 | 269 | unchanged members, without `m_flexLayout` and `computeGap`; the private `...Implementation` declarations and the two family friends |
| layout/algorithms/g5/f/RenderFlexibleBoxLayout.cpp | - | 874 | 33 RenderFlexibleBox member bodies, the two overriding-size scopes, the 4 file-local helpers only they use, and the integrated layout family |
| paint/g5/f/RenderFlexibleBoxPaint.cpp | - | 73 | `paintChildren` and the integrated paint family |
| rendering/RenderDeprecatedFlexibleBox.cpp | 1266 | 157 | construction, the style change that clears a line clamp, the renderer name; the family lookup and the 4 forwarding members |
| rendering/RenderDeprecatedFlexibleBox.h | 77 | 89 | unchanged members; the private `...Implementation` declarations and the family friend |
| layout/algorithms/g5/f/RenderDeprecatedFlexibleBoxLayout.cpp | - | 1253 | 11 RenderDeprecatedFlexibleBox member bodies, `FlexBoxIterator`, the 17 file-local helpers, and the integrated layout family |
| paint/g5/f/RenderFlexibleBoxStageRegistration.cpp | - | 18 | installs the three families into every integrated render-stage context |
| rendering/stage/f/RenderFlexibleBoxStageClients.h, RenderFlexibleBoxStageState.h | - | 62, 31 | the two RenderFlexibleBox family interfaces and their per-context handles |
| rendering/stage/f/RenderDeprecatedFlexibleBoxStageClients.h, RenderDeprecatedFlexibleBoxStageState.h | - | 35, 26 | the RenderDeprecatedFlexibleBox layout family interface and its per-context handle |

**RenderFlexibleBox, layout half** (33 members). Forwarded (17): `layoutBlock`, `firstLineBaseline`, `lastLineBaseline`,
`willStretchItem`, `computeIntrinsicLogicalWidths`, `isChildEligibleForMarginTrim`,
`usedFlexItemOverridingLogicalHeightForPercentageResolution`, `canUseFlexItemForPercentageResolution`,
`setStaticPositionForPositionedLayout`, `useContentBasedMinimumBlockSize`, `hasStretchedFlexItemWithAspectRatio`,
`isHorizontalFlow`, `isMultiline`, `mainAxisIsFlexItemInlineAxis`, `flexBasisForFlexItem`, `alignmentForFlexItem`,
`hasDefiniteCrossSizeForFlexItem`. Defined directly (16), because only the flex formatting context, its integration
(friends of RenderFlexibleBox, layout code) and the layout half call them: the layout of single items
(`layoutFlexItemWithMainSize`, `computeBlockAxisContentSizeForFlexItem`, `stretchFlexItemLogicalHeight`,
`relayoutFlexItemForStretchedCrossSize`, `setOverridingMainSizeForFlexItem`, `resetAutoMarginsAndLogicalTopInCrossAxis`,
`clearFlexItemOverridingSizes`), percentage heights (`dirtyPercentHeightDescendantsWithinFlexItem`,
`flexItemHasPercentHeightDescendants`, `canComputePercentageFlexBasis`, `flexItemMainSizeIsDefinite` with its four
instantiations), the pass around the formatting context (`prepareFlexItemsAndMargins`, `initializeMarginTrimState`,
`updateFlexContainerLogicalHeight`) and repaint during layout (`appendFlexItemBorderBoxRects`,
`repaintFlexItemsDuringLayoutIfMoved`). With them go the constructors and destructors of `OverridingSizesScope` and
`ScopedCrossAxisOverrideForFlexItem` and the helpers `crossAxisExtent`,
`mainAxisContentExtentForFlexItemIncludingScrollbar`, `computeFlexItemMarginValue` and
`updateFlexItemDirtyBitsBeforeLayout`.

**RenderFlexibleBox, paint half** (1 member): `paintChildren`, which paints the flex items in order.

**RenderDeprecatedFlexibleBox, layout half** (11 members). Forwarded (4): `layoutBlock`,
`computeIntrinsicLogicalWidths`, `computeIntrinsicLogicalWidthContributions`, `clearLineClamp`. Defined directly (7):
`layoutHorizontalBox`, `layoutVerticalBox`, `layoutSingleClampedFlexItem`, `hasClampingAndNoFlexing`, `applyLineClamp`,
`placeChild`, `allowedChildFlex`; no other file calls them. With them go `FlexBoxIterator` (the children in ordinal-group
order) and the 17 file-local helpers. The old box model paints like any block, so it has no paint half.

**What stayed in the tree halves and why**, where the choice was not obvious:

- The sizes cached per flex item are stored state. Other renderers store into them while they compute their own height
  (RenderListBox, RenderTable, RenderTableCell, RenderTextControl), the scrollbar relayout scope invalidates one, and
  the tree builder calls `flexItemWillBeRemoved` when a child leaves.
- `hitTestChildren` walks the flex item list the last layout stored; before any layout the list is empty.
- `allowedLayoutOverflow` reads two stored offsets.
- `canSetFlexItemContentLogicalHeight` (a file-local helper) is used only by the two cache setters and stays with them.

**OrderIterator.{cpp,h}** (the third file pair F owns) is classified rendertree as a whole: it walks a box's children in
the order of their `order` values over the box tree and computed style, with no layout or paint code. Only grid uses it
now; the flex container sorts its own item list in `prepareFlexItemsAndMargins` (layout half).

## Typed dispatch

`rendering/stage/f/` declares three families:

- `RenderFlexibleBoxLayoutClient` (boxlayout), 17 operations: the forwarded members above.
- `RenderFlexibleBoxPaintClient` (paint), 1 operation: `paintChildren`.
- `RenderDeprecatedFlexibleBoxLayoutClient` (boxlayout), 4 operations.

The members keep their signatures and are forwarders in the tree halves
(`renderFlexibleBoxLayoutClient(*this).layoutBlock(*this, ...)`); the original bodies are the private
`...Implementation` members, called only by `IntegratedRenderFlexibleBoxLayout`, `IntegratedRenderFlexibleBoxPaint` and
`IntegratedRenderDeprecatedFlexibleBoxLayout` (friends, defined at the end of the halves). The families are installed by
`RenderFlexibleBoxStageRegistration.cpp`, compiled into the Margen tools next to the other packages' registrars. The
handles are shared per services context (`RenderFlexibleBoxStageBundle`, `RenderDeprecatedFlexibleBoxStageBundle`, held
in the tree halves), so no renderer allocates anything.

A member forwards when it is virtual or when a file outside the family's layout code calls it:

| Forwarded member | Why |
|---|---|
| `layoutBlock`, `firstLineBaseline`, `lastLineBaseline`, `willStretchItem`, `computeIntrinsicLogicalWidths`, `isChildEligibleForMarginTrim`, `paintChildren` (RenderFlexibleBox) | virtual |
| `isHorizontalFlow`, `useContentBasedMinimumBlockSize`, `canUseFlexItemForPercentageResolution`, `usedFlexItemOverridingLogicalHeightForPercentageResolution`, `mainAxisIsFlexItemInlineAxis`, `hasDefiniteCrossSizeForFlexItem` | called by B1's layout half (layout/algorithms/g5/b1/RenderBoxLayout.cpp); the fourth also by rendering/RenderReplaced.cpp |
| `setStaticPositionForPositionedLayout`, `alignmentForFlexItem`, `flexBasisForFlexItem` | called by B3's layout half (layout/algorithms/g5/b3/RenderBlockLayout.cpp) |
| `isMultiline`, `hasStretchedFlexItemWithAspectRatio` | called by rendering/RenderBlockFlow.cpp (`dirtyForLayoutFromPercentageHeightDescendant`, which only layout code calls) |
| `layoutBlock`, `computeIntrinsicLogicalWidths`, `computeIntrinsicLogicalWidthContributions` (RenderDeprecatedFlexibleBox) | virtual |
| `clearLineClamp` (RenderDeprecatedFlexibleBox) | called by its own `styleWillChange`, in the tree half |

The nine flex-container queries of the second to fourth rows are thin proxies to `FlexFormattingUtils` (layout code), so
they are layout operations although some only read style.

**Without a layout service.** A layout or paint operation without its service stops with a capability assertion
(`RELEASE_ASSERT_WITH_MESSAGE`), as in the earlier packages. Three operations can be reached by a tree that has no layout
engine, and answer truthfully in a context that never had a layout service (the B1 rule; not a new decision):

- `firstLineBaseline` and `lastLineBaseline` answer "no baseline". The baselines come from the flex lines the last
  layout formed; with no layout there is no line, and the original body gives the same answer before the first layout
  (it returns early when the number of items on the first or last line is zero).
- `RenderDeprecatedFlexibleBox::clearLineClamp` does nothing. A style change runs it to drop the sizes a line clamp gave
  the children and to mark them for layout; with no layout no child was ever sized, and every child still needs its
  first layout.

If the layout service was detached while the tree lives they stop instead (`wasDetached(Layout)`), as in B1 and B3. In
the integrated engine every renderer has both services from construction until `RenderObject::willBeDestroyed`, so
nothing changes there.

## The integration object

RenderFlexibleBox held a `LayoutIntegration::FlexLayout` member (`m_flexLayout { *this }`), the object that runs the flex
formatting context for the container. It keeps no state: its only field is a reference to the container. Holding it made
RenderFlexibleBox.h include LayoutIntegrationFlexLayout.h and FlexFormattingContext.h, and made constructing a flex
container call a constructor defined in layout/integration/, so a flex container could not be created without the layout
code.

The member is gone. The layout half builds the object for each of its four uses
(`flexLayoutFor(*this).layout(relayoutChildren)`, `.firstLineBaseline()`, `.lastLineBaseline()`,
`.setStaticPositionForPositionedLayout(flexItem)`), which are the four edited body lines. `FlexLayout` stays a friend of
RenderFlexibleBox; the header forward-declares it. The renderer loses one pointer-sized member. RenderGrid already works
this way: it befriends `LayoutIntegration::GridLayout` and holds none.

## The gap query

`RenderFlexibleBox::computeGap(GapType)` was a proxy to `FlexFormattingUtils::computeGap` for callers outside the flex
formatting context. Nothing in the engine calls it (the header named the inspector overlay as its user, which Margen
does not have): the formatting context and the layout half ask `FlexFormattingUtils` directly. Its argument type is an
enum nested in `FlexFormattingUtils`, which cannot be forward-declared, so the proxy alone made the tree header include
FlexFormattingUtils.h. The proxy, its `GapType` alias and its family operation are removed, and RenderFlexibleBox.h
forward-declares `FlexFormattingUtils` (a friend) instead. Every file that uses `FlexFormattingUtils` includes its
header itself or through FlexFormattingContext.h. Recorded in STUBS.md ("G5 F").

## Includes and symbols

RenderFlexibleBox.h drops FlexFormattingContext.h, FlexFormattingUtils.h and LayoutIntegrationFlexLayout.h. It keeps
BaselineAlignment.h, which it does not use: three flex layout files outside this package get it only through this header
(handoff below).

RenderFlexibleBox.cpp drops the 16 includes only the moved code used (BaselineAlignment.h, FlexFormattingContext.h,
FontBaseline.h, LayoutIntegrationFlexLayout.h, LayoutRepainter.h, LineClampUpdater.h, RenderBlockFlow.h, RenderLayer.h,
RenderLayoutState.h, RenderSVGRoot.h, RenderTable.h, RenderView.h, StylePrimitiveNumericTypes+Evaluation.h, `<limits>`,
wtf/MathExtras.h, wtf/SetForScope.h). RenderDeprecatedFlexibleBox.cpp drops 16 (FontCascade.h, InlineIteratorLineBox.h,
LayoutIntegrationLineLayout.h, LayoutRepainter.h, RenderBlockFlowInlines.h, RenderBoxModelObjectInlines.h,
RenderDescendantIterator.h, RenderIterator.h, RenderLayer.h, RenderLayoutState.h, RenderView.h,
StyleComputedStyle+InitialInlines.h, `<ranges>`, wtf/Scope.h, wtf/StdLibExtras.h, wtf/unicode/CharacterNames.h). Both add
their two stage headers and wtf/NeverDestroyed.h (the handle store). The halves keep the original files' include lists
plus the stage clients header.

Compiled on Depot (WebCore's compile command, `nm` of the objects): the external symbols each file defines, the symbols
it leaves undefined, and how many of those name layout code:

| | defined | undefined | FlexFormattingUtils:: | LayoutIntegration:: | RenderLayoutState | LayoutRepainter |
|---|---:|---:|---:|---:|---:|---:|
| RenderFlexibleBox.cpp before | 58 | 262 | 14 | 5 | 0 | 2 |
| RenderFlexibleBox.cpp after | 37 | 191 | 0 | 0 | 0 | 0 |
| RenderFlexibleBoxLayout.cpp | 40 | 90 | 14 | 5 | 0 | 2 |
| RenderFlexibleBoxPaint.cpp | 2 | 5 | 0 | 0 | 0 | 0 |
| RenderDeprecatedFlexibleBox.cpp before | 19 | 230 | 0 | 2 | 1 | 2 |
| RenderDeprecatedFlexibleBox.cpp after | 14 | 183 | 0 | 0 | 0 | 0 |
| RenderDeprecatedFlexibleBoxLayout.cpp | 12 | 72 | 0 | 2 | 1 | 2 |

The five `LayoutIntegration::` symbols of the flex container are `FlexLayout`'s constructor and its four operations; the
two of the old box model belong to the inline layout of a child, which its line clamp asks whether the last line ends
in an ellipsis. Both tree halves still name `PaintInfo` in 6
and 7 symbols: the paint members they inherit from RenderBlock and RenderBox, which their vtables list and which B1 and
B3 already made forwarders.

## Stage map and wiring

docs/cut/g5/f-stages.tsv replaces the six P0 baseline rows of F's files ("mixed") and adds the eight outputs listed in
docs/cut/g5/owned/f.txt: 10 rendertree, 2 boxlayout and 2 paint rows. The build insertions in docs/cut/g5/f-wiring.txt
are applied in this branch (this package owns Sources.txt, Headers.cmake and webkit/Source/Margen); the three new WebCore
sources are `@no-unify`. G's lines (#121) and I1's (#123) are next to F's; T is split at the same time and adds its own.

## What B3, B4 and G handed to F

- **`RenderBlock::paintChild`** (a direct definition in B3's paint half) is called by `paintChildren`, now in F's paint
  half: paint to paint. F was the last caller to split (STUBS.md "G5 B3", first row, updated).
- **RenderLayoutState.h** (boxlayout since B4) was included by both original files for their layout code. Only the two
  layout halves include it now.
- **BaselineAlignment.h** (boxlayout since B4) is still included by RenderFlexibleBox.h, for the three files named under
  "Handoffs".

## G5 gate tooling

`python3 scripts/g5-native-includes.py --self-test`: GREEN. `python3 scripts/g5-audit-isolation.py --self-test`: GREEN.
`ownership()` on this tree stops, as on main, at the 23 files other packages added after the inventory was made
(`unclassified rendering/layout files: layout/formattingContexts/inline/InlineFormattingContextAdapter.cpp, ...`), none
of them F's; `manifests()` passes (517 rendertree and 217 boxlayout entries). With those 23 classified temporarily (owner
p0, stage mixed), `ownership()` passes and gives F's 14 files the stages of f-stages.tsv.

Per-TU include scan, run on Depot with `scripts/margen-vendor --exec` against the configured tree, the 23 files
classified temporarily in the job's private copy only: `g5-native-includes.py --build /cache/htmlcss --configured
--report-only`, for package f and for all packages. margen-vendor does not send docs/ to Depot, so the job first unpacks
docs/ of the measured commit from the repository's object store. "After" is b430d62b, the second of this branch's two
code commits. "Before" is the base commit fa6b1e6f, measured in the same job: F's four original files, Sources.txt,
Headers.cmake, Margen/CMakeLists.txt and docs/ are put back as they are at fa6b1e6f, F's new files are deleted, and the
configured tree is regenerated (CMake re-runs) before the same scan runs again.

| | before (fa6b1e6f) | after (b430d62b) |
|---|---|---|
| F files scanned (the two paint files are not scanned) | 6 | 12 |
| mixed inventory inputs | 6 | 0 |
| forbidden file/header pairs | 80 (L 63, B 17) | 30 (B 27, L 3) |
| rendering/RenderFlexibleBox.cpp | 13 (L 5, B 8) | 6 (B 5, L 1) |
| rendering/RenderFlexibleBox.h | 4 (L 4) | 1 (L 1) |
| rendering/RenderDeprecatedFlexibleBox.cpp | 63 (L 54, B 9) | 5 (B 5) |
| layout/algorithms/g5/f/RenderFlexibleBoxLayout.cpp | - | 8 (B 8) |
| layout/algorithms/g5/f/RenderDeprecatedFlexibleBoxLayout.cpp | - | 9 (B 9) |
| rendering/stage/f/RenderFlexibleBoxStageClients.h | - | 1 (L 1) |
| RenderDeprecatedFlexibleBox.h, OrderIterator.{cpp,h}, the other three stage headers | 0 | 0 |
| all packages: files, pairs, mixed inputs | 775, 4375, 387 | 781, 4229, 381 |
| all packages by class | L 1786, B 2569, compose 18, P 2 | L 1630, B 2579, compose 18, P 2 |

- **RenderDeprecatedFlexibleBox.cpp** lost all 54 L pairs (the inline layout headers its line clamp reads, through
  LayoutIntegrationLineLayout.h, and RenderLayoutState.h) and 4 B pairs (PaintInfo.h, RegionContext.h,
  GraphicsLayerEnums.h, GlyphDisplayListCacheRemoval.h).
- **RenderFlexibleBox.cpp** lost 4 L pairs (FlexFormattingContext.h, FlexFormattingUtils.h,
  LayoutIntegrationFlexLayout.h, RenderLayoutState.h) and 3 B pairs (PaintInfo.h, RegionContext.h,
  GraphicsLayerEnums.h).
- **The remaining L pair** is BaselineAlignment.h, in RenderFlexibleBox.h and the two files that include it
  (RenderFlexibleBox.cpp, the stage clients header). The remaining 5 B pairs of each tree half are GraphicsContext.h with
  its state headers, ImageBufferFormat.h and PaintPhase.h, which RenderBlock.h and RenderBox.h reach.
- **The layout files** have only B pairs, all transitive: the moved bodies keep the original include lists (PaintInfo.h,
  RegionContext.h and GraphicsLayerEnums.h through RenderLayer.h and RenderView.h).
- **32 files of other packages lose 3 L pairs each** (96 pairs), because RenderFlexibleBox.h no longer reaches
  FlexFormattingContext.h, FlexFormattingUtils.h and LayoutIntegrationFlexLayout.h: A2 RenderElement.cpp; B3
  RenderBlock.cpp; B4 RenderBlockFlow.cpp; H RenderLayer.cpp; Q RenderLayerScrollableArea.cpp; E RenderReplaced.cpp; C1
  RenderButton.{cpp,h}, RenderFileUploadControl.cpp, RenderListBox.cpp, RenderMenuList.{cpp,h}, RenderSlider.{cpp,h}; C2
  RenderSearchField.{cpp,h}, RenderTextControl.{cpp,h}, RenderTextControlMultiLine.{cpp,h},
  RenderTextControlSingleLine.{cpp,h}; T AutoTableLayout.cpp, RenderTable.cpp, RenderTableCell.cpp,
  RenderTableSection.cpp; U RenderTreeBuilder.cpp and its Block, FirstLetter, FormControls, List and MultiColumn files.
- Across all packages the pairs fall by 146: F's own 50 and those 96. L falls by 156; B rises by 10 (the 17 transitive
  pairs of the two new layout files, less the 7 the tree halves lost).

`scripts/g5-gate.sh --report-only` is not run here: after the two self-tests above it runs the isolation audit, which
builds rendertree and boxlayout with Cargo and so compiles their WebKit C++ locally, and the link gate (seam counts and
plain bytes), which needs a complete parity build of the engine. This package may run neither, so no seam or byte
numbers are claimed; the object check below is the link-level evidence.

## Handoffs

| Owner | What |
|---|---|
| L1, L3 (flex formatting context and its integration) | layout/formattingContexts/flex/FlexFormattingContext.cpp, FlexFormattingUtils.cpp and layout/integration/flex/LayoutIntegrationFlexLayout.cpp use `BaselineAlignment` and get its header only through RenderFlexibleBox.h. Each needs `#include "BaselineAlignment.h"`; then RenderFlexibleBox.h drops its last layout include, and the tree half, the stage clients header and every rendertree file that includes RenderFlexibleBox.h lose their last flex L pair. Checked: with the include removed from RenderFlexibleBox.h, the whole-engine syntax check fails in exactly those three files. They are outside this package's paths. |
| boxlayout crate (layout attachment, G5-design S2/S3) | The flex container still stores what its layout produces (the flex item list, the items per first and last line, the margin-trim sets, the phase flags), and the flex formatting context reaches it as a friend (STUBS.md "G5 F"). |
| R (final manifests) | The two new files of layout/algorithms/g5/f/ belong in docs/cut/G5-native-boxlayout.sources. OrderIterator.{cpp,h}, RenderFlexibleBox.{cpp,h} and RenderDeprecatedFlexibleBox.{cpp,h} are already listed as rendertree, which is now right. |
| C1, C2 (form and text controls) | RenderButton, RenderMenuList, RenderSlider, RenderSearchField and the text controls inherit a split RenderFlexibleBox and call its forwarders (`RenderFlexibleBox::layout`, `computeIntrinsicLogicalWidths`); unchanged signatures, nothing to do. |
| T (split at the same time) | It adds lines next to F's and G's in Sources.txt, Headers.cmake, Margen/CMakeLists.txt, STUBS.md and the plans; the hub keeps all of them. |
| P0 (plumbing) | margen_g5_plumbing has no F check yet (STUBS.md "G5 F"). |
| G5 inventory owner | docs/cut/G5-ownership.tsv and p0-stages.tsv lack the 23 files named in B4's results (unchanged). |

## Verification

All at b430d62b (the two code commits rebased onto fa6b1e6f, which has I1, #123), run again after that rebase.

- Multiset comparison of non-blank lines, original file against the files it was split into.
  RenderDeprecatedFlexibleBox.cpp: one line differs, the definition line of `layoutBlock`, whose forwarder names its
  second parameter. RenderFlexibleBox.cpp: seven lines differ: the same `layoutBlock` line, the four `m_flexLayout`
  lines and the two lines of the removed `computeGap`. The only other edits are the renamed definition lines and the
  include lists.
- Object check on Depot (`margen-vendor --exec`: the two tree halves, the two layout halves, the paint half and
  LayoutIntegrationFlexLayout.cpp compiled to objects with WebCore's compile command, then `nm`). The tree objects
  reference no symbol defined in the layout objects, the paint object or LayoutIntegrationFlexLayout.cpp; before the
  split RenderFlexibleBox.cpp referenced five symbols of the last. The layout objects reference nothing in the paint
  object and the paint object nothing in the layout objects. The layout objects reference the tree, the allowed direction:
  RenderFlexibleBoxLayout.cpp 3 symbols (`flexItemContentLogicalHeight`, `cacheFlexItemContentLogicalHeightIfAllowed` and
  the forwarder `canUseFlexItemForPercentageResolution`), RenderDeprecatedFlexibleBoxLayout.cpp 1 (the forwarder
  `computeIntrinsicLogicalWidths`). RenderFlexibleBoxLayout.cpp and LayoutIntegrationFlexLayout.cpp reference each other
  (5 symbols and 1, `updateFlexContainerLogicalHeight`): layout to layout.
- `scripts/margen-vendor --syntax-check` of RenderFlexibleBox.cpp, RenderDeprecatedFlexibleBox.cpp, OrderIterator.cpp,
  RenderFlexibleBoxLayout.cpp, RenderDeprecatedFlexibleBoxLayout.cpp, RenderFlexibleBoxPaint.cpp and
  RenderFlexibleBoxStageRegistration.cpp: all OK; again with `-Werror=undefined-inline -Werror=undefined-internal
  -Werror=missing-declarations -Werror=unused-function -UNDEBUG -DASSERT_ENABLED=1`: all OK.
- Whole-engine syntax check (`scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore
  webkit/Source/Margen`): checked 3192 (main's 3189 and the three new WebCore sources), failed 0, with the same 7 baseline
  files that already fail at fa6b1e6f (SnapshotSerialize, InsertListCommand, FrameDestructionObserver, LocalFrame,
  MarkedText, RenderLayerFilters, RenderView); no bundle's member list changed. This is also the check that nothing
  relied on the three headers RenderFlexibleBox.h dropped or on `computeGap`. The sweep does not select
  RenderFlexibleBoxStageRegistration.cpp (it is compiled by the Margen tools from outside their directory); the per-file
  check above covers it.
- `margen-build` of all 24 crates: every crate build=OK test=OK (490 tests passed in all, as on main). No crate compiles
  a file this package changed.
- Not run here: the six Margen targets, check-quick and check-full, and the plumbing binaries. They need the
  whole-engine build, which this package may not run.
