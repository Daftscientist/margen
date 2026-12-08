# G5 A1 — renderer identity, lifetime and attachments

Author: GPT-6.1 Sol (Codex). Branch: g5-a1. G3 IR prerequisite:
01b8d1f45392985cbc9de6174f9e6ca6589fb510 (PR #26), already inherited by this
branch. Integration base: origin/rust-workspace fcb5bed1, merged in
2b22149f (merge, never rebase). The earlier controlled baseline at 0114119b
already included G6/G7 P0; the new merge adds G3 IS/IR/AN/MD/SV, G1 Z-D
relocations and G4 P0. Baseline provenance is kept explicit below.

## Implementation and ownership audit

The 14 existing A1 files are accounted for in a1-stages.tsv. Iterator headers,
RenderTreeOrder, mutation guards and RenderGeometryMap retain their topology
and geometry implementations. RenderObject keeps identity, node association,
parent/sibling links, applied-style access, invalidation flags, published
geometry and hit-test/selection geometry. Its public entry signatures remain.

Seventeen execution sites now use typed dispatch: four layout-family operations
(including assertion validation) and thirteen paint-family operations (including
conditional diagnostics). The iOS geometry helper and its same-line predicate
move together; their editing policy crosses DocumentEditing. A1 emits five owned files: two tree-side family/state headers, one boxlayout
TU, one paint TU and one integration-only registration TU. The implementation
TUs are marked @no-unify. The upper registrar is compiled directly into Margen
tool sources, preserving registration with static archive dead stripping.
There is no Engine.cpp bootstrap change.

Layout scheduling, the concrete Layout::Box association, line-direction
queries and iOS bidi selection quad reconstruction live in layout/algorithms/g5/a1/RenderObjectLayout.cpp. RenderObject
stores an abstract LayoutAttachment and cached typed service handles. The
attachment clears the reverse box association before renderer destruction and
on layout-service detach. The renderer never owns a concrete layout object.

Outline collection, damage execution, concrete compositing/layer identifiers,
view-transition notification, control-part destruction and upper diagnostics
live in paint/g5/a1/RenderObjectPaint.cpp. ControlPart ownership is hidden behind
an abstract destructor; the existing RenderBox compatibility operations remain
available from the upper implementation. No service registry owns a renderer
strongly. Layout attachments retain only a weak renderer reference and invalidate
it on detach even when the box is absent. Family-detach callbacks clear the
renderer-side cached handles so an explicitly rebound renderer uses its new
context. Detach invalidates lookup before callbacks and keeps the context
alive across callback execution.

Public geometry queries read the existing published values. Legacy static
border/text rectangle entry points retain their synchronous style/layout flush
in the upper TU; the new FromPublishedGeometry entries provide the tree-only
path. No required layout/paint execution is replaced with a successful no-op:
missing execution capabilities fail explicitly. Optional compositor layer IDs
are absent when painting is absent.

The text-control relayout-boundary check uses the existing renderer-kind flag
and RenderBox item flags, without including the flexible-layout implementation.
The SVG fragmentation lookup uses the same ancestor walk as
SVGRenderSupport::findTreeRootObject, without importing SVG painting support.

## P0b commits

- 5cf6be89 — P0b: A1 wiring. Alphabetical Sources.txt/Headers.cmake entries and
  direct Margen registrar inclusion; exact lines are in a1-wiring.txt.
- 5c7d55b9 — P0b: deliver typed family lifecycle callbacks on stage detach.
  Optional typed-family observers release opaque state on renderer/service
  detach while preserving the base-client callback order.

- 28f42690 — P0b: deliver typed family lifecycle callbacks without the base
  client (PR #49 review round). RenderStageServices::detachRenderer told a typed
  family of kind K about a detach only when the base client of kind K was
  installed; now it always does, and a per-kind flag stops it repeating what
  detachService already delivered. RenderStageServices.cpp and g5_plumbing.cpp
  only; no header or signature changes.

- e814341f — P0b: expose iOS bidi selection policy through DocumentEditing.
  One iOS-guarded boolean query, forwarding to the existing Editor policy; the
  disconnected-document adapter returns false. This keeps bidi selection quad
  reconstruction in boxlayout, without Editor or paint-service dependencies.

- 6ffe0ae5 — P0b: release block-flow line layout before stage detach.
  B4 owns RenderBlockFlow.{h,cpp}. A1 needs the narrow detachLineLayout()
  operation to destroy the existing line-layout owner while its reverse box
  association is valid. It introduces no invalidation or paint side effects.

## Handoffs to other owners

These commits touch files A1 does not own. Each is a request for the named
owner to accept or re-apply it; A1 does not rely on any of them staying in this
form beyond the stated need.

| Commit | Files | Owner | What the owner must keep or confirm |
| --- | --- | --- | --- |
| 885787fb "mechanically hand off relocated inventory paths" | docs/cut/G5-ownership.tsv, docs/cut/g5/p0-stages.tsv, docs/cut/G5-native-rendertree.sources (path fields only) | G5 P0/R lead | Path-only updates for the G2-R/G3 N1 moves. The lead may drop the commit and re-apply the map. |
| 6ffe0ae5 "P0b: release block-flow line layout before stage detach" | RenderBlockFlow.{h,cpp} (adds `detachLineLayout()`) | B4 (owns RenderBlockFlow) | B4 must keep this operation: A1's layout family calls it before the box association is released. A function body in an owner's file, not an interface change. |
| 9ddd1bac "G5 ownership: classify files landed by G3/G4" | docs/cut/G5-ownership.tsv, docs/cut/g5/p0-stages.tsv (17 new rows) | G3 (15 rows) and G2-R (2 rows: ScrollSnapOffsetsInfo.{h,cpp}) | Lead-approved. Owner and stage were chosen from the landing package's own design text; the owners can re-label them. |

## Source and include ownership

The package accounts for all 14 original files and its five declared outputs.
Only RenderObject.cpp/.h require changes among the existing files. The iterator,
mutation-guard, tree-order and geometry-map files retain pure topology/geometry
bodies. There are no mixed A1 source rows and no hidden C++ inputs. All five
new output paths are in owned/a1.txt; the complete map is a1-stages.tsv.

The current same-base A1-only compiler scan measures **59 -> 28** forbidden
pairs: B **33 -> 28**, L **25 -> 0**, compose **1 -> 0**, P **0 -> 0**.
Mixed sources: **14 -> 0**; hidden C++ inputs **0 -> 0**. Before scans the
14 original files; after adds the three native-stage outputs (17 inputs).
Both use the merged build's compiler flags. A compiler VFS overlay reads all
14 original files from origin/rust-workspace 4654c52e for before; no worktree
source or build object is replaced. File hashes are in
build/a1-resume-before/source-proof.json. The scan invokes the existing G5
include scanner with the package map and A1-containing object records only,
because the global ownership inventory rejects newly landed G3 files.
This is package evidence, not a global ownership/gate pass.

The 28 surviving pairs (TU -> header) occur in three TUs (8 layout, 10
RenderObject, 10 RenderGeometryMap) and 11 headers. All are transitive
dependencies through foreign headers (include chains in
build/a1-resume-after/include-chains.json; the pair list is regenerated by
`scripts/g5-native-includes.py --package a1 --report-only`, which writes
build/closure/g5/includes-a1.json). Each row has one accountable owner and a
count; the counts sum to 28.

| # | Headers (each reached from RenderObject.cpp, RenderObjectLayout.cpp and RenderGeometryMap.cpp unless noted) | Pairs | Owner | Remedy |
| --- | --- | --- | --- | --- |
| 1 | platform/graphics/NativeImage.h, through DocumentHost -> DragImage -> TextIndicator -> Image -> ImageAdapter | 3 | G6 (image bridge) | Split image metadata from concrete drawable ownership; DocumentHost consumers need only metadata. |
| 2 | platform/graphics/GraphicsContext.h, GraphicsContextState.h, GraphicsContextStateSaver.h, ImageBufferFormat.h, skia/SkiaGPUTypes.h, through LocalFrameViewBase -> FrameView -> ScrollView -> ScrollableArea -> Scrollbar -> ScrollbarTheme (geometry reaches the same five through RenderLayer -> PaintInfo) | 15 (5 x 3) | G6 (scrollbar/graphics bridge) | ScrollbarTheme and the graphics-context types move behind the scrollbar/graphics bridge. |
| 3 | platform/graphics/GraphicsLayerEnums.h, rendering/PaintInfo.h, rendering/RegionContext.h, through RenderLayer (RenderObject.cpp and RenderGeometryMap.cpp only) | 6 (3 x 2) | G5 H | H separates layer topology from paint state. |
| 4 | rendering/PaintPhase.h, through RenderBox -> RenderBoxModelObject -> RenderLayerModelObject | 3 | G5 A2 | A2 separates the layer-model paint contract; the header body is G6's. |
| 5 | rendering/GlyphDisplayListCacheRemoval.h, through RenderedPosition -> CaretRectComputation -> InlineRunAndOffset -> InlineIteratorBoxLegacyPath -> LegacyInlineTextBox (RenderObjectLayout.cpp only) | 1 | G5 I2 | I2 consumes the abstract cache invalidator the G6 font bridge supplies (the P0 observer). |

These are required coordinated cuts, not an allowlist or a declaration that
the strict G5 gate passes. No foreign file or gate classification was changed.

## Verification

Fresh evidence uses build/a1-resume-*.log and build/a1-resume-{before,after}/.
Earlier Dec 2 build/a1-final-* records are historical; their plumbing and
reftest results failed and do not establish parity.

Standalone syntax checks of RenderObject.cpp, RenderObjectLayout.cpp and
RenderObjectPaint.cpp pass on the merged tree. Build-only wrappers forcing
ASSERT_ENABLED and TREE_DEBUGGING also pass for all three TUs
(build/a1-resume-layout-syntax.log and build/a1-resume-early-syntax.log).
The assertion-only out-of-flow descendant check stays in boxlayout, and
upper document diagnostics use DocumentHost::isRootFrame.

The final linked build, plumbing, quick/full and gate evidence is in the
"Final verification" sections below.

## G5 A1 deviations

Resumed 2026-12-08 and merged origin/rust-workspace 4654c52e (merge
b745d06d; never rebased). The landed G3 RendererHandle/RenderObjectHandle,
NodeRendererInlines, DocumentRenderState, DocumentLayoutQueries and
ElementRendererFactory remain the DOM/render boundary; A1 adds no second
handle or DOM-side concrete renderer access. Their operations survive the
RenderObject merge unchanged. g1_plumbing.cpp merged without conflicts and
all upstream check functions remain whole.

No A1-owned source path appears in G2-R-moves.tsv. For current G5 metadata,
the mechanical caller-handoff updates exact path fields in G5-ownership.tsv,
p0-stages.tsv and the rendertree source manifest using that map and the
four data headers moved to dom by G3 N1. Metadata owner: G5 P0/R lead;
affected row owners remain G2-R (22 style values), D (three hit/scroll value
headers) and A2 (RenderPtr.h). Stages, symbol regexes, ownership and gate
logic are unchanged. Historical p0-baseline-* evidence remains untouched.
There are no non-owned engine caller edits in this resumption.

The initial G5 report attempt stopped with exit 2 at the obsolete
rendering/HitTestRequest.h input, before the relocated paths were handed off.
Cargo is absent in the container; no native Cargo test/isolation result is
claimed.

### Teardown ordering correction

The saved Dec 2 validation did not pass: G5 and G1 plumbing crashed, and the
full reftest canary failed. A local diagnostic signal handler and addr2line
resolved the old binary's crash to LayoutIntegration::LineLayout::~LineLayout
through RenderBlockFlow destruction and document teardown. LineLayout::flow()
reads rootLayoutBox()->rendererForIntegration(); A1 had cleared that reverse
association at willBeDestroyed before the derived member destructor ran.

Commits 6ffe0ae5 (minimal B4 interface) and bc4e375e (owned layout adapter)
release the existing line-layout algorithm through the typed layout family
before clearLayoutBox(). Registry invalidation still precedes callbacks;
renderer identity and abstract attachment teardown are preserved. No golden,
feature, harness, tolerance or gate rule is changed.

### Final verification (resumed 2026-12-08, merge 44156156 plus fix 5ff48f82)

Second teardown correction. After merging origin/rust-workspace (G4 P6 and
others; one Headers.cmake conflict, both sides kept) the G1 plumbing binary
still aborted and the full tier lost 186 tests with 236 crashes. addr2line
resolved it to RenderObjectLayoutAttachment::willDetach reached from
RenderStageServices::detachRenderer: Layout::Box::~Box calls clearLayoutBox()
while the renderer is already unregistered (detachRenderer invalidates lookup
before its callbacks), so detachLayout was skipped, the registry kept the
attachment and its CheckedPtr<Box> outlived the box. 5ff48f82 made
clearLayoutBox() call the attachment's willDetach itself; that delivered the hook
twice on most paths, and the review round (below) replaced it with a version
that delivers it exactly once.

Results on the merged head (logs build/a1-m3-*):
- Six Margen targets plus g1/g3_an/g4_p3/g4_p4/g4_p6/g5 plumbing build clean
  (a1-m2-build.log full rebuild; a1-m3-build.log incremental after the fix).
- All six plumbing binaries exit 0 (G1, G3 AN, G4 P3/P4/P6, G5).
- check-quick GREEN (480 golden, 484 current, 0 lost, 4 newly passing; F01-F28
  PASS). check-full GREEN (14876 golden, 14982 current, 0 lost, 106 newly
  passing; 0 crashes; F01-F29 PASS). Manifest deleted before the runs.
- G1 gate report-only: page 0 (unchanged). G2 gate report-only: seams 37 -> 0,
  plain 4.19 MB (improved by upstream, not attributed to A1). Layer includes:
  242 lower-layer objects, 0 violations (before: 213 objects, 378 violations
  on the older base).
- A1-only per-TU scan unchanged: 59 -> 28 pairs (B 33 -> 28, L 25 -> 0).
- scripts/g5-gate.sh --report-only exits 2 before and after: its tooling unit
  and isolation self-tests are GREEN, but the ownership inventory rejects
  unclassified files landed by other packages (RenderIntersectionObserver,
  RenderViewTransition, ScrollSnapOffsetsInfo, rendering/editing ...). Not
  A1-owned; owner is the G5 P0/R lead. Cargo is absent, so no native Cargo
  build, test or isolation run was possible.
- (Superseded: the review round below adds the dedicated teardown check.)

## Review round (PR #49 review, lead decisions): fixes and evidence

Findings map to commits on g5-a1 (head after this round: see the PR comment).

- M1, hot path: 78d4a9b0. layoutBox() is inline again (renderer -> stage state ->
  cached Layout::Box*), no out-of-line call and no hash lookup on read.
  RenderObjectStageState.h is a light header (typed clients forward-declared,
  bind() defined in RenderObject.cpp) so RenderObject.h can include it; the cache
  is written only together with the layout attachment. The per-renderer state
  allocation stays: nearly every renderer receives a box during layout, so lazy
  creation would save almost nothing and cost a branch on every read.
- M2, teardown: 8f97ec53 (A1) and 28f42690 (P0b). The stage state holds the
  attachment until its hook has run; willDetach releases it; clearLayoutBox()
  reaches the registry through a weak pointer to the services that hold the
  attachment, so the hook is delivered once whether the box dies before, during
  or after the renderer's detach. LayoutAttachment.h keeps its "exactly once"
  contract, now true; no P0 comment changes. New g5_plumbing check
  checkLayoutAttachmentTeardown covers the three orders plus whole-document
  teardown with observable counters (RenderObjectLayoutAttachmentCounters:
  created, detached, destroyed): detached == destroyed (once, never zero or
  twice), live attachments == boxed renderers (no leak), box back-pointer
  cleared. Demonstrated locally to fail (the breaks are not committed): the old
  renderer-lookup clearLayoutBox fails "afterDetach.detached ==
  afterDetach.destroyed"; a leaked reference in willDetach fails
  "before.detached == before.destroyed"; a registry that keeps the attachment
  aborts (the old dangling CheckedPtr).
- Low 3: NODELETE removed from setLayoutBox/clearLayoutBox (78d4a9b0).
- Low 4: typed family callbacks are delivered without the base client
  (28f42690, plumbing check "lifecycle->detaches == 1" fails without it). The
  live-renderer detachService behaviour is documented at its definition and at
  the layout family callback.
- Low 5: the no-stage-services crash is deliberate and documented at the detach
  call in RenderObject::willBeDestroyed (8f97ec53): repaint*, scheduleLayout,
  containerForRepaint and the tree dumps stop with RELEASE_ASSERT_WITH_MESSAGE
  ("... capability is unavailable") rather than become no-ops.
- Low 6: handoffs table above.
- Low 7: per-row counts and one owner each in the 28-pair table above.
- Low 8: stale lines removed.
- Lead-approved extra: 9ddd1bac classifies 17 files landed by G3/G4 so that
  scripts/g5-gate.sh --report-only no longer exits 2.

### Verification of this round (merged tree; origin/rust-workspace e5fd5fb0 merged,
no conflicts)

- Build: 13 targets (six Margen tools, six plumbing binaries, margen_g4_p7_theme)
  build clean; each code commit of the round also built alone.
- All six plumbing binaries exit 0, including the new g5 teardown check.
- check-quick GREEN: 480 golden, 484 current, 0 lost, 4 newly passing; F01-F29
  PASS. check-full GREEN: 14876 golden, 14982 current, 0 lost, 106 newly passing;
  F01-F29 PASS. Manifest deleted before each run. Golden lists untouched.
- Timing (shared build container, load average noted; the container is shared,
  so only the interleaved A/B is a controlled comparison):
  - margen_render, 320 KB layout-heavy fixture (260 blocks with inline text,
    floats, flex and tables), 240 runs each, A and B interleaved: median
    339.9 ms/run before (c222e25f) vs 334.2 ms after (-1.7%, min 290.5 vs
    279.8), load 6-9. An earlier 200-run pair on the pre-merge binary: 323.5 vs
    322.9 ms (-0.2%), load 10-16.
  - check-full reftest run (18120 tests, 2 workers): 161 s before (load about
    10); 118 s and 156 s after (load about 7 and 8-11). Whole check-full: 200 s
    before, 196 s on the second after run. Same 14982 passes in all runs.
- scripts/g5-gate.sh --report-only: exit 2 in 17 s before (ownership inventory
  rejected 17 unclassified files); exit 0 after (5 min), "RED (measured
  unfinished cuts)" with the head totals rendertree 13,629,083 plain bytes /
  823 init-aware seams, boxlayout 12,664,952 plain bytes / 180 seams, 5482
  forbidden pairs over 738 files; A1: 17 files, 0 mixed, 28 pairs (unchanged).
- G1 layer include gate: 244 lower-layer objects, 0 violations; G2 boundary: 10
  pairs into 7 headers (reported, not counted).
