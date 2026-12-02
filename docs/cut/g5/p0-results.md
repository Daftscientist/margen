# G5 P0 results: contracts, ownership, gate tooling

Current PR #22 review-fix verification and commit mapping: [p0-review-results.md](p0-review-results.md), on the merged ddc2c673 base. Sections 5–7 below retain the original 1ea8aa34 baseline; use the review report for current results.

Branch g5-p0, merged with origin/rust-workspace 4054e9a0 (G1 Z-C, G2 P1). Design and package plan imported unchanged as docs/cut/G5-design.md and G5-packages.md; raw design measurements as docs/cut/g5/p0-baseline-*.

## 1. What P0 provides

| Item | Files |
|---|---|
| Base contracts (rendertree side, no upper includes) | rendering/stage/RenderStageServices.{h,cpp}, RenderLayoutClient.h, RenderPaintClient.h, RenderCompositingClient.h, RenderInvalidationClient.h, RenderControlMetrics.h, LayoutAttachment.h |
| Native C ABI v1 (N1/N2 implement) | rendering/stage/RenderTreeNativeAPI.h, BoxLayoutNativeAPI.h |
| Integration-only upper registrar | paint/g5/p0/G5IntegratedStageRegistration.cpp, compiled directly into every Margen tool (margen_COMMON_SOURCES), in neither native manifest |
| Plumbing test | Margen/g5_plumbing.cpp, target margen_g5_plumbing (EXCLUDE_FROM_ALL, -Werror) |
| Gate tooling | scripts/g5-gate.sh, g5-native-includes.py, g5-audit-isolation.py, g5-list-deps.sh |
| Ownership and stage maps | docs/cut/G5-ownership.tsv (every current rendering/ and layout/ file plus P0's new files: one owner), g5/p0-stages.tsv (one stage per file; 513 `mixed` until their package splits them), G5-native-{rendertree,boxlayout}.sources (candidate manifests) |
| Body/virtual inventory | g5/p0-body-inventory.tsv (brace sites per file), g5/p0-virtual-inventory.tsv (2611 virtual declarations), g5/p0-inventory-summary.json (per package) |
| Edge inventory | docs/cut/G5-couplings.tsv: the 430 distinct measured source/target pairs, each with a proposed owner |
| Cross-gate reservations | g5/p0-reservations.json, g5/p0-roots.json |
| Shared build insertions | g5/p0-wiring.txt, applied in the single "P0b: G5 wiring" commit |

## 2. Contract decisions (updated after PR #22 review)

- **Per-tree context.** RenderStageServices is ref-counted per tree/document. Base services can attach after renderer binding. A second live install returns Busy; after first use, detachment does not permit replacement. Dispatch tables remain immutable and are registered once per typed family. See p0-late-capabilities.md. Package families derive from RenderStageClient and are installed through `installFamily<Family>()`, keyed by the address of a per-type variable template: typed, no strings, no central list. A package declares its family header in rendering/stage/<pkg>/ and never edits these base headers.
- **Hot path.** `family<Family>()` returns a RenderStageFamilyHandle that a renderer caches at creation/binding. A call checks the weak context and optional capability, then reads a stable cached typed slot and calls directly. An initially absent slot observes later installation; capability-gated handles are revoked on detach. No family-map lookup per call.
- **No-service behaviour.** `require(kind)` returns MissingLayout/MissingPaint/MissingCompositing/MissingInvalidation/MissingControlMetrics, or Detached after shutdown. Public entry points must surface these; nothing substitutes a default success. A renderer without paint services stays inspectable.
- **Reentrancy.** RenderStageExecutionScope: a nested execution on the same tree returns Busy; first use seals only that capability against replacement. Other services can still attach later.
- **Free lookup before A1/A2/V.** `renderStageServices(const Document&)` and `renderStageServices(const RenderObject&)` work for ordinary integrated renderers through P0 bootstrap hooks in creation and both immediate/deferred teardown paths. One context is retained per document while automatically bound renderers live. Explicit native callers retain RAII scopes/bindings. No new renderer members or Document/renderer owning references are needed. See p0-bootstrap.md.
- **Teardown order.** detachRenderer: remove the lookup first; then invalidation, compositing, paint and layout `willDetachRenderer`; then the layout attachment's `willDetach` while the renderer is alive; then release. shutdown: unregister the document, detach every renderer in that order, then drop families and clients. Cached family handles go null after shutdown.
- **Opaque state.** LayoutAttachment and RenderCompositingAttachment are AbstractRefCounted with virtual destructors. rendertree never sees Layout::Box, backing or compositor types.
- **Native ABI v1.** Versioned input structs with struct_size, opaque handles, never-reused tree-scoped renderer ids, LayoutUnit raw values (1/64 px), explicit status codes (MISSING_LAYOUT, NEEDS_LAYOUT, BUSY, BUFFER_TOO_SMALL, ...). The fragment read is all-or-nothing per geometry version. Attaching boxlayout retains the tree, and detach releases it last. rendertree has no reference back, so there is no cycle.
- **Integrated registrar.** It registers one immutable installer from a static initializer in a TU compiled directly into each tool, never through an unreferenced archive member. `createIntegratedRenderStageServices(Document&)` builds per-tree clients that forward to today's virtual layout()/paint(). P0's normal renderer-creation hook now acquires it for integrated pages, with defined immediate/deferred teardown and no A1/A2/V prerequisite. Legacy layout/paint behavior remains unchanged; Engine.cpp is untouched.

## 3. Reconciliation with G3, G4 and G6 (lead decisions needed)

The open G3/G4/G6 P0 branches were read but not touched. Reservations are recorded in p0-reservations.json. The gate treats a new file in a reserved path as foreign-owned: it never becomes a G5 native input and does not break the coverage check.

1. **G3 IR edits two G5/G4 headers.** g3-packages.md IR owns additive edits to `rendering/RenderObject.h` (RendererHandle as first base, forwarding virtuals, an elementStateDidChange default) and `rendering/RenderTheme.h` (FormControlTheme base). G5 ownership gives RenderObject.h to A1, and RenderTheme.h goes to G4 P7 then G6. **Decision needed:** serialize them. Recommendation: G3 IR's additive base-class edit merges first, and A1 (and G4 P7 for RenderTheme.h) rebase onto it. Neither gate rewrites the other's lines.
2. **G3's new rendering/ files** (ElementRendererFactory*, including g3-p0's open ElementRendererFactory.{h,cpp}; DocumentUpdateDriver.*; RenderDOMServices.*; RenderDocumentExtension.*; *DOMUpdates.cpp) are reserved to G3. G5 R classifies their bodies by stage after they merge. U (builders) consumes the factory and does not edit it.
3. **G4's new adapter paths** (rendering/style-inputs/, anchors/G4*, style-images/G4StyleImageClient*, line/G4InlineTextBoxStyle*, grid/G4GridPositionsResolver*) and RenderTreeUpdater* are reserved to G4, as confirmed by the lead.
4. **G6** owns platform/graphics, image-decoders, InlineContentPainter and SVGTextBoxPainter. By lead decision N1/N2 wait for G6 Z (gfxtypes, textshape, imgcodec). Image sizing comes from imgcodec header parsing.
5. **Layout root.** The design's `FlexFormattingContext::layout(` root alternative never matched a global symbol: the design's 5 layout roots were LayoutState x2, BFC, IFC and TFC. The G5 gate checks every root expression separately and fails closed. Its roots (p0-roots.json) use `LayoutIntegration::FlexLayout::layout(`, the flex driver. The legacy reproduction keeps the design's union regex unchanged.

## 4. Gate tooling (design section 4)

- `scripts/g5-gate.sh [--report-only]` (BUILD_DIR, default build/g1; private build/closure/g5/; flock per worktree). It runs, in order: the self-test, the isolation audits for any existing native crate, then the link gate plus the per-TU include audit. counts.json records root matches, plain/init-aware/after-cut bytes, per-category seams with every edge, unresolved upper symbols, per-package include counts, unified-bundle coverage and graph provenance.
- **Fail-closed paths** (exit 2 even with --report-only):
  - a missing or empty archive or archive member;
  - a stale object (a dependency newer than its object);
  - a graph changed during the run;
  - an empty, escaping or duplicate manifest, or one containing paint/, compose/ or the registrar;
  - an unclassified rendering/ or layout/ file;
  - a root expression with no match, or a forbidden root;
  - the 6000-seam cap, or an incomplete legacy report;
  - a native crate without a current isolation audit.
- **Link gate.** It uses a private graph, which is regenerated whenever the archive member list, an object's mtime/size, the build or source root, or a script hash changes. Its traversal is init-aware: it follows the static initializers of reached objects and records the plain-versus-init delta. Forbidden sets: rendertree = P ∪ B ∪ compose ∪ layout namespaces ∪ boxlayout-stage bodies. boxlayout = P ∪ B ∪ compose. Body ownership comes from the exact per-object source lists, not basename group_of(). Unified objects count only when every input has one stage.
- **Native graph.** Current Cargo staticlibs, rlibs and native archives form a separate C ABI graph with archive/member/package ownership and hashes. Integrated legacy-root measurements remain in the parity graph. See p0-native-graphs.md.
- **New output ownership.** A package adds docs/cut/g5/owned/<pkg>.txt and its own stage fragment; the central table stays exclusive to base files. Declared native outputs join per-file include scans. See p0-owned-outputs.md.
- **Include audit.** The per-TU scan uses the real WebCore compile command with -MM. It maps copied PrivateHeaders back to their sources by content and fails on unmapped ones. It also reports hidden .cpp inputs, mixed sources and mixed unified bundles. `--package PKG` filters to one package.
- **Isolation.** g5-audit-isolation.py serializes its isolated build/test, direct inspection and hashing with the shared machine-wide isolation lock. Existing check-isolation.sh is unchanged. Its own isolated Cargo build/test emits JSON identifying all current executables, including freshly validated cache hits. It directly scans defined and unresolved symbols in every exact binary, requires nonzero passing tests, records input/executable/native-archive hashes, and checks one-way boxlayout → rendertree and build scripts that reach webkit/, an engine build dir, libWebCore or Skia. g5-list-deps.sh lists links, path dependencies, build-script link lines, ldd, defined WebCore classes and undefined symbols.
- **Self-test** (`g5-native-includes.py --self-test`): empty, missing and forbidden roots; an initializer-only upper edge; seam cap exhaustion; a stale object and an archive member without deps; a mixed unified bundle; an unsplit file; a foreign file inside a stage bundle; empty, upper, duplicate and escaping manifests.
- G1/G2 tools are unchanged. G5 loads symbol-closure.py helpers read-only and uses the G1 data policy from check-layer-includes.py.

## 5. Baseline (this branch, build/g1 at 1ea8aa34, merged base 4054e9a0)

Legacy reproduction: symbol-closure.py with the design's exact roots and regexes, on G5's private graph (777 objects: the design's 776 plus the new exclusive RenderStageServices.cpp.o; 31.3 MB).

| Report | Design (9a941945) | Now | Explanation |
|---|---:|---:|---|
| core plain | 22.47 MB, 4 roots | **18.96 MB**, 4 roots | G1 Z-C removed 5 of the 6 page seams. The plain closure now equals the old after-P-cut size (18.96). |
| core P seams | 6 | **1** | Remaining: CachedImage::unclampedImageSizeForRenderer → SVGImage::resolvedIntrinsicSize (S1: G1 Z-C/G2 resource closure, then G6 imgcodec sizing) |
| core P∪B seams | 216 / 18.37 MB | **211** / 18.37 MB | −5 page seams, backend set unchanged |
| core P∪B∪L | 421 / 17.73 MB | **416** / 17.73 MB | same −5 |
| layout plain | 22.58 MB, 5 roots | **19.05 MB**, 5 roots | same Z-C effect |
| layout P | 6 | **1** | same seam |
| layout P∪B | 213 / 18.46 MB | **208** / 18.46 MB | −5 |

G5 strict gate (new, init-aware, complete edge sets rather than shortest-path seams), report mode, **RED as expected**:

| Stage | Plain | Init-aware | Init delta | After cuts | Forbidden edges |
|---|---:|---:|---:|---:|---|
| rendertree (core roots) | 18,962,357 B | 22,492,115 B | 3,529,758 B | 11,338,699 B | 711: L 468, B 155, compose 86, P 2 |
| boxlayout (layout roots incl. FlexLayout) | 19,050,911 B | 22,603,736 B | 3,552,825 B | 11,192,452 B | 236: B 148, compose 86, P 2 |

Each stage's 2 P edges are as follows. Every edge is in build/closure/g5/counts.json.
- `CachedImage::unclampedImageSizeForRenderer → SVGImage::resolvedIntrinsicSize`: the legacy seam above. Owners: G1 Z-C/G2 resource closure, and G6 imgcodec for backend-free sizing.
- `.text.startup` of UnifiedSource-page-7.o → `PageRuntimeServicesProvider::registerOnce`: **initializer-only**, so the legacy non-init traversal cannot see it. The closure reaches a page model file bundled with PageRuntimeServicesProvider.cpp, and that object's static initializer registers the page runtime. This is the page-bundle artifact PR #20 reported. Owner: G1 Z-D (model relocation/bundling). G5 needs no source change.

Per-TU includes over both candidate manifests: **735 files, 0 runtime (P) pairs** (same as the design's 0), 5518 forbidden file/header pairs (B 3547, L 1936, compose 35), 513 mixed inputs, 0 hidden .cpp inputs. The rendering/layout objects are 43 unified bundles plus the exclusive stage object, 340 compiled sources in all. 32 bundles are mixed; the stage object is single-stage rendertree. P0's own files have 0 pairs. Per-package counts are in counts.json.

Bundle-attributed paint-header inventory: the design's method is Ninja dependency records of the rendering/ and layout/ objects, matched against the design's exact 45-header set. The result is **587** (rendering 510 in 32 objects, layout 77 in 11). All 43 objects have exactly the baseline's source list and header set, and the new RenderStageServices.cpp.o includes none of the 45 headers.

The first wiring put RenderStageServices.cpp inside the unified rendering list. That shifted one file in each of bundles rendering-20 to -32, which cost 7 bundle-mate pairs (580) without any include changing. The final wiring marks it `@no-unify`. It is now its own exclusive rendertree object, and every existing bundle keeps its sources, so the other packages' before/after attributions stay valid.

`symbol-closure.py --why 'RenderStage|LayoutAttachment|IntegratedRenderStage|renderStageServices'` from the core roots reports **no path**. No P0 code is in either measured closure, and integrated behaviour is unchanged.

## 6. Verification (final tree 1ea8aa34)

- **Build.** The six Margen targets and margen_g5_plumbing build. There are no warnings in P0 files.
- **Plumbing.** margen_g5_plumbing: `G5 plumbing GREEN: typed dispatch, per-tree state, missing capabilities, reentrancy, attachment ordering, weak lifetime, integrated layout`.
- **Quick tier** (fresh manifest): golden 480, current 484, 0 lost, GREEN. Features 29/29 (F01-F29), GREEN.
- **Full tier:** golden 14876, current 14982, 0 lost, GREEN. Features 29/29, GREEN.
- **Golden data.** tests/, check-quick.sh and check-full.sh are unchanged against origin/rust-workspace.
- **G5 gate** (`--report-only`): RED as expected, with the counts above. **Strict mode is RED**: unfinished cuts, and native crates absent until N1/N2.
- **G1 gate** (`--report-only`): link gate GREEN, 0 PAGE cuts for dom, style, render and css, and the axregion exception holds. Includes: 212 lower-layer objects, 378 violations. The merged base (PR #20) had 211 / 378. The +1 object is the new exclusive RenderStageServices.cpp.o, which has 0 violations. Bundles are identical to the base, so no existing object changed.
- **G2 gate** (`--report-only`): css 37 seams, 4.20 MB plain, 4.01 MB after cuts; resload 48 seams, 22.47 MB plain, 2.71 MB after cuts. The link gate is RED, as on the base. Includes: 271/408 files, 18863 violations. P0 adds no code reachable from G2 roots and changes no existing bundle, so these are the base values. They also equal an earlier run on this branch.

## 7. Unresolved, with owners

- The 513 mixed files and the 32 mixed bundles: the G5 source packages A1 to U, listed per package in counts.json.
- P seam CachedImage → SVGImage::resolvedIntrinsicSize: G1 Z-C/G2 resource closure, then G6 imgcodec sizing.
- Init-only P edge UnifiedSource-page-7 → PageRuntimeServicesProvider::registerOnce: G1 Z-D.
- B and compose edges in both stages: G5 packages (renderer-side bodies), G6 (bridges and painters), G4 (compose/style resolution).
- G3 IR's edits to RenderObject.h and RenderTheme.h: lead serialization decision (section 3).
- Native crates and isolation: N1/N2 after G6 Z (lead decision).
