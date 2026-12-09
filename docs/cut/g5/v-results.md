# G5 V — view model and layout lifecycle

Author: Claude Sonnet 5.5 (Claude Code). Branch g5-v. Based on origin/rust-workspace 98fb6dba
(G4 P2); origin/rust-workspace 7482cdb7 (G4 P11) merged (merge, never rebased). G5 A1 (#49) is merged
and is the pattern this package follows; A2 (#53, still in a fix round) is not merged and V does not use
any A2 interface.

## What changed

RenderView, LocalFrameViewBase and LocalFrameViewLayoutContext keep the viewport facts, zoom, scroll and
anchoring state, the layout milestones, the layout scheduling state and the invalidation bookkeeping. What
they used to execute inline is split into three typed families
(`rendering/stage/v/FrameViewStageClients.h`); the original bodies moved unchanged and are reached only
through the families. Public entry signatures are unchanged.

| Family | Stage / file | Operations |
| --- | --- | --- |
| FrameViewLayoutClient | boxlayout, `layout/algorithms/g5/v/FrameViewLayout.cpp` | `createViewLayoutState` (the Layout::InitialContainingBlock and Layout::LayoutState a RenderView owns), `layoutView` (the whole `RenderView::layout()` body), `performLayout` (the layout driver with its phases, `LayoutFrameScope`, the debug needs-layout checker, text autosizing), `createDetachedInlineContentStore` |
| FrameViewPaintClient | paint, `paint/g5/v/FrameViewPaint.cpp` | `createViewPaintState` (compositor + image quality controller), `paintView`, `paintViewBoxDecorations` (with the root-background helper), `paintContents` (frame view paint with its painting state), `layoutViewportOriginDidChange`, `hasExtendedBackgroundRectForPainting`, `extendedBackgroundRectForPainting` (TiledBacking) |
| FrameViewStyleClient | compose, `paint/g5/v/FrameViewStyle.cpp` | `forgetLastSuccessfulPositionOption` (the one place that needs a Styleable) |

Counts: 4 layout + 7 paint + 1 style = 12 typed operations; 3 opaque attachments with virtual destructors
(`RenderViewLayoutState`, `RenderViewPaintState`, `DetachedInlineContentStore`); 6 new outputs
(`owned/v.txt`); 3 owned classes changed (RenderView, LocalFrameViewBase, LocalFrameViewLayoutContext, six
files); the other 17 owned files are stage-classified without a code change. The registrar
(`FrameViewStageRegistration.cpp`) is compiled directly into the Margen tools; no Engine.cpp change.

Ownership of what the view classes held:

- `m_initialContainingBlock` / `m_layoutState` (UniqueRefs of Layout types) became one
  `std::unique_ptr<RenderViewLayoutState>` plus two cached raw references, so `initialContainingBlock()` and
  `layoutState()` stay two loads; they destruct at the same position as before (layout state before the initial
  containing block, after the later members).
- `m_compositor` / `m_imageQualityController` became one `RefPtr<RenderViewPaintState>`, created on first use by
  the paint service; the compositor is still destroyed before the image quality controller. `compositor()` and
  `imageQualityController()` are unchanged compatibility accessors (virtual calls on the state, no static edge).
- `LocalFrameViewLayoutContext::m_detachedInlineContent` (a list of `LayoutIntegration::InlineContent`) became an
  abstract store created by the layout service on first use; `detachInlineContent()` and
  `deleteDetachedInlineContentNow()` keep their signatures.
- Typed handles are cached per view in `FrameViewStageState` (revoked on service detach and rebound once from the
  document's current services, as in A2).

Stage classification of the 23 owned files (`v-stages.tsv`): rendertree: FrameView.{h,cpp}, FrameViewHost.h,
LayoutDisallowedScope.{h,cpp}, LayoutRepainter.{h,cpp}, LocalFrameViewBase.{h,cpp},
LocalFrameViewLayoutContext.{h,cpp}, RenderView.{h,cpp}, ScrollAnchoringController.{h,cpp},
ScrollbarUpdateScope.{h,cpp}, SubtreeScrollbarChangesState.{h,cpp}; boxlayout: LayoutScope.{h,cpp},
RelayoutScopeForScrollbarChange.{h,cpp} (their destructors run RenderBlock and RenderFlexibleBox layout
operations and every user is a Render* layout body).

## G5 V deviations

- Paths: none of the 23 V files is in G2-R-moves.tsv (the rows for `RenderViewTransition*` belong to G3 and G6).
  G3's RendererHandle, DocumentLayoutQueries and ElementRendererFactory are untouched; `RenderView::layoutBox()`
  stays A1's. The G4 P11 merge changed no V file.
- "Notifications to G1 interfaces": every notification V sends (`willDoLayout`, `didLayout`,
  `performPostLayoutTasks`, `adjustViewSize`, scheduling, milestones) already goes through FrameViewHost; V added
  no host operation and no P0b interface change. The only P0b commit is the build wiring.
- Layout driving moves to boxlayout (`performLayout` and everything it owns). `layout(bool)`,
  `interleavedLayout()`, scheduling, `didLayout`, the post-layout tasks, the layer-position flush and the
  SVG-transform batching stay in the layout context: they hold no layout algorithm, only scheduling and
  invalidation state that the host and the compose stage read. The legacy `RenderLayoutState` stack
  (`pushLayoutState`/`popLayoutState`/`layoutDelta`) also stays: `RenderLayoutState` is B4's class, and a family
  dispatch on every `LayoutStateMaintainer` would add an indirection to the per-block layout path for no gate
  benefit. It is a surviving foreign dependency owned by B4 (the stack type and its push/pop construction).
- Entries that need a service answer without one when the answer is truthful, and stop with a capability
  assertion otherwise (never a silent skip of a required operation):
  - no paint service: `usesCompositing()` is false, `setIsInWindow` and the compositing notifications
    (`willRecalcStyle`, `updateCompositingLayersAfterLayout`, `setTracksRepaints`, `resetTrackedRepaintRects`,
    `didRecalcStyleWithNoPendingLayout`) have no compositor to act on, tiled-backing queries answer "none";
    `layout()` / `paint()` / `paintBoxDecorations()` / `compositor()` / `imageQualityController()` /
    `paintContents()` (with a render tree) stop with "capability is unavailable";
  - no layout service: a view built without one has no initial containing block (`updateQuirksMode()` has nothing to
    update; `initialContainingBlock()`, `layoutState()` and `layout()` stop with an assertion);
  - `performLayout()` and `paintContents()` on a document whose first renderer has not been created yet (the
    services are attached with the first renderer) return exactly where the old bodies returned
    (`canPerformLayout()` false, "called paint with nil renderer").
- A paint-service detach on a live view revokes the cached handles but does not destroy the compositor; it dies
  with the RenderView, as before. Destroying it earlier would run `~RenderLayerCompositor` against layers whose
  backings H still owns; H releases `RenderLayer::m_backing` and this follows when H lands.
- Text autosizing (`ENABLE(TEXT_AUTOSIZING)`, compiled out in this build): `applyTextSizingIfNeeded` moved with
  the driver unchanged. Forcing the feature on fails to compile on the base commit too (`RenderElement::page()`
  was removed in G1); the failing line is `layoutRoot.page().textAutosizingWidth()` and needs a host query, which
  belongs to whoever re-enables the feature. Not introduced by V, not worked around.
- `LayoutIntegrationInlineContent.h` destroys `Vector<SVGTextFragment>` and relies on its includer to have
  included SVGTextFragment.h first (the layout context TU did so by accident). The layout TU includes it
  explicitly with a comment; the header's owner (L3) should include it itself.
- The new TUs are `@no-unify`. New outputs are declared in `owned/v.txt`, not as rows in G5-ownership.tsv (the gate
  rejects a path declared in both).
- `margen_g5_plumbing.cpp` gained one new check function (`checkFrameViewStages`); every existing check function
  is whole. A2's branch also extends this file (its own include lines and one check in `main`): the two merge
  textually and both sides must be kept.

## P0b commits

- 64d4443c "P0b: V wiring": Sources.txt (layout and paint, @no-unify), Headers.cmake (two rendering/stage/v
  headers), Margen/CMakeLists.txt (direct registrar). Exact lines in `v-wiring.txt`. No interface-header change
  and no change to any P0, A1 or A2 file.

## Handoffs to other owners

| Commit | Files | Owner | What the owner must keep or confirm |
| --- | --- | --- | --- |
| "G5 V: LayoutScope, LayoutRepainter and RelayoutScopeForScrollbarChange are boxlayout sources" and the follow-up that keeps LayoutRepainter low | docs/cut/G5-native-boxlayout.sources, docs/cut/G5-native-rendertree.sources (path rows only: LayoutScope.{h,cpp} and RelayoutScopeForScrollbarChange.{h,cpp} move to the boxlayout manifest) | G5 P0/R lead | The gate reads the stage of a manifest file from the manifest; the lead may drop the commit and re-apply the move in R. |

No engine caller outside the six V files changed, so there is no mechanical caller-handoff commit.

## Include ownership (per-TU scan, `g5-native-includes.py --package v`)

Before (base 98fb6dba): 23 files, 23 mixed, **175** forbidden pairs (B 108, L 67). After: 26 files (the 23
plus the layout TU and two stage headers; the paint and compose outputs are upper stage and are not scanned),
0 mixed, **100** pairs (**B 100, L 0**, compose 0, P 0). All 67 L pairs are gone: the layout, formatting-context and
LayoutIntegration headers left RenderView.cpp (ICB/LayoutState, layout body) and LocalFrameViewLayoutContext.cpp
(driver, inline content store, block-flow inlines); RelayoutScope and LayoutScope are boxlayout.

The 100 surviving pairs are all B, in 15 files, and all arrive through foreign headers; each has one owner and
none is a V include:

| Headers (pairs) | Reached through | Owner | Remedy |
| --- | --- | --- | --- |
| GraphicsContext.h, GraphicsContextState.h, GraphicsContextStateSaver.h, ImageBufferFormat.h, SkiaGPUTypes.h (11 each, 55) | LocalFrameViewBase.h -> FrameView.h -> platform/ScrollView.h -> ScrollableArea.h -> Scrollbar.h -> ScrollbarTheme.h; the TUs that include RenderBoxInlines.h reach LocalFrameViewBase.h the same way. `FrameView` itself derives from `ScrollView` | G6 (scrollbar/graphics bridge, as in A1's table) | ScrollbarTheme and the graphics-context types move behind the scrollbar/graphics bridge |
| NativeImage.h (12) | the same ScrollbarTheme -> GraphicsContext -> Image chain, and RenderView.h -> RenderWidget.h -> HTMLFrameOwnerElement.h -> Document.h -> DocumentHost.h -> DragImage.h -> TextIndicator.h -> Image.h | G6 (image bridge) | DocumentHost consumers need only image metadata; Image drawable ownership moves behind the bridge |
| PaintInfo.h, RegionContext.h, GraphicsLayerEnums.h (6 each, 18) | RenderLayer.h (FrameView.cpp includes it directly for `scrollableArea()`; RenderLayerInlines.h and RenderLayerScrollableArea.h reach it for the other TUs) | G5 H | H separates layer topology from paint state |
| PaintPhase.h (14) | RenderLayerModelObject.h, reached through RenderBox -> RenderBoxModelObject and through LocalFrameViewLayoutContext.h | G5 A2 / G6 | A2 forwards PaintPhase in its fix round; the header body is G6's |
| GlyphDisplayListCacheRemoval.h (1, layout TU) | RenderedPosition.h -> CaretRectComputation.h -> InlineRunAndOffset.h -> InlineIteratorBoxLegacyPath.h -> LegacyInlineTextBox.h | G5 I2 | I2 consumes the abstract cache invalidator the G6 font bridge supplies (A1's row 5) |

Total 55 + 12 + 18 + 14 + 1 = 100.

Cross-gate dependencies V knows about and does not own: `RenderLayerScrollableArea.cpp` (Q) includes
`LayoutScope.h` without using it (a rendertree TU including a boxlayout header once Q stages it); the callers of
`RenderLayoutState` (B4); `LayoutIntegrationInlineContent.h` (L3, see deviations).

## Hot-path measurement

The brief and the A1/A2 reviews ask for interleaved A/B on every indirection added to a layout or paint path.
Indirections V added on such paths: `RenderView::usesCompositing()`, `compositor()` and `imageQualityController()`
(one virtual call on the paint state; the image quality controller is called per image paint and per box
destruction), `initialContainingBlock()` and `layoutState()` (a null check), and one family call per
`RenderView::layout()`, `performLayout()`, `paintContents()`, `paint()` and `paintBoxDecorations()` (once per
layout or paint, not per box). `unregisterPositionTryBox` forwards but only runs for boxes with
`position-try-fallbacks`.

`margen_render`, baseline binary built at 98fb6dba against V's tip on the same base (before the merge), A and B
interleaved in alternating order, 240 runs each, parse + layout + paint of a fixture, shared container:

| Fixture | Median before | Median after | Delta | p25 / p75 before | p25 / p75 after | Load (1 min) |
| --- | --- | --- | --- | --- | --- | --- |
| 320 KB layout-heavy (260 blocks with inline text, floats, flex, tables) | 238.5 ms | 238.4 ms | -0.03% | 222.1 / 260.7 | 223.4 / 256.4 | 5.8-6.6 (median 6.2) |
| 2.5 MB: 1500 scaled data-URI images, 1500 positioned blocks with gradients | 204.4 ms | 202.4 ms | -1.0% | 197.5 / 219.5 | 196.7 / 222.0 | 5.2-6.5 (median 5.7) |

The merge brought no change to any V path (G4 P11 touches the compose stage), so the pre-merge pair stands. Both outputs are pixel-identical to the baseline (fnv1a of the PNG: `c942af32c2705e66` for the image fixture).
The differences are inside the run-to-run spread (the interquartile range is 15%): no measurable cost.

## Verification

Merged tree (origin/rust-workspace 7482cdb7 merged); logs under `build/` of the worktree.

- Build: six Margen tools (`margen_smoke`, `margen_render`, `margen_reftest`, `margen_features`,
  `margen_snapshot`, `margen_drive`) and the ten plumbing binaries build clean (merge rebuild: 188 steps, 936 s
  under load 9-11; zero errors). Every changed or new TU also passes `syntax-check` with assertions and
  `ENABLE_TREE_DEBUGGING` forced on, and with `ENABLE_ACCESSIBILITY_ANIMATION_CONTROL`; with
  `ENABLE_TEXT_AUTOSIZING` the only error is the pre-existing `RenderElement::page()` (deviations).
- All ten plumbing binaries exit 0 (G1, G3 AN, G4 P1/P2/P3/P4/P6/P9/P11, G5).
- `check-quick`: GREEN, 480 golden, 484 current, 0 lost, 4 newly passing; F01-F29 PASS; G1 include gate
  245 lower-layer objects, 0 violations (G2 boundary: 10 pairs into 7 headers, reported not counted).
- `check-full`: GREEN, 14876 golden, 14982 current, **0 lost**, 106 newly passing; F01-F29 PASS. Reftest manifest
  deleted before each run. Golden lists, harness and tolerances untouched.
- Plumbing (`checkFrameViewStages` in margen_g5_plumbing): the counters live in the upper TUs, so they only move when
  the lower entry really forwards. Checks: view layout state created by the layout service (counter) and the moved
  body gave the initial containing block the frame view's size (real geometry from `Layout::LayoutState`);
  a style change drives one more `RenderView::layout` and one more driver run, and the laid-out box is 90px wide;
  removing an inline block makes the layout service's store receive detached inline content (append counter) and
  draining it leaves nothing dangling; `paint()` moves the view-paint, decoration and frame-view paint counters;
  one paint state per view, with `compositor()` and `imageQualityController()` returning the state's objects;
  the CPU path has no compositing; tiled-backing queries go through the service and answer "none"; removing a
  position-try box makes the compose stage reset its Styleable (exactly one reset, set emptied); after
  `detachService(Paint)` the cached handle is revoked, the detached client is never called again, truthful answers
  are given and the layout and style clients stay available. Shown to fail on three uncommitted breaks (each
  bypasses one switch and was reverted): `paintBoxDecorations` calling its implementation directly fails
  `after.viewBoxDecorations > before.viewBoxDecorations`; `unregisterPositionTryBox` bypassing the compose family
  fails `positionOptionResets == before + 1`; `performLayout` bypassing the layout family fails
  `built.layoutDrives > layoutStart.layoutDrives`.
- `scripts/g5-gate.sh --report-only` (before: base 98fb6dba objects; after: merged tip; both exit 0, "RED
  (measured unfinished cuts)"; the base moved between them by G4 P11, so the "base 7482cdb7" column is the
  merged base without V):

  | | base 7482cdb7 (merged base, no V) | V tip |
  | --- | --- | --- |
  | rendertree plain bytes | 13,642,165 | 13,616,511 |
  | rendertree init-aware seams | 821 (B 301, L 453, compose 65, P 2) | 811 (B 297, L 446, compose 66, P 2) |
  | boxlayout plain bytes | 12,678,051 | 6,582,104 |
  | boxlayout init-aware seams | 181 (B 171, compose 8, P 2) | 182 (B 171, compose 9, P 2) |
  | core layout-cut report (seams / after-cut) | 316 / 12.40 MB | 303 / 12.39 MB |
  | core backend report (seams / after-cut) | 153 / 13.05 MB | 148 / 13.03 MB |
  | core plain | 13.64 MB | 13.62 MB |
  | V-only per-TU scan | 23 files, 23 mixed, 175 pairs (B 108, L 67) | 26 files, 0 mixed, 100 pairs (B 100, L 0) |
  | all packages, per-TU | 738 files, 5482 pairs (B 3537, L 1911, compose 34) | 741 files, 5412 pairs (B 3529, L 1849, compose 34) |

  The boxlayout plain closure halves on the same base; I did not trace the mechanism beyond the removed
  RenderView-to-LayoutState edges (the layout roots no longer reach the view model's paint and compositor code through
  `RenderView`), so the number is a measurement, not a claim about a specific cut. The boxlayout `+1` compose edge, and
  the rendertree L, B and compose edges from `FrameViewStageState::bind`, are the weak family-key data tags
  (`renderStageFamilyKey<...>`) that A1 and A2 report as well: the key's address is its whole content and the
  fix belongs to P0 (non-templated keys in the P0 base).

  Cargo is absent from this container's PATH for the native-crate steps, so no native Cargo build, test or
  isolation result is claimed (the gate's tooling and isolation self-tests are GREEN).
- Seam edges: every edge whose source is a V symbol is gone from the layout-cut and backend reports. Removed
  (layout-cut report): `RenderView::RenderView` to `LayoutState` construction, `InitialContainingBlock`'s
  constructor and the four `LayoutIntegration::*` formatting-context entry points (6),
  `RenderView::paintBoxDecorations` to `RenderLayerCompositor` (constructor and
  `rootBackgroundColorOrTransparencyChanged`) and `RenderLayerBacking::paintsIntoWindow` (3), `RenderView::layout()` to
  `LayoutState::ensureGeometryForBoxSlow`, `~RenderView` to `~LayoutState`, `RenderView::compositor()` and
  `LocalFrameViewBase::setNeedsCompositingGeometryUpdate` to the compositor (13 in all, 5 of them in the backend
  report). Added: none with a V source.
- G1 layer include gate: 245 lower-layer objects, 0 violations; G1 link gate GREEN (0 PAGE cuts in dom, style, render and css). G2 report (report-only, exit 0): css 0 seams, 4.19 MB plain; resload 43 seams, 22.58 MB plain / 2.66 MB after cuts, "RED" as on the base (no V file is in its set); the G2 include list names only style/ and css/ files.
