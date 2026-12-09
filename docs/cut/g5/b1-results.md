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
repaints). RenderBox.cpp went from 5747 to 2535 lines. 18 typed layout and 10 typed paint operations (28), 5 new outputs
(`owned/b1.txt`), 3 owned files edited, 0 caller handoffs. The registrar (`RenderBoxStageRegistration.cpp`) is compiled
directly into the Margen tools; no Engine.cpp change.

The typed handles are shared by the renderers of a services context (`RenderBoxStageBundle`, one per `RenderStageServices`,
held in RenderBox.cpp): a request resolves the renderer's services, then the bundle (the last-used one is remembered), then asks
the handle, which yields no client once its service was detached, shut down or replaced. A renderer bound to another context
resolves that context's bundle on its next request. RenderBox keeps its size (`SameSizeAsRenderBox` unchanged), no renderer
allocates anything on its first operation, `~RenderBox` is `= default`.

Missing capabilities: a required layout or paint operation without its service stops with a capability assertion (as in A1 and
A2). Entries with a truthful answer without a service give it, each with a stated reason:

- no layout service (no layout state exists): `removeFloatingOrOutOfFlowChildFromBlockLists` and
  `updateFloatPainterAfterSelfPaintingLayerChange` (no float lists), the layout half of the style notifications (no percent-height
  map, grid placement or shape-outside information to update), `shouldInvalidateContentWidths` (nothing is stretched);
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
| H | 1 | `maskClipRect`, `updateFloatPainterAfterSelfPaintingLayerChange` |
| B2 | 1 | `shouldComputeLogicalHeightFromAspectRatio`, `stretchesToViewport`, `hasAutoHeightOrContainingBlockWithAutoHeight` |

(Counted by a name search over the files of each package in G5-ownership.tsv: an upper bound, it does not tell overloads of other classes apart.
Callers of the virtual entries are not listed: they dispatch.)

Two of them are in files whose stage is rendertree by their packages' plans:

| Caller | Owner | What the owner must keep or confirm |
| --- | --- | --- |
| RenderLayer.cpp: `updateFloatPainterAfterSelfPaintingLayerChange`, `maskClipRect` | H | the first keeps its forwarding entry in RenderBox.cpp (it dispatches to the layout client, tolerant of no layout service); `maskClipRect` is a paint-TU definition: H calls it from its paint code |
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
  Sharing one bundle of typed handles per services context removed about 0.8 points of it (the allocation and removal per
  renderer; RenderBox also keeps its size).
- The dispatch itself costs about nothing: the no-dispatch variant (same code placement) is not faster than the dispatching one
  within noise (paired +0.70 / +1.47 / +0.89 / -0.11 % against +1.75 / +1.79 / +1.24 / +0.91 % on the layout fixtures; on the paint fixture the
  throwaway build was the slower, +2.03 % against +0.09 %). A direct-mapped cache of the resolved bundle (128 and 4096 entries)
  did not move the result either and was dropped (patches in build/opt-cache*.patch, not committed).
- What remains on the layout-heavy fixtures, about 1 point (paired +0.9 to +1.8 %, 10th percentile -0.4 to +2.1 %), is therefore code
  placement: the sizing algorithms no longer share a unified-source translation unit with RenderBlock*.cpp, RenderFlexibleBox.cpp
  and the other callers, so calls between them are no longer inlining candidates. A2 saw the same residual after moving 700 lines
  of RenderElement.cpp. The container has no profiler, so this attribution rests on the no-dispatch experiment, not on a profile.
  The rule "median above 2 % means remove hot-path overhead" was applied to what was measurable (the per-renderer allocation and
  hashing); the placement cost cannot be removed inside B1 without putting stage code back into rendering/ bundles or into a shared
  inline header that the callers' owners must include.
- Follow-up (owner G5 Z, as for A2): profile on a quieter or bigger host, and decide whether the boxlayout-stage translation
  units (a1, a2, b1, v and the later B3/B4/F/G/T ones) form one unified bundle of their own, which restores inlining between them
  without mixing stages.


## Not done

Native crates N1/N2 and the Cargo/isolation proofs belong to later packages and need cargo on the container's PATH (the
G5 gate prints no native result). The remaining positive counts above stay until their owners land; G5's global gate is
RED by design.
