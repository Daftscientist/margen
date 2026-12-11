# G5 design: independent render tree and box layout

Design only, 2026-12-01. No engine implementation or repository commit was made. Gate: docs/CUT-PLAN.md, G5; the Scope rule applies in full. Companion: ~/briefs/g5-packages.md. Raw measurements, proposed exclusive ownership and the complete measured edge inventory: ~/briefs/g5-files/.

## 0. Result and boundary

Produce two independently buildable native crates:

- **rendertree** owns renderer identity, parent/child structure, node association, renderer kinds, applied computed styles, invalidation flags, published geometry and hit-test/tree queries that use published geometry. Its inputs are DOM handles and computed styles. Creating, editing, traversing and destroying a tree works without a layout engine, painter or Page.
- **boxlayout** owns every layout algorithm, including legacy Render* algorithms, modern Layout formatting contexts, intrinsic sizing, line construction, flex/grid/table, fragmentation, positioning, SVG layout, layout scheduling within one tree, and layout-result publication. It depends on rendertree; rendertree never depends on it. It can lay out an independently supplied tree and viewport without painting or creating a Page.

Both may use legal lower crates (cssparse/cssmodel, resload, domtree, cssstyle and explicitly scoped shared support). Neither depends on paintlist, pixpaint, pagerun, Margen's engine, browser-backed loaders or an engine build directory. Paint consumes these stages through interfaces; it is not linked into them.

G5 also emits renderer-specific paint adapters under WebCore/paint/g5/<package>/, consumed by G6's paintlist source manifest. These adapters are upper-stage code, not a third render/layout crate and not a way to include painting in either native archive. G4 owns style/layout-interleaving composition; G5 U owns renderer construction/normalization; G7 owns the application pipeline. The older Phase 1 observation in PROJECT.md that layout and paint share classes describes the starting implementation; it is superseded as a constraint by CUT-PLAN's full-cut requirement.

## 1. Measured starting point

### 1.1 Provenance

Integration checkout was pulled --ff-only first: rust-workspace **9a94194598b973b491e89ff1ce10e5ef36817fcb**. Read-only measurement checkout: /home/leo/projects/g1-zb, HEAD **53ebcfaccc6ed73387ed7d8b26823c400eb62839**, clean. Both have tree **3e38faaa821a18a8dd413fad4ae132d3b7c9f6ff**. Thus this build measures the integration source tree, not an earlier package base.

Build: /home/leo/projects/g1-zb/build/g1. A **fresh** symbol graph was parsed into ~/briefs/g5-files/fresh-graph.pkl from its WebCore, WTF, PAL and bmalloc archives: **776 objects, 108,807 sections, 76,940 global symbols, 31.3 MB allocated**. No object was newer than the new cache at the final check. The pre-existing cache had 173 newer objects and was discarded, not used for these numbers. No build, configure, source edit or dependency-file edit was run in that checkout. See provenance.json (including measuring-script hashes).

Skia's archive is not in this graph, following symbol-closure.py's default. Sizes are decimal MB of allocatable sections excluding .eh_frame, not final executable sizes. External dependencies require the additional isolation/library checks below.

### 1.2 Root sets and link measurements

Exact regular expressions are saved in g5-files/roots.json. Existing representative roots:

- **core**: RenderElement::createFor, RenderObject::destroy, RenderView constructor; **4** matching global symbols.
- **layout**: LayoutState constructor; BlockFormattingContext::layoutInFlowContent, InlineFormattingContext::layout, FlexFormattingContext::layout, TableFormattingContext::layoutInFlowContent; **5** symbols.
- **legacy render diagnostic**: the G1 layout/render roots (LocalFrameViewLayoutContext::layout, RenderView::layout, RenderLayer::paint, RenderLayerCompositor::updateCompositingLayers, RenderTreeUpdater::commit); **6** symbols. Painting/composition roots are diagnostic here; they must not be used as core roots once those responsibilities have moved.

P = G1's runtime PAGE class set and SettingsBase::*Changed; AccessibilityRegionContext is classified as paint ownership, not a runtime class, in this design. Exact P is page-rx.txt. No STOP cut is used: G5 must see runtime reached through resload too.

B = graphics contexts/state/switchers, image buffers/allocators/switchers, NativeImage, graphics layers/animations, display-list implementations, platform displays, coordinated/texture-mapper implementations, RenderLayerBacking and RenderLayerCompositor, including class metadata. Exact B is paint-rx.txt. Font metrics, HarfBuzz/FreeType, Skia font helpers, paths, color and transform **values** are not paint backends. An early exploratory overly broad Skia regex was corrected; only the following final reports are authoritative.

| Roots | Plain closure | P seams / after P cuts | P union B seams / after those cuts |
|---|---:|---:|---:|
| core | **22.47 MB** | **6 / 18.96 MB** | **216 / 18.37 MB** |
| layout | **22.58 MB** | **6 / 19.05 MB** | **213 / 18.46 MB** |
| legacy render diagnostic | **22.47 MB** | **6 / 18.94 MB** | **213 / 18.35 MB** |

Adding Layout::, LayoutIntegration::, InlineDisplay:: and the layout directory to the core forbidden set gives **421 seams / 17.73 MB after cuts** (core-layoutcut.txt). This is a conservative namespace/directory measurement of the tree-to-layout boundary. It does not yet classify legacy layout methods mixed into Render* classes, so 421 is not a complete count of the eventual algorithm move. P0 must add the per-body source manifests and scan all virtual entries.

These are alternative seam runs, not additive totals. Cutting a graph edge is a diagnostic simulation, never evidence that code has already been separated. In particular 18 MB still contains legitimate lower stages plus lower-stage backedges that G3/G4/G6 must remove. It is not a proposed native crate size budget.

Largest P union B endpoint classes (legacy diagnostic): GraphicsContextState 51, GraphicsContext 49, RenderLayerCompositor 27, RenderLayerBacking 21, ImageBuffer 17, DisplayList 14, NativeImage 8, GraphicsContextSkia 6. Exact full edge lines are in the raw reports. The union of the four final seam inventories has **430 distinct source/target pairs**, all given a proposed owner in couplings.tsv; category definitions and structural solutions are in section 3.

### 1.3 Includes, measured with the existing include tool

check-layer-includes.py --report-only was loaded from the integration checkout with ROOT/CORE rebound to the measured g1-zb checkout, then run against build/g1. This matters: otherwise symlinks resolve into another checkout and the check can incorrectly see zero objects.

Whole lower tree: **209 active objects / 404 G1 violations**. Subset relevant to G5:

| Layer | Active object bundles | .cpp inputs in those bundles | Runtime-header object/header pairs | Paint-header object/header pairs |
|---|---:|---:|---:|---:|
| rendering | **32** | **253** | **0** | **510**, 44 distinct headers, all 32 objects |
| layout | **11** | **86** | **0** | **77**, 26 distinct headers, all 11 objects |
| total | **43** | **339** | **0** | **587** |

Paint inventory uses PaintInfo, *Painter/*PaintScope, GraphicsContext*, ImageBuffer*, GraphicsLayer*, NativeImage, PlatformDisplay*, and skia/displaylists/texmap/coordinated headers. It is an inventory of actual dependency records, not a claim that every bundled source includes every header. include-counts.json and include-entries.json retain the full attribution. The runtime rule is exactly the current G1 allow-data/model policy. The final G5 check uses stage manifests and per-TU compiler dependency scans, not allowlists or unified-bundle attribution.

All six remaining P seams are shared with G1 Z-C:
1. createPotentialAccessControlRequest -> Page::shouldDisableCorsForRequestTo and ~Page (2).
2. CachedImage::unclampedImageSizeForRenderer -> SVGImage::resolvedIntrinsicSize (1).
3. Style::CachedImage::{renderSVGResource,uncheckedRenderSVGResource} -> SVGImage::rootElement (2).
4. Style::CrossfadeImage::image -> SVGImageForContainer constructor (1).

They need no second implementation package in G5. G1 Z-C owns their fixes, G2 owns the resource boundary. G5's **plain**, unstopped closure must independently prove they disappeared after those merges.

## 2. Interfaces, state and direction

### D1. Preserve classes; separate their responsibilities

Keep renderer classes, ids, tree relationships and applied styles in rendertree. Existing virtual layout and paint entry points become small forwarding members, so renderer vtables reference only lower-stage dispatch code. Merely moving a virtual definition into another archive does not cut its vtable edge.

Each tree owns a RenderStageServices object with optional **RenderLayoutClient**, **RenderPaintClient**, **RenderCompositingClient**, **RenderInvalidationClient** and **RenderControlMetrics** contracts. P0 defines pure abstract interfaces in rendering/stage/, with lower-stage forward declarations and plain enums/geometry only. Use AbstractRefCounted/weak-pointer bases consistently with G1 D11; no concrete upper-class destruction or static upper-factory references in the lower implementation. Service state is per tree/document, not a mutable process-global renderer singleton.

Operation families are typed, with a forward-declared renderer class and the existing arguments. Preserve the existing overload/default/return semantics. The interface implementation can call an upper-stage member such as RenderBlock::layoutImplementation; the lower vtable must never reference that implementation directly. P0 fixes the pattern and operation inventory; each package owns a separate operation-family header fragment, implementation and adapter, avoiding parallel edits to a central list. No universal string operation name, void*-argument packet or dynamic lookup on the hot path.

Layout clients dispatch full layout, intrinsic-width/baseline/position queries that actually execute layout, and attach/detach/dirty-layout state. Paint clients receive a forward-declared PaintInfo by reference and paint dispatch requests; the lower header cannot inspect or construct PaintInfo. A renderer without paint services remains usable for tree/layout inspection. Requesting an absent execution service yields an explicit capability error at public APIs; integrated paths assert services are installed. Never silently replace a required layout/paint operation with a default success.

P0 supplies an **integration-only registrar**, WebCore/paint/g5/p0/G5IntegratedStageRegistration.cpp, compiled directly into Margen tool sources by a lead-owned CMake addition. It installs factories/immutable dispatch tables for integrated use; factories create per-tree service state. Static references to upper algorithms stay in that upper TU, absent from both native crates. Independent users explicitly attach boxlayout and/or paint services. G7's facade uses the explicit attach APIs. Static archive dead-stripping must not be trusted to retain an unreferenced registrar; direct source inclusion plus a plumbing test is mandatory.

### D2. Layout state is an opaque attachment

rendertree stores renderer geometry and invalidation as lower-stage values. Layout::Box, LayoutState, FormattingState, LayoutIntegration line-layout state, intrinsic sizing caches and legacy algorithm-only data belong to boxlayout. Any rendertree ownership of them becomes a reference-counted/abstract-destructor LayoutAttachment, created by an injected layout client. The attachment exposes lifecycle and published facts, not Layout::Box pointers for lower code to dereference.

Constructors/destructors, preferred-width queries, styleDidChange, imageChanged, renderer removal and inline accessors all need audit; cutting only layout() misses the vtable and RAII edges. Destroy attachment state before the associated renderer dies and invalidate weak references/cache keys before reuse. No registry owns a renderer strongly.

Published geometry includes box rectangles, line/fragments and hit-test facts with a version. Queries use a coherent completed layout result. The public API reports needs-layout when geometry is stale; integrated host entry points keep their existing flush/order behavior through the layout service. Keep synchronous reentrancy guards and partial/subtree layout behavior.

### D3. Paint and compositor state are upper-stage attachments

RenderLayer's layer topology, transforms, clipping bounds and invalidation stay low. Backing stores, GraphicsLayer, filter/mask surfaces, display lists, paint trackers, view-transition capture and compositor algorithms live above boxlayout, in G6's paint component or G7's runtime adapters as appropriate.

RenderLayer::m_backing and RenderView::m_compositor become opaque virtual-destructor attachments created by an injected factory. Their consumers use RenderCompositingClient operations and plain facts: paints-into-window, 3D capability, compositing reasons, current backing bounds, damage requests and scroll-layer updates. Keep the existing CPU compositing semantics; do not remove filters, blending, clipping, scrolling or feature support to obtain zero.

Any compatibility accessor that exposes a concrete backing is declared low but defined only in an upper paint-side header, following G1 D10. No lower TU may include that header or call the accessor. At close, remove obsolete compatibility APIs; retain only explicit paint-side helpers needed by upper consumers.

Damage remains geometry/invalidation low; actual painting and surface allocation are upper. Paint::EventRegion and Paint::Accessibility phases, selection/caret decoration and overlap tracking move with painting, while geometric hit testing and selection rectangles stay independently usable. Accessibility notification calls remain through AXNotificationSink. The G1 AccessibilityRegionContext exception does not exempt this paint implementation from G5.

### D4. Facts cross interfaces; algorithms keep their original order

Render/layout may read DOM and already computed styles. It does not call Style::TreeResolver, RenderTreeUpdater, Style::Resolver/Builder to repair its own inputs. G4's composition package owns style resolution plus renderer building, and supplies updated styles before layout. Dirty-style/dirty-layout scheduling is reported to that compose owner via an interface.

Render/layout queries editing, selection, view scheduling, popup, accessibility, frame relationships and scrolling through the existing G1 contracts (DocumentHost, DocumentEditing, DocumentInteraction, FrameViewHost, ScrollingNodeRegistry, etc.). No downcasts to page types and no DocumentHost::localFrame escape. Additional upper operations are added as minimal coordinated P0b changes by the interface owner, not independently invented by packages.

### D5. Lower support must really be lower

Geometry values, font metrics/shaping, decoded image facts and resource handles are legitimate dependencies. Drawing and raster ownership hidden in their vtables/destructors are not. G6 must supply the bridge cuts in section 3 before G5 extraction; this is a source/contract dependency, **not a dependency on G6's final paintlist crate or gate**. This prevents a G5 <-> G6 closure cycle.

No duplicate WebCore definitions across native crates: shared support is built once under its actual lower owner, and Cargo links metadata provides include/ABI access. Missing leaf crates must be assigned, not solved by vendoring all graphics into rendertree. Recommended lead allocation is in section 7.

## 3. Complete coupling register and solutions

couplings.tsv lists every distinct edge found in the four authoritative seam runs. owner is the proposed responsible gate/package; it is not permission to edit another gate's files. ownership.tsv gives exact current files for G5 and reserves the other gates' file sets. Each measured edge maps to the following structural fixes; the categories also cover header-only and ownership couplings that relocation graphs do not reveal.

| ID | Coupling and evidence | Structural solution / owner | Behavior that must survive |
|---|---|---|---|
| S1 | Six Page/SVGImage edges listed in 1.3 | Existing G1 Z-C policy and Image virtual/factory cuts; G2 resource closure; verify in G5 without STOP | Per-request CORS policy, SVG intrinsic size/root/container choice and lifetime |
| S2 | Renderer vtables and mixed TUs retain paint, GraphicsContext, ImageBuffer, painters and surfaces | All renderer-family packages move bodies into their paint/g5/<pkg>/ files and leave only RenderPaintClient forwarding members. G6 owns existing pure painter files and PaintInfo | Paint phase/order, backgrounds, outlines, text, controls, clipping, transforms, selection, SVG and overflow |
| S3 | Core reaches modern layout namespaces (421 combined seams); legacy Render* bodies and destructors own algorithms/state too | All renderer-family packages move algorithms to layout/algorithms/g5/<pkg>/; A1/A2 introduce per-tree attachments; L1/L2/L3 own modern layout and its integration | Exact widths/baselines, block/inline/flex/grid/table, floats, bidi, writing modes, positioned layout, columns, SVG geometry |
| S4 | RenderLayer/RenderView/LocalFrameViewBase retain backing/compositor destruction and creation; 48 diagnostic seams into backing/compositor | H, V and Q switch to RenderCompositingClient + opaque attachment; G6 owns concrete backing/compositor implementations and paint-side accessors | Damage, z-order, blend/filter/mask isolation, compositing decisions and scrolling geometry |
| S5 | Render tree and layout enter style resolution, renderer-building, animations and page scheduling through DOM callbacks | A2/V and each source owner use applied styles and lower notifications; G4 P11 owns rendering/updating/RenderTreeUpdater*; G5 U owns RenderTreeBuilder*/RenderTreePosition* and style adapters; G3 owns DOM/extension inversion; G7 owns accelerated-animation runtime | Style/layout flush ordering, pseudo/anonymous renderer construction, invalidation, animation clocks and callbacks |
| S6 | RenderTheme header directly includes GraphicsContext; theme virtual table mixes sizing, colors and drawing | C1/C2 consume RenderControlMetrics; G4 supplies style-adjustment facts; **G4 P7** extracts the real renderer-free StyleTheme/metric implementation; G6 supplies any render-specific metrics adapter and subsequently owns painting; preserve one cache/lifetime | Native control sizes, baseline, padding, appearance colors, zoom and font effects |
| S7 | FontCascadeFonts/FontCascadeCache store TextShapingResultAndDisplayList, whose displayList release reaches paint; GlyphDisplayListCache removal is called by line models | **G6 font bridge** separates cached shaping from optional abstract PaintCacheAttachment; drawing cache lives above textshape. I1/I2/L2/L3 invoke an injected cache-invalidation observer with stable keys | Shaping, metrics, bidi/ligature/variation results, cache keys/eviction and invalidation timing; no dangling run pointers |
| S8 | Image/BitmapImage/ImageDecoder/ImageFrame paths retain NativeImage, ImageBuffer and drawing through vtables/metadata access | E and SVG packages consume dimensions/aspect/orientation/opacity/resource metadata and opaque paint-resource ids. **G6 image bridge**, coordinated after G2 on CachedImage/Style image owners, separates drawable/native surfaces from imgcodec/metadata | Replaced-element sizing, decoded orientation, SVG dimensions, single-pixel opacity and image notifications; actual drawing unchanged |
| S9 | Modern InlineContentPainter and SVGTextBoxPainter occur in layout/render directories; region/selection paint can look like layout | Reserve those exact pure paint files to G6; L3/renderer packages call only PaintClient. D keeps geometric hit tests and dumps; backend/compositor parts of dumps move to paint adapters | Ellipsis, ruby, line decorations, event/accessibility regions, selection geometry and snapshot text |
| S10 | Ref/unique_ptr release, inline functions, static singleton destruction and registry initialization hide upper edges | Audit every vtable, constructor/destructor, attachment and static initializer in all package-owned files; interfaces release virtually and upper registrars are compiled only into upper targets | Renderer/document lifetimes, teardown order, no leaks, no use-after-free or global-state cross-document contamination |
| S11 | G1/G2 data relocations; names and generated forwards; shared build metadata | G1 Z-D/G2 R retain their exclusive file ownership. G5 packages don't move their files; G5 R resolves final stage paths/manifests after their moves | Same enums/values/ABI, all configured sources still compiled, no duplicated native owner |
| S12 | Shared geometry/text/image native objects can get copied into several crates, or a full WebCore archive can re-enter through build.rs | N1/N2 use unique support owners and Cargo links metadata; isolation audits all native libraries and unresolved symbols. Lead assigns missing leaf packaging | Independent build with no webkit tree, no parity loss, no accidental whole-engine link |

The two KeyframeEffect -> GraphicsLayerAnimation entries in the inventory are proposed **G3-animation / G7 runtime** ownership (G4's concurrent design assigns the existing animation files to G3): keep accelerated-animation construction above render/layout. G4/G3 extension contracts and G5 source callers remove the downward reach to that concrete runtime. Bitmap image/filter/applier entries are G6 (not unassigned residuals).

Measured edges often disappear upstream: e.g. removing the core's reference to a paint body eliminates many backend edges within that paint body's closure. The inventory is a completeness check, not an instruction to rewrite every foreign helper individually.

## 4. Gate tooling to implement in P0

Design specification only; this design task does not create executable gate scripts.

### 4.1 scripts/g5-gate.sh

API: scripts/g5-gate.sh [--report-only], BUILD_DIR selecting the caller's own complete parity build (default build/g1 for these packages). Use only G5-owned cache/report paths under build/closure/g5/. Write counts.json with root matches, plain bytes, after-cut bytes, per-category seams, per-stage include counts, unresolved upper symbols and provenance.

1. Validate build graph and archive paths; fail on stale/missing objects or an empty source manifest. Regenerate a private graph when the archive member list, object mtimes, build/source root or script version changes. Never reuse/delete G1/G2 caches.
2. Run symbol-closure.py in plain and seams modes for core and layout. Initially retain the old roots above for comparison. Add actual C ABI roots when N1/N2 land: tree create/update-style/inspect/destroy and boxlayout attach/run/read-result/detach. At close use these explicit roots plus constructor/vtable/destructor coverage of every shipped renderer family and layout entry point. Merely matching fewer roots is not a pass.
3. **core forbidden** = P union B union layout algorithm ownership union composition/runtime ownership. Include Layout/LayoutIntegration/InlineDisplay namespace metadata, all modern layout TUs and moved legacy algorithm bodies. **boxlayout forbidden** = P union B union composition/runtime ownership. Neither bans legal lower DOM/computed-style classes.
4. Supplement class/directory regexes with the exact native ownership map: basename-based group_of() misattributes duplicate names and cannot classify mixed Render* methods. Audit named sections, local/template/lambda bodies and defined AND unresolved references to upper-stage objects. A lower virtual forwarding member is legal; its upper implementation is not. Any forbidden root must be an error: symbol-closure.py currently silently removes forbidden roots from seams traversal. Check root match counts before invoking it. Detect a 6000-seam cap as incomplete/error.
5. The seams branch does not propagate --init today. Add a G5-local graph traversal that includes static initializers for reached objects, or a separate init-aware reachability audit; do not claim --init on the existing seam command proves initializer closure. Plain reports should also run --init and record the delta.
6. Run g5-native-includes.py and isolation audits once native crates exist. --report-only returns success for measured unfinished cuts but **still fails on malformed/stale/empty inputs or incomplete reports**. Strict mode is RED unless all requirements below hold.

### 4.2 Include/source and interface audits

New scripts/g5-native-includes.py [--build DIR] [--package PKG] [--report-only] uses real compiler flags and dependency scans, like extract-native.py/G2's per-TU scan. Scan the rendertree and boxlayout manifests plus package-declared native outputs in docs/cut/g5/owned/<pkg>.txt with their matching package stage fragments; also audit all shared dependencies they vendor. The central ownership table remains exclusive to base files. See docs/cut/g5/p0-owned-outputs.md. Resolve forwarding symlinks to their true source. P0 records before counts for each package's files. Until a package is split, mixed source TUs are inventory-only, not falsely marked pass.

Fail on any P runtime header, concrete paint implementation header, upper composition header, or (for rendertree) layout algorithm/attachment implementation header. Forward-declared PaintInfo/renderer/opaque attachment types are permitted; including PaintInfo.h, GraphicsContext.h, concrete backing headers, displaylists or raster headers is not. Font/path value headers are classified by actual responsibility, not blanket platform/graphics permission. Any Skia font implementation needed by textshape is scanned under textshape's own declared boundary, not copied into rendertree.

Check sources in both directions: every compiled renderer/layout file has exactly one stage and package; every native source is accounted for; no upper .cpp hidden in a unified bundle; all moved bodies disappear from the lower TU. Run ordinary G1 and G2 gates too; do not modify their forbidden sets to make G5 pass.

### 4.3 Pass criteria

- **0 P seams** in both independent plain closures, including metadata, destructors and initializers. No STOP boundary can conceal a Page.
- **0 B seams** and no concrete paint/compositor dependencies (defined or unresolved) in either closure; only paint-facing contracts are allowed.
- **0 layout-algorithm seams in rendertree**; boxlayout has a one-way native/Cargo dependency on rendertree. Separate archives that depend on each other fail.
- **0 forbidden per-TU include paths** for both stages and their interface headers. No runtime/painter allowlist and no runtime subclasses mislabeled as data.
- Real crate creation/update/destruction/layout/inspection smoke cases must pass, not just empty Rust wrappers. Cover all renderer families in source/vtable ownership, and representative block/inline/flex/grid/table/SVG geometry through the native API.
- scripts/check-isolation.sh output says ISOLATION OK for rendertree and boxlayout with the complete legal dependency list, and a G5 audit proves the inspected executable belongs to the requested crate, is nonempty and exercises its API. The existing helper uses shared /tmp paths and scans a bounded set of cached binaries: serialize it and audit the current artifact paths; never accept an unrelated old binary or zero tests.
- No webkit tree, parity build dir or full libWebCore/libSkia raster dependency in isolated crate builds. Inspect Cargo links metadata, native archives, nm and ldd. Skia font-only linkage must be explicitly proved scoped to textshape, never accepted as a blanket raster exception.
- Record plain before/after closure bytes, per-stage owned bytes, isolated binary sizes, native source count and external libraries. CUT-PLAN specifies no numeric G5 MB ceiling: section 7 recommends how to set one without fabricating a bound.
- Six Margen targets build; quick and full tiers GREEN, 0 lost, golden unchanged or grown, F01-F28 pass. At closing run viewer and phase1 suites plus G1 plumbing and independent crate tests. G7 subsequently runs the same pass lists through the composed crate pipeline; G5's integrated results do not replace G7's requirement.

P0 introduces contract tests for dispatch/attachment lifecycle and missing capability behavior only where they catch the boundary risk. Use existing parity suites for mechanically moved algorithms; no mirrored unit tests for each move.

## 5. Packaging and parallel execution

P0 first: new contracts, upper registrar, gate tooling, body/stage and ownership manifests. It does not edit existing renderer-family files or another gate's interfaces. Lead owns all shared build/workspace files.

Then the renderer and layout family packages listed in g5-packages.md run in parallel from P0. They own disjoint existing files and package-named new layout/paint adapter directories. Each changes the responsibilities of the same files once: extract both layout and paint while it has that file, keeping geometry/tree state low. This avoids two serial agents editing the same class.

No G5 source package needs to wait for G1 Z-C/Z-D or G2 closing: they avoid all policy/resource/style-relocation owners. Their global gates remain report-only until the dependencies land; their owned source/interface cuts are strict. Final relocation R waits for G1 Z-D and G2 R. Native crate N1/N2 and closing Z additionally wait for G2, G3/G4 lower crates and the named G6 bridge/leaf work. They do not wait for G6 paintlist packaging, so G6 can consume the finished G5 crates without a cycle.

G4's design/packages arrived during final review and were read. The ownership now agrees on its updater-vs-builder split and its initial active-theme ownership. Reserve G4's new rendering/anchors/G4*, rendering/style-inputs/*, rendering/style-images/G4StyleImageClient*, rendering/line/G4InlineTextBoxStyle* and rendering/grid/G4GridPositionsResolver* to their G4 extraction packages. R assigns each resulting body to rendertree, boxlayout, paint or compose by responsibility; a new rendering/ path is not automatically core. No G5 source package edits them. P0 must reconcile the still-arriving G3/G6 designs before agents edit shared files. The exact reservations and lead decisions are not optional scope deferrals.

## 6. Read-only measurement reproduction

In /home/leo/projects/g1-zb, run the integration script by absolute path, with --build build/g1 --src webkit and a new private --cache ~/briefs/g5-files/<fresh-name>.pkl. Read each exact root from roots.json as a single quoted argument. Plain reports omit --seams; page reports use page-rx.txt; backend reports use the union of page-rx.txt and paint-rx.txt. core-layoutcut additionally uses --forbid-dirs WebCore/layout and adds the Layout/LayoutIntegration/InlineDisplay namespace expression. All writes go under ~/briefs/g5-files/.

Authoritative reports: {core,layout,render}-{plain,page,backend}.txt, core-layoutcut.txt, includes-g1.txt, include-counts.json, include-entries.json, roots.json, page-rx.txt, paint-rx.txt, couplings.tsv, ownership.tsv and provenance.json. The 430-pair coupling union is deduplicated across those four seam reports. No estimates are presented as measured final closures.

## 7. Lead decisions, with recommendations

1. **Approve the genuine rendertree < boxlayout split and typed dispatch/attachment contract.** Recommended. Two Rust wrappers over the same archive, or moving virtual definitions without cutting vtables, fails the task. P0's contract is the early review point, not a reason to postpone independent family work.
2. **Confirm cross-gate file reservations.** Recommend G4 P11 owns rendering/updating/RenderTreeUpdater*; G5 U owns RenderTreeBuilder*/RenderTreePosition*; G2 R owns rendering/style/** and its source moves; G6 owns the pure painter/backing/graphics files reserved in ownership.tsv; G4 P7 first owns the five active theme files, then hands them to G6; G5 owns mixed renderer/layout files and its new paint adapters. G3 owns dom/, html/, svg/ DOM/extension files, and supplies its opaque renderer/style interfaces to G5 owners. Shared Sources.txt, Headers.cmake, CMake files, Cargo workspace/lock, vendor script, docs/layers.txt and check-quick wiring have one lead integrator. G5 packages submit exact lines/patches; none edits these files concurrently.
3. **Assign G6 bridge/leaf work explicitly before native extraction.** Recommend G6 owns font shaping vs display-list cache, image metadata/decoded pixels vs NativeImage/drawing, including their platform files. G4 P7 already owns control style/theme metrics vs paint extraction; consume that result rather than creating a second theme implementation. G6 supplies render-specific metrics/drawing adapters afterwards. After G2 closes, its CachedImage adapter edits get a scheduled exclusive G6 window; G4 supplies Style::Image metadata changes in its files. G6 should own textshape/imgcodec packaging; lead assigns shared geometry/webdata ownership consistently across G2-G4-G6, with a dedicated support crate if required. These are required dependencies of N1/N2 and Z, not exclusions from the bound. If another gate already packages them, reuse that work and its exact crate names. Do not copy their native implementations into both new crates.
4. **Approve closure budgets once lower closures are known.** Recommend P0 records strict zero-edge constraints now; at N1/N2 the lead sets per-stage owned-code and total legal-transitive-closure ceilings from measured lower crates, with no arbitrary 6 MB copy from the DOM/CSS gate. Record both numbers in CUT-PLAN. A numerical budget must not replace the zero-runtime/paint/layout boundaries.
5. **Schedule G7 animation/runtime ownership and upper registration integration.** Recommend G3 owns the existing animation source edits, matching the concurrent G4 file allocation, and exports accelerated graphics-layer construction to G7's upper extension/runtime package; G5 only removes its lower callers. G7 owns full facade parity; G5 has an integration-only registrar and independent attach APIs so all source packages can verify before G7 is finished.

6. **Resolve G4 P8's image sizing/realization handoff without a new compose dependency.** Its new StyleImageRenderer is upper orchestration. Recommend keep natural image metadata below style and place used sizing required for backend-free layout in boxlayout; only draw/SVG-mask/filter realization goes behind the paint client. G5 consumers must not include compose/StyleImageRenderer to obtain layout-required facts. G4 owns its new adapter files during extraction; R assigns their bodies to the correct stage.

These decisions affect ownership and public contract review, not permission to leave any measured coupling unsolved.

LEAD DECISIONS ON THE G5 DESIGN (2026-12-01; binding; no reply needed):
- The typed-dispatch contract is approved.
- Cross-gate ownership is confirmed: G4 keeps the RenderTreeUpdater; G5 owns the builders; the active theme files pass from G4 to G6.
- The missing support crates (gfxtypes, textshape, imgcodec) are created by G6's closing packages. G5's native packages N1 and N2 depend on G6 Z.
- The font and image bridges G5 needs are implemented in G6 packages (text drawing; imgcodec). G5 consumes them after they merge.
- Backend-free image sizing: intrinsic size and metadata come from imgcodec's header parsing (G6), never from the raster backend.
- Size budgets: G5 Z sets them from the measured legal lower closures. The pass criterion is zero forbidden edges plus the recorded size (the same rule as G4).

SHARED BUILD FILES (lead standing rule, 2026-12-01): make the Sources.txt, Headers.cmake and CMake insertions your package needs yourself. Additions only, in alphabetical position inside the right blocks, never the Sources.txt end block, no edits to others' lines. Use one separate "P0b: <pkg> wiring" commit and list it in the PR. Never wait for the lead to apply them.

## B2 deviations

- B2 uses the merged P0 typed families and B1's per-context weak-handle bundle pattern. It adds no renderer fields, base interface operation, or Engine.cpp registration. Required execution without a service asserts. A never-laid-out tree has no out-of-flow lists; removing those lists after a layout-service detach asserts. A tree without paint services has no accelerated animation. Without a paint service `RenderBoxModelObject::hasRunningAcceleratedAnimations()` returns false: this is correct for Margen, which has no compositor, so nothing runs accelerated. The dependency runs one way: a compositor requires the paint service (with the B2 paint family) to be installed in the same services context. G6 or H must not attach a compositor to a layout-only tree, because the layer and stacking callers (`RenderBox` and `RenderInline`) would then see false for animations that do run.
- B1's three algorithm calls (`shouldComputeLogicalHeightFromAspectRatio`, `stretchesToViewport`, `hasAutoHeightOrContainingBlockWithAutoHeight`) are in the assertion helper for relative positioning. The whole helper and positioning computation move to boxlayout, preserving assertion-enabled builds.
- BorderShape is a nonvirtual value class. Its seven GraphicsContext operations move to paint under their existing signatures; its radii, containment, offsets, snapping and path construction stay in rendertree. No renderer vtable points at the moved operations. Constructors and state contain only geometry values. BorderEdge remains lower, with its unnecessary RenderObject include removed.
- Sticky constraints, offset-parent mapping, transform mapping, border/padding and background-obscuration facts remain lower: they read published geometry, applied style and scrolling facts. Relative-position resolution, percentage-height detection, used image sizing and out-of-flow list maintenance execute through the B2 layout family.
- ImageQualityController cleanup stays before RenderLayerModelObject::willBeDestroyed. The paint family's detach hook also removes its renderer key, so an explicit detach cannot leave a stale key. The controller's removal is idempotent and stops its timer when the map empties. The first-letter weak map remains lower; the destructor has no upper ownership.
- The merged G3 Z2 rename left G5's native manifest naming the deleted HitTestRequest.cpp, and six new declaration headers lacked G5 inventory rows. The mechanical handoff reconciles the actual paths and exclusive G3/D owners, retaining existing mixed/upper classifications. No gate rule is relaxed.
- G4 P8 image adapter and G4 P10 grid-placement files remain owned by those packages. B2 preserves the merged P8 renderer-dependent used sizing in its moved boxlayout body and records the image bridge backedges for G4/G6. P8 and P10 are merged; their source is untouched by B2. Final native closure still requires the shared bridge cuts.

- Resume merge (P8 #63): keep the lower image-sizing entry as a typed layout forwarder and apply P8’s `StyleImageRenderer::computeIntrinsicDimensions` change to its moved boxlayout body. This preserves SVG resource/container sizing and generated-image behavior. P8 currently places this used-sizing operation in stylecompose: the direct boxlayout -> StyleImageRenderer bridge is explicitly outstanding for G4 P8/G5 R to lower to boxlayout, alongside its shared image metadata bridge to G6. Calling only intrinsicDimensions would silently drop renderer-dependent sizing and is not equivalent. No P8 or P10 source is edited; the gate must continue reporting this edge.

- G4 P10 handoff: relative-position percentage offsets consume only B1’s published `RenderBox::gridAreaContentWidth` / `gridAreaContentHeight` accessors, including their writing-mode conversion and optional-value semantics. The merged P10 preserves these published facts; B2 does not enter grid placement or edit P10 files.

- B2 explicitly instantiates both neutral family identity keys in RenderBoxModelObject.cpp, with extern instantiations in the owned family header. Otherwise inline COMDAT selection can attribute the paint key to an upper object and add a false wrong-stage key edge. No P0 API or gate classification changes; the lower identity facts now have one lower definition. The derived G3 SVG header ownership table is regenerated after central inventory reconciliation; RenderViewOf.h remains G3-owned.

- Final B2 verification merges P10 #64 at rust-workspace 22e0a4fd in df300fcd, retaining all source/build/plumbing changes. Only generated svgdom provenance counts conflicted; scripts/vendor-crates.sh svgdom regenerated the combined snapshot in separate commit 4e3e9f19. The authoritative B2-only measurements compare that merged base with the final B2 tree; the earlier P8 measurements remain a historical checkpoint.
## B3 deviations

B3 preserves the existing public RenderBlock, FloatingObject(s), and PositionedLayoutConstraints signatures. Block layout, intrinsic sizing, line-grid adjustment, positioned-child and percentage-height tracking, fragmentation calculations, and the complete float/positioning implementations execute under layout/algorithms/g5/b3. Virtual and lower-called execution entries forward through the typed RenderBlockLayoutClient. Drawing, selection clipping/filling, theme overflow and border painting execute through RenderBlockPaintClient under paint/g5/b3; selection geometry keeps its original order and only invokes paint for non-null PaintInfo.

Published rare data remains low: pagination strut/page offset, intrinsic fieldset borders/margins, and a weak enclosing-fragmented-flow cache. Its destructor releases geometry and weak references only. The block size assertion is unchanged. The weak renderer-keyed tracking maps are owned by the layout family of each services context and die with it; a weak registry only locates those states. They never enter lower constructors/destructors; typed handles are weak per-services bundles as in B1. Queries of tracking state for a tree that never had layout return no list; queries/removals after explicit layout detachment assert rather than abandon live tracking state. Required execution without a service asserts. The empty original float/positioning TUs preserve the existing additive-only build wiring; their implementations have one new native owner each.

G4 P7 already supplies the lower Adwaita control-size calculation to which RenderTheme delegates. B3 intrinsicSize calls that same lower calculation with the same appearance, font, auto dimensions and zoom, retaining the non-Adwaita auto result, instead of including the drawing theme. No B2 or G4 R implementation is edited. Shared G3 Z2 inventory repairs record its renamed hit-test TU and newly introduced headers; those files remain owned by D/G3.

B4 retains the inherited s_canPropagateFloatIntoSibling declaration: its definition and all uses are exclusively in RenderBlockFlow, outside B3 ownership. The old paintInfoForBlockChildren/paintChild symbols stay in the B3 paint TU for B4/F/G/G6 callers; those owners must keep their callers in paint when cutting their families. B3 changes no foreign caller implementation. Detailed body mapping, weak-state lifetime evidence, mutation proof and exact remaining foreign include chains are recorded in docs/cut/g5/b3-results.md.
