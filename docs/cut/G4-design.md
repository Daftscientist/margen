# G4 design: style separated from render

> Approved design, copied by G4 P0. Binding lead decisions are at the end of section 4; the compose directory is `stylecompose/` (see "P0 freeze" at the end, which also records the frozen contracts, root correspondence, gate tooling and baselines).

Design only, 2026-12-01. No implementation or repository commit was made. Apply the Scope rule in docs/CUT-PLAN.md: solve every upward coupling; neither a whitelist nor merging style into render is a solution. Package ownership and sequencing are in ~/briefs/g4-packages.md. Paths below are relative to webkit/Source/WebCore unless stated otherwise.

## 0. Evidence and the boundary

Integration was fast-forwarded first to 9a94194598b973b491e89ff1ce10e5ef36817fcb. Measurements use the existing, read-only g1-zb/build/g1 at checkout HEAD 53ebcfaccc6ed73387ed7d8b26823c400eb62839, not the integration checkout's older build/cut. The source checkout was clean at inspection. This is a starting census, not a claim that the latest G2 work is already in that binary. P0 must rebaseline its own successfully built merge of origin/rust-workspace.

Raw evidence and reproducible measurement drivers are in ~/briefs/g4-files/:
- measurement.json: source/build identity, exact twelve root expressions and forbidden expression/directory set.
- measure.py, plain.txt, plain.json, seams.txt, roots.txt: the unmodified integration scripts/symbol-closure.py reading g1-zb objects and g1-zb sources. graph.pkl is a private census cache, outside both source/build trees.
- include-measure.py, includes.txt: scripts/check-layer-includes.py's actual Ninja dependency algorithm, with its source predicate restricted to style/ and its forbidden predicate changed to rendering/ or layout/. Its ROOT/CORE were rebound to g1-zb; inactive Ninja objects were excluded.
- seam-attribution.json and edge-owners.tsv: every starting seam, with attribution/required owner.
- per-tu-measure.py, engine.flags, per-tu-includes.txt/json: separate, fresh compiler dependency scans of individual style TUs, using the real configured Ninja compiler command. This distinguishes unified-source contamination from real header exposure. The first attempt with cssparse.flags failed because those saved flags lacked page/svgimage; it is not acceptance evidence.

### 0.1 Measured starting numbers

| Measurement | Result |
|---|---:|
| Native graph | 776 objects; 108,807 sections; 31.3 MB allocated |
| Matching global root symbols | 235 |
| Plain closure | 65,354 sections; **22.49 MB** |
| Render/layout seams | **498** |
| Hypothetical closure with all 498 seams cut | 26,283 sections; **10.50 MB** |
| Ninja style-containing objects checked | **43** |
| Render/layout object-header pairs | **1,467** |
| Distinct forbidden headers in those objects | **142** (116 rendering; 26 layout) |
| Of those pairs, rendering/style data/header pairs | **403** |
| Fresh individual-TU compiler dependency scan | **299/339** style TUs violate; **4,561** file/header pairs; **142** distinct headers |
| Existing G1 include gate on the same build | 209 objects; 404 violations (unfinished G1, not G4 failures) |

The after-cuts number is a graph experiment; no code has been cut. There is no agreed MB ceiling for G4 in CUT-PLAN, so 10.50 MB is not a proposed size limit. Publish plain bytes and isolated linked sizes; the binding G4 limit is zero forbidden dependencies.

The root families are Resolver::styleForElement/styleForPage/styleForKeyframe, Adjuster::adjust*, Scope::*, DocumentScope::*, Extractor::*, ComputedStyle::*, ContainerQueryEvaluator::*, AnchorPositionEvaluator::*, Image::*, and MQ::MediaQueryEvaluator::evaluate*. The exact regexes are in measurement.json. The final root audit matches all twelve families; MQ:: is required on the media evaluator owner. These deliberately cover computed values, CSSOM serialization, queries, invalidation and image dispatch, beyond one selector-resolution happy path. Some currently mixed classes also contain upper-layer functions; split their responsibilities explicitly (S4/S5/S11), then retain and exercise the lower operation under its new public name. Never silently delete a root to improve the count.

Both include censuses are read-only and use the same source/build. The per-TU total is larger because each unified object's headers are counted once in Ninja but individually for every real source in the compiler scan. The 299 figure is the per-file compiler result, not a count inferred from unified neighbors.

By target subsystem: rendering 378, rendering/style 35, rendering/line 28, rendering/adwaita 6, rendering/svg 4, rendering/updating 3; 39 unknown-group symbols, 4 editing and 1 dom symbol also match the render/layout owner expression. Target classes include Style 106, RenderObject 60, RenderBox 48, InlineIterator 44, RenderBoxModelObject 35, RenderView 25, RenderElement 16, GridArea 14, RenderTheme 12, LocalFrameViewLayoutContext 11, GridSpan 10, PositionedLayoutConstraints 9 and RenderText 9. A class count is not a count of independent refactors.

Source attribution is heuristic: style 237, dom 63, WTF/templates 54, editing 45, css 38, platform/graphics 19, animation 17, loader 9, svg 7, unknown 8, Modules 1 = 498. The stock directory classifier has a verified bare-name collision: Style::LineWidth conversion is attributed to rendering/line/LineWidth.h; NullDocumentEditing methods are attributed from their Render* arguments. The 498 number is the reproducible stock-tool baseline, not a claim that each row is a real renderer call. P0 fixes owner attribution generically and records a second corrected baseline, while retaining this one. This is classification repair, not a special-case exemption. The NullDocumentEditing render signatures still require the G3 neutral renderer contract. Template functions named Style::* may be attributed to CSS, WTF or a resource argument. edge-owners.tsv assigns these by actual owner/operation, not by accepting that heuristic as an architectural boundary.

### 0.2 What belongs in cssstyle

cssstyle owns selector matching, cascade, computed-style storage and comparison, style building/adjustment, rule sets, invalidation, media/container/conditional query evaluation, style font selection, and renderer-free image descriptions. It uses cssparse's native model, resload, domtree, webnames and native support/font/image metadata as needed. Its Rust API accepts a document/model handle, explicit environment/facts and optional neutral providers; it returns opaque computed-style handles and changes. No WebKit C++ object crosses the C ABI.

The compose component owns traversal that interleaves style and layout, renderer construction/application, renderer-aware CSSOM used values, animation scheduling/timeline geometry, and installation of concrete adapters. rendertree/boxlayout own render traversal, anchor layout geometry, grid placement, inline-run decoration and render-side image clients. Paint/image realization stays at or above its backend, with G6 owning backend files. These are downward users of cssstyle.

G4 produces the independently buildable **cssstyle** crate and native compose sources for G7's composition component. Recommend crate name **stylecompose** for those sources, depending downward on cssstyle, rendertree and boxlayout; this does not merge them. P12 can prepare its contract/build inventory; binding it into pagerun/margen is G7. G4 does not duplicate G3's domtree or G5's render crates.

## 1. Interface decisions (P0 freezes these contracts)

D1. Resolver and Adjuster receive renderer facts as values. Introduce style/StyleRenderInputs.h: StyleViewportInputs (default/small/large/dynamic viewport sizes, existence of an active render view, zoom/scale, printing and pagination), StyleElementRenderFacts (renderer presence/kind, current and parent-box computed-style handles, static-position/replaced/containment facts), ContainerQueryFacts (presence, parent presence, eligible containment, physical/logical content sizes and writing mode), and TransformReferenceInputs (reference-box size and zoom). Copy dimensions using existing LayoutUnit/FloatSize/WritingMode value types; Layout:: and LayoutIntegration:: classes are forbidden, but platform LayoutUnit/LayoutSize geometry is lower-layer data.

Use optional fields to preserve absent-renderer/absent-layout distinctions. Zero size, no renderer and unresolved geometry are different states. Style inputs are coherent for a resolution pass, with a generation id. Compose refreshes them after each interleaved layout. A provider may compute a keyed fact lazily where the old algorithm was lazy; return copied facts, not Render* pointers.

D2. style/StyleRenderFactsProvider.h is a pure abstract, non-owning per-session provider for keyed container/anchor queries and current-style snapshots. It uses Element/Styleable identity, style handles and plain values. ref/deref and destroy operations of any owning provider/handle dispatch virtually/out of line. No static function in cssstyle constructs a concrete render implementation. The concrete providers live in new rendering/style-inputs/ and compose/ TUs. No casts back to RenderObject and no DocumentHost::localFrame escape hatch.

D3. style/StyleActionClient.h (named StyleInvalidationClient.h until P11b: the flat header export collided with dom/StyleInvalidationClient.h, so a translation unit that included it through the export saw G3's class) carries actions out: invalidate a neutral list of element/styleable identities, request a style/layout pass, and notify changed root/viewport/anchor facts. It has no renderer return type. Scope computes which elements/dependencies changed; the compose adapter performs renderer mutations. G3's document/style extension provides document integration. The integrated engine installs a real adapter before use; detached cssstyle sessions may supply a renderer-free provider. A null adapter must reproduce the existing detached-document branch, never suppress work for a living render tree.

D4. Anchor style evaluation consumes AnchorEvaluationInputs through AnchorEvaluationContext (P4 P0 deviation below): resolved anchor identity, anchor rectangle, writing modes and per-axis constraint ranges/flags. StyleAnchorInputs.h retains the shared resolution-stage enum. Keep name selection, property legality and fallback mapping in style. Move RenderBox/RenderLayer traversal, scroll/sticky snapshots and layout invalidation to rendering/anchors/. Preserve FindAnchors -> WaitingForAnchorToBePositioned -> Resolved -> Positioned and refresh boundaries. Missing/invalid/cyclic anchors retain existing nullopt/invalid-at-computed-value-time behavior.

D5. style/StyleTheme.h separates system colors, metrics, UA CSS and control style adjustment from renderer painting. Extract the active platform's existing style algorithms and color caches into a renderer-free style theme implementation. RenderTheme forwards its style operations downward; renderer painting stays in RenderTheme/G6. A style-only instance must produce the same Adwaita colors and metrics as the integrated engine. A callback that defaults to generic colors or a registration that works only with a Page is not completion.

D6. style/StyleImageInputs.h defines image identity/client notifications, intrinsic/resource dimensions, container size, scale, color/style and SVG-context facts without Render*. style retains descriptions/loading/selection; upper StyleImageRenderer realizes images, filters and draws using those inputs. The client identity is stable across resource callbacks, but is neither a castable renderer pointer nor an inline Render refcount. Cached resource ownership remains in resload and uses G2's CSSResourceSlot. Per-image render caches may be held through a neutral, virtually destroyed attachment; their concrete creators live above style. P8 owns the entire image family to make the virtual signature change atomic.

D7. style/StyleUsedValueInputs.h separates pure computed serialization from used-value CSSOM. Extractor's update-style/layout decision, renderer lookup, grid track geometry, transform reference boxes, SVG geometry and accelerated-style reads move to compose/StyleUsedValueExtractor*. A lower ComputedStyleSerializer serializes style values without forcing layout. CSSOM continues to dispatch to the upper path for properties that require used values.

D8. Interpolation receives reference-box dimensions, zoom, current computed style and feature flags, not Interpolation::Client::renderer(). Keep arithmetic, discrete fallback and accumulation in style. Styleable's stable element/pseudo identity remains lower; renderer mapping, view-transition capture and animation/timeline execution move to compose. G3 owns the DOM animation extension; G4 consumes it rather than editing Element animation storage concurrently.

D9. Existing entry points can coexist during parallel work as upper-layer forwarding definitions. Headers in cssstyle's final manifest expose only lower types. Every compatibility overload has an entry in P0's transitional-entry ledger, its sole package owner and removal package R. A lower out-of-line wrapper that calls the old upper implementation is still an upward edge and must disappear.

### 1.1 Mandatory P0 operation inventory

P0 freezes exact C++ names/signatures before P1–P11 start. The operation set is required, not a suggestion for packages to independently invent methods. Reuse existing enums/value types rather than adding duplicate layout models.

| Contract | Required operations/fields | Consumer / implementation owner |
|---|---|---|
| StyleResolutionResult | owned computed style plus change flags; lower ElementUpdate/TextUpdate/root-style action records with neutral identity; no traversal/rebuild-root registry | P0 type definitions; P1/P3 produce; P11 consumes |
| StyleResolutionSession | generation, borrowed fact/provider/action interfaces, semantic anchor/CQ dependency state; lower state needed by BuilderState | P0 header; P1/P2/P4 use; P11 owns traversal/retry/renderer state above |
| StyleResolutionInputs | generation; StyleViewportInputs; StyleElementRenderFacts; borrowed root/parent/parent-box ComputedStyle snapshots valid for that generation | P1/P2 consume; P1 adapter constructs |
| StyleViewportInputs | hasActiveRenderView; four viewport sizes; layout/media size; page/text/frame/device zoom; printing; pagination; root writing mode and root/body style facts | P1/P2/P3 consume; compose builds from existing environment and render view |
| StyleRenderFactsProvider | elementFacts(Styleable, generation); containerFacts(Element, generation); copyExistingStyle(Styleable, generation); container/anchor/position-try dependency identity lists | P1/P2/P3/P4/P9 consume; each package owns its new upper adapter, P11 assembles the session |
| StyleInvalidationClient | applyInvalidations(batch), where each record carries stable Element/pseudo identity and reason bits; requestStylePass(reasons); publishRootStyleChanges(result) | P3 computes; P11/compose applies render changes |
| AnchorEvaluationContext / AnchorEvaluationInputs | synchronous resolved identity, rectangle, writing modes, containing/anchor ranges and opposing/start/scroll flags | P4 semantics and live geometry adapter; replaces frozen anchorFacts (see P4 deviation) |
| StyleTheme | systemColor(id, options); focus/outline/tap-highlight metrics; selection/accent colors; extraDefaultStyleSheet; hasAppearanceForElementTypeFromUAStyle; adjustStyle(style,parent,element); every style-only virtual reached from those operations | P1/P6/P7 consumers; P7 real lower backend; P0 temporary integrated forwarding adapter |
| StyleImageInputs / ImageClient | stable client identity; current/first-line style and color; intrinsic vs used-size request; container size, scale and URL; imageChanged/change-rectangle callback; SVG context facts; neutral render-cache attachment destruction | P8 owns all style descriptors and new upper realizers; G5/G6 own their callers |
| StyleUsedValueInputs | property id; optional existing/animated style; layout-dependency flags; optional physical/logical box and margin/padding dimensions; track lists; transform reference box; SVG non-box geometry and zoom | P5 computed/used serializer split; P5 upper extractor obtains real geometry |
| StyleAnimationInputs | optional reference-box size (missing uses the existing empty-size branch), current style, transform prefix, zoom/device scale, sampled property set and animation impact flags | P9 consumes; G3 extension/runtime and P11 supply samples |

P0 copies each field's existing precision and enum type from the reader (for example layout sizes use fixed-point geometry where today required). Borrowed snapshots never survive a generation refresh. An owning snapshot uses lower-layer COW style data and an out-of-line/virtual release; it cannot retain a renderer. Provider requests must not force layout. Compose decides when layout is required, completes it, increments the generation and refreshes facts before invoking style again.

Per-package legacy entry points live in that package's upper adapter and preserve the old integrated call order while consumers migrate. They may construct facts by reading real render objects there. They are listed in the transitional ledger and cannot remain in cssstyle's final export/root set. That makes independently compiling packages possible without mock behavior or simultaneous foreign-file edits.

## 2. Coupling ledger: no exceptions

| ID | Coupling and concrete evidence | Structural solution | Sole G4 owner / other-gate prerequisite | Preserved behavior |
|---|---|---|---|---|
| S1 | Resolver reads document.renderView; Adjuster checks ancestor renderers, dynamic viewport heights and root writing mode; resolveForDocument changes RenderView column progression | D1 facts; root/column application is a compose action, not part of computing document style | P1; P2 supplies viewport conversion; P11 applies updates | Cascade/quirks/parent-box handling, viewport guards, root/body propagation, print/zoom/pagination and listener-region order |
| S2 | LengthResolutionContext holds RenderView; viewportFactor calls four view size methods; container units read RenderBox and NodeRenderStyle | D1/D2 viewport/container values, CSSResolutionContext remains G2's neutral interface; replace style-side concrete context internals | P2 after G2 P1 merges; G2 R later carries paths | setUsesViewportUnits before the missing-view test, lazy font metrics, root/parent styles, owning element lifetime, logical axes and zoom |
| S3 | ContainerQueryEvaluator/FeatureEvaluation and MQ features read RenderBox eligibility, geometry, RenderView/compositor; IfConditionEvaluator includes RenderElement | ContainerQueryFacts and environment copies with tri-state evaluation; remove renderer from feature context | P2 after G2 P1; G2 P2 already merged | Unknown vs false, missing parent/containment, scroll/media flags, sizes, writing modes and dynamic dependency registration |
| S4 | AnchorPositionEvaluator is 1,816 lines mixing style calculations with AnchorScrollAdjuster, RenderLayer, PositionedLayoutConstraints and layout-context registries | D4; render geometry/snapshots extracted to rendering/anchors; keep semantic/name/fallback algorithms in style | P4; P11 supplies interleaving; G5 reserves target directory | Anchor resolution stages, cycles, tree order, scoped/pseudo names, visibility/clipping, RTL/vertical transforms, scroll/sticky compensation and position-try ordering |
| S5 | Scope/DocumentScope scan containerQueryBoxes/anchors/positionTryBoxes and call renderer->setNeedsLayout; ChildChangeInvalidation/Relations use renderer styles | D2 copied dependency sets and D3 outbound actions; neutral computed-style retrieval through G3 extension | P3; G3 owns DOM registration/storage | Same invalidation set and timing, subtree/pseudo handling, viewport animations, root sizes; no unconditional whole-tree invalidation substitute |
| S6 | Extractor/ExtractorCustom/State reach RenderGrid, RenderBox, transforms, SVG renderers, animatedStyle and layout updates | D7; renderer-aware extraction moves above both layers; computed serialization stays lower | P5 after G2 P5 (serializer changes) merges; G3 owns CSSOM callers, P11 applies compose integration | CSSOM computed-vs-used distinctions; margin-trim, percent widths/margins, grid tracks, SVG non-box geometry, transforms, accelerated animation and existing serialization |
| S7 | ComputedStyle::usedClear/usedFloat take RenderElement; outline/accent/image outsets and inline decoration reach theme/InlineIterator | Replace enum/writing-mode/metric inputs; extract InlineTextBoxStyle to rendering/line; remove dead StyleDifference include | P6; P7 theme | Float/clear in each writing mode, equality/difference flags, decoration bounds, outline width/offset/focus behavior and repaint decisions |
| S8 | Adjuster/BuilderState/UserAgentStyle/computed defaults/StyleColor/KeywordColor call RenderTheme and platform subclass vtables | D5, renderer-free theme and caches; render theme delegates downward | P7 supplies implementation; P1/P6 rewrite their own consumers | Existing platform defaults/control styles, system/visited/dark colors, font metrics and UA stylesheet text; no headless approximation |
| S9 | Style::Image.h includes RenderObject; all image vtables expose renderer clients/sizing/drawing; CachedImage SVG mask/resource lookup, GeneratedImage client callbacks and FilterImage use CSSFilterRenderer | D6: descriptor/client/resource facts below, realization/render client/SVG-mask lookup above; retain G1 image virtuals and G2 slots | P8 after G1 Z-C (including its two style files); G2 P3 already merged; G6 owns backend internals | One load/URL cache, resource handle revalidation, natural vs used size, image-set scale, crossfade clients, gradient/filter/color output, invalidations and SVG context/masks |
| S10 | Interpolation::Client::renderer and TransformList blending read RenderBox; Styleable maps renderers/pseudos and drives KeyframeEffect/scroll/view timelines | D8; pure interpolation lower, animation/render orchestration upper through G3's extension | P9; G3 owns animation/** and DOM animation clients | Deterministic host clock, before/after-change styles, transition lists/events, pseudo identity, compositor decisions, box-dependent discrete blending and view-transition capture |
| S11 | TreeResolver constructs style and layout-interleaving state; Update roots renderer reconstruction; RenderTreeUpdater applies changes and generated/view-transition content | Move TreeResolver, Update and updater family to compose; split lower ElementUpdate/TextUpdate/root actions into StyleResolutionResult and BuilderState-required semantic state into StyleResolutionSession. TreeResolutionState traversal/retry state stays above | P11 after P0; G5 keeps RenderTreeBuilder family | Display:none/contents, anonymous/first-letter/before/after/backdrop/marker renderers, SVG update kinds, rebuild roots, callback suspension and exact interleave/resume order |
| S12 | GridPositionsResolver consumes RenderGrid/subgrid ancestry; rendering/style data leaks GridArea/GridSpan/CounterDirectives/Border/Outline into templates; zoom/transform helpers take renderers | Renderer algorithms to rendering/grid; values below style, renderer overloads above; G2 R first relocates common model data | P10 after G2 closes; P6 owns computed consumers; P9 owns transform interpolation | Subgrid named-line resolution, spans/implicit lines, data identity/equality, counters, zoom rounding and transform matrices |
| S13 | Lower/foreign paths reenter rendering: DOM 63, editing 45, animation 17, loader 9, SVG 7, Modules 1; WTF/CSS attribution also contains actual style templates | Gate all transitive reachability. G3 cuts DOM/editing/SVG/animation extension paths; G2 cuts resload callbacks; G1 cuts runtime reentry; actual style templates remain assigned to P1/P5/P6/P8/P9/P10 | P0 tracks every edge; P12/Z verify G1+G2+G3 closure, and P8 fixes style-side image callbacks | Detached documents, live lifecycle/destruction, resource and animation notifications remain real virtual services; no stopping traversal at a forbidden subsystem |
| S15 | Five template metadata edges use platform/graphics/RenderingResourceIdentifierType, a graphics identity marker; MemoryCache and CachedImage read render-view currentPaintTimeStamp; clip/motion-path wrappers reach SVG reference realization | Rename the lower marker to GraphicsResourceIdentifierType with the same public alias/one atomic generator; cache paint activity becomes lower resource-cache activity input, updated by render/paint; SVG lookup uses G3 neutral extension, realization remains upper | P0 one-header marker rename; G2 resload owner fixes MemoryCache/CachedImage; G5/G6 publish paint activity; P10 fixes path wrappers | Identical id uniqueness, pruning time/paint-throttle behavior, SVG URL/fragment scoping, missing targets and invalidations |
| S14 | Native extraction, generators, forwarding headers and public inline declarations can retain Render*/Layout even after link cuts | Exact TU/header manifests, per-TU compiler dependency scan, public-header syntax checks, standalone linked API tests, relocation | P0 tooling, P12 extraction, R path/generator cleanup, Z enforcement | No vendored engine/upper headers, duplicate native symbols, omitted registrations or unexercised API |

The 498 exact edges are retained in edge-owners.tsv, including non-style rows. The MemoryCache/CachedImage paint timestamp seam must be closed by G2 resload, with any G5/G6 producer hook merged; it is not deferred to an optional later paint gate. Path/transform adapters from P10 must not reconstruct concrete SVG renderers below style. P0 re-runs --why for any survivor, names the actual source/header/TU, and expands the appropriate package contract. A foreign attribution is a prerequisite to solve, not a STOP node.

## 3. Gate tooling specification (P0 implements; this design does not)

scripts/g4-gate.sh [--report-only] selects BUILD_DIR (default build/cut). It fails on missing/empty archives, missing required root families, incomplete graph reports, unresolved native extraction inputs, stale/inactive dependency-only results or exhausted 6,000-seam cap. Store all artifacts under build/closure/g4/, include git HEAD, configured source/build paths, archive/object timestamps, exact roots and manifests, and rebuild a private graph cache for that built tree. Build the tree successfully before measurements; a hash alone is not proof of object freshness.

1. Run symbol-closure.py without seams, with JSON byte output. Run it again against G4-F. The starting exact configuration is measurement.json; use it to reproduce the 498 baseline.
2. Keep the 498-seam stock-classifier baseline and an additional owner-corrected baseline. A general qualified-owner/provenance repair must distinguish Style::LineWidth from rendering/line/LineWidth, and NullDocumentEditing's owner from its argument types; never use per-class allowlists. G4-F includes all rendering and layout directory groups (all subgroups, including adwaita and future subdirectories), Render*-owned class symbols/metadata, Layout::/LayoutIntegration::/InlineDisplay::/InlineIterator::, LocalFrameViewBase, FrameView, LocalFrameViewLayoutContext and compose implementation symbols/directories. Class-owner matching includes vtables/typeinfo/VTT/thunks/guards and templates instantiated on forbidden classes; a lower function merely taking a neutral geometric value must not be misclassified because of an argument. Add a directory-prefix option or enumerate the current full group set without weakening G1/G2. Also enforce G1 page-runtime classes with no STOP exceptions and animation runtime implementations above style. Runtime or compose access via an exported C thunk remains forbidden.
3. Maintain required callable operations (resolve element/pseudo/page/keyframe, adjust, compute/store/drop style, invalidate, query, serialize computed values, image descriptor construction/selection, interpolation). At cutover map mixed initial roots to their lower successors, document both names and prove a nonempty match. Add the actual cssstyle C ABI roots and all cssstyle-defined exports/vtables as audit roots. TreeResolver/RenderTreeUpdater are positive roots of a separate compose audit, never cssstyle roots.
4. scripts/g4-style-includes.py [--report-only] [FILE...] scans every TU and public header in docs/cut/G4-cssstyle-sources.txt with extract-native's compiler -MM dependency method and the selected build's real flags. Ninja check-layer-includes gives a useful broad census too; unified neighbors cannot be excused in the isolated native manifest. Resolve forwarding headers by source path/content, as G2 does. Missing dependencies are errors, never excluded by -MG. Ban rendering/, layout/, compose/, runtime page/loading/animation headers transitively. Pure data currently in rendering/style must really move to a lower directory through G2 R/P10; no behavior-header allowlist.
5. Produce g4-counts.json with raw bytes, matched roots, seam totals/by package/by source and target, include counts, unresolved/unclassified edges, and isolation/parity status. --report-only still prints RED and records failures; it changes only the exit policy for expected unfinished cuts, never missing-input errors. Report-only output must not say GREEN because seam edges were hypothetically cut.
6. R/P12 run scripts/check-isolation.sh cssstyle FORBIDDEN DEPS... with actual Cargo dependency closure, including all native support dependencies and excluding any upper crate. Add a fail-closed wrapper: require at least one cssstyle test binary with the linked shim entry points, not just some executable in the helper's shared /tmp target. Serialize isolation runs across gates because the existing helper uses fixed /tmp/margen-isolation-* directories. Inspect declared deps, linked symbols and dynamic libraries, plus native/ and generated public include provenance. Ban Render*, Layout::, compose, Page/Frame/loading/editing/AX implementations, animation runtime and paint backend symbols. Font/image metadata and scalar geometry stay permitted only in their declared lower crates.
7. Test a real isolated pipeline: parse stylesheet + construct/populate a domtree document + resolve selector/cascade/custom properties/pseudo style with explicit viewport/theme/container/anchor facts + serialize computed values + drop every handle. No Page, render tree or Skia paint context is created. Separately test an integrated compose fixture exercising interleaved container/anchor layout and renderer reconstruction.

Pass criteria: **zero G4-F seams; zero transitive forbidden include violations; zero unknown-owner survivors; zero forbidden symbols and upper Cargo dependencies in an actual cssstyle isolation test; integrated build and quick/full tiers GREEN with 0 lost golden tests; F01-F28 green**. Record before/after numbers and isolation output in CUT-PLAN, G4-design and PHASE1-PROGRESS. Plain MB is measured and minimized, without inventing a missing bound. Wire enforcement into check-quick only after the final gate passes.

## 4. Lead decisions requested (recommendations)

L1. Confirm stylecompose as the separate native/Rust compose component name and G7 owner. Reserve compose/ for upper orchestration. Recommend accepting; cssstyle stays usable with no render dependency.
L2. Give G4 exclusive ownership of the exact style/theme/updater files in g4-packages; G3 owns all dom/html/svg/animation files, G5 owns remaining rendering/layout, G6 owns paint backends. Owners apply boundary call-site patches supplied by other gates. Recommend this schedule over concurrent edits/P0b commits to the same header.
L3. Final G4 enforcement depends on G3's renderer/style/animation extension cut as well as G1/G2. Recommend explicitly recording G3 as a closing prerequisite, while starting source-local packages now.
L4. G2 R relocates common rendering/style data before G4 P10; G1 Z-D owns its earlier moves. Recommend preserving those owners and avoiding redundant relocation in G4.
L6. Reserve P0's one-header neutral graphics-marker rename and require G2's resource-cache paint-activity cut/producer hook in the shared schedule. Recommend accepting; neither is waived because of misleading symbol spelling or a resource STOP set.
L5. No MB limit is specified for G4. Recommend enforce zero upper closure/includes plus measured real isolated size; decide a numeric ceiling only after the legitimate lower closure is isolated. This is not a request to weaken the zero-edge requirement.

LEAD DECISIONS ON THE G4 DESIGN (2026-12-01; binding; no reply needed): all recommendations in g4-design.md are approved.
- The compose directory and crate are named stylecompose. This also answers G3's O5.
- The file reservations are approved as listed.
- G4's final closure depends on G3 closing.
- G2's relocation (G2 R) goes first; G4 relocates after it.
- Pass criterion: zero forbidden edges, with the measured size recorded against the bound.
- The graphics-marker and cache-activity ownership handoffs go as recommended.

SHARED BUILD FILES (lead standing rule, 2026-12-01): make the Sources.txt, Headers.cmake and CMake insertions your package needs yourself. Additions only, in alphabetical position inside the right blocks, never the Sources.txt end block, no edits to others' lines. Use one separate "P0b: <pkg> wiring" commit and list it in the PR. Never wait for the lead to apply them.

## P0 reproducible census configuration

```json
{
  "repo": "/home/leo/projects/g1-zb",
  "head": "53ebcfaccc6ed73387ed7d8b26823c400eb62839",
  "roots": [
    "^WebCore::Style::Resolver::styleForElement",
    "^WebCore::Style::Resolver::styleForPage",
    "^WebCore::Style::Resolver::styleForKeyframe",
    "^WebCore::Style::Adjuster::adjust",
    "^WebCore::Style::Scope::",
    "^WebCore::Style::DocumentScope::",
    "^WebCore::Style::(?:Extractor|ComputedStyleSerializer)::",
    "^WebCore::Style::ComputedStyle::",
    "^WebCore::Style::ContainerQueryEvaluator::",
    "^WebCore::Style::AnchorPositionEvaluator::",
    "^WebCore::Style::Image::",
    "^WebCore::MQ::MediaQueryEvaluator::evaluate"
  ],
  "forbidden_regex": "^(?:(?:non-virtual thunk to |virtual thunk to |vtable for |typeinfo (?:name )?for |guard variable for |construction vtable for |VTT for ))?(?:WebCore::(?:Render[A-Za-z0-9_]*::|Layout::|LayoutIntegration::|InlineDisplay::|InlineIterator::|LocalFrameViewBase::|FrameView::|LocalFrameViewLayoutContext::|RenderTreeUpdater::)|WTF::[^ ]*<WebCore::(?:Render[A-Za-z0-9_]*|Layout::|LayoutIntegration::))",
  "forbidden_dirs": "WebCore/rendering,WebCore/rendering/svg,WebCore/rendering/updating,WebCore/rendering/line,WebCore/rendering/style,WebCore/rendering/shapes,WebCore/layout",
  "measurement_tool": "/home/leo/projects/webcore-htmlcss-cut/scripts/symbol-closure.py"
}
```

## P0 freeze (implemented 2026-12-01)

Path decision: the lead named the compose directory and crate **stylecompose**. Every `compose/...` reservation in this design and in G4-packages.md is `webkit/Source/WebCore/stylecompose/...`, C++ namespace `WebCore::StyleCompose`. The frozen per-file ownership is G4-ownership.tsv (one owner per file, no duplicates); manifests are G4-cssstyle-sources.txt and G4-compose-sources.txt; temporary upper entries are in G4-transitional-entries.tsv.

### Frozen contracts (style/, lower; no Render*/Layout::/runtime header)

| Header | Contents |
|---|---|
| StyleRenderInputs.h | StyleResolutionGeneration; StyleElementIdentity (Element* + optional PseudoElementIdentifier); StyleViewportInputs (active render view, default/small/large/dynamic/layout/media viewport FloatSize, page/text/frame/device zoom, printing, pagination, page size, root writing mode, root/body style); StyleBoxKind; StyleElementRenderFacts; ContainerQueryFacts (renderer/parent/eligibility, physical LayoutSize, logical LayoutUnit sizes, writing mode, zoom); TransformReferenceInputs; StyleResolutionInputs |
| StyleRenderFactsProvider.h | elementFacts, containerFacts, copyExistingStyle (unique_ptr<ComputedStyle>), containerDependencies (StyleContainerDependencySnapshot: element/pseudo identity + logical border-box size + the box style's container-type, which selects width-only or both-axes comparison), anchorDependencies (StyleAnchorDependencySnapshot: stable box-registration id + element/pseudo identity + absolute bounds + ordered containing-block content sizes + dependent identities), positionTryDependencies (identities); **DetachedStyleRenderFactsProvider** |
| StyleActionClient.h (was StyleInvalidationClient.h) | Style::StyleInvalidationReason bits; StyleInvalidation records; applyInvalidations(span), requestStylePass(reasons), publishRootStyleChanges; **DetachedStyleInvalidationClient** |
| StyleAnchorInputs.h | AnchorPositionResolutionStage (uint8_t); frozen StyleAnchorInputs record removed by P4 deviation |
| StyleTheme.h | systemColor, focusRingColor, selection/list-box/search/annotation/default-button colors, tapHighlightColor (CSS_TAP_HIGHLIGHT_COLOR), platformFocusRingWidth, minimumMenuListSize, extraDefaultStyleSheet, attachmentStyleSheet (ATTACHMENT_ELEMENT), adjustStyle, hasAppearanceForElementTypeFromUAStyle, adjustSliderThumbSize, adjustTextControlInner{Container,Placeholder,Text}Style, isControlStyled, supportsBoxShadow, supportsHover, supportsMeter, mayNeedBleedAvoidance, platformColorsDidChange, purgeCaches. Signatures and constness are RenderTheme's |
| StyleImageInputs.h | StyleWrappedImagePtr (= WrappedImagePtr); StyleImageClientIdentifier (AtomicObjectIdentifier); size request; SVG context; StyleImageInputs; StyleImageClient::imageChanged(StyleWrappedImagePtr, const IntRect* = nullptr); StyleImageAttachment (virtual destruction) |
| StyleUsedValueInputs.h | property, existing/animated style, update/layout flags, physical/logical boxes, margin/padding RectEdges<LayoutUnit>, column/row tracks, transform reference, SVG non-box geometry, zoom |
| StyleAnimationInputs.h | reference-box size (nullopt = existing empty-size branch), current style, transform prefix, zoom, device scale, sampled properties, OptionSet<AnimationImpact>, accelerated flag |
| StyleResolutionResult.h | ResolutionRecords::ElementUpdate / TextUpdate (exact copies of StyleUpdate.h's records), ElementUpdateRecord / TextUpdateRecord (owning target + retained nullable parent, as Update::addElement/addText), svgRendererUpdates, StyleRootStyleChanges::initialContainingBlockUpdate |
| StyleResolutionSession.h | StyleAnchorElements / StyleAnchorPositionedState / StyleAnchorPositionedStates (exact copies of AnchorPositionEvaluator.h's AnchorElements/AnchorPositionedState/AnchorPositionedStates: the lower part of TreeResolutionState); the session borrows inputs, provider, invalidation client, theme and the anchor state map |

All WebCore types are written `WebCore::`-qualified inside `namespace Style`, because Style declares homonyms (Style::Color, Style::URL) whose visibility would otherwise depend on include order (the uncommitted draft had exactly that ODR hazard). Each header syntax-checks standalone (`-include config.h`).

Absence semantics: DetachedStyleRenderFactsProvider/DetachedStyleInvalidationClient answer exactly what today's code computes when `document.renderView()`/`element.renderer()` is null (no box, unknown container, unresolved anchors, no existing box style, no registered boxes, renderer-side actions skipped by their null checks). They are real implementations for detached documents and renderer-free cssstyle sessions, never installed for a living render tree.

### Integrated adapters and bootstrap

stylecompose/G4StyleServices.{h,cpp}: `StyleCompose::initializeG4StyleServices()`, `g4StyleServicesInitialized()`. The integrated theme (LegacyStyleTheme, ledger T-P0-theme) forwards each operation to `RenderTheme::singleton()` / the static RenderTheme function that cssstyle calls today, so behavior is unchanged until P7. There is no static initializer and no lazy fallback; `Style::defaultStyleTheme()` (the single process-wide theme accessor) RELEASE_ASSERTs installation. P1–P11 adapters register through their own reserved TUs (G4-ownership.tsv) and are reached from compose; a lower session always receives its theme/provider/client explicitly.

Composition bootstrap hook (G7/lead applies; P0 does not edit Source/Margen): install `WebCore::StyleCompose::initializeG4StyleServices();` in the G7 composition root `webkit/Source/Margen/MargenComposition.cpp`, under the binding G7 L4 decision. The hook remains an explicit, referenced call. No consumer exists before P1/P6/P7 adopt the theme, so P0 parity does not depend on the hook.

G3 extension contracts consumed (not redefined here): `WebCore::StyleInvalidationClient`/DOMStyleLayer (dom RAII invalidation, G3 D6; distinct from `Style::StyleInvalidationClient` above), `DocumentUpdateDriver` (G3 D8; its implementation moves into stylecompose), `ComputedStyleFacts`, `DOMRenderLayer` and `DOMAnimationLayer`. G3 P0 is now merged at 8b42fd14's integration ancestry. Consumers (P3, P5, P9, P11) bind to those merged declarations; P0 does not duplicate or alter them.

### API-root correspondence (final cssstyle roots)

| Census root family | Lower successor root (cssstyle) | Upper remainder (compose audit) | Package |
|---|---|---|---|
| Resolver::styleForElement/styleForPage/styleForKeyframe | same names, consuming StyleResolutionSession/Inputs | StyleResolverInputsAdapter | P1 |
| Adjuster::adjust* | same names, consuming StyleResolutionInputs + StyleTheme | StyleResolverInputsAdapter | P1 |
| Scope::*, DocumentScope::* | same names; dependency lists + StyleInvalidationClient | StyleScopeInvalidationAdapter | P3 |
| Extractor::* | Style::ComputedStyleSerializer::* | StyleUsedValueExtractor::* | P5 |
| ComputedStyle::* | same names (render overloads removed) | StyleComputedValueAdapter | P6 |
| ContainerQueryEvaluator::*, MQ::MediaQueryEvaluator::evaluate* | same names over ContainerQueryFacts/StyleViewportInputs | StyleQueryFactsAdapter | P2 |
| AnchorPositionEvaluator::* | lower arithmetic over AnchorEvaluationInputs | G4AnchorGeometry, G4AnchorScrollSnapshots, StyleAnchorSessionAdapter | P4 |
| Image::* | same names over StyleImageInputs/StyleImageClient | StyleImageRenderer, StyleImageEffects, G4StyleImageClient | P8 |
| (added) Interpolation::*, Styleable identity | same names over StyleAnimationInputs | StyleableRenderAdapter, StyleAnimationCoordinator | P9 |
| compose audit roots | none (never cssstyle roots) | Style::TreeResolver::*, RenderTreeUpdater::*, StyleCompose::* | P11 |

A root family may only be renamed together with its successor in this table and a nonempty match in g4-counts.json.

### Gate tooling

scripts/g4-gate.sh [--report-only] [--census] [--build DIR] [--source DIR] measures four forbidden definitions on one freshly parsed graph of the selected build (fresh dry-run check, nonempty archives, all twelve root families matched, 6,000-seam cap, no graph STOP set, private cache under build/closure/g4/):

- **stock** — the approved census classifier unchanged (forbidden_regex + group_of in the seven census directories). Reproduces 498 seams on the census tree.
- **corrected** — the same forbidden definition with owner attribution repaired: the owner is the qualified prefix before the last top-level parameter list (so `decltype(auto)` return types, `operator()` and lambdas no longer become owners), a Style:: class resolves to its Style-prefixed header before any bare basename (Style::LineWidth is style, not rendering/line/LineWidth), other WebCore classes resolve by declaration provenance (NullDocumentEditing is dom, never its RenderBox argument), and only-forward-declared marker types by unanimous forward declaration.
- **core** — the final render/layout set G4-F: every rendering*/layout* directory group (enumerated from the classifier index and matched by prefix, so new subdirectories are included), Render/Layout owners by declaration provenance including template arguments and metadata (vtables, typeinfo, VTT, thunks, guards), the Layout/LayoutIntegration/InlineDisplay/InlineIterator namespaces and LocalFrameViewBase/FrameView/LocalFrameViewLayoutContext. Graphics `Rendering*` classes declared in platform/graphics are not render owners.
- **wider** — core plus G1 page-runtime owners, page/editing/accessibility/history/animation and loading-driver groups and compose/stylecompose.

core and wider classify every allocated section of the graph, not only Itanium-mangled ones (stock and corrected keep the mangled-only census set). A C-linkage function or named C constant has no C++ owner, so its defining object's directory group decides: an exported C thunk or scalar adapter in rendering/ or stylecompose/ is forbidden even when nothing after it is. An unnamed non-executable data section (a merged literal pool `.rodata.str1.1`/`.rodata.cst8`, a `.L` local constant, an unsuffixed data section) is part of whatever code in its object references it: it is forbidden only while every same-object referrer is forbidden (greatest fixed point), and by object provenance when it has no referrer (initializer arrays). Without that rule a WTF COMDAT template whose definition the graph takes from an accessibility or editing object would turn its string pool into an upper seam. Executable sections never inherit: ELF SHF_EXECINSTR flags preserve the classification of local upper implementations in `.text`, `.text.*` and misleading data-like section names, whoever calls them. Named data sections also never inherit, so local vtables and templates instantiated on forbidden classes keep their own classification. A compiled C/C++ graph fixture asserts all of this on every run (c-linkage-cases.json).

Classifier, owner-prefix and forbidden-owner cases are asserted on every run (classifier-cases.json, forbidden-cases.json). scripts/g4-style-includes.py scans every manifest TU and public header with the build's real compiler flags and `-MM` (missing headers are errors), resolving forwarding headers by content.

### Census reproduction (preserved g1-zb tree, 53ebcfac, read-only; artifacts build/closure/g4-census-p0/)

| Measurement | stock | corrected | core (G4-F render/layout) | wider (+runtime/compose) |
|---|---:|---:|---:|---:|
| Seams (frontier edges) | **498** | 2,058 | 11,342 | 986 |
| Distinct forbidden targets | 264 | 974 | 1,291 | 392 |
| Unknown-owner edges | 0 | 0 | 2 | 2 |
| Object-provenance attributed edges | 47 | 212 | 857 | 89 |
| Forbidden reachable sections | 8,360 | 8,754 | 9,632 | 18,023 |

Plain closure 22,513,253 bytes, 235 matching roots (twelve families). The one-pass frontier equals the shared iterative algorithm on stock (asserted). Stock reproduces 498 exactly; its 28 Style::LineWidth targets and the 2 NullDocumentEditing sources disappear under corrected attribution; the 5 RenderingResourceIdentifierType targets remain on the census tree only because it predates the marker rename (core, which matches owners by declaration provenance, already has 0).

Why corrected/core are larger than stock: the stock bare-name classifier marks misattributed hub nodes (page/, html/shadow, editing code reached through argument types and basenames) as render-owned, so its search stops early at them. With attribution repaired the search continues through the page runtime (G1, not yet closed) and reaches the real render/layout targets behind it. Core therefore exceeds the shared tool's 6,000-seam cap; the exact one-pass report is complete and records `exceeds_shared_tool_cap`. Wider stops at the runtime boundary itself, hence its smaller count. The two remaining unknown owners are a demangling failure (Style::applyValueCoordinatedValueListProperty<…ensureMaskLayers…>) and the free template WebCore::fromCSSValueID<ImageRendering> emitted only in a root bundle; both are reported, not excused.

### Own-build baseline (refreshed; base origin/rust-workspace 4054e9a0 versus g4-p0 merged on it)

Both trees were built with the six Margen targets, and each was measured fresh with `scripts/g4-gate.sh --report-only --build build/g1`. The base run used the same scripts and a manifest without the ten new contract headers. Artifacts are in build/closure/g4-before-base/ and build/closure/g4-after/.

| Measurement | base 4054e9a0 | g4-p0 | Change |
|---|---:|---:|---|
| stock seams | 498 | **493** | −5: exactly the RenderingResourceIdentifierType metadata edges (ImageBuffer ×3, FontCustomPlatformData::create, NativeImage), removed by the marker rename |
| corrected seams | 435 | 430 | −5, the same edges |
| core seams (G4-F) | 1,253 (389 targets) | 1,253 | none (core already matches owners by declaration provenance) |
| wider seams | 983 | 983 | none |
| unknown-owner edges (core/wider) | 2 / 2 | 2 / 2 | none |
| plain closure | 22,514,444 B | 22,514,432 B | −12 B |
| g4-style-includes | 419/696 files, 16,075 pairs, 246 headers | 428/706 files, 16,084 pairs, 246 headers | +10 contract headers; 9 of them carry 1 pair each, StyleTheme.h has 0 |
| G1 link | GREEN (0 PAGE) | GREEN | none |
| G1 includes | 211 objects, 378 violations | same | none |
| G2 css / resload seams | 37 / 48 | 37 / **43** | resload −5 (the same marker edges) |
| G2 includes | 271/408 files, 18,863 | same | none |

G1 Z-C (merged in 4054e9a0) cut the page-runtime reentry from style. With it, corrected falls from 2,054 to 435 and core from 11,346 to 1,253 (both measured on 224faa97 before it). This confirms the census explanation: the large corrected and core counts were transitive paths through page/.

The single forbidden header in the new contracts is `rendering/style/RenderStyleConstants.h`. It arrives only through the existing lower `style/PseudoElementIdentifier.h` (needed for StyleElementIdentity), and it is pure data that G2 R relocates (G4 P10 handles anything left after that). No contract includes a Render, Layout or runtime header directly.

PR #23 result lifetime clarification: ElementUpdateRecord owns its actual element/pseudo target with Ref<Element>; element and text records retain optional resolution-time parents with RefPtr<Element> until application or destruction. Null parent means no supplied parent. Borrowed fact identities require producer retention through pass consumption; a Document alone cannot retain unlinked elements.

### PR #23 review re-baseline (g4-p0 cea27352 build; artifacts build/closure/r3-before/ with the pre-review gate, build/closure/r5-after/ with the fixed gate)

| Measurement | pre-review gate | C-linkage/ownerless gate |
|---|---:|---:|
| stock / corrected seams | 494 / 430 | 494 / 430 (identical edge sets) |
| core seams | 1,226 (380 targets) | 1,226 (identical edge set) |
| wider seams | 954 (380 targets) | 954 (identical edge set) |
| core forbidden reachable sections | 9,667 | 9,787 |
| wider forbidden reachable sections | 18,067 | 18,232 |
| census tree stock | 498 | 498 |

The newly classified C-linkage and ownerless upper sections (+120 core, +165 wider) are all reachable only behind existing seams, so on the current tree no lower root escapes through a C thunk; the gate now proves that instead of assuming it. stock 494 versus the earlier 493 comes from the G1 Z-C/G2 P5 merge, not from the gate.

### PR #23 executable-section re-check (bbb34e9c build)

The ownerless-data exception excludes every SHF_EXECINSTR section. The shared ELF
reader now records flags without changing its existing graph fields. Unnamed
upper executable sections retain object provenance regardless of their referrers;
only non-executable data may inherit. The compiled fixture includes a lower style
root calling an allowed WTF function in a rendering object, which calls local
helpers in `.text`, `.text.anonymous`, `.rodata.exec` and `.Lexec`. With the old
classifier its assertions fail (core 4 seams, wider 5); with the fix they pass
(core 6, wider 7). The WTF string pools remain allowed.

Both report-only runs use the same fresh build/g1 archives (780 objects, 109,413
sections); artifacts are build/closure/pr23-executable-before/ and
build/closure/pr23-executable-after/. Comparing every seam row, including groups
and shortest chains, finds identical lists in all four modes: zero additions or
removals.

| Mode | Seams before → after | Forbidden reachable sections before → after |
|---|---:|---:|
| stock | 494 → 494 | 8,378 → 8,378 |
| corrected | 430 → 430 | 8,768 → 8,768 |
| core | 1,226 → 1,226 | 9,787 → 9,787 |
| wider | 954 → 954 | 18,232 → 18,232 |

The gate remains RED for the existing closure/include/isolation/parity blockers.
check-quick passes: build has no work; 585 reftests, 484 passing, zero golden
losses; all 29 feature tests pass. No engine C++ changes.

## P4 P0 deviation: synchronous anchor evaluation (PR #38 M2)

Binding lead decision: AnchorEvaluationContext supersedes the frozen
StyleRenderFactsProvider::anchorFacts operation and StyleAnchorInputs record.
The latter had no integrated producer or consumer. A whole-tree search and searches
of origin/g4-p3, origin/g4-p6 and origin/g5-a1 found only the declaration and detached
implementation, so P4 removes them rather than preserving a second fact contract.
This P0 freeze amendment is reflected in D4 and the contract tables above.
StyleAnchorInputs.h now retains only AnchorPositionResolutionStage.

AnchorEvaluationInputs carries only resolved identity, rectangle, writing modes and
per-axis PositionedLayoutConstraints ranges/flags used by the lower arithmetic.
The upper LiveAnchorEvaluationContext reads them synchronously within each evaluation,
at the same live layout boundary as before extraction. It retains no renderer;
copied geometry lives only for that evaluation. P11 owns session/interleave orchestration; detached callers supply
an AnchorEvaluationContext returning absent inputs. Name selection, legality,
fallback mapping, anchor-size dimensions and zoom arithmetic remain below.
Registry dependencies still use StyleRenderFactsProvider::anchorDependencies; that
separate invalidation operation is unchanged.

## P3 review handoffs (PR #34)

- P12: isolated cssstyle / resolve-css uses the lower no-render-tree scope-invalidation
  default when no compose factory is registered. It supplies false hasRenderView,
  empty geometry registries and viewport state, and no render actions. Viewport
  animation notification stays on Styleable in Scope, including detached documents.
  Applied styles use Node::renderStyle through G3's neutral RendererHandle.
- P11: sessions own their borrowed facts/actions. DocumentScope's explicit-services
  dependency-pass overloads accept session services without global registration.
  The program-wide factory is only the legacy integrated convenience entry; compose
  still registers it in initializeScopeInvalidationServices. P11 must use explicit
  session services for independent per-session providers. The allocation-free scroll
  callback preserves the current post-resolution call order.
- P11 transitional actions: publishRootStyleChanges and requestStylePass remain
  implemented in StyleScopeInvalidationAdapter. Production callers still apply the
  initial containing-block update via RenderTreeUpdater and schedule via Document;
  P11 owns routing these through its session's action client at orchestration cutover.
  The P3 plumbing target checks clone/publish and scheduling against that behavior,
  plus absent-render-tree actions. R removes transitional registration at cutover.

Caller handoffs for owner review:

- G3 D1: accepted mechanical dom/Document.cpp relation-commit callback in 90d369dc
  (lead decision F3). Preserve it when D1 reconciles the Document entry point. Existing
  history is retained; new commits are built independently before pushing.
- P11: existing style/StyleTreeResolver.cpp relation-commit callback in d340f431.
- Lead F5: add margen_g4_p3_plumbing to check-quick; P3 does not edit check scripts.

## P9 deviations and handoffs (interpolation facts, Styleable identity, animation composition)

Recorded by G4 P9 (branch `g4-p9`).

- **Interpolation (D8).** `Interpolation::Client::renderer()` is replaced by `std::optional<LayoutSize> referenceBoxSize() const` (nullopt is the old no-box / non-RenderBox branch: the empty size). `StyleAnimationInputs::referenceBoxSize` is `LayoutSize` instead of the frozen `FloatSize`, the type `RenderBox::borderBoxSize()` produced (P0b). `Interpolation::InputsClient` (`StyleInterpolationInputsClient.h`) answers a Client from plain `StyleAnimationInputs`, so interpolation (transform prefix, noninvertible-matrix and discrete fallback, additive/accumulative composition) is callable with no renderer and no animation runtime. `KeyframeEffect` implements `referenceBoxSize()` from its target's `RenderBox` border box (caller handoff). `StyleTransformList.cpp`, `StyleTransform.cpp` and `StyleInterpolationFunctions.h` no longer include `RenderBox.h`.
- **Styleable identity.** `Styleable`/`WeakStyleable` keep the element + pseudo identity, `fromElement`, equality/hash, the Element animation-state accessors (forwarding inline to G3's element extension) and `capturedInViewTransition()` (element data). `viewportSizeDidChange`/`queryContainerDidChange` stay member functions (Scope calls them, including on detached documents) and reach the animation runtime only through two new `DOMAnimationLayer` operations (P0b); `DocumentAnimationLayer` carries the original bodies, the null layer reports nothing.
- **`stylecompose/StyleableRenderAdapter`.** `fromRenderer`, `renderer`, `mayHaveNonZeroOpacity`, `willChangeRenderer` and the renderer half of `setCapturedInViewTransition` (bodies unchanged).
- **`stylecompose/StyleAnimationCoordinator`.** `computeAnimatedStyle`, `computeAnimationExtent`, the accelerated-animation queries, `animationWasAdded/Removed`, `removeStyleOriginatedAnimationFromListsForOwningElement`, `elementWasRemoved`, `applyKeyframeEffects`, `cancelStyleOriginatedAnimations` (both), `animationListContainsNewlyValidAnimation`, `updateCSSAnimations/Transitions/ScrollTimelines/ViewTimelines` (bodies unchanged). The style-originated controller reads use G3 AN's `DocumentAnimationExtension` statics, as AN's "exact caller switch" prescribes; the two `StyleTreeResolver.cpp` expressions of that switch (`ensureStyleOriginatedTimelinesController`, `existingTimeline`) are switched in the handoff commit.
- **Caller handoff (one mechanical commit).** `animation/{WebAnimation,AnimationTimeline,CSSTransition,StyleOriginatedAnimation,DocumentAnimationExtension,KeyframeEffect,ScrollTimeline,ViewTimeline,DocumentTimeline,AcceleratedEffectStackUpdater}` (owner G3 Z/AN), `rendering/{RenderElement,RenderBoxModelObject,RenderLayer,RenderLayerBacking,RenderLayerCompositor,RenderView,RenderViewTransition}` and `rendering/updating/RenderTreeUpdater*.cpp` (G5/P11), `rendering/anchors/G4AnchorGeometry.cpp` and `stylecompose/StyleAnchorSessionAdapter.cpp` (P4), `style/StyleTreeResolver.cpp` (P11), `style/StyleExtractor.cpp` (P5), `page/EventHandler.cpp` (page owner). Each call site keeps its position and arguments; only the receiver form changes.
- **Remaining (ledger T-P9-\*).** The animation to stylecompose calls above are an upward edge that disappears when G3 Z/AN folds the list management into the animation extension. `Styleable.h` still includes `WebAnimationTypes.h` for the accessor typedefs; the pure animation typedefs and the `BlendingContext` of `AnimationUtilities.h` that `Interpolation::Context` uses are G3's to relocate below `animation/`.
- **Plumbing.** `margen_g4_p9_plumbing` (optional target, `g4_p9_plumbing.cpp`; the lead adds it to check-quick) asserts pure box-dependent transform blending against the live animated style, identity and renderer mapping (element, `::before`, detached), view-transition capture, opacity and compositor queries, CSS animation lists, transition start/finish/cancel with before/after/starting style, scroll and view timelines with removal, and the viewport/container notifications through the DOM animation layer.

## P1 deviations: resolver, adjuster and document style (Style::ResolverRenderServices)

Binding facts: P2's length context and P11's session assembly are not on the base this package merged, so the resolver
family consumes the D1 value types through one narrow, P1-owned lower interface instead of waiting for them.

- **`Style::ResolverRenderServices`** (`style/StyleResolver.h`, process-wide, installed by `initializeG4StyleServices()`
  through `StyleCompose::initializeResolverRenderServices()`; `setResolverRenderServices(const*)` returns the previous
  one so a test or session can decorate it, as P3's scope-invalidation factory does). Operations: `elementFacts(Element)`
  (D1 `StyleElementRenderFacts`: kind, `currentStyle` = renderer->style(), replaced/out-of-flow flags),
  `viewportInputs(Document)` (D1 `StyleViewportInputs`: the four viewport sizes, zoom/scale/printing/pagination,
  `rootWritingMode`, and the P0b field `renderViewStyle`), `updateRenderViewFontCascade(Document)` (the one box-tree
  action). The detached default answers exactly what the old null checks computed. The live fields it does not fill
  (parentBoxStyle, eligible containment, static position, layout/media sizes, text zoom) belong to their consumers (P2).
  Installing the detached services over a living render tree is an error: the root propagation fails loudly.
- **P0b**: `StyleViewportInputs::renderViewStyle` (the initial containing block as the box tree holds it; the writing-mode
  propagation clones it and it can differ from `Document::initialContainingBlockStyle()`).
- **Lower/upper split.** `Adjuster::computeRootPropagation(RootPropagationInputs) -> RootPropagationChanges` and
  `Style::resolveDocumentStyle(const Document&)` are lower and renderer-free. The old entry points
  (`Adjuster::propagateToDocumentElementAndInitialContainingBlock(Update&, const Document&)`, `Style::resolveForDocument`)
  keep their names and callers (StyleTreeResolver.cpp, DocumentUpdateDriver.cpp) as upper definitions in
  `stylecompose/StyleResolverInputsAdapter.cpp` (ledger T-P1-adjuster, T-P1-document). `resolveForDocument` applies the
  paginated column progression to the multi-column flow after the lower style is complete; the old code applied it in
  the middle, but `updateColumnProgressionFromStyle` reads only the column axis/progression and writing mode, all
  final by then.
- **Theme.** Adjuster, BuilderState and UserAgentStyle call `Style::defaultStyleTheme()` (P6/P7 accessor); their
  RenderTheme/PlatformRenderTheme includes are gone.
- **Not done here (owner):** the session shape (`StyleResolutionSession`) is not threaded through Resolver (P11 assembles
  sessions; R removes the process-wide convenience and the three ledger rows). `LengthResolutionContext::renderView` and
  the BuilderResolutionContext initializer are P2's. Pure-data headers still included from rendering/ (Pagination.h,
  RenderStyleConstants.h) wait for G2 R / P10.
- **Handoff:** add `margen_g4_p1_plumbing` to `scripts/check-quick.sh` (lead; P1 does not edit check scripts).

## P2 handoffs (length contexts and media/container/conditional query facts)

Contract. `Style::QueryFactsServices` (style/StyleResolutionContexts.h; pure abstract, process-wide accessor, detached default with
real absence semantics) is the single provider the length-resolution contexts and the query evaluators read: `viewportInputs(Document)`,
`containerFacts(Element)`, `boxStyles(Element)`, `canRender3DTransforms(Document)` and `evaluateAnchor/evaluateAnchorSize`. The live
implementation (rendering/style-inputs/StyleQueryFactsAdapter, installed by initializeG4StyleServices) takes the view facts from P1's
`Style::ResolverRenderServices::viewportInputs` (one producer) and adds only what that producer leaves out. Container facts distinguish
no renderer (`hasRenderer` false), a renderer that is not a box (`contentBoxSize` unset), a box not yet in the render tree (`hasParent`
false), a box without eligible containment, and a laid-out zero-sized box (present size zero); the four non-box states are Unknown for size
features, never false. `MQ::FeatureEvaluationContext::renderer` is replaced by `std::optional<ContainerQueryFacts> container` (two P0b
commits: additive field, then removal). `LengthResolutionContext::renderView()` is replaced by `viewportDocument()`; `CSSResolutionContext` is
unchanged (`hasRenderView()` is kept and answered from the viewport facts). Lazy behavior is kept: the viewport dependency flag is set before
the no-view test, the compositor is created only when transform-3d is evaluated, the principal-box facts are asked only on the inline-size
branch that read the renderer, and font-relative units read the style lazily as before.

Handoffs.
- G2 Z: `LengthResolutionContext::renderView()` no longer exists; follow-ups to CSSResolutionContext/LengthResolutionContext must use
  `viewportDocument()` / `viewportInputs()`. `conversionDataForStyle` and `computeUnzoomedNonCalcLengthDouble` take the viewport document.
- P1: `ResolverRenderServices::viewportInputs` is the viewport producer P2 consumes; its pageZoomFactor must keep equalling RenderView's
  (P2 plumbing pins it). BuilderState keeps constructing BuilderResolutionContext(BuilderState&) unchanged.
- P10: `Style::adjustForAbsoluteZoomFactor(int, double)` (StyleResolutionContexts.h) is the zoom-fact form of
  `adjustForAbsoluteZoom(int, const ComputedStyle&)`; fold it into StyleZoomPrimitives and rebase the style overload on it.
- P11/R: replace the process-wide accessor with the session's `StyleResolutionInputs::viewport` and `StyleRenderFactsProvider::containerFacts`
  (T-P2-context); `StyleAnchorSessionAdapter` is reached only through the services now.
- G3: svg/SVGLengthContext.cpp passes the document to conversionDataForStyle (mechanical, applied). G2 R-moved style/query/MediaQueryEvaluator.cpp and
  SizesAttributeParser.cpp and unowned style/StyleResolveForFont.cpp changed mechanically (one handoff commit).
- Lead: add `margen_g4_p2_plumbing` to check-quick next to the other G4 plumbing targets (P2 does not edit check scripts).


## P11 deviations and handoffs (compose traversal, update application and renderer construction)

Recorded by G4 P11 (branch `g4-p11`).

- **Moves (git mv, content unchanged in the first commit).** `style/{StyleTreeResolver.{h,cpp},StyleTreeResolverInlines.h,StyleUpdate.{h,cpp},TreeResolutionState.h}` and
  `rendering/updating/RenderTreeUpdater{,GeneratedContent,ViewTransition}.{h,cpp}` now live in `stylecompose/` as separate objects (`@no-unify`). Class and
  function names are unchanged (`Style::TreeResolver`, `Style::Update`, `RenderTreeUpdater`, `Style::PostResolutionCallbackDisabler`): every caller includes by
  bare name, so the move touches no caller and the compose audit classifies the objects by directory. `RenderTreeBuilder*`, `RenderTreePosition` and
  `ElementRendererFactory*` stay in `rendering/updating/` (G5). Manifests (`G4-ownership.tsv`, `G4-compose-sources.txt`, `G7-stylecompose-sources.txt`) follow the files.
  `G5-ownership.tsv` still lists the six updater rows under their old path (G5's file; handoff).
- **Lower records.** `Style::ElementUpdate`/`TextUpdate` are aliases of `ResolutionRecords::ElementUpdate/TextUpdate` (P0 contract). `Update::addResolutionResult(StyleResolutionResult&&)`
  ingests a renderer-free resolver's output in record order (elements, texts, SVG updates, root change); rebuild roots, update roots and application stay in `Update`/`RenderTreeUpdater`.
- **P0b `Style::StylePendingElementStyles`** (`style/StyleResolutionResult.h`): the one lower, read-only interface through which the container query evaluator reads a container's
  not-yet-applied style. `ContainerQueryEvaluationState::styleUpdate` (a `Style::Update` pointer) becomes `pendingStyles`; `Update` implements it. `StyleBuilderState`/`Resolver::ResolutionContext` carry
  a `StyleAnchorPositionedStates*` (the lower map `TreeResolutionState` now holds) instead of a `TreeResolutionState` pointer. No lower file includes the resolver, update or state headers any more.
- **`StyleCompose::StylePipeline`** (`stylecompose/StylePipeline.{h,cpp}`): `resolveTree(Document&, pendingUpdate, Host&)` is the loop `RenderDocumentUpdateDriver::resolveStyle` ran inline
  (resolve; while the resolver asks for layout: apply the update and lay out, resolve again; bookkeeping; apply the last update), with the resolver alive until the last application as before.
  The `Host` carries the three steps that touch the Document's private lifecycle state; `RenderDocumentUpdateDriver` implements it as a local class inside `resolveStyle`. Order, scope and
  state flags are unchanged. `resolveDocumentStyle` and `propagateRootToUpdate` replace `Style::resolveForDocument` and `Adjuster::propagateToDocumentElementAndInitialContainingBlock`
  (T-P1-document, T-P1-adjuster: closed, both declarations removed from lower headers). `Statistics` counts resolved trees and applied updates for the plumbing check.
- **Root actions (P3 handoff).** `RenderTreeUpdater::updateRenderViewStyle` publishes the initial containing block through `StyleInvalidationClient::publishRootStyleChanges`
  (`stylecompose/StylePipelineUpdate.cpp`), with a client created for each application (each interleaved layout generation sees the view as it is then). The adapter's body is the old `setStyle(clone)`.
  `requestStylePass`: neither the resolver nor the updater schedules a style pass (the callers that did are DocumentScope's, already routed by P3), so there is no production call to switch.
  The multi-column column progression of a paginated view stays a direct compose action in `resolveDocumentStyle`, because `publishRootStyleChanges` has the initial containing block update semantics only.
- **Callback suspension.** `StyleDOMServices::resolveComputedStyle/resolvePseudoElementStyle` (G3's file) suspended post resolution callbacks with `Style::PostResolutionCallbackDisabler` (a compose class):
  they now use `DocumentUpdateDriver::suspendPostResolutionCallbacks/resume` (G3 D8), whose compose implementation holds the same disabler, and do nothing for a document without a registered driver (renderer-free sessions).
- **Include fallout.** Moving the bundle members changed which translation units share a unified object; `stylecompose/TreeResolutionState.h` holds the `WeakStyleable`-keyed anchor map by value, so it
  includes `Styleable.h` itself (its `HashTraits` specialization must precede the first instantiation; the lower `StyleResolutionSession.h` keeps its forward declaration and stays at 0 per-TU violations).
  `animation/BlendingKeyframes.cpp` names `Style::AnchorPositionEvaluator` and had reached it through `StyleBuilderState.h`: it includes the header.
- **Not done (and why).** The full `StyleResolutionSession` (inputs, facts provider, theme for each pass) is not assembled: there is no live `StyleRenderFactsProvider` and no lower consumer that takes a session
  (Resolver/Adjuster/BuilderState read `ResolverRenderServices`, the length/query contexts read `QueryFactsServices`, both process-wide and used outside tree resolution). Building one would be a producer without a consumer;
  R, which deletes those accessors (T-P1-resolver, T-P2-context), threads the session and adds the provider with its first reader. What reads a session part today is wired: the anchor state map, the pending-style interface and the action client.
- **Handoffs.** G3 (`dom`, `stylecompose/DocumentUpdateDriver.cpp`): the Document entry is `StylePipeline::resolveTree` (applied here mechanically; g3-z touches the same file in the `updateSVGRenderer` signature and `NodeRendererInlines.h`; its `SVGRendererUpdateType` move also edits `StyleUpdate.h` at its new path; both merge by rename detection).
  `dom/Document.h`, `dom/DocumentUpdateDriver.h`, `dom/DOMLayerRegistry.cpp` still name `Style::Update`; G3 replaces them with a neutral handle when it folds the update driver. G5: `RenderTreeBuilderFormControls.cpp`, `RenderTreeBuilderList.cpp`
  call `RenderTreeUpdater::GeneratedContent` (rendering to compose); `RenderDOMServices.cpp` the static teardown. G7: `page/DocumentPageRuntime.cpp`, `loader/FrameLoader.cpp`,
  `history/CachedFrame.cpp`, `editing/Editor.cpp`, `editing/FrameSelection.cpp`, `rendering/RenderListBox.cpp` include `StyleTreeResolver.h` for `PostResolutionCallbackDisabler`/`postResolutionCallbacksAreSuspended` (a page-runtime to compose edge; their owners route through `DocumentUpdateDriver`).
  Lead: add `margen_g4_p11_plumbing` to `scripts/check-quick.sh`.
- **Plumbing.** `margen_g4_p11_plumbing` (optional target; `g4_p11_plumbing.cpp`) asserts reconstruction (display none/contents, generated content, marker, first-letter/line, backdrop, SVG renderer attribute/style updates), root actions through a counting client decorator
  (writing mode via the client exactly once, none for an unrelated change, lower result applied through a pending update with its root change), interleaving (statistics distinguish a plain pass from container/anchor passes, style() container reading the pending style, position-try settling) and the callback order.

## P11b: explicit resolution session, document style services, renamed action header (PR for branch `g4-p11b`)

Completes what P11 left (review of PR #54: explicit session assembly, generation refresh and session-owned action clients unfinished; core seams stayed 522).

- **Correction of PR #54's seam attribution.** PR #54 said its three removed wider seams were updater chains removed through Scope. The saved baseline/after wider edge sets differ by exactly three
  pairs and no additions: `VisibleSelection::~VisibleSelection`, `VisibleSelection::operator=(const VisibleSelection&)` and `VisibleSelection::operator=(VisibleSelection&&)` to `Node::removedLastRef`.
  Their baseline chains were `DocumentScope::mediaQueryViewportStateForDocument` -> `StyleDOMServices::singleton()` -> `vtable for StyleDOMServices` -> `resolvePseudoElementStyle` ->
  `PostResolutionCallbackDisabler` ctor -> `Document::ensureResourceRequester` -> `DocumentServicesProvider::current` -> `NullDocumentServicesProvider::createEditing` -> `NullDocumentEditing` (dtor, `setSelection`,
  `moveWithoutValidationTo`) -> the `VisibleSelection` special member. They are callback / resource / editing chains; moving the callback suspension into the update driver cut those three static paths only.
  The runtime resource and editing dependencies of the callback driver are not eliminated by it.
- **The explicit session (`StyleCompose::ResolutionSession`, `stylecompose/StyleResolutionSessionAssembly.{h,cpp}`).** Every `Style::TreeResolver` assembles one for its resolution: the `Style::StyleResolutionSession`
  the lower code receives is (inputs with the generation and the viewport facts, the document's facts provider, the session's own action client, the default theme, the traversal's anchor positioning state).
  Compose refreshes it after each interleaved update application (`StylePipeline::resolveTree`: apply + layout, `session().refresh()`, resolve again): the generation advances and the viewport inputs, whose borrowed
  render view style the application replaced, are re-read. `ResolutionSession::setClientFactory` is the single seam for decorating the session client (plumbing and tests); nullptr is the live client.
- **Session-owned action clients.** The client is created by the session (`LiveInvalidationClient`: applyInvalidations, requestStylePass, publishRootStyleChanges, updateRenderViewFontCascade). `StylePipelineUpdate`'s
  `publishRootStyleChanges` takes the client; `RenderTreeUpdater` takes it in its constructor; the pipeline `Host` operations receive the resolving session's client. An update applied outside a resolution
  (`Document::updateRenderTree`, text/SVG updates) uses the document's own services as its client. The process-wide scope invalidation factory and the P3 transitional "client created for each application" are gone.
- **Document style services, no process-wide providers.** `Style::StyleScopeInvalidationServices` is now a `StyleRenderFactsProvider` plus a `StyleInvalidationClient` for one document, owned by the document's `DocumentScope`
  (`exchangeServices`; `documentStyleServices(document)`). Compose binds `LiveDocumentStyleServices` when it creates the document's render state
  (`RenderDocumentExtension`, `bindDocumentStyleServices`). Until then the scope answers with its own `DocumentEnvironmentStyleServices` (PR #59 review L1): no render tree, but the facts of the
  document's style environment ((overflow-block: paged) through `viewportInputs().paginated`, the layout size, zoom and printing state of `mediaQueryViewportState`), so a hosted document answers them from its first
  query on, as it did when the live services were registered for every document; a hostless document answers the neutral defaults. The live services build on the same two lower functions
  (`environmentViewportInputs`, `environmentMediaQueryViewportState`). Only `DetachedStyleScopeInvalidationServices` (explicit renderer-free sessions) knows nothing of a host. Plumbing: P1 "hosted before render state". `Style::ResolverRenderServices` and `Style::QueryFactsServices` (and their `set...` installers, the detached classes and
  `initializeResolverRenderServices`/`initializeQueryFactsServices`) are deleted: ledger rows T-P1-resolver and T-P2-context are closed. `StyleDOMServices` (G3) lost `setScopeInvalidationServicesFactory`,
  `createScopeInvalidationServices` and the anchor scroll callback, so `DocumentScope` no longer names `StyleDOMServices::singleton()`; its generation-bracketed dependency passes (`beginGeneration`/`endGeneration`) retain identities for one pass only.
- **What reads the session (PR #59 review L2).** The resumed pass of an interleaved resolution asks every provider operation with the refreshed generation (>= 1); a read of the document's services carries
  generation 0 (`makeAnchorEvaluationContext` takes the generation like the other fact operations, P0b). g4_p11_plumbing "resumed pass" and "anchors" report refreshed viewport and container facts through
  the services and observe them in viewport-unit lengths (`1vh`), container-unit lengths (`10cqw`), the container query, and the generation of the SVG z-index fact request; the anchor() geometry request is asserted
  to carry generation >= 1. Each fails when its consumer reads the document instead (mutation logs in the PR). One deliberate exception: `computeUnzoomedNonCalcLengthDouble(..., viewportDocument)`
  (StyleLengthResolution.cpp) passes no session. Its only caller with a document is `resolveForUnresolvedFont` (a `font` shorthand parsed for a script context such as canvas), which never runs inside a tree
  resolution and so has no session to pass; the style builder's lengths never reach it (they use `LengthResolutionContext::viewportInputs()`, which reads `resolutionSession()`).
- **Consumers switched** (P1/P2/P3/P4 owners, one mechanical handoff commit): `Adjuster` (element facts, viewport quirks), `Resolver` (font cascade action, `ResolutionContext::session`), `BuilderState`/`BuilderContext::session`,
  `LengthResolutionContext` (viewport, container, anchor facts through `resolutionSession()`), `ElementResolutionContext::tryCreate` (renderer styles), `ContainerQueryEvaluator` (state carries the session), media-query
  features and `SizesAttributeParser` (document services). Inside tree resolution these read the session's facts and viewport snapshot; outside it, the document's services. Anchor geometry is a provider operation
  (`makeAnchorEvaluationContext`: one context per evaluation, as before). `StyleAnchorSessionAdapter::evaluate/evaluateSize` had no remaining caller and are removed.
- **P0b commits.** (1) `style/StyleInvalidationClient.h` -> `style/StyleActionClient.h`. (2) `StyleRenderFactsProvider` gains `viewportInputs`, `canRender3DTransforms`, `makeAnchorEvaluationContext`; `StyleInvalidationClient`
  gains `updateRenderViewFontCascade`; `StyleScopeInvalidationServices` becomes provider + client with `beginGeneration`/`endGeneration` and the lower `DetachedStyleScopeInvalidationServices`.
- **Handoffs.** G3: `StyleDOMServices` members removed (G3's file); `dom/Document.h`, `dom/DocumentUpdateDriver.h`, `dom/DOMLayerRegistry.cpp` still name `Style::Update` (unchanged from P11). G7/lead: `initializeG4StyleServices`
  now installs only the theme and the platform-colors notifier; per-document services are bound by compose with the render state (MargenComposition needs nothing more). G5: unchanged (`RenderTreeBuilder*` -> `GeneratedContent`,
  `RenderDOMServices` -> updater teardown). R: the remaining upper adapters keep their paths; T-P3-scope renderer walks live in `LiveDocumentStyleServices` until the rendering/compose relocation.
- **Plumbing** (`margen_g4_p11_plumbing`, extended; P1/P2/P3 plumbing now decorate the document's services through `g4_services_decorator.h`): a plain pass assembles exactly one session and never refreshes it; a size container
  query refreshes the session once per applied interleaved update and the resumed pass asks the provider under the refreshed generation (document-level callers always pass generation 0); the container facts the query sees are
  the services' (an edited 100px report keeps a 240px box's `width > 200px` query false); the root writing mode change reaches the view through the session client exactly once, an unrelated change publishes nothing, and a
  lower result applied outside a resolution publishes through the document's services once and through no session client.
  A single-pass resolution (no interleaving) publishes its root change through the session client as well. Mutation evidence (each break compiled and
  failed an assertion, then reverted): removing `session().refresh()` (refresh count 0 vs 1), not re-reading the viewport inputs in `refresh()` (viewport generation stays 0), asking the container
  facts outside the session (a generation-0 request in the resumed pass), applying the final update through the document's services instead of the session client (root publication count),
  and the same for the interleaved update.

## P10 deviations and handoffs (residual values, grid placement, renderer overloads)

- **P10-only baseline:** `38cd8c355b726c25647ee120372e709b0d8a5c41` (rust-workspace with both P5 #62 and P8 #63). Merge commits `b3ef09f7` and `cd950422` retain both packages. The exact baseline engine/scripts/docs were temporarily restored in this same worktree, checked with `git diff --quiet 38cd8c35 -- webkit scripts docs`, and all six targets rebuilt successfully (31 seconds, shared cache). G4 core **295** / wider **307** seams, one unknown owner each; full includes **207/855 files, 588 pairs, 78 headers**. The identical 16-file focused scan has **63 pairs / 46 headers in 4/16 files**. G1: 268 objects / zero violations; G2 boundary 7 pairs / 2 headers. This baseline gives P10 no credit for P5 or P8. Logs: `build/p10-base-p8-final-{build,gate,layer}.log`, `build/p10-base-p8-owned.log`; the baseline source SHA is in `build/p10-base-p8-final-source.sha`.
- G2 R already moved GridSpan/GridArea, RenderStyleConstants, CounterDirectives and the other rendering/style data into style/values; rendering/style no longer exists. No duplicate data relocation is needed. Numeric evaluation's stale Render header was already removed. The value conversion TU and the optional SVG constructor had moved to style/conversion; the caller handoff follows those landed paths.
- `Style::GridPositionsResolver` retains only the pure initial/final side mapping. `Style::G4GridPositionsResolver` in rendering/grid owns the original placement algorithm and ancestor/subgrid traversal, with the line/span algorithm unchanged. Three G5 caller files use the upper class. Parsing, named-area caches, equality and serialization remain lower.
- `adjustForAbsoluteZoomFactor` moves from P2's StyleResolutionContexts.h into StyleZoomPrimitives.h; the ComputedStyle overload calls it. RenderElement overloads move out of the lower headers into rendering/style-inputs/StyleRenderValueOverloads. The same upper adapter exposes `Style::transformOperationData(rect, renderer)` to copy motion-path data and the SVG-box flag. No renderer is stored. The box-only TransformOperationData constructor is now lower and inline, so style-only transforms never call the rendering constructor.
- MotionPath's path traversal and matrix arithmetic are pure geometry: the body moves to TransformResolver's value overload, with explicit WebCore::Path qualification to avoid Style::Path. The old renderer/accelerated entry forwards downward; renderer acquisition stays above. Reference-box, anchor, closed-path wrap, auto rotation and SVG transform-box arithmetic are unchanged.
- G3's SVG document extension did not yet expose reference paths. P0b adds the specialized `SVGReferencePathProvider` (derived from SVGDocumentExtensionHooks) with `resolveReferencePath(iri, treeScope)` returning only optional copied Path geometry; SVGDocumentExtensions uses the original SVGURIReference lookup and pathFromGraphicsElement, which already gets styled shape geometry through G3 Z2's DOMSVGRenderLayer. The integrated adapter calls `shapeElementPath`, the neutral successor to `pathFromGraphicsElement` (which now forwards to it). The lower descriptor keeps URL identity, fragment and path bytes; its new pure constructor accepts the copied data. `referencePathFragment` performs the original local-URL test and percent decoding below SVG, including without a registered namespace; only target/geometry lookup needs the optional provider. The common DOM extension header is unchanged in the final tree. The logically const builder may lazily ensure the SVG extension slot, just as SVG clients do; this does not change document contents. No concrete SVG element/renderer is exposed by the hook. Local percent decoding, document/external URL rules, treeScopeForSVGReferences and SVG-use scope rules stay in the original implementation. Missing/remote references still yield no path and perform no new fetch. Existing render resource registration/invalidation is unchanged.
- One mechanical caller-handoff commit covers non-owned files: G5 rendering/{RenderGrid,GridMasonryLayout,GridTrackSizingAlgorithm,MotionPath,TransformOperationData,RenderBox,RenderLayerModelObject,RenderDOMServices,RenderHTMLDOMUpdates,RenderTextControlDOMUpdates,RenderViewTransition} and rendering/svg/RenderSVGDOMUpdates; G3 animation/KeyframeEffect; G3 dom/ImageOverlay; G7 page/DocumentPageRuntime; P11 stylecompose/DocumentUpdateDriver; P2 style/StyleResolutionContexts.h; G2 R style/conversion/StylePathOperationWrappers+Conversion.cpp and style/values/motion/TransformOperationData.h. The G3 SVG interface/implementation is a separate P0b commit. P5/P8 owned files are untouched.
- **P5 handoff (after #62):** stylecompose/StyleUsedValueExtractorCustom.h must replace `TransformOperationData(rect, renderer)` with `Style::transformOperationData(rect, renderer)` and include StyleRenderValueOverloads.h. Until P5 applies that switch, the two-argument constructor is a tracked upper compatibility definition in rendering/TransformOperationData.cpp, declared in the lower value header; it stores no renderer. R removes that declaration/definition after P5 switches (the G5/SVG/animation callers are switched mechanically here). Box-only construction is already independent. The legacy ReferencePathOperation+SVG constructor, its create() overload and TU were removed in the PR 64 fix round (8780222c); nothing is left for R here.
- **G3/R handoff:** WebAnimationTime.h/WebAnimationTypes.h remain transitive includes through BuilderState/Styleable in transform parsing and grid value conversion. Their pure enum/data relocation is G3/P9's recorded handoff, not a P10 renderer dependency. The focused scan reports these rather than hiding them.
- Plumbing `margen_g4_p10_plumbing` exercises signed/fractional zoom, layout-unit conversion, named areas/implicit and negative lines, spans and inherited subgrid names, grid value equality/serialization and counters, nonzero transform reference boxes, and decoded SVG clip/motion references including missing/remote targets and re-resolution. Each check function is whole. Lead adds the optional target to check-quick; P10 changes no gate/test/golden script.
- **Preserved P0b history:** the earlier pushed titles are retained without rewriting commits. `abfc255e` adds copied-path factory implementation as well as the SVG interface/adapter; `90d98af9` specializes the SVG contract; `7caa047a` contains upper grid/renderer implementation besides build/header wiring; `ac933a10` implements fragment classification; `4105c3aa` contains the residual extraction, motion-path math, mechanical caller handoff and source/handoff notes; `b4868a15` contains the observable plumbing implementation besides CMake wiring. These are not all interface-only commits. Their implementation is explicitly disclosed in the PR. The post-P8 native regeneration is separate commit `0e479a6a` (`scripts/vendor-crates.sh cssparse domtree svgdom`); seven unchanged graphics/Skia header copies move from svgdom into its domtree dependency, with matching manifests/forwarding/provenance.
- Isolation adapts to landed interfaces: this checkout has no crates/resload. G2's current acceptance is strict zero native resload/css closure plus actual cssparse isolation (scripts/g2-gate.sh), with resource driver/cache behavior covered by margen_g1_plumbing. P10 reruns that exact strict gate and isolation; it cannot claim a nonexistent resload Cargo test.

- **Final P10-only evidence (P5+P8 merged).** Source head `d9a6764f9fcfb13613cc7e339edcfdfd94bb25d2`: core/wider **295/307 → 288/300**, one unknown-owner edge each, whole G4 still RED. Full includes `207/855 files; 588 file/header violations; 78 distinct forbidden headers` → `206/859 files; 522 file/header violations; 54 distinct forbidden headers`; plain closure `21851858 bytes; 225 matching roots` → `21850290 bytes; 225 matching roots`. Focused roots are committed in `docs/cut/G4-p10-owned.txt`: 63 pairs / 46 headers in 4/16 files → `2/16 files; 4 file/header violations; 2 distinct forbidden headers`. Extra PathOperation.cpp/.h and conversion scan: 1/3 files, two pairs into the same animation data headers, zero renderer includes; this extends the existing G3/P9/R handoff to path conversion. Edge lists in `build/closure/p10-p8-edge-diff.json` retain every removed/added pair.
- **Parity and switch proof.** Six-target merged build: 232 steps / 1,827s; restored six-target + 14-plumbing build: 111 steps / 134s. All 14 plumbing executables pass. Adding one to the upper integer zoom return fails the distinctive `14 / 2.5 → 6` assertion; restoration passes (`build/p10-mutation-failure.log`). Quick/full are GREEN, zero lost, all 29 feature tests pass in both; 330 full passing grid paths match placement/subgrid/named-line names. G1 link/includes GREEN (zero PAGE cuts, 270 objects / zero violations); strict G2 CSS/resload zero seams, 0/425 model includes, real cssparse isolation OK with three actual test binaries and native parser roots; strict G3 zero seams and zero include/ownership problems. Vendored freshness compares 4,347 engine files / zero problems, with 66 generated rows counted separately. G5 tooling self-tests pass but its existing HitTestRequest.cpp native-manifest mismatch remains (G5/R); G6 report-only completes with its existing open cuts. Logs use `build/p10-p8-final-*`, `build/p10-p8-finish.log`, and `build/p10-p8-final-isolation-roots.log`.

## P8 deviations (image descriptors, clients and upper realization)

- The package starts after G2 and G3 Z2, at `983c4136`, rather than the historical pre-close schedule. It retains `CSSResourceSlot` / `CachedResourceSlot` and the existing abstract SVG image-cache boundary. No resload implementation or backend file is changed. The approved upper directory is `stylecompose/`.
- The complete renderer-typed Image virtual family is removed together. `Style::Image` retains descriptions, equality, computed serialization, loading, resource handles, selection, scale/natural-dimension metadata and neutral counted client subscriptions. `intrinsicDimensions(width,height,ratio)` is the renderer-free resource metadata operation; cached and selected multi-images preserve the resource result. Used sizing and renderer-dependent SVG dimensions are upper operations. No lower renderer overload forwards upward.
- `StyleCompose::StyleImageRenderer` receives a descriptor and owns used sizing, opacity/load/frame queries with SVG context, container setup, SVG mask/resource lookup and image realization. Filter/crossfade realization lives in `StyleImageEffects.cpp`, as definitions of the same upper class (no separate effects header is needed). Algorithms and recursive argument order are retained. The upper-only cache attachment owns the original deferrable generated-image eviction timers, cached platform images, used container size and SVG lookup state; destruction dispatches through `StyleImageAttachment`.
- `inputsForRenderer` produces the current and first-line computed styles, current color, device scale and stable neutral client identifier. Gradient/color realization consumes these facts. P0b amendments: `StyleImageClient` supports weak counted subscriptions with real reference-count protection and explicitly exposes the existing resload `CachedImageClient` through `resourceClient()`; `StyleImageInputs::client` is optional, because the detached branch has no client. No synthetic client identifier is assigned to that branch. The client identity/subscription and attachment declarations live in `style/values/images/kinds/StyleImageClient.h`; only the upper adapter includes `StyleImageInputs.h` for realization facts. This separation is required by the closed G2 CSS-model include boundary: model values retain image descriptors without importing `StyleRenderInputs.h`.
- `G4StyleImageClient` is created lazily in the existing refcounted `RenderObject::CachedImageListener`; it holds a weak RenderElement. Generated-image callbacks use its neutral weak identity; cached-image subscriptions and SVG cache context retain the existing RenderObject resource listener via `resourceClient()`. This preserves resource revalidation and the resource listener behavior without storing renderer identity in a descriptor. The listener retains the adapter with RefPtr through image unregistration during renderer teardown. This P0b correction avoids adding renderer instance storage (the existing size assertion remains intact), and avoids rare data, which teardown destroys before removing image clients. `RenderObject.{h,cpp}` are the additional G5-owned interface/implementation handoff.
- Foreign caller handoff (one mechanical commit): G7/page owner: `page/EventHandler.cpp`; G5/render owner: `rendering/{RenderElement.h,RenderElement.cpp,RenderImageResource.cpp,RenderListMarker.cpp,RenderBoxModelObject.cpp,RenderLayerBacking.cpp,shapes/ShapeOutsideInfo.cpp}`; G6/paint owner: `rendering/{BackgroundPainter.cpp,BorderPainter.cpp,InlineBoxPainter.cpp,NinePieceImagePainter.cpp}` and `paint/g5/{a2/RenderElementPaint.cpp,b1/RenderBoxPaint.cpp}`. P6/R value owners: `style/values/backgrounds/{StyleBackgroundLayer.h,StyleBackgroundLayer.cpp,StyleFillLayers.h}` and `style/values/masking/{StyleMaskLayer.h,StyleMaskLayer.cpp}`. Layer opacity moves to the upper helper; the lower loaded-images template accepts a neutral predicate. Their renderer declarations are removed, rather than retained as compatibility entries. A separate P0b adds the missing neutral GraphicsTypes include in P6-owned StyleInheritedRareData.h: its LineCap/LineJoin preferred-type declarations previously relied on the removed image-to-renderer include chain.
- R/P12 handoff: the image-family renderer API portion of T-P8-image is closed at this tip. Final extraction must include the actual image-bearing style construction/serialization/drop roots. The 31-file owned lower/public-header scan leaves only StyleImageCreation.cpp -> StyleBuilderState.h -> PropertyCascade.h -> animation/WebAnimationTypes.h -> animation/WebAnimationTime.h (two file/header pairs), owned by P9/R. The unused BuilderState include in CursorImage is removed; every image-family file/header has zero forbidden includes. This shared animation type path is recorded separately from the image-family include result. Lead: add `margen_g4_p8_plumbing` to check-quick (this package does not edit check scripts).
- Plumbing checks observe descriptor equality/serialization/metadata and image-bearing style clone/drop without a Document or renderer, exact counted subscription lifetime and attachment destruction, distinct current/first-line gradient stop colors, device scale, selected image-set density, container size, crossfade sizing/filter realization, failed/null/invalid resources, genuine handle/client transfer during revalidation, resource-to-crossfade/filter notifications after repeated removal, and repeated cached layout/paint.


- **Completed resume verification.** The 16 implementation commits and the uncommitted deviations note are retained. Merge `5928f450` includes `origin/rust-workspace` through `9add9417` (P5/#62), retaining both P5 and P8 sections and the new quick-check steps. Code HEAD `8a10356d` builds all six Margen targets; all 13 plumbing binaries pass, including P5/P7/P8. Quick: 585 tests / 484 passing, golden 480, lost 0, newly passing 4. Full: 18,120 tests / 14,982 passing, golden 14,876, lost 0, newly passing 106. Both tiers pass all 29 feature tests. Golden lists, tolerances, harness and gate scripts are unchanged. Logs: `build/p8-final-{build,plumbing,quick,full}.log`.
- **Rebuilt gate evidence.** Saved baseline `983c4136`: core/wider 466/478, one unknown owner each, 21,859,482 plain bytes, 245 roots; whole-manifest includes 216/849 files, 832 pairs, 96 headers. Final: core/wider 295/307, one unknown owner each, 21,851,136 bytes, 225 roots; includes 207/855 files, 588 pairs, 78 headers. Raw deltas include the P5 merge (superseded by the P8-only measurement in the Fix round bullet below; do not read them as P8 figures). The six-file baseline image scan (154 pairs / 58 headers in 5/6 files) is now zero on those same files. The explicit 31-file owned manifest scan (`--manifest /tmp/p8-owned-manifest.txt`) leaves only the two animation headers through StyleImageCreation.cpp described above; every image-family file/header has zero forbidden includes. Reports: `build/p8-before-closure`, `build/closure/p8-final`, `build/p8-final-owned-includes.{json,log}`.
- **Remaining source-attributed rows / handoff.** Diagnostic filtering of image-class source owners (Cached/Color/Crossfade/Cursor/Filter/Generated/Gradient/Invalid/Multi/Named/Paint Image) changes 26/28 core/wider rows to 1/2. Both surviving targets already occur in the baseline: MultiImage::load -> Node::removedLastRef (G3 lifetime/upper-definition ownership), and CachedImage -> cachedImage(CSSResourceSlot) (permitted lower resload resource bridge, classified under loader by the wider gate; G2/R/Z provenance handoff). The edge ledgers are `p8-image-source-edges.json` in both report directories. No resload upward edge is introduced. The global unknown chain remains Resolver::styleForKeyframe -> BuilderGenerated -> mask/composite applyValueCoordinatedValueListProperty -> CSSValueConversion<CompositeOperator> (P1/conversion plus gate attribution). Whole G4 remains RED pending the other cuts, R/P12 ABI/isolation and Z parity integration; this is a completed P8 engine cut, with no isolated cssstyle claim.
- **Lower-gate and snapshot evidence.** G1: zero PAGE cuts; 268 lower objects, zero include violations. G2: CSS/resload zero seams at 4.19/2.68 MB, model includes zero across 425 files, real cssparse isolation OK. Strict G3: domtree/markdom/svgdom zero seams at 3.91/4.50/2.74 MB; includes zero across 520/15 files; svgdom upper-header ownership zero problems. Separate commit `8a10356d` regenerates cssparse and svgdom with `scripts/vendor-crates.sh`; freshness compares 4,346 engine files with zero problems. Seven graphics headers no longer needed by cssparse move into the svgdom snapshot. G5 tooling self-tests pass, but its audit stops at the existing missing native manifest input rendering/HitTestRequest.cpp (G5/R); G6 report-only completes with its existing open cuts. Logs: `build/p8-final-{g1-gate,g1-includes,g5,g6}.log`.

- **Fix round (PR #63 review; lead decisions L1-L6).**
  - **L1, P8-only gate measurement.** `scripts/g4-gate.sh --report-only` was run on the merged base `9add9417` (rust-workspace with P5, a detached scratch worktree built with the shared cache) and on the fix-round head `abaeb8b9`, both fresh (ninja: no work to do), both RED. Base to head, P8 alone:
    core/wider seams 335/349 to 295/307 (distinct targets 69/85 to 49/64; object-attributed 56/69 to 49/60); stock 106 to 28; corrected 50 to 24; one unknown-owner edge in each (the keyframe mask/composite chain, unchanged);
    plain closure 21,846,900 to 21,851,858 bytes (+4,958; the upper realization classes and the neutral client are linked in); 225 matching roots both sides (P5's frozen-root edit is already in the base);
    whole-manifest includes 216/854 to 207/855 files, 832 to 588 file/header pairs, 96 to 78 forbidden headers. Diagnostic image-source rows: 26/28 core/wider to 1/2 (`scripts/g4-p8-report.py edges`).
    The earlier 466/478 to 295/307 pair measured the pre-P5 base `983c4136` and credits P8 with P5's seams: P5 alone moved 464/475 to 335/349. Never cite it as P8's.
  - **L2, what the P0b commits carry.** `7682daba` is not interface-only: it adds the first upper compatibility layer over the then-existing image API (`StyleImageRenderer.{h,cpp}` about 120 lines, a stub `StyleImageEffects.cpp`) and the first `G4StyleImageClient.{h,cpp}`, besides the Sources.txt/Headers.cmake lines. `27d45d74` changes G5-owned `RenderObject.{h,cpp}` and `RenderElement.{h,cpp}` (the client now lives in the refcounted `CachedImageListener`, whose destructor is out of line so the renderer size assertions hold; the intermediate `RenderElement` member is removed), and `9afd7553` changes `RenderObject.h` (the listener keeps the client in a `RefPtr`) and the client's refcount support. Those two are G5 lifetime handoffs by commit, not only by file name. `8986609d` is a one-line include in P6-owned `StyleInheritedRareData.h`. History is not rewritten.
  - **L3, plumbing.** `margen_g4_p8_plumbing` now also checks the cursor image container context, `mask-image:url(#fragment)` resolving an SVG resource (and a missing fragment, and the remembered negative lookup), the gradient platform-image cache (reuse, per-size entries, uncacheable currentColor, restart on use, eviction after 3 s) and renderer teardown (client leaves the generated image, other subscribers still notified). Each new assertion was shown to fail on a temporary local mutation (log: `build/p8-fix-mutations.txt` in the worktree, not committed). Pixels stay covered by the reftest tiers (F01, F02, image reftests). Lead: add the target to check-quick in the merge.
  - **L4, no wasted allocation.** `inputsForRenderer` no longer creates the renderer client (`clientIdentifierForRenderer` creates it on demand); the SVG lookups read the remembered answer without allocating the attachment and a fragment-less URL never writes one. Parity is unchanged (quick 585 tests, lost 0; full 18,120 tests, lost 0).
  - **L5, reproducible evidence.** The owned manifest is committed as `docs/cut/G4-p8-owned.txt`, derived by `scripts/g4-p8-report.py owned` (31 files; the include scan is `g4-style-includes.py --manifest docs/cut/G4-p8-owned.txt`: 1/31 files, 2 pairs, the P9/R animation chain). The diagnostic edge filter is `g4-p8-report.py edges`; both are report-only and wired into no gate. `G4-compose-sources.txt` promotes `stylecompose/StyleImageRenderer.{h,cpp}` and `StyleImageEffects.cpp`; `StyleImageEffects.h` is never created.
  - **L6, guards.** Every `protect()` guard dropped in the caller handoff and in the upper recursion is restored (`RenderImageResource`, `RenderListMarker`, `BorderPainter`, crossfade from/to, selected image of multi-image dispatch). The `ColorData.cpp` path churn in the cssparse snapshot is left as is: its MANIFEST row is `build:WebCore/DerivedSources/ColorData.cpp`, which `scripts/check-vendored-snapshots.py` counts but does not compare (66 build-derived rows), so the gperf `#line` paths cannot make the freshness check fail.

## P5 deviations (computed serialization and renderer-aware CSSOM used values)

- **Current interfaces.** P5 starts after G2 R and G3 Z: CSSOM lives in dom/cssom, and its reads already go through
  DOMStyleLayer into StyleDOMServices+ComputedStyle.cpp. The one mechanical handoff changes that bridge, the SVG bridge,
  animation, editing and renderer callers to StyleCompose::StyleUsedValueExtractor; it preserves their arguments and order.
  Style::Extractor remains an upper source-compatibility class, forwarding by inheritance, outside the lower manifest.
  The legacy serializeShorthandValue(Style::Extractor) definition had no caller and is deleted (PR62 L6); its declaration in the lower
  css/ShorthandSerializer.h (owner G2 R) is removed in a caller-handoff commit of that fix round, together with the now unused Style::Extractor forward declaration.
- **Callable lower successor.** Style::ComputedStyleSerializer::propertyValue/propertyValueSerialization accept a ComputedStyle,
  property, CSSValuePool and visited-style permission, with no Element, Document, renderer or update policy. The custom-property
  serializer likewise reads only the supplied style. The explicit renderer-free overload uses computed-value semantics (including
  min-size:auto and a transform list). The integrated resolved path keeps its historical no-box branches. The measured root
  expression above accepts the old family or its actual lower successor, so the preserved census still matches Extractor; the P5
  baseline inputs.json records the original expression. Both generated extraction entry points remain shared, with recursive shorthand acquisition routed through the lower serializer.
  No build-generated file is edited.
- **D7 snapshot refinement.** The frozen StyleUsedValueInputs box/track record is not a sufficient representation of the existing
  inset, sticky, margin-trim, implicit-grid and SVG branches. Rather than duplicate those algorithms across the boundary, their
  complete custom adaptors live in StyleUsedValueExtractorCustom.h and compose evaluates only the requested property/longhands.
  It supplies a borrowed map of copied CSSValue results in ExtractorState::usedValues. These values contain no renderer or callback;
  the lower serializer consumes them before its pure computed fallback, including recursive shorthand longhands.
  A root-element boolean preserves direction/writing-mode propagation serialization. An optional borrowed ComputedStyle snapshot
  preserves background/mask layer sampling and distinguishes no supplied snapshot from an explicitly absent existing style.
  Every borrow ends on return from serialization; compose retains any owned animated snapshot through that call.
  StyleUsedValueInputs remains the P0 record for other future consumers, but is not a second, partially filled production path.
- **Preserved upper policy.** Style flush, exposure checks, shadow-tree/owner-document layout decisions, viewport dependencies,
  renderer/pseudo lookup and accelerated-style reads keep their original sequence. Inset percentages/auto positioning, margin-trim
  and the special percentage margin-right calculation, padding, SVG non-box lengths, transform reference boxes/matrices, inline
  transform components, grid tracks and subgrid line expansion retain their original algorithms above style. No null or detached
  service is installed over a live render tree. P11b sessions, AnchorEvaluationContext and defaultStyleTheme remain authoritative.
- **Mechanical handoff owners.** G3: StyleDOMServices+ComputedStyle.cpp, StyleSVGDOMServices.cpp, animation/{KeyframeEffect,WebAnimation}.cpp,
  svg/SVGElement.cpp. G5: rendering/{RenderViewTransition.cpp,editing/EditingStyle.cpp}. G7/page runtime: editing/{ApplyStyleCommand,
  ReplaceSelectionCommand}.cpp. G2 P5/R: style/StyleShorthandSerialization.cpp. The shared CSS property generator needs no edit: its existing
  include/config now points entirely at the pure lower custom/state family; all generated outputs stay generated. P6: StyleDifference.cpp (replace its null-element custom-paint comparison extractor with the lower serializer). New Sources.txt/Headers.cmake
  and optional Margen plumbing target wiring are P0b commits. R may delete the old Extractor compatibility class after external
  downstream callers are reconciled. Lead: add margen_g4_p5_plumbing to check-quick; P5 runs it separately without changing gates.
- **Verification.** Baseline HEAD 52ca1ec5 builds all six targets. Baseline core/wider seams: 464/475 (one unknown owner each);
  whole-manifest includes: 216/849 files, 824 pairs, 95 headers. The mixed extractor-family scan: 2/5 files, 109 pairs, 74 headers.
  P5 lower scan: 0/5 files, 0 pairs, 0 forbidden headers (ComputedStyleSerializer.cpp/.h, StyleExtractorCustom.h,
  StyleExtractorState.h, StyleExtractorGenerated.h). Final merged code HEAD ce3ed60c includes origin/rust-workspace
  983c413676fa9383c5f62576d5469a01215b5eb4 (G3 Z2); the three new documentScope calls from that merge live in the upper extractor.
  The restored six-target build and all twelve plumbing targets pass. Standalone syntax checks pass for all six lower/upper public
  headers. Breaking both lower usedValues reads fails the integrated assertion (37% instead of 148px); restoring them passes.
  Logs: build/p5-wiring-check-build.log, p5-header-syntax.log, p5-mutation-failure.log, p5-final-build.log,
  p5-final-plumbing.log, p5-p7-plumbing.log and p5-check-quick.log (all under build/).
- **Final rebuilt G4 evidence.** build/closure/p5-after records 335 core / 349 wider seams (one unknown owner in each),
  stock 106 / corrected 50, 21,846,901 plain bytes and 225 matched roots, including seven callable ComputedStyleSerializer roots.
  Whole-manifest includes are 216/854 files, 832 pairs, 96 headers. The eight added pairs against the saved baseline are all
  rendering/RenderViewOf.h in query/{MediaQueryEvaluator,SizesAttributeParser}, values/grid/StyleGridPositionsResolver and
  values/images/kinds/{StyleCachedImage,StyleFilterImage,StyleGeneratedImage,StyleMultiImage,StylePaintImage}; none is in P5.
  Both raw deltas include the G3 Z2 merge and are not an attribution of all changes to P5. The final five-file lower scan is zero.
  G1 reports 267 lower objects / zero violations (baseline 265 / zero); G2-boundary diagnostics improve from 12 pairs / 7 headers
  to 7 / 2. Source-specific before/after seam snapshots are core-p5-exact-edges.json and wider-p5-exact-edges.json in the before/after
  report directories (120/121 to 2/2). Their source filter selects Style::Extractor, PropertyExtractorAdaptor, *SharedAdaptor,
  ExtractorGenerated, extractCSSValue, extractSerialization, extractGridTemplate, extractFillLayerProperty and ComputedStyleSerializer;
  generic WTF KeyExtractor/IdentityExtractor template rows are excluded. These two files and their 120/121 to 2/2 counts are diagnostic, not
  g4-gate.sh output; scripts/g4-p5-roots.py edges re-derives them from the saved edge reports (PR62 L5). The mapping of each of the 27 old
  census roots to its lower or compose successor, which approves the census-expression edit as D7 intent, is docs/cut/g4/p5-roots.md.
- **Remaining diagnostic chains / handback.** The two remaining P5-selected rows are generated property 589 (text-box):
  ComputedStyleSerializer -> ExtractorGenerated -> PropertyExtractorAdaptor -> CSSValueCreation or serializationForCSSOnTupleLike
  for SpaceSeparatedTuple<WebCore::TextBoxTrim, Style::TextBoxEdge>. The gate conflates the neutral TextBoxTrim enum in
  style/values/RenderStyleConstants.h with the nested LocalFrameViewLayoutContext::TextBoxTrim struct. Both targets are pure
  style serialization; the include scan is zero. This conservative provenance collision is handed to P0/R/Z without changing the
  classifier or hiding the rows. The pre-existing unknown-owner chain remains Resolver::styleForKeyframe -> Builder ->
  BuilderGenerated -> mangled applyValueCoordinatedValueListProperty (mask/composite) -> CSSValueConversion<CompositeOperator>
  (P1/conversion plus gate-owner attribution). Other remaining global chains include AnchorPositionEvaluator -> add(Hasher&,
  WeakStyleable) (P4/P9, object-attributed render ownership), and Resolver::styleForKeyframe -> Node::removedLastRef (G3/P1).
  Whole G4 remains RED for other implementation/include cuts, P12 ABI/isolation and Z integration. P5 is an engine seam cut,
  not evidence of an isolated cssstyle crate. R retains the explicitly listed upper Extractor compatibility class until downstream
  reconciliation; there is no renderer-typed lower entry point. Lead still owns adding the optional P5 plumbing target to quick.

- **Completed parity evidence (resume audit).** Saved exit files confirm the six-target build, P5/P7 checks, header syntax checks,
  quick and full tiers all exited 0 on the merged code. Quick: 585 tests / 484 passing, golden 480, lost 0, newly passing 4.
  Full: 18,120 tests / 14,982 passing, golden 14,876, lost 0, newly passing 106. Both feature runs: 29 passing / 0 failing,
  golden 29, lost 0. Quick also runs the other ten plumbing executables and the strict G1 include, G2 and G3 gates successfully;
  P5 and P7 were checked separately, completing all twelve plumbing executables. No golden/test/gate files changed.
  G5 report tooling passes its self-tests but cannot complete its native audit: `invalid/missing native input:
  rendering/HitTestRequest.cpp` (exit 2, existing manifest relocation mismatch; G5/R owner). G6 report-only completes (exit 0)
  with its existing open cuts. These reports do not establish G5/G6 closure. No P12 isolation claim is made.

## R: serialized relocation and boundary reconciliation

R starts from `22e0a4fd` with the merged P1–P11/P11b implementations. The
pure `git mv` operations are recorded in `G4-R-moves.tsv`; source/header mappings
follow those moves without changing file contents in the relocation commits.
`WebAnimationTypes.h` ends in `style/`, not `style/values/`: its weak DOM identities
belong to style facts, while the latter directory belongs to G2's CSS model.
The unused `WebAnimationTime.h` import is removed in the implementation commit.
`Pagination.h` and `CompositeOperationParsing.h` are lower declarations.
The DOM computed-style and SVG style bridges now live in `stylecompose/`.

The animation coordinator belongs to `animation/` / `AnimationIntegration`, and
the renderer mapping adapter to `rendering/style-inputs/` / `RenderingIntegration`.
All callers retain their argument order and lifetime guards. Animation's supplied
style serialization uses `DOMStyleLayer` with the same element/pseudo identity and
computed semantics; the bridge calls the same upper extraction implementation.
Custom property registration notifications use `DOMAnimationLayer`, whose live
implementation retains the original instance iteration and RefPtr guards.

The renderer-keyed anchor map moves from lower `DocumentScope` into
`RenderDocumentExtension`; `Scope` includes only the lower `ScopedName` contract.
The live invalidation action still updates scroll adjustments before removing
empty anchor entries. Anchor and anchor-size evaluations retain P11b's explicit
session provider. Both remaining renderer-taking transform constructor callers
switch to the existing upper `Style::transformOperationData`; the compatibility
constructor and TU are deleted. The unused `Style::Extractor` compatibility class
and TU are deleted after all callers have switched. The ShorthandSerializer
declaration was already removed by `c6314e9e`, before R.

`G4-cssstyle-sources.txt` now covers every active `style/` TU and public header,
plus the explicit lower contracts. `G4-cssstyle-generated.txt` records the seven
generated TUs separately. `G4-compose-sources.txt` and the G7 handoff contain the
exact live upper files. `scripts/g4-r-check-manifests.py` checks completeness,
physical existence, build membership, duplicated ownership and generated inputs.
The G5 native manifest follows the already merged HitTestRequestStyle successor
instead of referring to deleted HitTestRequest.cpp.

The original ledger is preserved in `G4-R-original-transitional.tsv` and every
disposition is recorded in `G4-R-handoffs.tsv`. The live ledger records unresolved
dependencies with owners, concrete replacement work and target due dates. These
are prerequisites, not exemptions from G4. R uses 2026-12-17 as the integration
target for those handoffs; the G3 Z36 date is already recorded in G3-design.
No root regex, classifier, golden list, test tolerance or enforcement gate is
weakened. This is a preparation handback to P12/Z while G4 remains RED. There is
no `crates/cssstyle` at this base, hence no actual cssstyle isolation result can be
claimed. The strict G2 gate exercises the real lower cssparse isolation instead.

P0b commit `fcaa1147` adds the two minimal callback operations and their live/null
adapters. Its title does not imply declarations only: the live animation adapter
contains the existing notification loop and the style adapter forwards to the
existing computed serializer policy. No algorithm is replaced with a stub.
