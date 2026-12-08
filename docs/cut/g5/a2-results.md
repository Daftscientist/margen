# G5 A2 — renderer factory, applied style and execution hooks

Author: Claude Sonnet 5.5 (Claude Code). Branch g5-a2, based on origin/rust-workspace
607614e7; origin/rust-workspace 32fbbcca (G4 P9) merged (merge, never rebased).

## What changed

RenderElement and RenderLayerModelObject keep the renderer kind choice
(`createFor`), the applied style and style difference, layer topology and the
pseudo/anonymous structure. What they executed inline is split into three typed
families (rendering/stage/a2/RenderElementStageClients.h); the original bodies
moved unchanged and are reached only through the families. Public entry
signatures are unchanged.

| Family | Stage / file | Operations |
| --- | --- | --- |
| RenderElementLayoutClient | boxlayout, layout/algorithms/g5/a2/RenderElementLayout.cpp | `layout()` child recursion; layout-box style notifications (`LineLayout::containing/styleWillChange/rootStyleWillChange/updateStyle`); `getLeading/TrailingCorner`, `absoluteAnchorRect`, `absoluteAnchorRectWithScrollMargin`; text autosizing; the `layoutBox()` accessors |
| RenderElementPaintClient | paint, paint/g5/a2/RenderElementPaint.cpp | `paintAsInlineBlock`, `paintOutline`, `issueRepaintForOutlineAuto`, `repaintAfterLayoutIfNeeded`, the fixed-root-background compositor query; RenderLayerModelObject: `startAnimation`, `animationPaused/Finished`, `transformRelatedPropertyDidChange`, `suspendAnimations`, `hasAcceleratedCompositing`, `shouldPaintSVGRenderer`, `paintSVGClippingMask/Mask/EventRegion` |
| RenderElementStyleClient | compose adapter, paint/g5/a2/RenderElementStyle.cpp | the `Style::Resolver::styleForPseudoElement` call of `resolvePseudoElementStyle`; `G4AnchorScrollSnapshots::captureScrollSnapshots` after `layoutIfNeeded` |

Counts: 7 layout (2 of them text-autosizing, compiled out in this build), 15 paint and 2 style
operations (24 typed operations), 6 new outputs (owned/a2.txt), 4 owned files edited (RenderElement.{h,cpp}, RenderLayerModelObject.{h,cpp}) and 7 handoff headers. The registrar
(RenderElementStageRegistration.cpp) is compiled directly into the Margen
tools; no Engine.cpp change.

Cached handles live in a per-renderer `RenderElementStageState`, created on the
first execution request (RenderElement grew one pointer; the size static_assert
mirror was updated). A cached handle that no longer yields a client is rebound
once from the renderer's current services; `RenderElement::releaseStageHandles()`
is called by every family from `willDetachRenderer`.

Missing capabilities: a required layout/paint/style operation without its
service stops with a capability assertion (as in A1). Two entries have a truthful
answer without a paint service and give it: `hasAcceleratedCompositing()` is
false, and the layer-animation entries return early when the layer has no
backing (`layer()->isComposited()` is false, no service needed).

## G5 A2 deviations

- File paths: RenderPtr.h is dom/RenderPtr.h (G2-R/G3 N1 move; already in
  G5-ownership.tsv). No other A2 file is in G2-R-moves.tsv.
- Factory: G3's ElementRendererFactory (rendering/updating/ElementRendererFactory*)
  calls `RenderElement::createFor`, which already takes the supplied computed
  style and the `Element`; no second renderer handle was added. `createFor` stays
  in rendertree: the renderer kinds are rendertree's, and their constructors are
  the owners' (B/F/G/T/E/I1).
- Style resolution: G4 landed no renderer-level "resolve a pseudo-element style
  against a given parent style" operation (`DOMStyleLayer::resolvePseudoElementStyle`
  is the element-level cached one with different semantics). The compose-stage
  adapter in paint/g5/a2 is therefore a transitional G5 A2 implementation of
  `RenderElementStyleClient`; G4 may replace it by installing its own family.
- Not moved: `hasNonWhitespaceTextContent` (InlineWalker is I2's; moving it
  would make `setStyle` need a layout service in tree-only use);
  `RenderLayerModelObject::updateLayerTransform` (frame-view layout context, V);
  the four transient `s_was*` statics of RenderLayerModelObject (unchanged
  behaviour; they hold state only between `styleWillChange` and `styleDidChange`).
- `RenderElement::layoutBox()` is now defined in the layout TU. RenderInline
  (I1) still calls it, which shows as three new rendertree L edges: they are I1's
  coupling, previously hidden behind a rendertree definition.
- PaintPhase: RenderLayerModelObject.h forward-declares `enum class PaintPhase`;
  the seven headers that used it through RenderLayerModelObject.h include it
  directly (handoff below).

## P0b commits

- 2218d6dd "P0b: A2 wiring": Sources.txt (layout RenderElementLayout.cpp; paint
  RenderElementPaint.cpp, RenderElementStyle.cpp, all @no-unify), Headers.cmake
  (two rendering/stage/a2 headers), Margen/CMakeLists.txt (direct registrar).
  Exact lines in a2-wiring.txt. No interface-header (P0) change.

## Handoffs to other owners

| Commit | Files | Owner | What the owner must keep or confirm |
| --- | --- | --- | --- |
| 9c4ed3ed "Mechanically hand off the PaintPhase include" | RenderBox.h (B1), RenderTable.h (T), svg/RenderSVGResourceMarker.h, svg/RenderSVGViewportContainer.h (S1B/S2B), svg/RenderSVGModelObject.h, svg/RenderSVGRoot.h, svg/RenderSVGForeignObject.h (S1A) | the named packages | one `#include <WebCore/PaintPhase.h>` each, for `PaintPhase::` in default arguments; owners may replace the defaults and drop the include |

## Verification

Merged tree (origin/rust-workspace 32fbbcca merged, head as in the PR); logs
build/a2-*.log.

- Build: six Margen targets plus the g1/g3_an/g4_p1/p3/p4/p6/p9 and g5 plumbing
  binaries build clean (full rebuild, 316 steps, zero errors). Each moved TU also
  passes `syntax-check` with assertions forced on (`-UNDEBUG -DASSERT_ENABLED`,
  `ENABLE_TREE_DEBUGGING`) and with `ENABLE_TEXT_AUTOSIZING`, which the build
  leaves off.
- check-quick GREEN: 480 golden, 484 current, 0 lost, 4 newly passing; F01-F29
  PASS; every plumbing binary passes, including the extended g5 check.
- check-full GREEN: 14876 golden, 14982 current, 0 lost, 106 newly passing;
  F01-F29 PASS. Reftest manifest deleted before each run. Golden lists, harness
  and tolerances untouched.
- Plumbing (`checkRenderElementStages` in margen_g5_plumbing): integrated
  counters and real geometry; fake families on an explicit context (dispatch,
  answers only the fakes produce, revocation on detach, lifecycle once, rebind to
  the integrated families). Shown to fail on two uncommitted breaks:
  `absoluteAnchorRect` bypassing its client fails
  `anchorRects == before + 1`; a renderer that never rebinds aborts with the
  capability assertion (exit 134).
- `scripts/g5-gate.sh --report-only` (before: baseline objects at 607614e7;
  after: merged final objects, which also contain G4 P9, so bytes include
  upstream effects):

  | | before | after |
  | --- | --- | --- |
  | rendertree plain bytes | 13,635,257 | 12,868,881 |
  | rendertree init-aware seams | 823 (B 302, L 454, compose 65, P 2) | 819 (B 300, L 453, compose 64, P 2) |
  | boxlayout plain bytes | 12,671,126 | 11,863,321 |
  | boxlayout init-aware seams | 180 (B 172, compose 6, P 2) | 181 (B 172, compose 7, P 2) |
  | A2-only per-TU scan | 11 files, 131 pairs (B 52, L 76, compose 3), 11 mixed | 14 files, 92 pairs (B 49, L 41, compose 2), 0 mixed |
  | all packages, per-TU | 738 files, 5482 pairs | 741 files, 5380 pairs |

  Exit 0 both times, "RED (measured unfinished cuts)". Cargo is absent from the
  container's PATH for the native crate steps, so no native Cargo build, test or
  isolation result is claimed.
- Seam edges: rendertree removed 20, added 16; boxlayout removed 1, added 2.
  Removed: RenderElement::styleWillChange/styleDidChange to LineLayout (4),
  resolvePseudoElementStyle to Style::Resolver (2), styleWillChange to
  RenderLayerCompositor, RenderLayerModelObject::startAnimation to
  RenderLayerBacking, repaintAfterLayoutIfNeeded to shadowHorizontalExtent,
  OutlinePainter edges (9), RenderInline::collectLineBoxRects to LineLayout (2, I1; path change). Added: path changes in other
  owners' code (TextBoxPainter, BackgroundPainter, positionForRun via
  InlineIterator, owners I2/B2/D), three RenderInline to `RenderElement::layoutBox()`
  (I1), and the family-key tags below. The boxlayout `+2` and rendertree `+3` are
  `RenderElementStageState::bind` referencing `renderStageFamilyKey<...Client>`:
  a weak data tag whose address is its whole content, kept by the linker from an
  upper object. A1's `RenderObjectStageState::bind` has the same edges today. The
  fix belongs to P0 (define the keys non-templated in the P0 base); clang does not
  allow declaring a variable-template specialization without defining it, so A2
  could not pin them to a lower object (tried and reverted).
- G1 layer includes: 245 lower-layer objects, 0 violations. G2: 10 boundary
  pairs into 7 headers (reported for G2); the G2 gate report lists only style/
  and css files, none of A2's. No before run of the G2 gate was taken.

## Source and include ownership

All 11 original files and 6 new outputs are in a2-stages.tsv (17 rows, one
stage each; mixed 11 -> 0, hidden C++ inputs 0). The per-TU scan (rendertree/
boxlayout files only; the paint and compose outputs are upper stage):

| File | pairs |
| --- | --- |
| rendering/RenderElement.cpp | 34 (L 21, B 11, compose 2) |
| rendering/RenderLayerModelObject.cpp | 36 (L 20, B 16) |
| layout/algorithms/g5/a2/RenderElementLayout.cpp | 8 (B 8) |
| rendering/RenderObjectInlines.h | 7 (B) |
| RenderElementInlines.h, RenderElementStyleInlines.h, RenderLayerModelObjectInlines.h | 2 each (B) |
| RenderObjectDocument.h | 1 (B) |
| RenderElement.h, RenderLayerModelObject.h, RenderObjectStyle.h, dom/RenderPtr.h, stage/a2 headers | 0 |

Direct fixes: PaintPhase.h left RenderLayerModelObject.h; RenderElement.cpp no
longer includes OutlinePainter.h, RenderLayerCompositor.h, StyleResolver.h,
LayoutIntegrationLineLayout.h, the inline-iterator headers or LayoutElementBox.h;
RenderLayerModelObject.cpp no longer includes RenderLayerBacking.h,
RenderLayerCompositor.h or BlendingKeyframes.h; the stage headers carry no
forbidden include.

Surviving foreign edges (each reached through a foreign header, each with one
owner; no allowlist, no gate change):

| Edge | Owner | Remedy |
| --- | --- | --- |
| compose (2): RenderTreeUpdater.h, StyleTreeResolver.h through RenderTreeBuilderRuby.h (`createAnonymousStyleForRuby`) | G5 U (G4 P11 for the updater) | expose the ruby anonymous-style helper without the updater include |
| L (21) and B (11) in RenderElement.cpp: concrete renderer class headers that `createFor` constructs (RenderBlockFlow, RenderFlexibleBox, RenderGrid, RenderTable*, RenderListItem, RenderImage, RenderInline) and RenderLayer.h | B3/B4/F/G/T/I1/E (class headers), H (RenderLayer) | each owner removes layout/paint state from its class header |
| RenderLayerModelObject.cpp L (20) / B (16): RenderSVGText.h -> SVGTextChunk.h -> InlineIteratorSVGTextBox.h; RenderSVGResourceMasker.h -> ImageBuffer.h; RenderLayer.h | S1B/S1C/S2B (SVG resources/text), H | SVG owners drop the iterator and ImageBuffer includes from their headers |
| B (1-7) in the inline headers and RenderObjectInlines.h: LocalFrameViewBase.h -> FrameView/ScrollView/Scrollbar chain (GraphicsContext*, NativeImage, SkiaGPUTypes); Document.h -> DocumentHost -> DragImage -> NativeImage | G6 (scrollbar/graphics and image bridges) | as in A1's table |
| B (8) in the layout TU: the same G6 chains through RenderBlock.h/RenderBlockFlow.h | G6, B4 | as above |

The chain attribution for the compose pair is measured (compiler -H); the
class-header attribution is by direct include inspection.

## Not done

Native crates N1/N2 and the Cargo/isolation proofs belong to later packages and
need cargo, which this container lacks. The eight rendertree/boxlayout pairs
above stay positive until their owners land; G5's global gate is RED by design.
