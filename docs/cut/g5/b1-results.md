# G5 B1 — RenderBox sizing, geometry and paint

Author: Claude Sonnet 5.5 (Claude Code). Branch g5-b1, based on origin/rust-workspace fbe94037 (G5 A2, #53 merged);
origin/rust-workspace e0e4d8d2 (symbol-closure change only) and later 2dfa736c (G2 Z, G2 L, G3 Z) merged (merges, never rebased).

## What changed

RenderBox keeps the stored box geometry (border box, margins, overflow, overriding sizes, grid-area sizes, trimmed
margins), the flag and style queries, the pure geometry and coordinate-mapping operations (`mapLocalToContainer`,
`computeVisibleRectsInContainer`, `flipForWritingMode`, `applyVisualEffectOverflow`, the propagation rects), scrolling
queries, hit testing, `styleWillChange/styleDidChange/updateFromStyle`, `willBeDestroyed`. What it executed inline is split
into two typed families (`rendering/stage/b1/RenderBoxStageClients.h`); the original bodies moved unchanged and are
reached only through the families (virtual and lower-called entries) or are defined in the stage translation units under
their own names (everything only layout or paint code calls). Public signatures are unchanged.

| Family | Stage / file | Operations |
| --- | --- | --- |
| RenderBoxLayoutClient | boxlayout, `layout/algorithms/g5/b1/RenderBoxLayout.cpp` | `layout`, `updateLogicalWidth`, `computeLogicalHeight`, `availableLogicalHeight`, `positionForPoint`, `addOverflowFromInFlowChildren`, `shouldResetLogicalHeightBeforeLayout`, `computeIntrinsicLogicalWidthContributions`, `offsetFromLogicalTopOfFirstPage`; float lists (`removeFloatingOrOutOfFlowChildFromBlockLists`, `updateFloatPainterAfterSelfPaintingLayerChange`); `outOfFlowContainingInlineSize`; `hasStretchedLogicalHeight`; the layout half of the style notifications (`flexItemWillBeRemoved`, `removePercentHeightDescendant`, `clearPercentHeightDescendantsAfterWritingModeChange`, `updateShapeOutsideInfoAfterStyleChange`, `updateGridPositionAfterStyleChange`) |
| RenderBoxPaintClient | paint, `paint/g5/b1/RenderBoxPaint.cpp` | `paintBoxDecorations`, `paintMask`, `paintClippingMask`, `imageChanged`, `backgroundIsKnownToBeOpaqueInRect`, `foregroundIsKnownToBeOpaqueInRect`, `computeBackgroundIsKnownToBeObscured`; `hitTestReferenceClipContent` (SVG clip resource); the compositor notifications of the root and body boxes (`rootLayerConfigurationChanged`, `rootOrBodyStyleChanged`) |

Counts: of the 279 member definitions of RenderBox.cpp (5028 lines), 108 definitions (2487 lines) moved to boxlayout (sizing,
margins, percentage heights, stretch and aspect-ratio rules, positioned layout, preferred widths, overflow propagation,
floats, shape-outside, pagination predicates) plus four inlines from RenderBoxInlines.h (`tryLayoutDoingOutOfFlowMovementOnly`,
`stretchesToViewport`, `hasStretchedLogicalHeight/Width`, now declared non-inline in RenderBox.h); 22 definitions (546 lines)
moved to paint (box decorations, masks, contents clips, control parts, bleed avoidance, opacity queries, image-change
repaints). RenderBox.cpp went from 5747 to 2535 lines. 18 typed layout and 11 typed paint operations (29; `maskClipRect` joined in the PR #60 fix round), 5 new outputs
(`owned/b1.txt`), 3 owned files edited, no file of another owner edited. Callers of the moved members in other owners' files are
handed off (40 files of 16 owner packages, table under "Handoffs to other owners"); the exact added gate edges are listed in the
appendix at the end of this file. The registrar (`RenderBoxStageRegistration.cpp`) is compiled
directly into the Margen tools; no Engine.cpp change.

The typed handles are shared by the renderers of a services context (`RenderBoxStageBundle`, one per `RenderStageServices`,
held in RenderBox.cpp): a request resolves the renderer's services, then the bundle (the last-used one is remembered), then asks
the handle, which yields no client once its service was detached, shut down or replaced. A renderer bound to another context
resolves that context's bundle on its next request. RenderBox keeps its size (`SameSizeAsRenderBox` unchanged), no renderer
allocates anything on its first operation, `~RenderBox` is `= default`.

Missing capabilities: a required layout or paint operation without its service stops with a capability assertion (as in A1 and
A2). Entries with a truthful answer without a service give it, each with a stated reason:

- no layout service (no layout state exists): the layout half of the style notifications (no percent-height
  map, grid placement or shape-outside information to update), `shouldInvalidateContentWidths` (nothing is stretched);
  `removeFloatingOrOutOfFlowChildFromBlockLists` and `updateFloatPainterAfterSelfPaintingLayerChange` (no float lists) only in a
  context that never had a layout service. If the layout service was detached while the tree lives
  (`RenderStageServices::wasDetached(Layout)`, P0b 501487f0) the containing blocks' lists may still hold the renderer and nothing
  can maintain them, as the original code always removed it: that case stops with a capability assertion (fix L3). A renderer that
  left its context at shutdown cannot be told from one that never had one; that happens only while the tree is destroyed;
- no paint service: the compositor notifications of the root and body boxes (no compositor), `imageChanged` (no painted output to
  invalidate), `hitTestClipPath` for a clip-path reference (the SVG resource geometry belongs to the paint stage, so the
  reference does not clip, as for a reference to a missing element).

## G5 B1 deviations

- Paths: none of the 3 B1 files is in `G2-R-moves.tsv`; G3's RendererHandle, DocumentLayoutQueries and ElementRendererFactory
  are untouched (RenderBox has no member the G3 interfaces replaced).
- The brief names "preferred widths and position computations to boxlayout, background/replaced/decorations to paint".
  RenderBox has no replaced-element code (RenderReplaced is E's); backgrounds, borders, masks, clips, control parts and
  image-change repaints are in the paint TU.
- Kept low on purpose (pure geometry, style facts or stored state, no layout or paint execution): `adjust*ForBoxSizing`,
  `overflowClipRect`/`clipRect`, `applyVisualEffectOverflow`, `addLayoutOverflow`/`addVisualOverflow`/`clampToAllowedLayoutOverflow`,
  the overriding-size and grid-area maps, `lineHeight`, `preferredAspectRatio*`, `scroll*`/autoscroll,
  `repaintDuringLayoutIfMoved` (it only requests invalidation), `usesCompositedScrolling` (a RenderLayer flag query, H's).
  The legacy `RenderLayoutState` reads of the coordinate-mapping functions (`layoutDelta`, paint-offset cache) stay: the
  class is B4's and V recorded the same dependency.
- Hit testing: `nodeAtPoint`, `hitTestVisualOverflow`, `hitTestBorderRadius` stay low (published geometry); only the SVG clip
  resource evaluation goes through the paint client (D owns the rest of hit testing).
- The lower `containingBlockLogicalWidthForContent` stays (virtual, hot, used by `marginBoxRect`); only its out-of-flow
  branch (`PositionedLayoutConstraints`) is dispatched.
- `RenderBox.h` no longer includes `PaintPhase.h`: the default of `overflowClipRect`'s phase is spelled `PaintPhase { }`
  (forward-declared fixed-underlying-type enum), pinned to `PaintPhase::BlockBackground` by a `static_assert` in the paint TU.
  The headers A2 handed the include to (RenderTable.h, the SVG model headers) keep their own include and default.
- Unchanged by decision: `RenderBox.h` still includes `ShapeOutsideInfo.h` (not a forbidden header for the gate; L1 owns it).

## P0b commits

- 7b0ff5f3 "P0b: B1 wiring": Sources.txt (layout RenderBoxLayout.cpp, paint RenderBoxPaint.cpp, both @no-unify),
  Headers.cmake (two rendering/stage/b1 headers), Margen/CMakeLists.txt (direct registrar). Exact lines in b1-wiring.txt.
  No interface-header (P0) change.
- 501487f0 "P0b: RenderStageServices::wasDetached(kind)" (fix round, L3): RenderStageServices.h/.cpp only, one query
  (`serviceDetached` already existed as private state). Reconcile with A1/A2/V's own users of the base services.

## Handoffs to other owners

No file of another owner was edited, apart from docs/cut/G5-ownership.tsv and docs/cut/g5/p0-stages.tsv (commit
69b07643 "G5 ownership: classify files landed by G3 Z", 7 rows: RenderEditingNotifications.{h,cpp} rendertree, the
rendering/editing headers EditingLayout.h, EditingStyle.{h,cpp}, MarkupVisualAppearance.h, TextControlEditing.h paint; G3 owns
them; the per-package scan rejected the inventory without them. The lead may re-label them).

Callers of the moved members in other owners' files (a static reference into the boxlayout/paint TU; each owner
classifies its caller or calls the family):

| Package | Files | Members called (examples) |
| --- | ---: | --- |
| L3 | 5 | `shapeOutsideInfo`, `isUnsplittableForPagination`, `updateLogicalHeight` |
| C1 | 4 | `constrainIntrinsicLogicalWidthsByMinMax` |
| T | 4 | `addOverflowFromContainedBox`, `pushContentsClip`/`popContentsClip`, `paintMaskImages`, `computePercentageLogicalHeight`, `updateLogicalHeight` |
| E | 4 | `computeIntrinsicKeywordLogicalWidths`, `hasAutoHeightOrContainingBlockWithAutoHeight`, `computeMinMaxLogicalWidthFromAspectRatio`, `clipToContentBoxShape`, `fillAvailableMeasure` |
| G | 4 | `computeContentLogicalHeight`, `resetLogicalHeightBeforeLayoutIfNeeded`, `updateLogicalHeight`, `hasStretchedLogicalHeight`, `constrain*ByMinMax` |
| B3 | 3 | `shouldComputeLogicalHeightFromAspectRatio`, `shapeOutsideInfo`, `sizesLogicalWidthToFitContent`, `tryLayoutDoingOutOfFlowMovementOnly`, `containingBlockRangeForPositioned` |
| L1, F, C2, M, U, S1A, S2A | 2, 2, 2, 2, 2, 1, 1 | `updateLogicalHeight`, `computePercentageLogicalHeight`, `computeLogicalWidthUsing`, `computeInlineDirectionMargins`, `computeBlockDirectionMargins`, `constrainIntrinsicLogicalWidthsByMinMax`, `removeFloatingAndInvalidateForLayout`, `pushContentsClip` |
| B4 | 2 | `avoidsFloats`, `shrinkToAvoidFloats`, `computeAndSetBlockDirectionMargins`, `addOverflowFromFloatBox`, `isUnsplittableForPagination` |
| H | 1 | `maskClipRect`, `updateFloatPainterAfterSelfPaintingLayerChange` (both are forwarding entries in RenderBox.cpp; no edge into a stage) |
| B2 | 1 | `shouldComputeLogicalHeightFromAspectRatio`, `stretchesToViewport`, `hasAutoHeightOrContainingBlockWithAutoHeight` |

(Counted by a name search over the files of each package in G5-ownership.tsv: an upper bound, it does not tell overloads of other classes apart.
Callers of the virtual entries are not listed: they dispatch.)

Two of them are in files whose stage is rendertree by their packages' plans:

| Caller | Owner | What the owner must keep or confirm |
| --- | --- | --- |
| RenderLayer.cpp: `updateFloatPainterAfterSelfPaintingLayerChange`, `maskClipRect` | H | both keep forwarding entries with unchanged signatures in RenderBox.cpp: the first dispatches to the layout client, the second (`localBoundingBox` asks for it, as part of the layer's own geometry for bounds, overlap and repaint; it is not paint code and does not move with H's painting) dispatches to `RenderBoxPaintClient::maskClipRect` (fix M1, dd753dbd; the PR text of the first version wrongly said H calls it from its paint code). RenderLayer.cpp is unchanged and needs no replacement: no seam edge starts or ends at `maskClipRect` any more |
| RenderBoxModelObject.cpp: `shouldComputeLogicalHeightFromAspectRatio`, `stretchesToViewport`, `hasAutoHeightOrContainingBlockWithAutoHeight` | B2 | boxlayout-stage definitions (RenderBoxLayout.cpp); B2 either classifies the calling function into boxlayout or adds a typed operation (separate P0b) |

## Verification

Merged tree (origin/rust-workspace e0e4d8d2 merged; head as in the PR); logs `build/b1-*.log`.

- Build: the six Margen targets plus the g1/g3_an/g4_p*/g5 plumbing binaries build clean (`RenderBox.h` changed, so the whole
  of WebCore rebuilt: 158 steps, zero errors; the last build is the committed tree).
  `scripts/syntax-check.sh` with assertions forced on (`-UNDEBUG -DASSERT_ENABLED=1`) passes for RenderBox.cpp and both stage TUs
  (also with `-DENABLE_TREE_DEBUGGING=1`; it found an assertion-only helper, `canHaveBoxInfoInFragment`, that moved code uses in ASSERTs: now defined in the boxlayout TU too).
- check-quick GREEN: 480 golden, 484 current, 0 lost, 4 newly passing; F01-F29 PASS (29 of 29); every plumbing binary passes,
  including the extended g5 check. Wall 222 s (load 9 -> 13).
- check-full GREEN: 14876 golden, 14982 current, 0 lost, 106 newly passing; F01-F29 PASS. Wall 180 s (load 13 -> 12). Reftest manifest
  deleted before each run. Golden lists, harness and tolerances untouched. (Run on the sources of 538380e6; the head adds documents,
  an assertion-only helper and an include reorder, and the margen_render built from the head is byte-identical to the one measured.)
- Rendered PNG hashes (fnv1a) of the baseline binary and the B1 binary are identical for the three timing fixtures.
- Plumbing (`checkRenderBoxStages` in margen_g5_plumbing): integrated counters and real geometry (width and height from the moved
  computations, containing-block width of an out-of-flow box, shape-outside information created and removed by style changes, the
  paint family's decorations and opacity queries with real answers, a clip-path reference hit test at two points, the stretch query of
  an aspect-ratio flex item, the float painter update); fake families on an explicit context whose answers the real implementations
  never produce (dispatch, revocation on detach, each lifecycle hook once per renderer, rebind to the integrated families without a
  stale handle). Shown to fail on three uncommitted breaks (build/b1-breaks.log):
  `RenderBox::updateLogicalWidth` bypassing its client fails `layoutAfter.logicalWidth > layoutBefore.logicalWidth`;
  `backgroundIsKnownToBeOpaqueInRect` bypassing its client fails `opacityQueries == opacityBefore + 3`; a services lookup that ignores
  the renderer's binding aborts with the capability assertion (exit 134).
- Object check (nm, `build/b1-edgecheck.txt`): compiled alone, the lower RenderBox.cpp has 239 undefined symbols and none of
  them is defined in the boxlayout or paint objects (the first version had two: `addMarginBoxOverflow`, called by
  `addOverflowWithRendererOffset`, which the mechanical split had left behind because its comment names `RenderBox::location()`, and
  `hasStretchedLogicalHeight`, called by `shouldInvalidateContentWidths`; both fixed). The boxlayout TU references nothing in the paint TU.
- `scripts/g5-gate.sh --report-only` (before: baseline objects at fbe94037; after: committed tree; the same numbers with the
  symbol-closure.py of fbe94037 and of the merged e0e4d8d2, so that script change does not confound):

  | | before | after |
  | --- | --- | --- |
  | rendertree plain bytes | 12,821,068 | 12,759,615 |
  | rendertree init-aware seams | 796 (B 286, L 445, compose 63, P 2) | 1063 (B 315, L 683, compose 63, P 2) |
  | boxlayout plain bytes | 6,581,878 | 6,575,183 |
  | boxlayout init-aware seams | 182 (B 170, compose 10, P 2) | 187 (B 175, compose 10, P 2) |
  | B1-only per-TU scan | 3 files, 89 pairs (B 30, L 59), 3 mixed | 6 files, 28 pairs (B 28), 0 mixed |
  | all packages, per-TU | 746 files, 5313 pairs | 749 files, 5110 pairs |
  | seam edges whose source is a RenderBox member (rendertree closure) | 35 (B 10, L 25) | 7 (B 5, L 2) |

  Exit 0 both times, "RED (measured unfinished cuts)". Cargo is not on the container's PATH, so no native Cargo build, test or
  isolation result is claimed.
- Seam edges: rendertree removed 51, added 318 (L 277, B 41); boxlayout added 5 (B), removed 0. The increase is the mechanism A2
  described: the sources of the added edges are other owners' classes that still sit in the rendertree closure and call the
  algorithms B1 moved (RenderReplaced and RenderImage (E) 87, RenderBlock and RenderBlockFlow (B3, B4) 67, RenderGrid and the grid
  helpers (G) 35, RenderTable and RenderTableCell (T) 29, RenderDeprecatedFlexibleBox (F) 11, RenderBoxModelObject (B2) 5, lambdas and
  templates of those classes 32); their targets are `RenderBox::perpendicularContainingBlockLogicalHeight`,
  `computeSizingKeywordLogicalWidthUsing`, `avoidsFloats`, `updateLogicalHeight`, `containingBlockLogicalHeightForContent`,
  `computeContentLogicalHeight`, `computePercentageLogicalHeight` (and `PositionedLayoutConstraints`, now reached from the moved bodies), previously
  definitions inside rendertree's RenderBox.cpp, now in boxlayout. They become stage-internal as the owners move their
  algorithm bodies; nothing in B1 reaches back. Of the 7 remaining edges that start at a RenderBox member, 6 end at weak copies of
  RenderBoxInlines.h inlines (`isSkippedContentRoot`, `flippedContentBoxRect`, `marginBoxRect`, `contentBoxRect`) and a WTF vector
  instance that the closure tool resolves to a copy in an upper object (the lower object defines its own copies: nm check above).
- G1 layer includes: 248 lower-layer objects, 0 violations. G2: 10 boundary pairs into 7 headers (unchanged, reported for G2; none of
  B1's files).

### Final verification on the head merged with origin/rust-workspace 2dfa736c (G2 Z, G2 L, G3 Z)

The branch contains origin/rust-workspace 2dfa736c (merge 25d111ab; merged, never rebased; both sides kept, no conflict in
g5_plumbing.cpp/g1_plumbing.cpp). Logs `build/b1-build6.log`, `b1-build7.log`, `b1-quick-r4.log`, `b1-quick-r5.log`, `b1-full-r4.log`,
`after-gate-r2.log`.

- Build: the six Margen targets plus every g1, g3_an, g4_p1/p2/p3/p4/p6/p9/p11 and g5 plumbing binary rebuilt on the merged
  tree (build6 521 steps in 1843 s, build7 90 steps in 99 s), no FAILED step.
- check-quick GREEN (exit 0, `build/b1-quick-r5.log`): 480 golden, 484 current, 0 lost, 4 newly passing; F01-F29 PASS (29 of 29);
  every plumbing binary passes (g1, g3-an, G4 P1/P2/P3/P4/P6/P9/P11, G5); G1 includes 265 lower-layer objects, 0 violations; G2 link
  gate GREEN (css and resload zero-strict), G2 includes 0/425, `ISOLATION OK (cssparse)`. Wall 1980 s (the G2 isolation step compiles
  cssparse under a machine load of 15 to 19). The first run on this tree (`b1-quick-r4.log`) stopped in the isolation step with
  `could not compile margen-build`: `scripts/check-isolation.sh` uses the fixed paths `/tmp/margen-isolation-src` and
  `/tmp/margen-isolation-target`, which other worktrees' gate runs were using at the same time. The same isolation build with
  private paths passes (`build/b1-iso.log`: 5 unit tests and the doc test), and the repeat of check-quick passed unchanged. The
  script is the lead's; the fix other worktrees carry locally (per-worktree paths) is the remedy.
- check-full GREEN (`build/b1-full-r4.log`): 14876 golden, 14982 current, 0 lost, 106 newly passing; F01-F29 PASS; golden
  lists, harness and tolerances untouched; reftest manifest deleted before each run.
- `scripts/g5-gate.sh --report-only` after the merge (before is the baseline at fbe94037 as above; exit 0 both times, "RED (measured
  unfinished cuts)"):

  | | before (fbe94037) | after (merged head) |
  | --- | --- | --- |
  | rendertree plain bytes | 12,821,068 | 12,692,112 |
  | rendertree init-aware seams | 796 (B 286, L 445, compose 63, P 2) | 1061 (B 327, L 675, compose 58, P 1) |
  | boxlayout plain bytes | 6,581,878 | 6,474,531 |
  | boxlayout init-aware seams | 182 (B 170, compose 10, P 2) | 187 (B 176, compose 10, P 1) |
  | B1 per-TU scan | 3 files, 89 pairs, 3 mixed | 6 files, 28 pairs, 0 mixed |
  | all packages, per-TU | 746 files, 5313 pairs, 465 mixed inputs | 749 files, 5106 pairs, 462 mixed inputs |

  The rendertree and boxlayout seam counts include the effect of the other packages that merged in between (G2/G3 moves, other
  owners' callers of the moved algorithms, as described above); the B1 rows are B1's own.

## Source and include ownership

All 3 original files and 5 new outputs are in b1-stages.tsv (8 rows, one stage each; mixed 3 -> 0, hidden C++ inputs 0). The
per-TU scan counts the rendertree and boxlayout files only (the paint output is upper stage):

| File | pairs | Through |
| --- | ---: | --- |
| rendering/RenderBox.cpp | 10 (B) | LocalFrameViewBase.h 6, RenderLayerInlines.h 3, ContainerNodeInlines.h 1 |
| layout/algorithms/g5/b1/RenderBoxLayout.cpp | 11 (B) | RenderBlockFlowInlines.h 7, RenderLayerInlines.h 3, ContainerNodeInlines.h 1 |
| rendering/RenderBoxInlines.h | 7 (B) | LocalFrameViewBase.h and RenderBlock.h (GraphicsContext*, ImageBufferFormat, NativeImage, SkiaGPUTypes, PaintPhase) |
| rendering/RenderBox.h, stage/b1 RenderBoxStageClients.h, RenderBoxStageState.h | 0 | |

Before, the three original files had 89 pairs (B 30, L 59); RenderBox.cpp alone had 21 L pairs through RenderBlockFlowInlines.h,
RenderFlexibleBox.h and the layout namespace, 16 B through the SVG clipper headers and PaintInfo.h.

Direct fixes: RenderBox.h dropped PaintPhase.h; RenderBox.cpp no longer includes BackgroundPainter.h, BorderPainter.h,
GraphicsContext.h, PaintInfo.h, RenderLayerCompositor.h, the legacy and modern SVG clipper headers, RenderFlexibleBox.h,
RenderGrid.h, RenderBlockFlowInlines.h, RenderDeprecatedFlexibleBox.h, RenderImage.h, FloatingObjects.h, CSSFilter.h, RenderTheme.h, the inline-iterator headers,
LayoutIntegrationLineLayout.h, PositionedLayoutConstraints.h; the stage headers carry no forbidden include.

Surviving foreign edges (each reached through a foreign header, each with one owner; no allowlist, no gate change):

| Edge | Owner | Remedy |
| --- | --- | --- |
| RenderBox.cpp B (6), RenderBoxInlines.h B (7): LocalFrameViewBase.h -> FrameView/ScrollView/Scrollbar chain (GraphicsContext*, ImageBufferFormat, SkiaGPUTypes, PaintPhase.h) | V (class), G6 (scrollbar and graphics bridge) | the frame-view header drops its drawing types; B1 needs it for `view().frameView()` and `topLeftLocation()` |
| RenderBox.cpp B (3), RenderBoxLayout.cpp B (3): RenderLayerInlines.h -> GraphicsLayerEnums.h, PaintInfo.h, RegionContext.h | H | RenderLayer's header keeps no backing or paint types |
| RenderBox.cpp B (1), RenderBoxLayout.cpp B (1): ContainerNodeInlines.h -> Document.h -> DocumentHost -> DragImage -> NativeImage.h | G6 (image bridge), as in A1 and A2 | |
| RenderBoxLayout.cpp B (7): RenderBlockFlowInlines.h -> GraphicsContext*, ImageBufferFormat, GlyphDisplayListCacheRemoval.h, PaintPhase.h | B4 | the block-flow inline header carries painting types |
| RenderBox.cpp: `RenderLayoutState.h` (the legacy layout-state stack, `layoutDelta`/paint-offset cache read by the coordinate-mapping functions); not flagged by the scan | B4 | as in V's results |

## Audits (S2/S3/S10)

Constructors, destructor and state members: both constructors are unchanged; `~RenderBox` is `= default` and
`willBeDestroyed` unchanged (it reads view and interaction facts only); no member of RenderBox names a layout, paint or
compositor object (`m_overflow` is a lower value class; `ShapeOutsideInfo` is owned by a map defined in the boxlayout TU, as
before weakly keyed, so its destructor and initializer are boxlayout's). Static singletons: the override-size maps stay low
(keyed values are lower types); the typed bundle registry is a `NeverDestroyed` in RenderBox.cpp holding handles only; the
shape-outside map and the counters moved to their stage TUs. No upper registrar is referenced from a lower TU.

Virtual entries defined in RenderBox: forwarded through the layout client: `layout`, `updateLogicalWidth`,
`computeLogicalHeight`, `availableLogicalHeight`, `positionForPoint`, `addOverflowFromInFlowChildren`,
`shouldResetLogicalHeightBeforeLayout`, `computeIntrinsicLogicalWidthContributions`, `offsetFromLogicalTopOfFirstPage`;
through the paint client: `paintBoxDecorations`, `paintMask`, `paintClippingMask`, `imageChanged`,
`backgroundIsKnownToBeOpaqueInRect`, `foregroundIsKnownToBeOpaqueInRect`, `computeBackgroundIsKnownToBeObscured`. Kept low
(geometry, flags, style, scrolling or state): `referenceBoxRect`, the margin and offset accessors, `isSelfCollapsingBlock`,
`collapsedMargin*`, `allowedLayoutOverflow`, `scroll*`, `setScroll*`, `verticalScrollbarWidth`, `horizontalScrollbarHeight`,
`logicalScroll`, `canBeProgramaticallyScrolled`, `autoscroll`, `panScroll`, `min/maxContentLogicalWidthContribution`,
`intrinsicSize`, `adjust*ForBoxSizing`, `hasIntrinsicAspectRatio`, `preferredAspectRatio*`, `shouldInvalidateContentWidths`
(one dispatched query), `hasRelative*`, `overflowClipRect*`, `hasControlClip`, `controlClipRect`, `paintObject`,
`adjustBorderBoxRectForPainting`, `nodeAtPoint`, `boundingRects`, `absoluteQuads`, `offsetFromContainer`, `offsetLeft/Top`,
`outlineBoundsForRepaint`, `repaintRectInLocalCoordinates`, `objectBoundingBox`, `localRectsForRepaint`,
`computeVisibleRectsInContainer`, `repaintOverhangingFloats` (empty), `applyCachedClipAndScrollPosition`,
`containingBlockLogicalWidthForContent` (one dispatched branch), `needsLayoutAfterFragmentRangeChange`,
`markForPaginationRelayoutIfNeeded`, `first/lastLineBaseline`, `applyTransform`, `requiresLayer`, the style hooks,
`mapLocalToContainer`, `pushMappingToContainer`, `mapAbsoluteToLocalPoint`, `overflowChangesMayAffectLayout`,
`isScrollableOrRubberbandableBox`, `frameRectForStickyPositioning`.

RenderBoxInlines.h (every inline): stay low, with their values read from the stored geometry, style or flags:
`marginBoxLogicalHeight`, `computedCSSContentBoxRect`, `contentBox*`, `paddingBox*`, `logical*` and `setLogical*`,
`scrollbarLogical*`, `scrollsOverflow*`, `isScrollContainer*`, `hasHorizontalOverflow`, `hasVerticalOverflow`, `hasScrollableOverflow*`,
`intrinsicLogicalHeight`, `flippedContentBoxRect`, `scrollable*OverflowRect`, `paddingBoxRectIncludingScrollbar`, `contentBoxRect`,
`marginBoxRect`, `explicitIntrinsicInnerLogical*`, `isColumnSpanner`, `shouldTrimChildMargin`, `markShapeOutsideDependentsForLayout`
(calls the forwarded float entry), `isSkippedContentRoot` (style containment), `backgroundIsKnownToBeObscured` (state plus one
virtual call, forwarded), `blockSizeFromAspectRatio` and `resolveHeightForRatio` (arithmetic), `topLeftLocation*` (a frame view
flag through LocalFrameViewBase, V's). Moved to boxlayout: `tryLayoutDoingOutOfFlowMovementOnly`, `stretchesToViewport`,
`hasStretchedLogicalHeight`, `hasStretchedLogicalWidth`.

Compositor and backing uses: before, `view().compositor()` in `styleWillChange` and `styleDidChange` (root and body), and
`isComposited()`/`layer()->contentChanged()`/`hasCompositedMask()` in `imageChanged`; now the first two are paint-client
operations and the others live in the paint TU. What remains in the lower file is `layer()->usesCompositedScrolling()` (a
RenderLayer flag query, H's) and `layer()->scrollableArea()` calls (scrolling state, Q). The lower file includes no compositor,
backing, GraphicsContext or PaintInfo header; the lower object has no undefined reference to a symbol defined in the
boxlayout or paint objects (nm check below).

## Performance

Method: as in A2. Baseline = the binary of the first build of this worktree (origin/rust-workspace fbe94037, same configuration),
B1 = the committed head. Each iteration runs every binary once in a shuffled order (interleaved) as a child process; "A/A" is a
byte-identical copy of the baseline binary and shows the noise of the method; "no dispatch" is a throwaway build in which the eight
forwarding entries of the layout family call their `...Implementation` directly (same code placement, no client lookup: it isolates
what the dispatch costs). CPU time = user+sys of the child; wall agrees within 0.3 points. Fixtures are in ~/b1-perf on the build
container: `layout.html` (366 KB: blocks with inline text, floats, flex, tables), `layout2.html` (generated, 375 KB: 14 trees of
nested boxes with percentage and min/max sizes, auto margins, vertical writing, floats, positioned and inline-block boxes, about 5k
boxes) and `paint2.html` (A2's paint fixture). The machine is shared (12 cores) and was loaded throughout (1-minute load at the start ->
end of each run is given): medians move by several points with it, so the paired median of the per-iteration ratios, the 10th percentile
and the minimum are given as well.

How often the new dispatch runs (counters printed at the end of a render; a temporary local patch, not committed): `layout.html`
23.5k dispatches (width 6770, height 9630, available height 4504, overflow 2605), `layout2.html` 37.8k (width 17456, height 16749,
available height 1659, overflow 1963), `paint2.html` 2.7k (550 + 550 + 5 layout, 547 decorations, 1092 opacity queries, 4 compositor). That is below 0.3 % of a render at
about 25 ns each, and the no-dispatch rows below confirm it.

| fixture | run | load | A/A | B1 median / paired / p10 | no dispatch median / paired / p10 |
| --- | --- | --- | --- | --- | --- |
| layout x2, n=150 | first version (per-renderer table), quiet | 4.9 -> 9.9 | -0.18 % / -0.17 % | +3.18 % / +2.57 % / +1.54 % | - |
| layout x2, n=150 | shared bundle | 4.9 -> 9.9 | -0.18 % / -0.17 % | +2.63 % / +1.75 % / +1.18 % | - |
| layout x2, n=200 | shared bundle | 18.6 -> 18.4 | +0.04 % / +0.05 % | +2.00 % / +1.75 % / +2.11 % | +1.15 % / +0.70 % / +0.88 % |
| layout x2, n=150 | shared bundle | 15.2 -> 6.1 | +1.40 % / +0.63 % | +2.44 % / +1.79 % / +1.87 % | +2.13 % / +1.47 % / +2.60 % |
| layout x2, n=150 | final head | 14 -> 18 | -3.99 % / +0.51 % | +15.3 % (load bursts) / +1.24 % / -0.42 % | +17.1 % / +0.89 % / +1.44 % |
| layout2 x1, n=100 | final head | 12 -> 10 | -0.47 % / -0.71 % | +1.08 % / +0.91 % / +6.07 % | +0.76 % / -0.11 % / -2.91 % |
| paint2 x5, n=100 | final head | 12 -> 9 | -2.83 % / -1.08 % | +0.58 % / +0.09 % / +0.77 % | +4.88 % / +2.03 % / +2.44 % |
| layout2 x1, n=150 | final head (re-run, same binaries) | 18.9 -> 13.3 | +0.07 % paired (cpu) / -1.36 % paired (wall) | +0.35 % / +0.09 % / -0.50 % (cpu) | -0.37 % / +0.10 % / +2.29 % (cpu) |
| paint2 x5, n=150 | final head (re-run, same binaries) | 14.1 -> 13.5 | +0.13 % median, -0.33 % paired (cpu) | +0.23 % / +0.05 % / -4.52 % (cpu) | +3.28 % / +2.16 % / +0.62 % (cpu) |

(The two n=100 rows were repeated at n=150 on the same binaries after the merge; B1 code is unchanged by the merge, so these are the figures for the PR head. CPU time, wall agrees within 1 point except where noted.)

Reading. The A/A control moves between -4 % and +1.4 % in the medians (it is a byte-identical binary), so single medians cannot
resolve one or two points; the paired median and the 10th percentile are steadier. Rendered output is identical (same PNG hashes).
What the measurements show:

- The first version kept one heap entry per renderer in a hash table (A2's side-table pattern): +2.6 % paired on the layout fixture.
  Sharing one bundle of typed handles per services context appeared to remove about 0.8 points of it (the allocation and removal per
  renderer; RenderBox also keeps its size). That figure comes from one pair of runs, while the A/A control and the no-dispatch
  control themselves swing by 2 points or more (paint2: no-dispatch +2.03 % against B1 +0.09 %), so it is a hypothesis, not a measurement.
- The dispatch itself costs about nothing: the no-dispatch variant (same code placement) is not faster than the dispatching one
  within noise (paired +0.70 / +1.47 / +0.89 / -0.11 % against +1.75 / +1.79 / +1.24 / +0.91 % on the layout fixtures; on the paint fixture the
  throwaway build was the slower, +2.03 % against +0.09 %). A direct-mapped cache of the resolved bundle (128 and 4096 entries)
  did not move the result either and was dropped (patches in build/opt-cache*.patch, not committed).
- What remains on the layout-heavy fixtures, about 1 point (paired +0.9 to +1.8 %, 10th percentile -0.4 to +2.1 %), is therefore code
  placement: the sizing algorithms no longer share a unified-source translation unit with RenderBlock*.cpp, RenderFlexibleBox.cpp
  and the other callers, so calls between them are no longer inlining candidates. A2 saw the same residual after moving 700 lines
  of RenderElement.cpp. The container has no profiler, so this attribution rests on the no-dispatch experiment, not on a profile: the placement explanation is
  unprofiled, and the whole residual of about 1 point is within A/A noise (an upper bound on the dispatch cost, not a measured regression).
  The rule "median above 2 % means remove hot-path overhead" was applied to what was measurable (the per-renderer allocation and
  hashing); the placement cost cannot be removed inside B1 without putting stage code back into rendering/ bundles or into a shared
  inline header that the callers' owners must include.
- Follow-up (owner G5 Z, as for A2; owed before G5 Z closes, fix L5): profile on a quieter or bigger host (a perf profile of the layout
  fixtures, which this shared 12-core container cannot give), and decide whether the boxlayout-stage translation
  units (a1, a2, b1, v and the later B3/B4/F/G/T ones) form one unified bundle of their own, which restores inlining between them
  without mixing stages.


## PR #60 review fixes (head 7a5357f4 -> this head)

Review: ~/briefs/review-pr60-result.md (1 medium, 4 low); decisions: ~/briefs/pr60-decisions.md. origin/rust-workspace 2cb9e89f
(G4 P11b, check-isolation lock) merged in 66e7898e (merge, no conflict; never rebased).

| Finding | Fix | Commit |
| --- | --- | --- |
| M1 `RenderLayer::localBoundingBox` -> `RenderBox::maskClipRect` was a direct rendertree-to-paint edge, described wrongly | `maskClipRect` is `RenderBoxPaintClient::maskClipRect`; `RenderBox::maskClipRect` stays in RenderBox.cpp as a forwarding entry with the same signature (RenderLayer unchanged); the body is `maskClipRectImplementation` in paint/g5/b1. The text above is corrected. Plumbing: fake family answers a distinctive rect, integrated family answers the real mask area (0,0,40,20) of a masked box and counts the call, rebinding returns to the integrated family | dd753dbd |
| L2 added edges asserted, "0 caller handoffs" contradicted the tables | counts line corrected (40 caller files of 16 owners); the exact list of added gate edges is the appendix below | the commit adding this section |
| L3 float and out-of-flow list maintenance silently did nothing after a layout service was detached | decision: the assertion (the original always removed the renderer; the lists cannot be maintained without the layout code). No layout service ever: empty answer; detached layout service: `RELEASE_ASSERT`. New P0b query `wasDetached`. Plumbing: both entries crash after `detachService(Layout)` (forked child, crash signal required, a timeout does not count) and are inert on a context that never had one | 501487f0 (P0b), 84f59f27 |
| L4 plumbing gaps | fake families now observe `layout()`, `paintBoxDecorations`, `paintMask`, `paintClippingMask` (separate counters, `NullGraphicsContext` PaintInfo); the integrated half checks that the masked box paints its mask through the paint family. Two uncommitted breaks fail: `RenderBox::layout` calling `layoutImplementation()` directly fails `log.layout == 1`; `RenderBox::paintMask` calling `paintMaskImplementation` directly fails `masks > paintBefore.masks` (build/fix-breaks.log). `computeIntrinsicLogicalWidthContributions` is protected and virtual (subclasses override it, so no public path reaches RenderBox's entry): not covered through the fake | fb52f1f4 |
| L5 performance attribution | the 0.8-point and the placement statements are recorded as hypotheses within A/A noise; a profile on a quieter or bigger host is owed before G5 Z (same follow-up as A2) | the commit adding this section |

Verification on the merged head (logs `build/fix-final-build.log`, `fix-verify.out`, `fix-quick.log`, `fix-full.log`, `fix-after-gate.log`):

- Build: margen_render, margen_reftest, margen_features, margen_snapshot, margen_drive, margen_smoke and margen_g5_plumbing, 178 steps
  in 952 s, no failure. margen_g5_plumbing passes (all earlier checks unchanged; none weakened).
- check-quick GREEN (480 golden, 484 current, 0 lost, 4 newly passing; F01-F29 PASS, 29 of 29); check-full GREEN (14876 golden, 14982
  current, 0 lost, 106 newly passing; F01-F29 PASS). Golden lists, harness, scripts and tolerances untouched; manifest deleted before
  each run. G1 includes 265 lower-layer objects, 0 violations; G2 boundary 12 pairs into 7 headers (10 before: from the merged G4 P11b,
  reported for G2, none in B1's files).
- `scripts/g5-gate.sh --report-only` (exit 0, RED measured unfinished cuts, as before):

  | | before (7a5357f4) | after (this head) |
  | --- | --- | --- |
  | rendertree plain bytes | 12,692,112 | 12,691,568 |
  | rendertree init-aware seams | 1061 (B 327, L 675, compose 58, P 1) | 1061 (B 326, L 675, compose 59, P 1) |
  | boxlayout plain bytes | 6,474,531 | 6,463,246 |
  | boxlayout init-aware seams | 187 (B 176, compose 10, P 1) | 185 (B 176, compose 8, P 1) |
  | B1 per-TU scan | 6 files, 28 pairs, 0 mixed | 6 files, 28 pairs, 0 mixed |
  | all packages, per-TU | 749 files, 5106 pairs, 462 mixed inputs | 749 files, 5106 pairs, 462 mixed inputs |

  (The compose and boxlayout differences come from the merged G4 P11b.) Against the baseline at fbe94037 (796 rendertree seams) the
  exact edge difference is in the appendix: rendertree 338 added, 73 removed; boxlayout 9 added, 6 removed.

## Appendix: added gate edges (rendertree and boxlayout stages)

Generated by comparing the `stages.<stage>.edges` of the baseline closure (fbe94037, `build/before-closure/counts.json`) with this head
(`build/closure/g5/counts.json`), by demangled source and target symbol (`~/b1split/addededges.py`). Columns: stage, source symbol,
target symbol, category (B backend, L layout, compose, P page), source class, owner package (`docs/cut/G5-ownership.tsv`; a class that is
not a file name, a free function, a template instance or a foreign class is "unattributed"), source file, its stage in `p0-stages.tsv`
(mixed = not yet cut by its owner; each owner's cut is what removes the edge and G5 Z checks that the count returns to zero),
`target_is_b1_moved` (yes: the target is a RenderBox member or PositionedLayoutConstraints, i.e. a body that B1 moved into boxlayout or
paint; no: the edge changed for another reason, such as the other packages merged since the baseline). Counts by owner: E 91,
B3 39, G 37, T 35, B4 34, F 16, H 14, B1 11 (its own bundle and handle edges), B2 5, A1 3, V 2, M 1, G6 1, unattributed 58.

```
stage	source	target	category	source_class	owner	source_file	p0_stage	target_is_b1_moved
rendertree	AnchorScrollAdjuster::setFallbackLimits(RenderBox const&)	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	AnchorScrollAdjuster	unattributed (free function, template or foreign class)		?	yes
rendertree	AnchorScrollAdjuster::setFallbackLimits(RenderBox const&)	RenderBox::marginBoxRect() const	L	AnchorScrollAdjuster	unattributed (free function, template or foreign class)		?	yes
rendertree	BackgroundPainter::paintBackground(LayoutRect const&, BleedAvoidance) const	isSkippedContentRoot(RenderBox const&)	B	BackgroundPainter	G6	rendering/BackgroundPainter.cpp	paint	no
rendertree	BitmapImageSource::colorSpace() const	DestinationColorSpace BitmapImageDescriptor::primaryNativeImageMetadata<DestinationColorSpace>(DestinationColorSpace&, DestinationColorSpace const&, BitmapImageDescriptor::CachedFlag, DestinationColorSpace (NativeImage::*)() const) const	B	BitmapImageSource	unattributed (free function, template or foreign class)		?	no
rendertree	CSSCalc::resolveRandomBaseValue(mpark::variant<CSSCalc::RandomSharingOptions, CSSCalc::Random::SharingFixed> const&, Style::BuilderState&)	Style::BuilderState::lookupCSSRandomBaseValue(CSSCalc::RandomCachingKey const&, std::optional<Constant<(CSSValueID)872> >) const	compose	CSSCalc	unattributed (free function, template or foreign class)		?	no
rendertree	ComputeFloatOffsetForLineLayoutAdapter<(FloatingObjectType)1>::updateOffsetIfNeeded(FloatingObject const&)	RenderBox::shapeOutsideInfo() const	L	ComputeFloatOffsetForLineLayoutAdapter	unattributed (free function, template or foreign class)		?	yes
rendertree	ComputeFloatOffsetForLineLayoutAdapter<(FloatingObjectType)2>::updateOffsetIfNeeded(FloatingObject const&)	RenderBox::shapeOutsideInfo() const	L	ComputeFloatOffsetForLineLayoutAdapter	unattributed (free function, template or foreign class)		?	yes
rendertree	FindNextFloatLogicalBottomAdapter::collectIfNeeded(PODInterval<LayoutUnit, FloatingObject*> const&)	RenderBox::shapeOutsideInfo() const	L	FindNextFloatLogicalBottomAdapter	unattributed (free function, template or foreign class)		?	yes
rendertree	G4AnchorGeometry::computeAnchorRectRelativeToContainingBlock(WTF::CheckedRef<RenderBoxModelObject const, WTF::RawPtrTraits<RenderBoxModelObject const> >, RenderLayerModelObject const&, RenderBox const&)	RenderBox::contentBoxRect() const	B	G4AnchorGeometry	unattributed (free function, template or foreign class)		?	yes
rendertree	Gradient::fill(GraphicsContext&, FloatRect const&)	GraphicsContextSkia::createFillPaint() const	B	Gradient	unattributed (free function, template or foreign class)		?	no
rendertree	GridLayoutFunctions::computeMarginLogicalSizeForGridItem(RenderGrid const&, Style::GridTrackSizingDirection, RenderBox const&)	RenderBox::computeBlockDirectionMargins(RenderBlock const&, LayoutUnit&, LayoutUnit&) const	L	GridLayoutFunctions	g	rendering/GridLayoutFunctions.cpp	mixed	yes
rendertree	GridLayoutFunctions::computeMarginLogicalSizeForGridItem(RenderGrid const&, Style::GridTrackSizingDirection, RenderBox const&)	RenderBox::computeInlineDirectionMargins(RenderBlock const&, LayoutUnit, std::optional<LayoutUnit>, LayoutUnit, LayoutUnit&, LayoutUnit&) const	L	GridLayoutFunctions	g	rendering/GridLayoutFunctions.cpp	mixed	yes
rendertree	GridLayoutFunctions::hasStretchableSizeInColumnAxis(RenderBox const&, RenderGrid const&)	RenderBox::percentageLogicalHeightIsResolvable() const	L	GridLayoutFunctions	g	rendering/GridLayoutFunctions.cpp	mixed	yes
rendertree	GridLayoutFunctions::hasStretchableSizeInRowAxis(RenderBox const&, RenderGrid const&)	RenderBox::percentageLogicalHeightIsResolvable() const	L	GridLayoutFunctions	g	rendering/GridLayoutFunctions.cpp	mixed	yes
rendertree	GridLayoutFunctions::isAspectRatioBlockSizeDependentGridItem(RenderBox const&)	RenderBox::hasStretchedLogicalHeight(StretchingMode) const	L	GridLayoutFunctions	g	rendering/GridLayoutFunctions.cpp	mixed	yes
rendertree	GridLayoutFunctions::isGridItemInlineSizeDependentOnBlockConstraints(RenderBox const&, RenderGrid const&, ItemPosition)	RenderBox::hasStretchedLogicalHeight(StretchingMode) const	L	GridLayoutFunctions	g	rendering/GridLayoutFunctions.cpp	mixed	yes
rendertree	GridMasonryLayout::calculateMasonryIntrinsicLogicalWidth(RenderBox&, GridMasonryLayout::MasonryLayoutPhase)	RenderBox::computeSizingKeywordLogicalWidthUsing(Constant<(CSSValueID)498>, LayoutUnit, LayoutUnit) const	L	GridMasonryLayout	g	rendering/GridMasonryLayout.cpp	mixed	yes
rendertree	GridMasonryLayout::calculateMasonryIntrinsicLogicalWidth(RenderBox&, GridMasonryLayout::MasonryLayoutPhase)	RenderBox::computeSizingKeywordLogicalWidthUsing(Constant<(CSSValueID)500>, LayoutUnit, LayoutUnit) const	L	GridMasonryLayout	g	rendering/GridMasonryLayout.cpp	mixed	yes
rendertree	GridTrackSizingAlgorithmStrategy::minContentContributionForGridItem(RenderBox&, RenderGridLayoutState&) const	RenderBox::constrainLogicalHeightByMinMax(LayoutUnit, std::optional<LayoutUnit>, IsComputingIntrinsicSize) const	L	GridTrackSizingAlgorithmStrategy	g	rendering/GridTrackSizingAlgorithm.cpp	mixed	yes
rendertree	GridTrackSizingAlgorithmStrategy::minContentContributionForGridItem(RenderBox&, RenderGridLayoutState&) const	RenderBox::constrainLogicalWidthByMinMax(LayoutUnit, LayoutUnit, RenderBlock const&, RenderBox::AllowIntrinsic) const	L	GridTrackSizingAlgorithmStrategy	g	rendering/GridTrackSizingAlgorithm.cpp	mixed	yes
rendertree	GridTrackSizingAlgorithmStrategy::minContributionForGridItem(RenderBox&, RenderGridLayoutState&) const	RenderBoxModelObject::borderAndPaddingLogicalHeight() const	L	GridTrackSizingAlgorithmStrategy	g	rendering/GridTrackSizingAlgorithm.cpp	mixed	no
rendertree	GridTrackSizingAlgorithmStrategy::minLogicalSizeForGridItem(RenderBox&, Style::MinimumSize const&, std::optional<LayoutUnit>) const	RenderBox::computeLogicalHeightUsing(Style::MinimumSize const&, std::optional<LayoutUnit>) const	L	GridTrackSizingAlgorithmStrategy	g	rendering/GridTrackSizingAlgorithm.cpp	mixed	yes
rendertree	GridTrackSizingAlgorithmStrategy::minLogicalSizeForGridItem(RenderBox&, Style::MinimumSize const&, std::optional<LayoutUnit>) const	RenderBox::computeLogicalWidthUsing(Style::MinimumSize const&, LayoutUnit, RenderBlock const&) const	L	GridTrackSizingAlgorithmStrategy	g	rendering/GridTrackSizingAlgorithm.cpp	mixed	yes
rendertree	IndefiniteSizeStrategy::freeSpaceForStretchAutoTracksStep() const	RenderBox::computeContentLogicalHeight(Style::MinimumSize const&, std::optional<LayoutUnit>) const	L	IndefiniteSizeStrategy	unattributed (free function, template or foreign class)		?	yes
rendertree	IndefiniteSizeStrategy::isComputingSizeContainment() const	RenderElement::shouldApplySizeContainment() const	L	IndefiniteSizeStrategy	unattributed (free function, template or foreign class)		?	no
rendertree	IndefiniteSizeStrategy::recomputeUsedFlexFractionIfNeeded(double&, LayoutUnit&) const	RenderBox::computeContentLogicalHeight(Style::MaximumSize const&, std::optional<LayoutUnit>) const	L	IndefiniteSizeStrategy	unattributed (free function, template or foreign class)		?	yes
rendertree	IndefiniteSizeStrategy::recomputeUsedFlexFractionIfNeeded(double&, LayoutUnit&) const	RenderBox::computeContentLogicalHeight(Style::MinimumSize const&, std::optional<LayoutUnit>) const	L	IndefiniteSizeStrategy	unattributed (free function, template or foreign class)		?	yes
rendertree	LayoutUnit RenderTable::convertStyleLogicalWidthToComputedWidth<Style::MaximumSize>(Style::MaximumSize const&, LayoutUnit)	RenderBox::computeSizingKeywordLogicalWidthUsing(Style::MaximumSize const&, LayoutUnit, LayoutUnit) const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	LayoutUnit RenderTable::convertStyleLogicalWidthToComputedWidth<Style::MinimumSize>(Style::MinimumSize const&, LayoutUnit)	RenderBox::computeSizingKeywordLogicalWidthUsing(Style::MinimumSize const&, LayoutUnit, LayoutUnit) const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	LayoutUnit RenderTable::convertStyleLogicalWidthToComputedWidth<Style::PreferredSize>(Style::PreferredSize const&, LayoutUnit)	RenderBox::computeSizingKeywordLogicalWidthUsing(Style::PreferredSize const&, LayoutUnit, LayoutUnit) const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	LayoutUnit std::__invoke_impl<LayoutUnit, WTF::Visitor<RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(Style::Length<CSS::Range{(double)[0000000000000000], (double)[417f	RenderBox::computeSizingKeywordLogicalContentHeightUsing(Style::MaximumSize const&, std::optional<LayoutUnit>, LayoutUnit) const	L	std	unattributed (free function, template or foreign class)		?	yes
rendertree	LayoutUnit std::__invoke_impl<LayoutUnit, WTF::Visitor<RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(Style::Length<CSS::Range{(double)[0000000000000000], (double)[417f	RenderBox::computeSizingKeywordLogicalContentHeightUsing(Style::MinimumSize const&, std::optional<LayoutUnit>, LayoutUnit) const	L	std	unattributed (free function, template or foreign class)		?	yes
rendertree	LayoutUnit std::__invoke_impl<LayoutUnit, WTF::Visitor<RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(Style::Length<CSS::Range{(double)[0000000000000000], (double)[	RenderBox::computeSizingKeywordLogicalContentHeightUsing(Style::PreferredSize const&, std::optional<LayoutUnit>, LayoutUnit) const	L	std	unattributed (free function, template or foreign class)		?	yes
rendertree	LocalFrameViewLayoutContext::isSkippedContentRootForLayout(RenderBox const&) const	isSkippedContentRoot(RenderBox const&)	B	LocalFrameViewLayoutContext	v	rendering/LocalFrameViewLayoutContext.cpp	mixed	no
rendertree	PositionedLayoutConstraints::PositionedLayoutConstraints(RenderBox const&, Style::ComputedStyle const&, LogicalBoxAxis)	RenderBox::containingBlockRangeForPositioned(RenderBoxModelObject const&, BoxAxis) const	L	PositionedLayoutConstraints	b3	rendering/PositionedLayoutConstraints.cpp	mixed	yes
rendertree	PositionedLayoutConstraints::computedInlineStaticDistance() const	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	PositionedLayoutConstraints	b3	rendering/PositionedLayoutConstraints.cpp	mixed	no
rendertree	RelayoutScopeForScrollbarChange::~RelayoutScopeForScrollbarChange()	RenderBox::sizesLogicalWidthToFitContent() const	L	RelayoutScopeForScrollbarChange	v	rendering/RelayoutScopeForScrollbarChange.cpp	mixed	yes
rendertree	RenderBlock::addOverflowFromOutOfFlowBoxes()	RenderBox::addOverflowFromContainedBox(RenderBox const&, WTF::OptionSet<RenderBox::ComputeOverflowOptions, (WTF::ConcurrencyTag)0>)	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::adjustBorderBoxRectForPainting(LayoutRect&)	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	no
rendertree	RenderBlock::availableLogicalHeightForPercentageComputation() const	RenderBox::computePercentageLogicalHeight(Style::PreferredSize const&, RenderBox::UpdatePercentageHeightDescendants) const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::availableLogicalHeightForPercentageComputation() const	RenderBox::constrainContentBoxLogicalHeightByMinMax(LayoutUnit, std::optional<LayoutUnit>) const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::availableLogicalHeightForPercentageComputation() const	RenderBox::isBlockSizeResolvableForStretch() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::availableLogicalHeightForPercentageComputation() const	RenderBox::shouldComputeLogicalHeightFromAspectRatio() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::availableLogicalHeightForPercentageComputation() const	RenderBox::skipContainingBlockForPercentHeightCalculation(RenderBox const&, bool) const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::blockSelectionGaps(RenderBlock&, LayoutPoint const&, LayoutSize const&, LayoutUnit&, LayoutUnit&, LayoutUnit&, LogicalSelectionOffsetCaches const&, PaintInfo const*)	isSkippedContentRoot(RenderBox const&)	B	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	no
rendertree	RenderBlock::borderBefore() const	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	no
rendertree	RenderBlock::canPerformSimplifiedLayout() const	isSkippedContentRoot(RenderBox const&)	B	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	no
rendertree	RenderBlock::childBoxIsUnsplittableForFragmentation(RenderBox const&) const	RenderBox::isUnsplittableForPagination() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::clearLayoutOverflow()	RenderBox::flippedContentBoxRect() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::computeBlockIntrinsicLogicalWidths() const	RenderBox::avoidsFloats() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::computeChildIntrinsicLogicalWidths(RenderBox&) const	RenderBox::computeLogicalHeightForIntrinsicWidthContribution() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::computeChildIntrinsicLogicalWidths(RenderBox&) const	RenderBox::shouldComputeLogicalHeightFromAspectRatio() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::computeInFlowOverflow(LayoutRect, WTF::OptionSet<RenderBox::ComputeOverflowOptions, (WTF::ConcurrencyTag)0>)	RenderBox::flippedContentBoxRect() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::computeInFlowOverflow(LayoutRect, WTF::OptionSet<RenderBox::ComputeOverflowOptions, (WTF::ConcurrencyTag)0>)	RenderBox::scrollablePaddingAreaOverflowRect() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::computeIntrinsicLogicalWidthContributions()	RenderBox::applyAutomaticContentBasedMinimumSize(LayoutUnit&, LayoutUnit&) const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::computeIntrinsicLogicalWidthContributions()	RenderBox::computeLogicalWidthFromAspectRatio() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::computeIntrinsicLogicalWidthContributions()	RenderBox::constrainIntrinsicLogicalWidthsByMinMax(LayoutUnit&, LayoutUnit&) const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::computeIntrinsicLogicalWidthContributions()	RenderBox::shouldComputeLogicalWidthFromAspectRatio() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::findFieldsetLegend(RenderBlock::FieldsetFindLegendOption) const	isSkippedContentRoot(RenderBox const&)	B	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	no
rendertree	RenderBlock::hasDefiniteLogicalHeightForPercentageResolutionFromStyle() const	RenderBox::shouldComputeLogicalHeightFromAspectRatio() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::hasDefiniteLogicalHeightForPercentageResolutionFromStyle() const	RenderBox::stretchesToViewport() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::layout()	RenderBox::sizesLogicalWidthToFitContent() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::layoutOutOfFlowBox(RenderBox&, RelayoutChildren, bool)	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::layoutOutOfFlowBox(RenderBox&, RelayoutChildren, bool)	RenderBox::tryLayoutDoingOutOfFlowMovementOnly()	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::layoutOutOfFlowBox(RenderBox&, RelayoutChildren, bool)	RenderBox::updateLogicalHeight()	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::markFixedPositionBoxForLayoutIfNeeded(RenderBox&)	RenderBox::computeLogicalWidth(RenderBox::LogicalExtentComputedValues&) const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::nodeAtPoint(HitTestRequest const&, HitTestResult&, HitTestLocation const&, LayoutPoint const&, HitTestAction)	isSkippedContentRoot(RenderBox const&)	B	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	no
rendertree	RenderBlock::paint(PaintInfo&, LayoutPoint const&)	RenderBox::popContentsClip(PaintInfo&, PaintPhase, LayoutPoint const&)	B	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::paint(PaintInfo&, LayoutPoint const&)	RenderBox::pushContentsClip(PaintInfo&, LayoutPoint const&)	B	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::paintObject(PaintInfo&, LayoutPoint const&)	isSkippedContentRoot(RenderBox const&)	B	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	no
rendertree	RenderBlock::paintRectToClipOutFromBorder(LayoutRect const&)	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	no
rendertree	RenderBlock::relayoutRenderBlockForScrollbarChange(RenderBlock&)	RenderBox::sizesLogicalWidthToFitContent() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::simplifiedLayout()	RenderBox::flippedContentBoxRect() const	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlock::simplifiedLayout()	RenderBox::tryLayoutDoingOutOfFlowMovementOnly()	L	RenderBlock	b3	rendering/RenderBlock.cpp	mixed	yes
rendertree	RenderBlockFlow::MarginInfo::MarginInfo(RenderBlockFlow const&, RenderBlockFlow::MarginInfo::IgnoreScrollbarForAfterMargin)	RenderBox::logicalHeightBehavesAsAuto() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::addOverhangingFloats(RenderBlockFlow&, bool)	RenderBox::addOverflowFromFloatBox(FloatingObject const&)	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::adjustBlockChildForPagination(LayoutUnit, LayoutUnit, RenderBox&, bool)	RenderBox::avoidsFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::adjustBlockChildForPagination(LayoutUnit, LayoutUnit, RenderBox&, bool)	RenderBox::shrinkToAvoidFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::adjustBlockChildForPagination(LayoutUnit, LayoutUnit, RenderBox&, bool)	RenderElement::shouldApplySizeContainment() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	no
rendertree	RenderBlockFlow::adjustSizeContainmentChildForPagination(RenderBox&, LayoutUnit)	RenderElement::shouldApplySizeContainment() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	no
rendertree	RenderBlockFlow::collapseMargins(RenderBox&, RenderBlockFlow::MarginInfo&)	RenderBox::avoidsFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::computeInFlowOverflow(LayoutRect, WTF::OptionSet<RenderBox::ComputeOverflowOptions, (WTF::ConcurrencyTag)0>)	RenderBox::addOverflowFromFloatBox(FloatingObject const&)	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::computedClearDeltaForChild(RenderBox&, LayoutUnit)	RenderBox::avoidsFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::determineLogicalLeftPositionForChild(RenderBox&, RenderBlock::ApplyLayoutDeltaMode)	RenderBox::avoidsFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::inlineSelectionGaps(RenderBlock&, LayoutPoint const&, LayoutSize const&, LayoutUnit&, LayoutUnit&, LayoutUnit&, LogicalSelectionOffsetCaches const&, PaintInfo const*)	isSkippedContentRoot(RenderBox const&)	B	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	no
rendertree	RenderBlockFlow::insertFloatingBoxAndMarkForLayout(RenderBox&)	RenderBox::computeAndSetBlockDirectionMargins(RenderBlock const&)	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::layoutBlock(RelayoutChildren, LayoutUnit)	RenderBox::flippedContentBoxRect() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::layoutBlock(RelayoutChildren, LayoutUnit)	RenderBox::resetLogicalHeightBeforeLayoutIfNeeded()	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::layoutBlock(RelayoutChildren, LayoutUnit)	RenderBox::updateLogicalHeight()	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::layoutBlockChild(RenderBox&, RenderBlockFlow::MarginInfo&, LayoutUnit&, LayoutUnit&)	RenderBox::avoidsFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::layoutBlockChild(RenderBox&, RenderBlockFlow::MarginInfo&, LayoutUnit&, LayoutUnit&)	RenderBox::computeAndSetBlockDirectionMargins(RenderBlock const&)	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::layoutBlockChild(RenderBox&, RenderBlockFlow::MarginInfo&, LayoutUnit&, LayoutUnit&)	RenderBox::shrinkToAvoidFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::layoutBlockChildren(RelayoutChildren, LayoutUnit&)	RenderBox::avoidsFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::layoutBlockChildren(RelayoutChildren, LayoutUnit&)	RenderBox::shrinkToAvoidFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::layoutBlockChildren(RelayoutChildren, LayoutUnit&)	isSkippedContentRoot(RenderBox const&)	B	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	no
rendertree	RenderBlockFlow::layoutBlockWithNoChildren()	RenderBox::updateLogicalHeight()	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::marginBeforeEstimateForChild(RenderBox&, LayoutUnit&, LayoutUnit&) const	RenderBox::computeAndSetBlockDirectionMargins(RenderBlock const&)	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::markAllDescendantsWithFloatsForLayout(RenderBox*, bool)	RenderBox::shrinkToAvoidFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::markAllDescendantsWithFloatsForLayout(RenderBox*, bool)	isSkippedContentRoot(RenderBox const&)	B	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	no
rendertree	RenderBlockFlow::performBlockStepSizing(RenderBox&, LayoutUnit) const	RenderBox::marginBoxRect() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::positionNewFloats()	RenderBox::shapeOutsideInfo() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::previousSiblingWithOverhangingFloats(bool&) const	RenderBox::avoidsFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::rebuildFloatingObjectSetFromIntrudingFloats()	RenderBox::avoidsFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::styleDidChange(Style::Difference, Style::ComputedStyle const*)	RenderBox::avoidsFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBlockFlow::styleWillChange(Style::Difference, Style::ComputedStyle const&)	RenderBox::avoidsFloats() const	L	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	yes
rendertree	RenderBox::backgroundIsKnownToBeObscured(LayoutPoint const&)	isSkippedContentRoot(RenderBox const&)	B	RenderBox	b1	rendering/RenderBox.cpp	mixed	no
rendertree	RenderBox::ensureOverflow()	RenderBox::flippedContentBoxRect() const	L	RenderBox	b1	rendering/RenderBox.cpp	mixed	yes
rendertree	RenderBox::explicitIntrinsicInnerHeight() const	isSkippedContentRoot(RenderBox const&)	B	RenderBox	b1	rendering/RenderBox.cpp	mixed	no
rendertree	RenderBox::explicitIntrinsicInnerWidth() const	isSkippedContentRoot(RenderBox const&)	B	RenderBox	b1	rendering/RenderBox.cpp	mixed	no
rendertree	RenderBox::referenceBoxRect(CSSBoxType) const	RenderBox::contentBoxRect() const	B	RenderBox	b1	rendering/RenderBox.cpp	mixed	yes
rendertree	RenderBox::referenceBoxRect(CSSBoxType) const	RenderBox::marginBoxRect() const	L	RenderBox	b1	rendering/RenderBox.cpp	mixed	yes
rendertree	RenderBoxModelObject::borderAfter() const	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderBoxModelObject	b2	rendering/RenderBoxModelObject.cpp	mixed	no
rendertree	RenderBoxModelObject::borderBefore() const	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderBoxModelObject	b2	rendering/RenderBoxModelObject.cpp	mixed	no
rendertree	RenderBoxModelObject::borderEnd() const	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderBoxModelObject	b2	rendering/RenderBoxModelObject.cpp	mixed	no
rendertree	RenderBoxModelObject::borderStart() const	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderBoxModelObject	b2	rendering/RenderBoxModelObject.cpp	mixed	no
rendertree	RenderBoxModelObject::paddingAfter() const	RenderBoxModelObject::computedCSSPaddingAfter() const	L	RenderBoxModelObject	b2	rendering/RenderBoxModelObject.cpp	mixed	no
rendertree	RenderBoxStageBundle::RenderBoxStageBundle(RenderStageServices&)	renderStageFamilyKey<RenderBoxLayoutClient>	L	RenderBoxStageBundle	b1	rendering/RenderBox.cpp	mixed	no
rendertree	RenderBoxStageBundle::RenderBoxStageBundle(RenderStageServices&)	renderStageFamilyKey<RenderBoxPaintClient>	B	RenderBoxStageBundle	b1	rendering/RenderBox.cpp	mixed	no
rendertree	RenderDeprecatedFlexibleBox::computeIntrinsicLogicalWidthContributions()	RenderBox::constrainIntrinsicLogicalWidthsByMinMax(LayoutUnit&, LayoutUnit&) const	L	RenderDeprecatedFlexibleBox	f	rendering/RenderDeprecatedFlexibleBox.cpp	mixed	yes
rendertree	RenderDeprecatedFlexibleBox::layoutBlock(RelayoutChildren, LayoutUnit)	RenderBox::flippedContentBoxRect() const	L	RenderDeprecatedFlexibleBox	f	rendering/RenderDeprecatedFlexibleBox.cpp	mixed	yes
rendertree	RenderDeprecatedFlexibleBox::layoutBlock(RelayoutChildren, LayoutUnit)	RenderBox::resetLogicalHeightBeforeLayoutIfNeeded()	L	RenderDeprecatedFlexibleBox	f	rendering/RenderDeprecatedFlexibleBox.cpp	mixed	yes
rendertree	RenderDeprecatedFlexibleBox::layoutBlock(RelayoutChildren, LayoutUnit)	RenderBox::updateLogicalHeight()	L	RenderDeprecatedFlexibleBox	f	rendering/RenderDeprecatedFlexibleBox.cpp	mixed	yes
rendertree	RenderDeprecatedFlexibleBox::layoutHorizontalBox(RelayoutChildren)	RenderBox::computeAndSetBlockDirectionMargins(RenderBlock const&)	L	RenderDeprecatedFlexibleBox	f	rendering/RenderDeprecatedFlexibleBox.cpp	mixed	yes
rendertree	RenderDeprecatedFlexibleBox::layoutHorizontalBox(RelayoutChildren)	RenderBox::updateLogicalHeight()	L	RenderDeprecatedFlexibleBox	f	rendering/RenderDeprecatedFlexibleBox.cpp	mixed	yes
rendertree	RenderDeprecatedFlexibleBox::layoutSingleClampedFlexItem()	RenderBox::contentBoxRect() const	B	RenderDeprecatedFlexibleBox	f	rendering/RenderDeprecatedFlexibleBox.cpp	mixed	yes
rendertree	RenderDeprecatedFlexibleBox::layoutSingleClampedFlexItem()	RenderBox::flippedContentBoxRect() const	L	RenderDeprecatedFlexibleBox	f	rendering/RenderDeprecatedFlexibleBox.cpp	mixed	yes
rendertree	RenderDeprecatedFlexibleBox::layoutSingleClampedFlexItem()	RenderBox::updateLogicalHeight()	L	RenderDeprecatedFlexibleBox	f	rendering/RenderDeprecatedFlexibleBox.cpp	mixed	yes
rendertree	RenderDeprecatedFlexibleBox::layoutVerticalBox(RelayoutChildren)	RenderBox::computeAndSetBlockDirectionMargins(RenderBlock const&)	L	RenderDeprecatedFlexibleBox	f	rendering/RenderDeprecatedFlexibleBox.cpp	mixed	yes
rendertree	RenderDeprecatedFlexibleBox::layoutVerticalBox(RelayoutChildren)	RenderBox::updateLogicalHeight()	L	RenderDeprecatedFlexibleBox	f	rendering/RenderDeprecatedFlexibleBox.cpp	mixed	yes
rendertree	RenderFlexibleBox::layoutBlock(RelayoutChildren, LayoutUnit)	RenderBox::flippedContentBoxRect() const	L	RenderFlexibleBox	f	rendering/RenderFlexibleBox.cpp	mixed	yes
rendertree	RenderFlexibleBox::layoutBlock(RelayoutChildren, LayoutUnit)	RenderBox::resetLogicalHeightBeforeLayoutIfNeeded()	L	RenderFlexibleBox	f	rendering/RenderFlexibleBox.cpp	mixed	yes
rendertree	RenderFlexibleBox::setFlexItemContentLogicalHeightIfNeeded(RenderBox const&, LayoutUnit)	RenderBox::shouldComputeLogicalHeightFromAspectRatio() const	L	RenderFlexibleBox	f	rendering/RenderFlexibleBox.cpp	mixed	yes
rendertree	RenderGrid::applyStretchAlignmentToGridItemIfNeeded(RenderBox&, RenderGridLayoutState&)	RenderBox::constrainLogicalHeightByMinMax(LayoutUnit, std::optional<LayoutUnit>, IsComputingIntrinsicSize) const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::applyStretchAlignmentToGridItemIfNeeded(RenderBox&, RenderGridLayoutState&)	RenderBox::constrainLogicalWidthByMinMax(LayoutUnit, LayoutUnit, RenderBlock const&, RenderBox::AllowIntrinsic) const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::availableLogicalHeightForContentBox() const	RenderBox::computeContentLogicalHeight(Style::PreferredSize const&, std::optional<LayoutUnit>) const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::availableLogicalHeightForContentBox() const	RenderBox::constrainContentBoxLogicalHeightByMinMax(LayoutUnit, std::optional<LayoutUnit>) const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::availableLogicalHeightForContentBox() const	RenderBox::shouldComputeLogicalHeightFromAspectRatio() const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::computeAutoRepeatTracksCount(Style::GridTrackSizingDirection, std::optional<LayoutUnit>) const	RenderBox::computeMinMaxLogicalWidthFromAspectRatio() const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::computeAutoRepeatTracksCount(Style::GridTrackSizingDirection, std::optional<LayoutUnit>) const	RenderBox::containingBlockLogicalHeightForContent(AvailableLogicalHeightType) const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::computeAutoRepeatTracksCount(Style::GridTrackSizingDirection, std::optional<LayoutUnit>) const	RenderElement::shouldApplySizeContainment() const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	no
rendertree	RenderGrid::contentOverflowRect() const	RenderBox::flippedContentBoxRect() const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::explicitIntrinsicInnerLogicalSize(Style::GridTrackSizingDirection) const	RenderElement::shouldApplySizeContainment() const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	no
rendertree	RenderGrid::gridAreaRangeForOutOfFlow(RenderBox const&, Style::GridTrackSizingDirection) const	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	no
rendertree	RenderGrid::gridAreaRangeForOutOfFlow(RenderBox const&, Style::GridTrackSizingDirection) const	RenderBox::scrollablePaddingAreaOverflowRect() const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::hasDefiniteLogicalHeight() const	RenderBox::computeContentLogicalHeight(Style::PreferredSize const&, std::optional<LayoutUnit>) const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::hasDefiniteLogicalHeight() const	RenderBox::shouldComputeLogicalHeightFromAspectRatio() const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::layoutGrid(RelayoutChildren)	RenderBox::hasStretchedLogicalHeight(StretchingMode) const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::layoutGrid(RelayoutChildren)	RenderBox::resetLogicalHeightBeforeLayoutIfNeeded()	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::layoutGrid(RelayoutChildren)	RenderBox::updateLogicalHeight()	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::layoutGrid(RelayoutChildren)	RenderElement::shouldApplySizeContainment() const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	no
rendertree	RenderGrid::layoutMasonry(RelayoutChildren)	RenderBox::computeContentLogicalHeight(Style::PreferredSize const&, std::optional<LayoutUnit>) const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::layoutMasonry(RelayoutChildren)	RenderBox::hasStretchedLogicalHeight(StretchingMode) const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::layoutMasonry(RelayoutChildren)	RenderBox::resetLogicalHeightBeforeLayoutIfNeeded()	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::layoutMasonry(RelayoutChildren)	RenderBox::updateLogicalHeight()	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	yes
rendertree	RenderGrid::layoutMasonry(RelayoutChildren)	RenderElement::shouldApplySizeContainment() const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	no
rendertree	RenderGrid::shouldCheckExplicitIntrinsicInnerLogicalSize(Style::GridTrackSizingDirection) const	RenderElement::shouldApplySizeContainment() const	L	RenderGrid	g	rendering/RenderGrid.cpp	mixed	no
rendertree	RenderImage::computeBackgroundIsKnownToBeObscured(LayoutPoint const&)	RenderBox::getBackgroundPaintedExtent(LayoutPoint const&, LayoutRect&) const	B	RenderImage	e	rendering/RenderImage.cpp	mixed	yes
rendertree	RenderImage::foregroundIsKnownToBeOpaqueInRect(LayoutRect const&, unsigned int) const	RenderBox::contentBoxRect() const	B	RenderImage	e	rendering/RenderImage.cpp	mixed	yes
rendertree	RenderImage::imageChanged(void const*, IntRect const*)	RenderBox::incrementVisuallyNonEmptyPixelCountIfNeeded(IntSize const&)	B	RenderImage	e	rendering/RenderImage.cpp	mixed	yes
rendertree	RenderImage::layout()	RenderBox::contentBoxRect() const	B	RenderImage	e	rendering/RenderImage.cpp	mixed	yes
rendertree	RenderImage::nodeAtPoint(HitTestRequest const&, HitTestResult&, HitTestLocation const&, LayoutPoint const&, HitTestAction)	RenderBox::contentBoxRect() const	B	RenderImage	e	rendering/RenderImage.cpp	mixed	yes
rendertree	RenderImage::paintReplaced(PaintInfo&, LayoutPoint const&)	RenderBox::contentBoxRect() const	B	RenderImage	e	rendering/RenderImage.cpp	mixed	yes
rendertree	RenderImage::updateInnerContentRect()	RenderBox::contentBoxRect() const	B	RenderImage	e	rendering/RenderImage.cpp	mixed	yes
rendertree	RenderLayer::calculateLayerBounds(RenderLayer const*, LayoutSize const&, WTF::OptionSet<RenderLayer::CalculateLayerBoundsFlag, (WTF::ConcurrencyTag)0>) const	RenderLayerBacking::paintsIntoWindow() const	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
rendertree	RenderLayer::clearBacking(WTF::OptionSet<UpdateBackingSharingFlags, (WTF::ConcurrencyTag)0>, bool)	RenderLayerBacking::willBeDestroyed(WTF::OptionSet<UpdateBackingSharingFlags, (WTF::ConcurrencyTag)0>)	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
rendertree	RenderLayer::clearBacking(WTF::OptionSet<UpdateBackingSharingFlags, (WTF::ConcurrencyTag)0>, bool)	RenderLayerCompositor::layerBecameNonComposited(RenderLayer const&)	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
rendertree	RenderLayer::establishesTopLayerWillChange()	RenderLayerCompositor::establishesTopLayerWillChangeForLayer(RenderLayer&)	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
rendertree	RenderLayer::invalidateEventRegion(RenderLayer::EventRegionInvalidationReason)	RenderLayerBacking::setNeedsEventRegionUpdate(bool)	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
rendertree	RenderLayer::invalidateEventRegion(RenderLayer::EventRegionInvalidationReason)	RenderLayerCompositor::scheduleCompositingLayerUpdate()	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
rendertree	RenderLayer::paintLayer(GraphicsContext&, RenderLayer::LayerPaintingInfo const&, WTF::OptionSet<RenderLayer::PaintLayerFlag, (WTF::ConcurrencyTag)0>)	RenderLayerBacking::paintsIntoWindow() const	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
rendertree	RenderLayer::paintLayerContents(GraphicsContext&, RenderLayer::LayerPaintingInfo const&, WTF::OptionSet<RenderLayer::PaintLayerFlag, (WTF::ConcurrencyTag)0>, std::optional<WTF::Range<unsigned int> >)	RenderLayerBacking::paintsIntoWindow() const	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
rendertree	RenderLayer::paintLayerWithEffects(GraphicsContext&, RenderLayer::LayerPaintingInfo const&, WTF::OptionSet<RenderLayer::PaintLayerFlag, (WTF::ConcurrencyTag)0>)	RenderLayerBacking::paintsIntoWindow() const	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
rendertree	RenderLayer::setBackingNeedsRepaint(GraphicsLayerShouldClipToLayer)	RenderLayerBacking::paintsIntoWindow() const	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
rendertree	RenderLayer::updateLayerPosition(WTF::OptionSet<RenderLayer::UpdateLayerPositionsFlag, (WTF::ConcurrencyTag)0>*, RenderLayer::UpdateLayerPositionsMode)	RenderLayerCompositor::hasCompositedWidgetContents(RenderObject const&)	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
rendertree	RenderLayer::updateTransformFromStyle(TransformationMatrix&, Style::ComputedStyle const&, WTF::OptionSet<Style::TransformResolverOption, (WTF::ConcurrencyTag)0>) const	RenderLayerCompositor::canRender3DTransforms() const	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
rendertree	RenderLayoutState::computePaginationInformation(WTF::Vector<std::unique_ptr<RenderLayoutState, std::default_delete<RenderLayoutState> >, 0ul, WTF::CrashOnOverflow, 16ul, WTF::FastMalloc> const&, RenderBox&, LayoutUnit, bool)	RenderBox::isUnsplittableForPagination() const	L	RenderLayoutState	b4	rendering/RenderLayoutState.cpp	mixed	yes
rendertree	RenderLayoutState::propagateLineGridInfo(RenderLayoutState const&, RenderBox&)	RenderBox::isUnsplittableForPagination() const	L	RenderLayoutState	b4	rendering/RenderLayoutState.cpp	mixed	yes
rendertree	RenderMultiColumnSet::calculateMaxColumnHeight() const	RenderBox::computeContentLogicalHeight(Style::MaximumSize const&, std::optional<LayoutUnit>) const	L	RenderMultiColumnSet	m	rendering/RenderMultiColumnSet.cpp	mixed	yes
rendertree	RenderObject::isSkippedContent() const	isSkippedContentRoot(RenderBox const&)	B	RenderObject	a1	rendering/RenderObject.cpp	mixed	no
rendertree	RenderObject::markContainingBlocksForLayout(RenderElement*)	RenderElement::shouldApplySizeContainment() const	L	RenderObject	a1	rendering/RenderObject.cpp	mixed	no
rendertree	RenderReplaced::computeIntrinsicLogicalWidthContributions()	RenderBox::applyTransferredMinMaxSizesFromAspectRatio(LayoutUnit&, LayoutUnit&) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeIntrinsicLogicalWidthContributions()	RenderBox::shouldIgnoreLogicalMinMaxWidthSizes() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeIntrinsicSizesConstrainedByTransferredMinMaxSizes(FloatSize&, FloatSize&) const	RenderBox::computeMinMaxLogicalHeightFromAspectRatio() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeIntrinsicSizesConstrainedByTransferredMinMaxSizes(FloatSize&, FloatSize&) const	RenderBox::computeMinMaxLogicalWidthFromAspectRatio() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeIntrinsicSizesConstrainedByTransferredMinMaxSizes(FloatSize&, FloatSize&) const	RenderBox::isBlockSizeResolvableForStretch() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeIntrinsicSizesConstrainedByTransferredMinMaxSizes(FloatSize&, FloatSize&) const	RenderBox::percentageLogicalHeightIsResolvable() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalHeight(std::optional<LayoutUnit>) const	RenderBox::hasAutoHeightOrContainingBlockWithAutoHeight(RenderBox::UpdatePercentageHeightDescendants) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalHeight(std::optional<LayoutUnit>) const	RenderBox::isBlockSizeResolvableForStretch() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalHeight(std::optional<LayoutUnit>) const	RenderElement::shouldApplySizeContainment() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	no
rendertree	RenderReplaced::computeReplacedLogicalHeightRespectingMinMaxHeight(LayoutUnit) const	RenderBox::shouldIgnoreLogicalMinMaxHeightSizes() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidth(IsComputingIntrinsicSize) const	RenderBox::computeMinMaxLogicalWidthFromAspectRatio() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidth(IsComputingIntrinsicSize) const	RenderBoxModelObject::borderAndPaddingLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	no
rendertree	RenderReplaced::computeReplacedLogicalWidth(IsComputingIntrinsicSize) const	RenderElement::shouldApplySizeContainment() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	no
rendertree	RenderReplaced::computeReplacedLogicalWidthRespectingMinMaxWidth(LayoutUnit, IsComputingIntrinsicSize) const	RenderBox::shouldIgnoreLogicalMinMaxWidthSizes() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	RenderBox::computeContentLogicalHeight(Style::PreferredSize const&, std::optional<LayoutUnit>) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	RenderBox::fillAvailableMeasure(LayoutUnit, LayoutUnit&, LayoutUnit&) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	RenderBox::shrinkLogicalWidthToAvoidFloats(LayoutUnit, LayoutUnit, RenderBlock const&, std::optional<LayoutUnit>) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(Constant<(CSSValueID)502> const&)#1}::operator()(Constant<(CSSValueID)502> const&) const	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(Constant<(CSSValueID)502> const&)#1}::operator()(Constant<(CSSValueID)502> const&) const	RenderBox::fillAvailableMeasure(LayoutUnit) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(Constant<(CSSValueID)502> const&)#1}::operator()(Constant<(CSSValueID)502> const&) const	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(Constant<(CSSValueID)503> const&)#1}::operator()(Constant<(CSSValueID)503> const&) const	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(Constant<(CSSValueID)503> const&)#1}::operator()(Constant<(CSSValueID)503> const&) const	RenderBox::computeSizingKeywordLogicalWidthUsing(Constant<(CSSValueID)503>, LayoutUnit, LayoutUnit) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(Constant<(CSSValueID)503> const&)#1}::operator()(Constant<(CSSValueID)503> const&) const	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	RenderBox::computeContentLogicalHeight(Style::PreferredSize const&, std::optional<LayoutUnit>) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	RenderBox::fillAvailableMeasure(LayoutUnit, LayoutUnit&, LayoutUnit&) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	RenderBox::shrinkLogicalWidthToAvoidFloats(LayoutUnit, LayoutUnit, RenderBlock const&, std::optional<LayoutUnit>) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(Constant<(CSSValueID)502> const&)#1}::operator()(Constant<(CSSValueID)502> const&) const	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(Constant<(CSSValueID)502> const&)#1}::operator()(Constant<(CSSValueID)502> const&) const	RenderBox::fillAvailableMeasure(LayoutUnit) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(Constant<(CSSValueID)502> const&)#1}::operator()(Constant<(CSSValueID)502> const&) const	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(Constant<(CSSValueID)503> const&)#1}::operator()(Constant<(CSSValueID)503> const&) const	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(Constant<(CSSValueID)503> const&)#1}::operator()(Constant<(CSSValueID)503> const&) const	RenderBox::computeSizingKeywordLogicalWidthUsing(Constant<(CSSValueID)503>, LayoutUnit, LayoutUnit) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(Constant<(CSSValueID)503> const&)#1}::operator()(Constant<(CSSValueID)503> const&) const	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	RenderBox::computeContentLogicalHeight(Style::PreferredSize const&, std::optional<LayoutUnit>) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	RenderBox::fillAvailableMeasure(LayoutUnit, LayoutUnit&, LayoutUnit&) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(Constant<(CSSValueID)448> const&)#1}::operator()(Constant<(CSSValueID)448> const&) const	RenderBox::shrinkLogicalWidthToAvoidFloats(LayoutUnit, LayoutUnit, RenderBlock const&, std::optional<LayoutUnit>) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(Constant<(CSSValueID)502> const&)#1}::operator()(Constant<(CSSValueID)502> const&) const	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(Constant<(CSSValueID)502> const&)#1}::operator()(Constant<(CSSValueID)502> const&) const	RenderBox::fillAvailableMeasure(LayoutUnit) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(Constant<(CSSValueID)502> const&)#1}::operator()(Constant<(CSSValueID)502> const&) const	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(Constant<(CSSValueID)503> const&)#1}::operator()(Constant<(CSSValueID)503> const&) const	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(Constant<(CSSValueID)503> const&)#1}::operator()(Constant<(CSSValueID)503> const&) const	RenderBox::computeSizingKeywordLogicalWidthUsing(Constant<(CSSValueID)503>, LayoutUnit, LayoutUnit) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(Constant<(CSSValueID)503> const&)#1}::operator()(Constant<(CSSValueID)503> const&) const	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::intrinsicSize() const	RenderElement::shouldApplySizeContainment() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	no
rendertree	RenderReplaced::layout()	RenderBox::updateLogicalHeight()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::layoutShadowContent(LayoutSize const&)	RenderBox::contentBoxRect() const	B	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::paint(PaintInfo&, LayoutPoint const&)	RenderBox::clipToContentBoxShape(GraphicsContext&, LayoutPoint const&, float) const	B	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::paint(PaintInfo&, LayoutPoint const&)	isSkippedContentRoot(RenderBox const&)	B	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	no
rendertree	RenderReplaced::preferredAspectRatioAsSize() const	RenderElement::shouldApplySizeContainment() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	no
rendertree	RenderReplaced::replacedContentRect(LayoutSize const&) const	RenderBox::contentBoxRect() const	B	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::setNeedsLayoutIfNeededAfterIntrinsicSizeChange()	RenderBox::hasAutoHeightOrContainingBlockWithAutoHeight(RenderBox::UpdatePercentageHeightDescendants) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderReplaced::shouldInvalidateContentWidths() const	RenderBox::hasStretchedLogicalHeight(StretchingMode) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	RenderTable::addOverflowFromInFlowChildren(WTF::OptionSet<RenderBox::ComputeOverflowOptions, (WTF::ConcurrencyTag)0>)	RenderBox::addOverflowFromContainedBox(RenderBox const&, WTF::OptionSet<RenderBox::ComputeOverflowOptions, (WTF::ConcurrencyTag)0>)	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::borderAfter() const	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	no
rendertree	RenderTable::calcBorderEnd() const	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	no
rendertree	RenderTable::calcBorderStart() const	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	no
rendertree	RenderTable::layout()	RenderBox::flippedContentBoxRect() const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::layout()	RenderBox::resetLogicalHeightBeforeLayoutIfNeeded()	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::layout()	RenderBox::shouldIgnoreLogicalMinMaxHeightSizes() const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::layout()	RenderBox::updateLogicalHeight()	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::paddingAfter() const	RenderBoxModelObject::computedCSSPaddingAfter() const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	no
rendertree	RenderTable::paint(PaintInfo&, LayoutPoint const&)	RenderBox::popContentsClip(PaintInfo&, PaintPhase, LayoutPoint const&)	B	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::paint(PaintInfo&, LayoutPoint const&)	RenderBox::pushContentsClip(PaintInfo&, LayoutPoint const&)	B	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::paintBoxDecorations(PaintInfo&, LayoutPoint const&)	RenderBox::determineBleedAvoidance(GraphicsContext&) const	B	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::paintMask(PaintInfo&, LayoutPoint const&)	RenderBox::paintMaskImages(PaintInfo const&, LayoutRect const&)	B	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::paintObject(PaintInfo&, LayoutPoint const&)	RenderBox::paintMaskImages(PaintInfo const&, LayoutRect const&)	B	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::updateLogicalWidth()	RenderBox::avoidsFloats() const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::updateLogicalWidth()	RenderBox::computeInlineDirectionMargins(RenderBlock const&, LayoutUnit, std::optional<LayoutUnit>, LayoutUnit, LayoutUnit&, LayoutUnit&) const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::updateLogicalWidth()	RenderBox::computeOutOfFlowPositionedLogicalWidth(RenderBox::LogicalExtentComputedValues&) const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::updateLogicalWidth()	RenderBox::containingBlockAvailableLineWidth() const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::updateLogicalWidth()	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::updateLogicalWidth()	RenderBox::shrinkLogicalWidthToAvoidFloats(LayoutUnit, LayoutUnit, RenderBlock const&, std::optional<LayoutUnit>) const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTable::updateLogicalWidth()	RenderBox::shrinkToAvoidFloats() const	L	RenderTable	t	rendering/RenderTable.cpp	mixed	yes
rendertree	RenderTableCell::borderAfter() const	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderTableCell	t	rendering/RenderTableCell.cpp	mixed	no
rendertree	RenderTableCell::borderEnd() const	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderTableCell	t	rendering/RenderTableCell.cpp	mixed	no
rendertree	RenderTableCell::borderStart() const	RectEdgesView<true, BorderData, Style::UsedBorderWidthsAccessor, Style::LineWidth, Style::LineWidth>::at(BoxSide) const	L	RenderTableCell	t	rendering/RenderTableCell.cpp	mixed	no
rendertree	RenderTableCell::computeIntrinsicPadding(LayoutUnit)	RenderBoxModelObject::computedCSSPaddingAfter() const	L	RenderTableCell	t	rendering/RenderTableCell.cpp	mixed	no
rendertree	RenderTableCell::logicalHeightForRowSizing() const	RenderBox::computeLogicalWidth(RenderBox::LogicalExtentComputedValues&) const	L	RenderTableCell	t	rendering/RenderTableCell.cpp	mixed	yes
rendertree	RenderTableCell::logicalHeightForRowSizing() const	RenderBoxModelObject::computedCSSPaddingAfter() const	L	RenderTableCell	t	rendering/RenderTableCell.cpp	mixed	no
rendertree	RenderTableCell::paddingAfter() const	RenderBoxModelObject::computedCSSPaddingAfter() const	L	RenderTableCell	t	rendering/RenderTableCell.cpp	mixed	no
rendertree	RenderTableCell::paintMask(PaintInfo&, LayoutPoint const&)	RenderBox::paintMaskImages(PaintInfo const&, LayoutRect const&)	B	RenderTableCell	t	rendering/RenderTableCell.cpp	mixed	yes
rendertree	RenderTableSection::computeOverflowFromCells(unsigned int, unsigned int)	RenderBox::addOverflowFromContainedBox(RenderBox const&, WTF::OptionSet<RenderBox::ComputeOverflowOptions, (WTF::ConcurrencyTag)0>)	L	RenderTableSection	t	rendering/RenderTableSection.cpp	mixed	yes
rendertree	RenderTableSection::paint(PaintInfo&, LayoutPoint const&)	RenderBox::popContentsClip(PaintInfo&, PaintPhase, LayoutPoint const&)	B	RenderTableSection	t	rendering/RenderTableSection.cpp	mixed	yes
rendertree	RenderTableSection::paint(PaintInfo&, LayoutPoint const&)	RenderBox::pushContentsClip(PaintInfo&, LayoutPoint const&)	B	RenderTableSection	t	rendering/RenderTableSection.cpp	mixed	yes
rendertree	Style::AnchorPositionEvaluator::findAnchorForAnchorFunctionAndAttemptResolution(Style::BuilderState&, std::optional<Style::ScopedName>)	Style::BuilderState::anchorPositionedStates()	compose	Style	unattributed (free function, template or foreign class)		?	no
rendertree	Style::conversionDataFromBuilderState(Style::BuilderState const&, CSS::RangeZoomOptions)	Style::BuilderState::useSVGZoomRulesForLength() const	compose	Style	unattributed (free function, template or foreign class)		?	no
rendertree	computeRoundedRectForBoxShape(CSSBoxType, RenderBox const&)	RenderBox::marginBoxRect() const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	mapRepaintRectToOwnerCoordinates(LayoutRect, RenderView const&, RenderBox const&)	RenderBox::contentBoxRect() const	B		unattributed (free function, template or foreign class)		?	yes
rendertree	transparencyClipBox(RenderLayer const&, RenderLayer const*, TransparencyClipBoxBehavior, TransparencyClipBoxMode, WTF::OptionSet<PaintBehavior, (WTF::ConcurrencyTag)0>, LayoutRect const*)	RenderLayerBacking::paintsIntoWindow() const	B		unattributed (free function, template or foreign class)		?	no
rendertree	_ZNK7WebCore17CSSPrimitiveValue8switchOnIJZNS_5Style26convertNumericFromCSSValueITkNS2_7NumericENS2_6LengthIXtlNS_3CSS5RangeELd0000000000000000ELd7ff0000000000000ELNS5_22RangeParseTimeBehaviorE0ELS7_0ELNS5_16RangeZoomOptionsE1EEEfEEJEEET_RN	Style::BuilderState::setCurrentPropertyInvalidAtComputedValueTime()	compose		unattributed (free function, template or foreign class)		?	no
rendertree	_ZNK7WebCore17CSSPrimitiveValue8switchOnIJZNS_5Style26convertNumericFromCSSValueITkNS2_7NumericENS2_6LengthIXtlNS_3CSS5RangeELdfff0000000000000ELd7ff0000000000000ELNS5_22RangeParseTimeBehaviorE0ELS7_0ELNS5_16RangeZoomOptionsE1EEEfEEJEEET_RN	Style::BuilderState::setCurrentPropertyInvalidAtComputedValueTime()	compose		unattributed (free function, template or foreign class)		?	no
rendertree	auto RenderBlockFlow::markSiblingsWithFloatsForLayout(RenderBox*)::$_0::operator()<RenderBox>(RenderBox&) const	isSkippedContentRoot(RenderBox const&)	B	RenderBlockFlow	b4	rendering/RenderBlockFlow.cpp	mixed	no
rendertree	auto RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::Percentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::Percentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (	RenderBox::containingBlockLogicalHeightForContent(AvailableLogicalHeightType) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[00000000000000	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[00000000000000	RenderBox::containingBlockLogicalHeightForContent(AvailableLogicalHeightType) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::Percentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::Percentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (	RenderBox::containingBlockLogicalHeightForContent(AvailableLogicalHeightType) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[00000000000000	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[00000000000000	RenderBox::containingBlockLogicalHeightForContent(AvailableLogicalHeightType) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::Percentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::Percentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000	RenderBox::containingBlockLogicalHeightForContent(AvailableLogicalHeightType) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[0000000000	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalHeightUsingGeneric<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[0000000000	RenderBox::containingBlockLogicalHeightForContent(AvailableLogicalHeightType) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::Percentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS::Ran	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::Percentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS::Ran	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[0000000000000000], (do	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalWidthUsing<Style::MaximumSize>(Style::MaximumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[0000000000000000], (do	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::Percentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS::Ran	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::Percentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS::Ran	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[0000000000000000], (do	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalWidthUsing<Style::MinimumSize>(Style::MinimumSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[0000000000000000], (do	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::Percentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS:	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::Percentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS:	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[0000000000000000],	PositionedLayoutConstraints::~PositionedLayoutConstraints()	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	auto RenderReplaced::computeReplacedLogicalWidthUsing<Style::PreferredSize>(Style::PreferredSize const&) const::{lambda(auto:1 const&)#1}::operator()<Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[0000000000000000],	RenderBox::perpendicularContainingBlockLogicalHeight() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	bool RenderFlexibleBox::canComputePercentageFlexBasis<Style::FlexBasis>(RenderBox const&, Style::FlexBasis const&, RenderBox::UpdatePercentageHeightDescendants)	RenderBox::computePercentageLogicalHeight(Style::FlexBasis const&, RenderBox::UpdatePercentageHeightDescendants) const	L	RenderFlexibleBox	f	rendering/RenderFlexibleBox.cpp	mixed	yes
rendertree	bool RenderFlexibleBox::canComputePercentageFlexBasis<Style::PreferredSize>(RenderBox const&, Style::PreferredSize const&, RenderBox::UpdatePercentageHeightDescendants)	RenderBox::computePercentageLogicalHeight(Style::PreferredSize const&, RenderBox::UpdatePercentageHeightDescendants) const	L	RenderFlexibleBox	f	rendering/RenderFlexibleBox.cpp	mixed	yes
rendertree	bool RenderReplaced::replacedMinMaxLogicalHeightComputesAsNone<Style::MaximumSize, Style::MaximumSize>(Style::MaximumSize const&, Style::MaximumSize const&) const	RenderBox::hasAutoHeightOrContainingBlockWithAutoHeight(RenderBox::UpdatePercentageHeightDescendants) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	bool RenderReplaced::replacedMinMaxLogicalHeightComputesAsNone<Style::MaximumSize, Style::MaximumSize>(Style::MaximumSize const&, Style::MaximumSize const&) const	RenderBox::isBlockSizeResolvableForStretch() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	bool RenderReplaced::replacedMinMaxLogicalHeightComputesAsNone<Style::MinimumSize, Style::MinimumSize>(Style::MinimumSize const&, Style::MinimumSize const&) const	RenderBox::hasAutoHeightOrContainingBlockWithAutoHeight(RenderBox::UpdatePercentageHeightDescendants) const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	bool RenderReplaced::replacedMinMaxLogicalHeightComputesAsNone<Style::MinimumSize, Style::MinimumSize>(Style::MinimumSize const&, Style::MinimumSize const&) const	RenderBox::isBlockSizeResolvableForStretch() const	L	RenderReplaced	e	rendering/RenderReplaced.cpp	mixed	yes
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueI	CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueID)497> >::tuple	L		unattributed (free function, template or foreign class)		?	no
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueI	RenderBox::computeSizingKeywordLogicalContentHeightUsing(Style::MinimumSize const&, std::optional<LayoutUnit>, LayoutUnit) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueI	CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueID)497> >::tuple	L		unattributed (free function, template or foreign class)		?	no
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueI	RenderBox::computeSizingKeywordLogicalContentHeightUsing(Style::PreferredSize const&, std::optional<LayoutUnit>, LayoutUnit) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueI	CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueID)497> >::tuple	L		unattributed (free function, template or foreign class)		?	no
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueI	RenderBox::computeSizingKeywordLogicalWidthUsing(Constant<(CSSValueID)498>, LayoutUnit, LayoutUnit) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueI	RenderBox::computeSizingKeywordLogicalWidthUsing(Constant<(CSSValueID)500>, LayoutUnit, LayoutUnit) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueI	CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueID)497> >::tuple	L		unattributed (free function, template or foreign class)		?	no
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueI	RenderBox::computeSizingKeywordLogicalWidthUsing(Constant<(CSSValueID)498>, LayoutUnit, LayoutUnit) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueI	RenderBox::computeSizingKeywordLogicalWidthUsing(Constant<(CSSValueID)500>, LayoutUnit, LayoutUnit) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueI	RenderBox::computeSizingKeywordLogicalContentHeightUsing(Style::MinimumSize const&, std::optional<LayoutUnit>, LayoutUnit) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)340>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueI	RenderBox::computeSizingKeywordLogicalContentHeightUsing(Style::PreferredSize const&, std::optional<LayoutUnit>, LayoutUnit) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)7>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueID)	CSS::KeywordList<Constant<(CSSValueID)7>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueID)497> >::tuple	L		unattributed (free function, template or foreign class)		?	no
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)7>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueID)	RenderBox::computeSizingKeywordLogicalContentHeightUsing(Style::MaximumSize const&, std::optional<LayoutUnit>, LayoutUnit) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)7>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueID)	CSS::KeywordList<Constant<(CSSValueID)7>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueID)497> >::tuple	L		unattributed (free function, template or foreign class)		?	no
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)7>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueID)	RenderBox::computeSizingKeywordLogicalWidthUsing(Constant<(CSSValueID)498>, LayoutUnit, LayoutUnit) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)7>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueID)	RenderBox::computeSizingKeywordLogicalWidthUsing(Constant<(CSSValueID)500>, LayoutUnit, LayoutUnit) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) CSS::KeywordList<Constant<(CSSValueID)7>, Constant<(CSSValueID)498>, Constant<(CSSValueID)500>, Constant<(CSSValueID)503>, Constant<(CSSValueID)448>, Constant<(CSSValueID)502>, Constant<(CSSValueID)496>, Constant<(CSSValueID)	RenderBox::computeSizingKeywordLogicalContentHeightUsing(Style::MaximumSize const&, std::optional<LayoutUnit>, LayoutUnit) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::InsetEdgeSharedAdaptor<(CSSPropertyID)414>::computedValue<Style::extractCSSValue<(CSSPropertyID)414>(Style::ExtractorState&)::{lambda(auto:1&&)#1}>(Style::ExtractorState&, Style::InsetEdge const&, Style::extractCSSValu	RenderBox::containingBlockLogicalHeightForContent(AvailableLogicalHeightType) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::InsetEdgeSharedAdaptor<(CSSPropertyID)414>::computedValue<Style::extractCSSValue<(CSSPropertyID)414>(Style::ExtractorState&)::{lambda(auto:1&&)#1}>(Style::ExtractorState&, Style::InsetEdge const&, Style::extractCSSValu	RenderBox::containingBlockRangeForPositioned(RenderBoxModelObject const&, BoxAxis) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::InsetEdgeSharedAdaptor<(CSSPropertyID)422>::computedValue<Style::extractCSSValue<(CSSPropertyID)422>(Style::ExtractorState&)::{lambda(auto:1&&)#1}>(Style::ExtractorState&, Style::InsetEdge const&, Style::extractCSSValu	RenderBox::containingBlockLogicalHeightForContent(AvailableLogicalHeightType) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::InsetEdgeSharedAdaptor<(CSSPropertyID)422>::computedValue<Style::extractCSSValue<(CSSPropertyID)422>(Style::ExtractorState&)::{lambda(auto:1&&)#1}>(Style::ExtractorState&, Style::InsetEdge const&, Style::extractCSSValu	RenderBox::containingBlockRangeForPositioned(RenderBoxModelObject const&, BoxAxis) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::InsetEdgeSharedAdaptor<(CSSPropertyID)439>::computedValue<Style::extractCSSValue<(CSSPropertyID)439>(Style::ExtractorState&)::{lambda(auto:1&&)#1}>(Style::ExtractorState&, Style::InsetEdge const&, Style::extractCSSValu	RenderBox::containingBlockLogicalHeightForContent(AvailableLogicalHeightType) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::InsetEdgeSharedAdaptor<(CSSPropertyID)439>::computedValue<Style::extractCSSValue<(CSSPropertyID)439>(Style::ExtractorState&)::{lambda(auto:1&&)#1}>(Style::ExtractorState&, Style::InsetEdge const&, Style::extractCSSValu	RenderBox::containingBlockRangeForPositioned(RenderBoxModelObject const&, BoxAxis) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::InsetEdgeSharedAdaptor<(CSSPropertyID)448>::computedValue<Style::extractCSSValue<(CSSPropertyID)448>(Style::ExtractorState&)::{lambda(auto:1&&)#1}>(Style::ExtractorState&, Style::InsetEdge const&, Style::extractCSSValu	RenderBox::containingBlockLogicalHeightForContent(AvailableLogicalHeightType) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::InsetEdgeSharedAdaptor<(CSSPropertyID)448>::computedValue<Style::extractCSSValue<(CSSPropertyID)448>(Style::ExtractorState&)::{lambda(auto:1&&)#1}>(Style::ExtractorState&, Style::InsetEdge const&, Style::extractCSSValu	RenderBox::containingBlockRangeForPositioned(RenderBoxModelObject const&, BoxAxis) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::PrimitiveNumericOrKeyword<Style::LengthPercentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS::RangeParseTimeBehavior)0, (CSS::RangeParseTimeBehavior)2, (CSS::RangeZoomOptions)1}, float>, Co	RenderBox::computePercentageLogicalHeight(Style::MinimumSize const&, RenderBox::UpdatePercentageHeightDescendants) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::PrimitiveNumericOrKeyword<Style::LengthPercentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS::RangeParseTimeBehavior)0, (CSS::RangeParseTimeBehavior)2, (CSS::RangeZoomOptions)1}, float>, Co	RenderBox::computePercentageLogicalHeight(Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS::RangeParseTimeBehavior)0, (CSS::RangeParseTimeBehavior)2, (CSS::RangeZoom	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::PrimitiveNumericOrKeyword<Style::LengthPercentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS::RangeParseTimeBehavior)0, (CSS::RangeParseTimeBehavior)2, (CSS::RangeZoomOptions)1}, float>, Co	RenderBox::computePercentageLogicalHeight(Style::PreferredSize const&, RenderBox::UpdatePercentageHeightDescendants) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::PrimitiveNumericOrKeyword<Style::LengthPercentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS::RangeParseTimeBehavior)0, (CSS::RangeParseTimeBehavior)2, (CSS::RangeZoomOptions)1}, float>, Co	RenderBox::computePercentageLogicalHeight(Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS::RangeParseTimeBehavior)0, (CSS::RangeParseTimeBehavior)2, (CSS::RangeZoom	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::PrimitiveNumericOrKeyword<Style::LengthPercentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS::RangeParseTimeBehavior)0, (CSS::RangeParseTimeBehavior)2, (CSS::RangeZoomOptions)1}, float>, Co	RenderBox::computePercentageLogicalHeight(Style::MaximumSize const&, RenderBox::UpdatePercentageHeightDescendants) const	L		unattributed (free function, template or foreign class)		?	yes
rendertree	decltype(auto) Style::PrimitiveNumericOrKeyword<Style::LengthPercentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS::RangeParseTimeBehavior)0, (CSS::RangeParseTimeBehavior)2, (CSS::RangeZoomOptions)1}, float>, Co	RenderBox::computePercentageLogicalHeight(Style::UnevaluatedCalculation<CSS::LengthPercentage<CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (CSS::RangeParseTimeBehavior)0, (CSS::RangeParseTimeBehavior)2, (CSS::RangeZoom	L		unattributed (free function, template or foreign class)		?	yes
boxlayout	BitmapImageSource::colorSpace() const	DestinationColorSpace BitmapImageDescriptor::primaryNativeImageMetadata<DestinationColorSpace>(DestinationColorSpace&, DestinationColorSpace const&, BitmapImageDescriptor::CachedFlag, DestinationColorSpace (NativeImage::*)() const) const	B	BitmapImageSource	unattributed (free function, template or foreign class)		?	no
boxlayout	G4AnchorGeometry::computeAnchorRectRelativeToContainingBlock(WTF::CheckedRef<RenderBoxModelObject const, WTF::RawPtrTraits<RenderBoxModelObject const> >, RenderLayerModelObject const&, RenderBox const&)	RenderBox::contentBoxRect() const	B	G4AnchorGeometry	unattributed (free function, template or foreign class)		?	yes
boxlayout	Gradient::fill(GraphicsContext&, FloatRect const&)	GraphicsContextSkia::createFillPaint() const	B	Gradient	unattributed (free function, template or foreign class)		?	no
boxlayout	RenderBox::explicitIntrinsicInnerHeight() const	isSkippedContentRoot(RenderBox const&)	B	RenderBox	b1	rendering/RenderBox.cpp	mixed	no
boxlayout	RenderBox::explicitIntrinsicInnerWidth() const	isSkippedContentRoot(RenderBox const&)	B	RenderBox	b1	rendering/RenderBox.cpp	mixed	no
boxlayout	RenderBoxStageBundle::RenderBoxStageBundle(RenderStageServices&)	renderStageFamilyKey<RenderBoxPaintClient>	B	RenderBoxStageBundle	b1	rendering/RenderBox.cpp	mixed	no
boxlayout	RenderLayer::clearBacking(WTF::OptionSet<UpdateBackingSharingFlags, (WTF::ConcurrencyTag)0>, bool)	RenderLayerBacking::willBeDestroyed(WTF::OptionSet<UpdateBackingSharingFlags, (WTF::ConcurrencyTag)0>)	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
boxlayout	RenderLayer::clearBacking(WTF::OptionSet<UpdateBackingSharingFlags, (WTF::ConcurrencyTag)0>, bool)	RenderLayerCompositor::layerBecameNonComposited(RenderLayer const&)	B	RenderLayer	h	rendering/RenderLayer.cpp	mixed	no
boxlayout	RenderObject::isSkippedContent() const	isSkippedContentRoot(RenderBox const&)	B	RenderObject	a1	rendering/RenderObject.cpp	mixed	no
```

## Not done

Native crates N1/N2 and the Cargo/isolation proofs belong to later packages and need cargo on the container's PATH (the
G5 gate prints no native result). The remaining positive counts above stay until their owners land; G5's global gate is
RED by design.
