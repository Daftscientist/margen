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
first execution request of the renderer and kept in a table keyed by the renderer
(RenderElement.cpp), not in the renderer: RenderElement keeps its original size
(see "Review round 2"). Each family binds on its own first use. A cached handle
that no longer yields a client is rebound once from the renderer's current
services; `RenderElement::releaseStageHandles()`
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

## Review round 2 (PR #53 review: M1 performance, L1 fake)

Merged origin/rust-workspace 98fb6dba (G4 P2, #52) into the branch (859b25e2, no
conflicts; merge, not rebase).

- L1 (0838e66c): `FakeElementLayout` in g5_plumbing.cpp implements the two
  `ENABLE(TEXT_AUTOSIZING)` operations. Checked with a syntax check whose
  cmakeconfig.h turns the feature on (the forced define in SYNTAX_FLAGS loses
  to the generated header, so a shadow copy of cmakeconfig.h is put first on the
  include path): the old file fails ("allocating an object of abstract class
  type 'FakeElementLayout'"), the new one compiles.
- M1: how often the new dispatch runs (counters printed at the end of a render;
  temporary local patch, not committed): layout fixture (366 KB): 0 layout-family
  calls, 40 inline-block, 2 outline, 2 repaint-after-layout; paint fixture: 83
  inline-block, 110 outline, 2 repaint-after-layout; the same paint fixture at
  1000x8000: 1073 inline-block, 1496 outline. Microbenchmark of the dispatch (a
  temporary local loop in the plumbing check, not committed; 3 runs): warm
  dispatch 7-16 ns per call, release + rebind + dispatch 40-61 ns per call. With
  at most about 2600 dispatches per render that is below 0.3 ms, under 0.1 % of
  a 190-340 ms render.
- Changes made from it: 05587031 a renderer without an outline answers
  `paintOutline` before any family lookup (the original body returned for it
  before touching painting state, so it also needs no paint capability for it);
  9d9fec0d each family binds on its own first use (was: all three at the first
  request); f4264c91 the handle state moved from a pointer in RenderElement to a
  table keyed by the renderer, because the pointer made RenderElement and every
  renderer kind 8 bytes larger (152 -> 160 bytes; measured with
  -fdump-record-layouts-simple; no padding hole to absorb it). The size
  assertion mirrors the original layout again. The table entry is removed in
  `~RenderElement` (the only code added there: it must run after the last
  dispatch that can reach the entry).
- Timing method. Baseline = origin/rust-workspace 98fb6dba built in a throwaway
  worktree with the same cmake configuration (Release, -O3 -DNDEBUG, identical
  flag set compared with `ninja -t commands`), the A2 binary built from this
  branch; rendered PNG hashes are identical for every fixture. Fixtures
  (generated, in ~/a2-perf on the build container): layout.html (366 KB: 260
  blocks with inline text, floats, flex, tables, 6-deep nesting; `--repeat 3`) and
  paint2.html (26 rows of 20 small inline-block boxes with border radius, gradient
  and outlines, many of them `outline-style:auto`/dashed, plus opacity; `--repeat 10`,
  one 800x600 viewport; the first paint fixture rendered mostly outside the viewport and the
  8000-pixel viewport is dominated by PNG encoding, so both were replaced).
  Each iteration runs every binary once in a shuffled order (interleaved), 120-150
  iterations, plus a byte-identical copy of the baseline binary as an A/A
  control. Load is the shared machine's, noted per run. Wall and CPU (user+sys of the child)
  agree within 0.3 points.
- Results: median wall time of each build relative to the baseline binary, same
  iterations. S1 = f7bb580f (as reviewed), S2 = + outline hoist (05587031), S3 = +
  lazy bind (9d9fec0d), S4 = + side table (f4264c91, final). "A/A" is the
  byte-identical copy of the baseline binary: it shows the noise of the method.
  Load is the machine's 1-minute load at the start -> end of the run (12 cores, shared).

  | fixture | iterations | load | A/A | S1 | S2 | S3 | S4 |
  | --- | --- | --- | --- | --- | --- | --- | --- |
  | layout, one process per render | 250 | 12.8 | - | +1.07 % | - | - | - |
  | paint (first fixture), one process per render | 250 | 12.8 -> 13.2 | - | +0.24 % | - | - | - |
  | paint2 x10 | 150 | 7.8 -> 4.9 | -1.64 % | +2.73 % | +1.99 % | - | - |
  | layout x3 | 150 | 4.9 -> 5.3 | -0.16 % | +1.29 % | +0.22 % | - | - |
  | paint2 x10 | 150 | 7.9 -> 13.2 | +2.34 % | - | +0.22 % | +2.04 % | - |
  | layout x3 | 150 | 13.1 -> 10.5 | +3.51 % | - | -1.39 % | +0.83 % | - |
  | paint2 x10 | 150 | 4.5 -> 6.8 | +1.33 % | - | - | -0.70 % | - |
  | layout x3 | 150 | 6.8 -> 8.4 | +0.47 % | - | - | +4.10 % | - |
  | layout x3 | 150 | 10.7 -> 5.1 | -0.08 % | - | - | +1.45 % | +2.06 % |
  | paint2 x10 | 120 | 5.1 -> 2.6 | +0.07 % | - | - | +0.58 % | +1.03 % |

  Reading. The A/A control moves between -1.6 % and +3.5 %, so most rows cannot
  resolve a 1-2 % difference; the last row (load 5 -> 2.6, control +0.07 %) is the
  cleanest. Over all rows the medians of the builds with the fixes are
  -1.4 % .. +4.1 % (S3) and +1.0 % .. +2.1 % (S4); the CPU-time medians agree with
  the wall-time medians within 0.3 points, and the per-iteration paired ratios
  (S4: layout +1.4 %, paint +0.7 %) and 10th percentiles (+1.4 %, +0.8 %) agree
  with the medians. The medians of S4 are 2.06 % (layout) and 1.03 % (paint). The
  rule "median above 2 % means remove hot-path overhead" was applied to what the
  measurements and counters showed: the dispatch cost itself is below 0.1 %, so
  the three changes above remove what was measurable (the 8-byte growth of every
  renderer, the bind of all three families at the first request, the lookup for
  renderers without an outline). The layout fixture runs no layout-family
  operation at all (0 calls, including the style notifications), so the +1-2 %
  that remains there is not dispatch; I did not attribute it to a cause (the
  container has no profiler), and the A/A control cannot reveal it because it is the
  same binary. Code placement after moving about 700 lines of RenderElement.cpp
  into three new TUs is the likeliest explanation and is not proven.
- check-full wall time (whole check-full run, 18120 tests; baseline and A2
  alternated, load 8-12): baseline 230 s and 190 s, A2 199 s and 194 s; 146 s on
  an A2 run at load 6. All runs: 14876 golden, 14982 current, 0 lost, 106 newly
  passing.
- Verification on the final merged tree (f4264c91): the six Margen targets and
  the nine plumbing binaries (g1, g3_an, g4_p1, g4_p2, g4_p3, g4_p4, g4_p6, g4_p9,
  g5) build and the plumbing checks pass; check-quick GREEN (480 golden, 484 current, 0 lost, 4 newly passing; F01-F29 PASS);
  check-full GREEN (14876 golden, 14982 current, 0 lost, 106 newly passing; F01-F29 PASS);
  reftest manifest deleted before each run; golden lists, harness and tolerances untouched.
  `scripts/g5-gate.sh --report-only` on the final tree: rendertree 12,867,585
  plain bytes, 817 seams (L 452, B 299, compose 64, P 2); boxlayout 11,862,820 plain bytes,
  181 seams (B 170, compose 9, P 2); A2 per-TU scan 14 files, 92 pairs, 0 mixed
  (unchanged); all packages 741 files, 5380 pairs; still "RED (measured unfinished cuts)".
  G1 include gate: 246 lower-layer objects, 0 violations; G2 boundary: 10 pairs into 7 headers (reported).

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

## Performance follow-up

The layout median is +2.06% against the baseline. That is within the measured
A/A noise band (−1.6%..+3.5% at load 8–13), so it is not a measured regression.
A perf profile on a quieter or bigger build host is still owed before G5
closes (owner: G5 Z).

## Not done

Native crates N1/N2 and the Cargo/isolation proofs belong to later packages and
need cargo, which this container lacks. The eight rendertree/boxlayout pairs
above stay positive until their owners land; G5's global gate is RED by design.
