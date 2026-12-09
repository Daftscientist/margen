# G5 implementation packages

Design only, 2026-12-01. Read ~/briefs/g5-design.md first. Proposed source snapshot: rust-workspace 9a941945 (tree identical to measured g1-zb 53ebcfac). No code was implemented or committed by the designer.

## Schedule and exclusive ownership

**P0 starts now. The 28 source packages below start after P0's contract/tooling merge, without waiting for G1 Z-C/Z-D or G2 to close.** They also do not wait for each other. None owns dom/, html/, css/, style/, svg/ DOM files, loader/cache/, platform graphics, page/, or G4's rendering/updating/RenderTreeUpdater* files. These are cross-gate dependencies, not directories available for opportunistic fixes.

The exact existing-file allocation is ~/briefs/g5-files/ownership.tsv (P0 imports it as docs/cut/G5-ownership.tsv). It has one owner for every current file in rendering/ and layout/. Rows marked G2-R, G4 or G6 are reservations, never G5 permissions. Per-package file lists below are authoritative for the snapshot; after unrelated merges P0 reconciles new files and records the one owner before edits. In particular reserve G1 Z-D's newly relocated InteractionRegion, InlineRunAndOffset and RenderedPosition files to that gate until it merges.

Every source package additionally owns only its own new paths:
- rendering/stage/<pkg>/**: typed operation-family declarations and lower forwarding support, if needed.
- layout/algorithms/g5/<pkg>/**: moved legacy algorithm bodies and layout attachments.
- paint/g5/<pkg>/**: moved paint bodies and upper adapters.
- docs/cut/g5/<pkg>-{stages.tsv,wiring.txt,results.md}: exact stage/body map, requested shared-file insertions and results.
- docs/cut/g5/owned/<pkg>.txt: new WebCore-relative output paths in this package\'s three namespaces, with a matching row in its own stages.tsv. The gate derives their exclusive ownership; packages do not edit P0\'s shared base table. See docs/cut/g5/p0-owned-outputs.md.

These paths are relative to webkit/Source/WebCore except docs/. P0's base contracts are separate from package operation-family fragments. A package never edits another family's header or implementation. P0 establishes free context/attachment lookup APIs and a lazy integration default factory in new TUs; packages can use them before A1/A2/V merge, so no hidden dependency on their new members is allowed. Cache typed family handles at renderer creation/binding; no dynamic string lookup on layout/paint hot paths. P0 and every package review the lifetime of those handles.

**Shared metadata has one owner: the lead integrator.** Sources.txt, Headers.cmake, CMake files, Cargo.toml/Cargo.lock, vendor-crates.sh, docs/layers.txt, global check-quick wiring and existing G1/G2 tooling are not package-owned. Packages supply exact source/header/build entries in their own wiring.txt; the lead applies and commits those additions in short serialized windows before package build verification. Other gates can keep coding. Do not have several agents stage/commit different hunks in the same file. Interface extensions outside a package's family are separate minimal P0b changes coordinated through P0/the actual owning gate.

Planning capacity: 33 packages at about half a day is roughly 16.5 agent-days of G5 work, before shared build-queue delay. The intended critical chain is P0 -> parallel source cuts -> R -> parallel N1/N2 preparation (N2 final link after N1) -> Z. Lower-gate/bridge delivery and the shared build lock are the schedule risks; do not make all source work wait for those late dependencies.

## Dependency and verification rules

“Now” here describes source work, not permission to declare the global gate green:
- **Before G1 closes:** P0 and all 28 source packages can start. G1 Z-C owns the six measured runtime seams. G1 Z-D owns data relocation and include classification. Packages keep those files untouched.
- **After G1 Z-C:** remeasure the plain runtime closure; expected P count becomes 0. No new G5 source package becomes available solely at this point.
- **After G1 Z-D and G2 R:** R starts once G5 source splits are merged; final classification follows the relocated paths.
- **After G2 closes:** native package verification additionally needs G3/G4 lower native APIs/crates and the G6 bridge/leaf work in design section 7. N1/N2 can prepare their separate crate directories in parallel after R; N2's final linked test/merge needs N1. They need G6's lower bridge cuts, not the finished G6 paintlist crate or gate.
- **Z:** after R, N1, N2 and all named upstream source fixes. G7's facade parity is a separate required gate, not a prerequisite for source work.

For each package, record these before and after:
1. Own changed TUs build (syntax-check only supplements an actual build). Build margen_render margen_reftest margen_features margen_snapshot margen_drive margen_smoke.
2. Run scripts/check-quick.sh AND scripts/check-full.sh detached, wait for both: ratchet GREEN, 0 lost, F01-F28 pass. Golden lists/tolerances/harness stay untouched.
3. BUILD_DIR=build/g1 scripts/g5-gate.sh --report-only and python3 scripts/g5-native-includes.py --build build/g1 --package <pkg> --report-only. Report core/layout P/B/L cuts and plain bytes plus the package's source/header ownership and forbidden-include counts.
4. Every targeted owned body/RAII/header edge is removed or transferred to its correct upper TU; zero unclassified output, zero new wrong-direction dependencies in the package's final native-stage files. Before the gate closes global counts can stay positive due to other packages; report the responsible owners. Do not require a fixed numerical subtraction of shortest-path seams: they are non-additive and paths can change. Explain any increase and show the actual new/removed edges.
5. Existing G1/G2 report gates must not regress on the same merged base. Never weaken either gate to accept G5 changes.
6. Merge origin/rust-workspace before final verification, preserve both sides of interface additions, rebuild and retest. Wait for your own builds by polling; do not end your turn while a build or test you need is running.

Estimates are **about half an agent day (3-5 hours)** each with P0 contracts available and shared compiler-cache hits. B1/B3/B4/H/V and SVG text are the largest/riskier slices; report immediately if one cannot fit, and split its remaining exclusive method-family work through the lead rather than dropping behavior. All packages still need completed verification; the build lock can dominate elapsed time. Start source changes in parallel, queue builds once per coherent slice and avoid redundant full builds while no source changed.

## P0 — contracts, source ownership, gate tooling (first; now; about half a day)

Own only new files: rendering/stage/{RenderStageServices.h,RenderStageServices.cpp,RenderLayoutClient.h,RenderPaintClient.h,RenderCompositingClient.h,RenderInvalidationClient.h,RenderControlMetrics.h,LayoutAttachment.h,RenderTreeNativeAPI.h,BoxLayoutNativeAPI.h}; paint/g5/p0/** including G5IntegratedStageRegistration.cpp; new Margen/g5_plumbing.cpp; scripts/{g5-gate.sh,g5-native-includes.py,g5-audit-isolation.py,g5-list-deps.sh}; docs/cut/{G5-design.md,G5-packages.md,G5-ownership.tsv,G5-couplings.tsv,G5-native-rendertree.sources,G5-native-boxlayout.sources}; docs/cut/g5/p0-*. Do not edit the existing renderer-family files in later packages. Lead applies shared build insertions from p0-wiring.txt.

Steps:
1. Import design, package/file inventories and baseline evidence; reconcile G3/G4/G6 reservations and list any lead contract decisions before declaring the interfaces frozen. Do not edit another gate's files to make them fit.
2. Define typed operation families, opaque state destruction, per-tree context ownership, no-service capability behavior, and attachment/teardown ordering. Fix the native C ABI inputs/results and context lifetime so N1/N2 can prepare independently. Establish a free lookup/attachment API usable before A1/A2/V merge; family headers live in package directories and require no parallel central-header edits.
3. Add integration-only upper registrar/factories and plumbing tests. It may refer to upper implementations; both native source manifests must exclude it. Get lead-owned direct CMake source inclusion, not an unreferenced archive initializer.
4. Implement gate tooling exactly as G5-design section 4, including stale/empty/root/initializer checks, per-TU scans, package filter and dependency-closure-aware source ownership. Existing G1/G2 tools stay unchanged. Record the full 430-pair edge inventory and algorithm/virtual inventory for every family; classify all current rendering/layout files.
5. Demonstrate unchanged integrated behavior before cut packages start. Baseline strict G5 is expected RED; report mode must give the measured positive counts, never declare a cut implemented.

Verification: six targets, plumbing, quick and full as above. Reproduce (or explain merged-base changes to) core 22.47 MB / P6 / P+B216, layout 22.58 MB / P6 / P+B213, core P+B+L421; G5 runtime include pairs 0, paint-header inventory 587. Test tooling against empty roots, forbidden roots, stale graph and mixed unified inputs. No fake baseline zero.

## Parallel source packages (all after P0; no mutual merge dependency)

| Package | Scope | Existing files / C++ TUs | Start | Depends on | Estimate |
|---|---|---:|---|---|---|
| A1 | Renderer identity, lifetime and attachments | 14 / 4 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| A2 | Renderer factory, applied style and execution hooks | 11 / 2 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| B1 | RenderBox sizing, geometry and paint | 3 / 1 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| B2 | Box-model, borders and shared geometry | 7 / 3 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| B3 | Block algorithms, floats and positioning | 7 / 3 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| B4 | Block-flow driving and baseline/state | 10 / 4 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| I1 | Inline renderers, text and generated content | 25 / 12 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| I2 | Legacy line models and line layout | 31 / 11 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| F | Flex and deprecated flex layout | 6 / 3 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| G | Grid, subgrid and masonry layout | 16 / 8 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| T | Table layout | 22 / 9 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| M | Columns and fragmentation | 12 / 6 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| C1 | Native controls, lists and scrollbars | 22 / 11 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| C2 | Text controls and search fields | 8 / 4 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| E | Images, replaced elements and embedding | 21 / 10 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| S1A | Modern SVG geometry and containers | 46 / 19 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| S1B | Modern SVG resources, masks and filters | 35 / 12 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| S1C | Modern SVG text and glyph geometry | 39 / 18 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| S2A | Legacy SVG geometry and containers | 26 / 12 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| S2B | Legacy SVG resources and effects | 38 / 15 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| L1 | Modern non-inline formatting, layout tree and shapes | 114 / 48 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| L2 | Modern inline formatting and display geometry | 65 / 25 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| L3 | Render-to-layout integration and iterators | 46 / 18 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| V | View model and layout lifecycle | 23 / 11 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| H | Layer topology, geometry and damage | 10 / 3 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| Q | Scrollable layer state and coordination | 4 / 1 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| D | Hit testing, selection geometry and diagnostics | 40 / 13 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |
| U | Render-tree construction and normalization | 24 / 12 | after P0, before G1/G2 close | P0 only; final closure also needs named cross-gate fixes | ~0.5 day |

## A1 — Renderer identity, lifetime and attachments

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 14 existing files, 4 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/RenderAncestorIterator.h
- rendering/RenderChildIterator.h
- rendering/RenderDescendantIterator.h
- rendering/RenderGeometryMap.cpp
- rendering/RenderGeometryMap.h
- rendering/RenderIterator.h
- rendering/RenderObject.cpp
- rendering/RenderObject.h
- rendering/RenderObjectEnums.h
- rendering/RenderObjectNode.h
- rendering/RenderTreeMutationDisallowedScope.cpp
- rendering/RenderTreeMutationDisallowedScope.h
- rendering/RenderTreeOrder.cpp
- rendering/RenderTreeOrder.h

**Steps:** A1 owns RenderObject and tree/geometry traversal helpers. Separate topology/style/geometry access from layout, damage execution, outline drawing, view-transition capture and compositor calls. Make renderer destruction release only abstract attachments, preserving destruction order and stable identity. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** renderer creation/destruction, anonymous nodes, document detach, invalidation and geometry transforms. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## A2 — Renderer factory, applied style and execution hooks

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 11 existing files, 2 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/RenderElement.cpp
- rendering/RenderElement.h
- rendering/RenderElementInlines.h
- rendering/RenderElementStyleInlines.h
- rendering/RenderLayerModelObject.cpp
- rendering/RenderLayerModelObject.h
- rendering/RenderLayerModelObjectInlines.h
- rendering/RenderObjectDocument.h
- rendering/RenderObjectInlines.h
- rendering/RenderObjectStyle.h
- rendering/RenderPtr.h

**Steps:** A2 owns RenderElement and RenderLayerModelObject. Split createFor/styleDidChange/animation and layer notifications from layout/paint execution; factories consume supplied computed styles and G3's renderer handle. Move direct style resolution and renderer-building orchestration to G4 through the contracted notification boundary, not by editing G4's files. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** renderer kind choice, style differences, pseudo/anonymous structure, image observation and layer creation ordering. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## B1 — RenderBox sizing, geometry and paint

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 3 existing files, 1 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/RenderBox.cpp
- rendering/RenderBox.h
- rendering/RenderBoxInlines.h

**Steps:** B1 owns RenderBox. Keep stored box geometry and flag queries low; extract sizing/layout algorithms, preferred widths and position computations to boxlayout, background/replaced/decorations drawing to paint. Audit every inline in RenderBoxInlines and each compositor/backing use. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** box sizing, min/max/percentage sizes, overflow, vertical writing modes and positioned layout. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## B2 — Box-model, borders and shared geometry

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 7 existing files, 3 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/BorderEdge.cpp
- rendering/BorderEdge.h
- rendering/BorderShape.cpp
- rendering/BorderShape.h
- rendering/RenderBoxModelObject.cpp
- rendering/RenderBoxModelObject.h
- rendering/RenderBoxModelObjectInlines.h

**Steps:** B2 owns RenderBoxModelObject and border shape/edge helpers. Separate geometric border/padding/background facts and transform state from box algorithms and surface/painter calls. Pure border geometry can stay low only when its own closure is lower; otherwise split its body into values vs upper operations. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** border radii/edges, background positioning, zoom, transforms and accurate damage rectangles. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## B3 — Block algorithms, floats and positioning

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 7 existing files, 3 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/FloatingObjects.cpp
- rendering/FloatingObjects.h
- rendering/PositionedLayoutConstraints.cpp
- rendering/PositionedLayoutConstraints.h
- rendering/RenderBlock.cpp
- rendering/RenderBlock.h
- rendering/RenderBlockInlines.h

**Steps:** B3 owns RenderBlock, FloatingObjects and PositionedLayoutConstraints. Move block/float/preferred-size and positioned-layout implementations plus their algorithm-only state to boxlayout. Keep published block geometry low. Paint/decorations become typed paint dispatch. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** floats, margin collapse, positioned children, block selection/caret geometry and overflow. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## B4 — Block-flow driving and baseline/state

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 10 existing files, 4 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/BaselineAlignment.cpp
- rendering/BaselineAlignment.h
- rendering/BaselineAlignmentInlines.h
- rendering/BlockStepSizing.cpp
- rendering/BlockStepSizing.h
- rendering/RenderBlockFlow.cpp
- rendering/RenderBlockFlow.h
- rendering/RenderBlockFlowInlines.h
- rendering/RenderLayoutState.cpp
- rendering/RenderLayoutState.h

**Steps:** B4 owns RenderBlockFlow, BlockStepSizing, BaselineAlignment and RenderLayoutState. Extract legacy/modern inline-layout selection and execution from renderer virtuals; layout state is opaque below boxlayout. Keep public geometry and dirtiness interfaces compatible while I1/I2/L2/L3 change their own files. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** inline/block switching, baseline alignment, line clamp, block step sizing, partial layout and pagination. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## I1 — Inline renderers, text and generated content

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 25 existing files, 12 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/BreakablePositions.cpp
- rendering/BreakablePositions.h
- rendering/CounterNode.cpp
- rendering/CounterNode.h
- rendering/RenderCombineText.cpp
- rendering/RenderCombineText.h
- rendering/RenderCounter.cpp
- rendering/RenderCounter.h
- rendering/RenderInline.cpp
- rendering/RenderInline.h
- rendering/RenderLineBoxList.cpp
- rendering/RenderLineBoxList.h
- rendering/RenderLineBreak.cpp
- rendering/RenderLineBreak.h
- rendering/RenderQuote.cpp
- rendering/RenderQuote.h
- rendering/RenderText.cpp
- rendering/RenderText.h
- rendering/RenderTextFragment.cpp
- rendering/RenderTextFragment.h
- rendering/RenderTextInlines.h
- rendering/RenderTextLineBoxes.cpp
- rendering/RenderTextLineBoxes.h
- rendering/TextBoxTrimmer.cpp
- rendering/TextBoxTrimmer.h

**Steps:** I1 owns RenderInline, RenderText family, counters/quotes/line breaks and text trimming. Separate text identity/style and published line facts from line construction, intrinsic widths and drawing. Replace display-list invalidation dependencies with the P0 observer. Coordinate G6 font-cache contracts without editing platform font files. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** bidi, ligatures, text transforms, counters/quotes, decoration overflow, selection and line breaks. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## I2 — Legacy line models and line layout

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 31 existing files, 11 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/BidiRun.cpp
- rendering/BidiRun.h
- rendering/InlineWalker.h
- rendering/LegacyInlineBox.cpp
- rendering/LegacyInlineBox.h
- rendering/LegacyInlineBoxInlines.h
- rendering/LegacyInlineFlowBox.cpp
- rendering/LegacyInlineFlowBox.h
- rendering/LegacyInlineIterator.cpp
- rendering/LegacyInlineIterator.h
- rendering/LegacyInlineIteratorInlines.h
- rendering/LegacyInlineTextBox.cpp
- rendering/LegacyInlineTextBox.h
- rendering/LegacyLineLayout.cpp
- rendering/LegacyLineLayout.h
- rendering/LegacyRootInlineBox.cpp
- rendering/LegacyRootInlineBox.h
- rendering/LineClampUpdater.h
- rendering/LogicalSelectionOffsetCaches.h
- rendering/LogicalSelectionOffsetCachesInlines.h
- rendering/line/BreakingContext.h
- rendering/line/LineBreaker.cpp
- rendering/line/LineBreaker.h
- rendering/line/LineInfo.cpp
- rendering/line/LineInfo.h
- rendering/line/LineInlineHeaders.h
- rendering/line/LineWidth.cpp
- rendering/line/LineWidth.h
- rendering/line/TrailingObjects.cpp
- rendering/line/TrailingObjects.h
- rendering/line/WordTrailingSpace.h

**Steps:** I2 owns LegacyInline* and rendering/line/** plus legacy line layout/bidi helpers. Separate published legacy line geometry from line algorithms/state and paint dispatch. Route cache removal through an observer, never GlyphDisplayListCache::singleton. Preserve modern-vs-legacy path selection. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** legacy inline geometry, bidi, ellipsis, ruby, line-clamp and run teardown/cache invalidation. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## F — Flex and deprecated flex layout

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 6 existing files, 3 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/OrderIterator.cpp
- rendering/OrderIterator.h
- rendering/RenderDeprecatedFlexibleBox.cpp
- rendering/RenderDeprecatedFlexibleBox.h
- rendering/RenderFlexibleBox.cpp
- rendering/RenderFlexibleBox.h

**Steps:** F owns RenderFlexibleBox, RenderDeprecatedFlexibleBox and OrderIterator. Move all flex layout, intrinsic sizing, baseline and sorting algorithm implementations into boxlayout; keep renderer state/geometry low and paint forwarding only. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** flex ordering, wrapping, gaps, min-content, writing modes, baseline and deprecated box compatibility. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## G — Grid, subgrid and masonry layout

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 16 existing files, 8 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/AncestorSubgridIterator.cpp
- rendering/AncestorSubgridIterator.h
- rendering/Grid.cpp
- rendering/Grid.h
- rendering/GridBaselineAlignment.cpp
- rendering/GridBaselineAlignment.h
- rendering/GridLayoutFunctions.cpp
- rendering/GridLayoutFunctions.h
- rendering/GridMasonryLayout.cpp
- rendering/GridMasonryLayout.h
- rendering/GridTrackSizingAlgorithm.cpp
- rendering/GridTrackSizingAlgorithm.h
- rendering/RenderGrid.cpp
- rendering/RenderGrid.h
- rendering/RenderGridLayoutState.cpp
- rendering/RenderGridLayoutState.h

**Steps:** G owns RenderGrid and grid algorithm/helper files. Separate tree/geometry state from track sizing, placement, baseline and subgrid/masonry algorithms. Layout attachments own algorithm caches; geometry consumers see completed results. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** explicit/implicit tracks, intrinsic sizing, subgrid, gaps, ordering and repeat/minmax behavior. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## T — Table layout

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 22 existing files, 9 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/AutoTableLayout.cpp
- rendering/AutoTableLayout.h
- rendering/FixedTableLayout.cpp
- rendering/FixedTableLayout.h
- rendering/RenderTable.cpp
- rendering/RenderTable.h
- rendering/RenderTableCaption.cpp
- rendering/RenderTableCaption.h
- rendering/RenderTableCell.cpp
- rendering/RenderTableCell.h
- rendering/RenderTableCellInlines.h
- rendering/RenderTableCol.cpp
- rendering/RenderTableCol.h
- rendering/RenderTableInlines.h
- rendering/RenderTableRow.cpp
- rendering/RenderTableRow.h
- rendering/RenderTableRowInlines.h
- rendering/RenderTableSection.cpp
- rendering/RenderTableSection.h
- rendering/RenderTableSectionInlines.h
- rendering/TableLayout.cpp
- rendering/TableLayout.h

**Steps:** T owns RenderTable* and TableLayout/AutoTableLayout/FixedTableLayout. Cut both virtual layout edges and ownership/destruction of sizing strategies. Split collapsed-border geometry from drawing without changing the table algorithm. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** fixed/auto layout, row/column spans, collapsed borders, captions, baselines and table overflow. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## M — Columns and fragmentation

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 12 existing files, 6 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/RenderFragmentContainer.cpp
- rendering/RenderFragmentContainer.h
- rendering/RenderFragmentContainerSet.cpp
- rendering/RenderFragmentContainerSet.h
- rendering/RenderFragmentedFlow.cpp
- rendering/RenderFragmentedFlow.h
- rendering/RenderMultiColumnFlow.cpp
- rendering/RenderMultiColumnFlow.h
- rendering/RenderMultiColumnSet.cpp
- rendering/RenderMultiColumnSet.h
- rendering/RenderMultiColumnSpannerPlaceholder.cpp
- rendering/RenderMultiColumnSpannerPlaceholder.h

**Steps:** M owns fragment/fragmented-flow/multicol renderer families. Layout owns balancing, breaks, spanner and fragment iteration state; rendertree retains fragment identity and completed geometry. Paint adapters preserve traversal/clip behavior. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** columns, spanners, break-inside, fragment coordinates, balancing and print pagination. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## C1 — Native controls, lists and scrollbars

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 22 existing files, 11 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/RenderButton.cpp
- rendering/RenderButton.h
- rendering/RenderFileUploadControl.cpp
- rendering/RenderFileUploadControl.h
- rendering/RenderListBox.cpp
- rendering/RenderListBox.h
- rendering/RenderListItem.cpp
- rendering/RenderListItem.h
- rendering/RenderListMarker.cpp
- rendering/RenderListMarker.h
- rendering/RenderMenuList.cpp
- rendering/RenderMenuList.h
- rendering/RenderMeter.cpp
- rendering/RenderMeter.h
- rendering/RenderProgress.cpp
- rendering/RenderProgress.h
- rendering/RenderScrollbar.cpp
- rendering/RenderScrollbar.h
- rendering/RenderScrollbarPart.cpp
- rendering/RenderScrollbarPart.h
- rendering/RenderSlider.cpp
- rendering/RenderSlider.h

**Steps:** C1 owns non-text controls, list renderers and scrollbar renderers. Replace RenderTheme's metrics access with RenderControlMetrics; move control sizing/layout to boxlayout and all drawing to package paint adapters. G6 owns RenderTheme/ScrollbarTheme and its metrics implementation. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** control appearance dimensions, list marker positioning, select/list scrolling, slider/meter/progress and popup behavior through G1 interfaces. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## C2 — Text controls and search fields

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 8 existing files, 4 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/RenderSearchField.cpp
- rendering/RenderSearchField.h
- rendering/RenderTextControl.cpp
- rendering/RenderTextControl.h
- rendering/RenderTextControlMultiLine.cpp
- rendering/RenderTextControlMultiLine.h
- rendering/RenderTextControlSingleLine.cpp
- rendering/RenderTextControlSingleLine.h

**Steps:** C2 owns text control renderer families and RenderSearchField. Split intrinsic sizing, inner-editor layout and baseline algorithms from tree identity and paint. Consume typed control metrics and existing DocumentEditing/UI contracts. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** single/multiline sizing, text selection, placeholder/search decoration, caret placement and editing callbacks. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## E — Images, replaced elements and embedding

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 21 existing files, 10 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/MotionPath.cpp
- rendering/MotionPath.h
- style/values/shapes/PathOperation.cpp
- style/values/shapes/PathOperation.h
- rendering/ReferencedSVGResources.cpp
- rendering/ReferencedSVGResources.h
- rendering/RenderHighlight.cpp
- rendering/RenderHighlight.h
- rendering/RenderImage.cpp
- rendering/RenderImage.h
- rendering/RenderImageResource.cpp
- rendering/RenderImageResource.h
- rendering/RenderReplaced.cpp
- rendering/RenderReplaced.h
- rendering/RenderReplica.cpp
- rendering/RenderReplica.h
- rendering/RenderVTTCue.cpp
- rendering/RenderVTTCue.h
- rendering/RenderWidget.cpp
- rendering/RenderWidget.h
- rendering/RenderWidgetInlines.h

**Steps:** E owns RenderImage/RenderImageResource, RenderReplaced, RenderReplica/Widget, highlight/VTT fallback and shared SVG references/path helpers. Use resource metadata and opaque draw resources; move intrinsic sizing/layout algorithms up to boxlayout, drawing up to paint and frame work behind G1 interfaces. Avoid direct NativeImage/ImageBuffer or nested Page construction. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** intrinsic image dimensions/aspect/orientation, image errors/notifications, object-fit, SVG resources, replaced-element baselines and host widgets. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## S1A — Modern SVG geometry and containers

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 46 existing files, 19 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/svg/RenderSVGBlock.cpp
- rendering/svg/RenderSVGBlock.h
- rendering/svg/RenderSVGBlockInlines.h
- rendering/svg/RenderSVGContainer.cpp
- rendering/svg/RenderSVGContainer.h
- rendering/svg/RenderSVGEllipse.cpp
- rendering/svg/RenderSVGEllipse.h
- rendering/svg/RenderSVGForeignObject.cpp
- rendering/svg/RenderSVGForeignObject.h
- rendering/svg/RenderSVGHiddenContainer.cpp
- rendering/svg/RenderSVGHiddenContainer.h
- rendering/svg/RenderSVGImage.cpp
- rendering/svg/RenderSVGImage.h
- rendering/svg/RenderSVGModelObject.cpp
- rendering/svg/RenderSVGModelObject.h
- rendering/svg/RenderSVGModelObjectInlines.h
- rendering/svg/RenderSVGPath.cpp
- rendering/svg/RenderSVGPath.h
- rendering/svg/RenderSVGRect.cpp
- rendering/svg/RenderSVGRect.h
- rendering/svg/RenderSVGRoot.cpp
- rendering/svg/RenderSVGRoot.h
- rendering/svg/RenderSVGShape.cpp
- rendering/svg/RenderSVGShape.h
- rendering/svg/RenderSVGShapeInlines.h
- rendering/svg/RenderSVGTSpan.cpp
- rendering/svg/RenderSVGTSpan.h
- rendering/svg/RenderSVGTransformableContainer.cpp
- rendering/svg/RenderSVGTransformableContainer.h
- rendering/svg/RenderSVGViewportContainer.cpp
- rendering/svg/RenderSVGViewportContainer.h
- rendering/svg/SVGBoundingBoxComputation.cpp
- rendering/svg/SVGBoundingBoxComputation.h
- rendering/svg/SVGContainerLayout.cpp
- rendering/svg/SVGContainerLayout.h
- rendering/svg/SVGLayerTransformUpdater.h
- rendering/svg/SVGMarkerData.h
- rendering/svg/SVGPathFromElement.cpp
- rendering/svg/SVGPathFromElement.h
- rendering/svg/SVGRenderSupport.cpp
- rendering/svg/SVGRenderSupport.h
- rendering/svg/SVGRenderingContext.cpp
- rendering/svg/SVGRenderingContext.h
- rendering/svg/SVGSubpathData.h
- rendering/svg/SVGTransformComputation.h
- rendering/svg/SVGVisitedRendererTracking.h

**Steps:** S1A owns modern SVG geometry/container/root/image/model renderer files except the separately owned resource and text families. Split viewport/intrinsic sizing, geometry and SVG layout algorithms from drawing; preserve resource notifications using the contracted facts. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** SVG viewport, viewBox, transforms, object/stroke bounds, foreignObject, object-fit and hit testing. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## S1B — Modern SVG resources, masks and filters

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 35 existing files, 12 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/svg/RenderSVGGradientStop.cpp
- rendering/svg/RenderSVGGradientStop.h
- rendering/svg/RenderSVGGradientStopInlines.h
- rendering/svg/RenderSVGResourceClipper.cpp
- rendering/svg/RenderSVGResourceClipper.h
- rendering/svg/RenderSVGResourceClipperInlines.h
- rendering/svg/RenderSVGResourceContainer.cpp
- rendering/svg/RenderSVGResourceContainer.h
- rendering/svg/RenderSVGResourceFilter.cpp
- rendering/svg/RenderSVGResourceFilter.h
- rendering/svg/RenderSVGResourceFilterInlines.h
- rendering/svg/RenderSVGResourceFilterPrimitive.cpp
- rendering/svg/RenderSVGResourceFilterPrimitive.h
- rendering/svg/RenderSVGResourceGradient.cpp
- rendering/svg/RenderSVGResourceGradient.h
- rendering/svg/RenderSVGResourceGradientInlines.h
- rendering/svg/RenderSVGResourceLinearGradient.cpp
- rendering/svg/RenderSVGResourceLinearGradient.h
- rendering/svg/RenderSVGResourceLinearGradientInlines.h
- rendering/svg/RenderSVGResourceMarker.cpp
- rendering/svg/RenderSVGResourceMarker.h
- rendering/svg/RenderSVGResourceMarkerInlines.h
- rendering/svg/RenderSVGResourceMasker.cpp
- rendering/svg/RenderSVGResourceMasker.h
- rendering/svg/RenderSVGResourceMaskerInlines.h
- rendering/svg/RenderSVGResourcePaintServer.cpp
- rendering/svg/RenderSVGResourcePaintServer.h
- rendering/svg/RenderSVGResourcePattern.cpp
- rendering/svg/RenderSVGResourcePattern.h
- rendering/svg/RenderSVGResourcePatternInlines.h
- rendering/svg/RenderSVGResourceRadialGradient.cpp
- rendering/svg/RenderSVGResourceRadialGradient.h
- rendering/svg/RenderSVGResourceRadialGradientInlines.h
- rendering/svg/SVGPaintServerHandling.h
- rendering/svg/SVGPaintServerHandlingInlines.h

**Steps:** S1B owns modern SVG resource/gradient/pattern/clip/mask/filter renderer files. Keep resource identity/dependency graph and geometric facts low; layout resolves geometry; paint owns surfaces, filter execution, raster caches and drawing callbacks. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** resource invalidation, clip rules, mask coordinates, filter outsets, gradient/pattern transforms and lifecycle. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## S1C — Modern SVG text and glyph geometry

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 39 existing files, 18 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/svg/RenderSVGInline.cpp
- rendering/svg/RenderSVGInline.h
- rendering/svg/RenderSVGInlineInlines.h
- rendering/svg/RenderSVGInlineText.cpp
- rendering/svg/RenderSVGInlineText.h
- rendering/svg/RenderSVGText.cpp
- rendering/svg/RenderSVGText.h
- rendering/svg/RenderSVGTextPath.cpp
- rendering/svg/RenderSVGTextPath.h
- rendering/svg/SVGInlineFlowBox.cpp
- rendering/svg/SVGInlineFlowBox.h
- rendering/svg/SVGInlineTextBox.cpp
- rendering/svg/SVGInlineTextBox.h
- rendering/svg/SVGInlineTextBoxInlines.h
- rendering/svg/SVGRenderTreeAsText.cpp
- rendering/svg/SVGRenderTreeAsText.h
- rendering/svg/SVGRootInlineBox.cpp
- rendering/svg/SVGRootInlineBox.h
- rendering/svg/SVGTextChunk.cpp
- rendering/svg/SVGTextChunk.h
- rendering/svg/SVGTextChunkBuilder.cpp
- rendering/svg/SVGTextChunkBuilder.h
- rendering/svg/SVGTextFragment.h
- rendering/svg/SVGTextLayoutAttributes.cpp
- rendering/svg/SVGTextLayoutAttributes.h
- rendering/svg/SVGTextLayoutAttributesBuilder.cpp
- rendering/svg/SVGTextLayoutAttributesBuilder.h
- rendering/svg/SVGTextLayoutEngine.cpp
- rendering/svg/SVGTextLayoutEngine.h
- rendering/svg/SVGTextLayoutEngineBaseline.cpp
- rendering/svg/SVGTextLayoutEngineBaseline.h
- rendering/svg/SVGTextLayoutEngineSpacing.cpp
- rendering/svg/SVGTextLayoutEngineSpacing.h
- rendering/svg/SVGTextMetrics.cpp
- rendering/svg/SVGTextMetrics.h
- rendering/svg/SVGTextMetricsBuilder.cpp
- rendering/svg/SVGTextMetricsBuilder.h
- rendering/svg/SVGTextQuery.cpp
- rendering/svg/SVGTextQuery.h

**Steps:** S1C owns modern SVG text/font/glyph/inline renderer helpers, excluding SVGTextBoxPainter. Move text positioning/baseline/layout algorithms into boxlayout and text drawing into paint. Retain the published text geometry needed by selection/hit testing. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** SVG text positioning, textLength, textPath, rotations, writing direction and selection/hit-test bounds. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## S2A — Legacy SVG geometry and containers

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 26 existing files, 12 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/svg/legacy/LegacyRenderSVGContainer.cpp
- rendering/svg/legacy/LegacyRenderSVGContainer.h
- rendering/svg/legacy/LegacyRenderSVGEllipse.cpp
- rendering/svg/legacy/LegacyRenderSVGEllipse.h
- rendering/svg/legacy/LegacyRenderSVGForeignObject.cpp
- rendering/svg/legacy/LegacyRenderSVGForeignObject.h
- rendering/svg/legacy/LegacyRenderSVGHiddenContainer.cpp
- rendering/svg/legacy/LegacyRenderSVGHiddenContainer.h
- rendering/svg/legacy/LegacyRenderSVGImage.cpp
- rendering/svg/legacy/LegacyRenderSVGImage.h
- rendering/svg/legacy/LegacyRenderSVGModelObject.cpp
- rendering/svg/legacy/LegacyRenderSVGModelObject.h
- rendering/svg/legacy/LegacyRenderSVGModelObjectInlines.h
- rendering/svg/legacy/LegacyRenderSVGPath.cpp
- rendering/svg/legacy/LegacyRenderSVGPath.h
- rendering/svg/legacy/LegacyRenderSVGRect.cpp
- rendering/svg/legacy/LegacyRenderSVGRect.h
- rendering/svg/legacy/LegacyRenderSVGRoot.cpp
- rendering/svg/legacy/LegacyRenderSVGRoot.h
- rendering/svg/legacy/LegacyRenderSVGShape.cpp
- rendering/svg/legacy/LegacyRenderSVGShape.h
- rendering/svg/legacy/LegacyRenderSVGShapeInlines.h
- rendering/svg/legacy/LegacyRenderSVGTransformableContainer.cpp
- rendering/svg/legacy/LegacyRenderSVGTransformableContainer.h
- rendering/svg/legacy/LegacyRenderSVGViewportContainer.cpp
- rendering/svg/legacy/LegacyRenderSVGViewportContainer.h

**Steps:** S2A owns legacy SVG geometry/container/root/image renderer files. Apply the same stage contracts while retaining the configured legacy dispatch paths. Geometry and cache invalidation must stay equivalent; no disabling legacy rendering to obtain a smaller closure. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** legacy SVG geometry, viewport, stroke bounds, transforms, hit testing and paint order. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## S2B — Legacy SVG resources and effects

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 38 existing files, 15 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/svg/legacy/LegacyRenderSVGResource.cpp
- rendering/svg/legacy/LegacyRenderSVGResource.h
- rendering/svg/legacy/LegacyRenderSVGResourceClipper.cpp
- rendering/svg/legacy/LegacyRenderSVGResourceClipper.h
- rendering/svg/legacy/LegacyRenderSVGResourceClipperInlines.h
- rendering/svg/legacy/LegacyRenderSVGResourceContainer.cpp
- rendering/svg/legacy/LegacyRenderSVGResourceContainer.h
- rendering/svg/legacy/LegacyRenderSVGResourceContainerInlines.h
- rendering/svg/legacy/LegacyRenderSVGResourceFilter.cpp
- rendering/svg/legacy/LegacyRenderSVGResourceFilter.h
- rendering/svg/legacy/LegacyRenderSVGResourceFilterInlines.h
- rendering/svg/legacy/LegacyRenderSVGResourceFilterPrimitive.cpp
- rendering/svg/legacy/LegacyRenderSVGResourceFilterPrimitive.h
- rendering/svg/legacy/LegacyRenderSVGResourceGradient.cpp
- rendering/svg/legacy/LegacyRenderSVGResourceGradient.h
- rendering/svg/legacy/LegacyRenderSVGResourceGradientInlines.h
- rendering/svg/legacy/LegacyRenderSVGResourceLinearGradient.cpp
- rendering/svg/legacy/LegacyRenderSVGResourceLinearGradient.h
- rendering/svg/legacy/LegacyRenderSVGResourceLinearGradientInlines.h
- rendering/svg/legacy/LegacyRenderSVGResourceMarker.cpp
- rendering/svg/legacy/LegacyRenderSVGResourceMarker.h
- rendering/svg/legacy/LegacyRenderSVGResourceMarkerInlines.h
- rendering/svg/legacy/LegacyRenderSVGResourceMasker.cpp
- rendering/svg/legacy/LegacyRenderSVGResourceMasker.h
- rendering/svg/legacy/LegacyRenderSVGResourceMaskerInlines.h
- rendering/svg/legacy/LegacyRenderSVGResourcePattern.cpp
- rendering/svg/legacy/LegacyRenderSVGResourcePattern.h
- rendering/svg/legacy/LegacyRenderSVGResourceRadialGradient.cpp
- rendering/svg/legacy/LegacyRenderSVGResourceRadialGradient.h
- rendering/svg/legacy/LegacyRenderSVGResourceRadialGradientInlines.h
- rendering/svg/legacy/LegacyRenderSVGResourceSolidColor.cpp
- rendering/svg/legacy/LegacyRenderSVGResourceSolidColor.h
- rendering/svg/legacy/SVGResources.cpp
- rendering/svg/legacy/SVGResources.h
- rendering/svg/legacy/SVGResourcesCache.cpp
- rendering/svg/legacy/SVGResourcesCache.h
- rendering/svg/legacy/SVGResourcesCycleSolver.cpp
- rendering/svg/legacy/SVGResourcesCycleSolver.h

**Steps:** S2B owns legacy resource/paint-server/filter/clip/mask/pattern renderer files. Extract paint surfaces and effects and isolate their destruction, while retaining resource registration and geometry facts in the correct lower stage. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** legacy masks/filters/clips/gradients/patterns, cache lifetime, resource invalidation and fallback behavior. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## L1 — Modern non-inline formatting, layout tree and shapes

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 114 existing files, 48 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/shapes/BoxLayoutShape.cpp
- rendering/shapes/BoxLayoutShape.h
- rendering/shapes/LayoutShape.cpp
- rendering/shapes/LayoutShape.h
- rendering/shapes/PolygonLayoutShape.cpp
- rendering/shapes/PolygonLayoutShape.h
- rendering/shapes/RasterLayoutShape.cpp
- rendering/shapes/RasterLayoutShape.h
- rendering/shapes/RectangleLayoutShape.cpp
- rendering/shapes/RectangleLayoutShape.h
- rendering/shapes/ShapeInterval.h
- rendering/shapes/ShapeOutsideInfo.cpp
- rendering/shapes/ShapeOutsideInfo.h
- layout/FormattingState.cpp
- layout/FormattingState.h
- layout/LayoutContext.cpp
- layout/LayoutContext.h
- layout/LayoutPhase.cpp
- layout/LayoutPhase.h
- layout/LayoutState.cpp
- layout/LayoutState.h
- layout/LayoutUnits.cpp
- layout/LayoutUnits.h
- layout/MarginTypes.h
- layout/Verification.cpp
- layout/floats/FloatAvoider.cpp
- layout/floats/FloatAvoider.h
- layout/floats/FloatingContext.cpp
- layout/floats/FloatingContext.h
- layout/floats/PlacedFloats.cpp
- layout/floats/PlacedFloats.h
- layout/formattingContexts/FormattingConstraints.h
- layout/formattingContexts/FormattingContext.cpp
- layout/formattingContexts/FormattingContext.h
- layout/formattingContexts/FormattingGeometry.cpp
- layout/formattingContexts/FormattingGeometry.h
- layout/formattingContexts/FormattingQuirks.cpp
- layout/formattingContexts/FormattingQuirks.h
- layout/formattingContexts/block/BlockFormattingContext.cpp
- layout/formattingContexts/block/BlockFormattingContext.h
- layout/formattingContexts/block/BlockFormattingGeometry.cpp
- layout/formattingContexts/block/BlockFormattingGeometry.h
- layout/formattingContexts/block/BlockFormattingQuirks.cpp
- layout/formattingContexts/block/BlockFormattingQuirks.h
- layout/formattingContexts/block/BlockFormattingState.cpp
- layout/formattingContexts/block/BlockFormattingState.h
- layout/formattingContexts/block/BlockLayoutState.h
- layout/formattingContexts/block/BlockMarginCollapse.cpp
- layout/formattingContexts/block/BlockMarginCollapse.h
- layout/formattingContexts/block/PrecomputedBlockMarginCollapse.cpp
- layout/formattingContexts/block/tablewrapper/TableWrapperBlockFormattingContext.cpp
- layout/formattingContexts/block/tablewrapper/TableWrapperBlockFormattingContext.h
- layout/formattingContexts/block/tablewrapper/TableWrapperBlockFormattingQuirks.cpp
- layout/formattingContexts/block/tablewrapper/TableWrapperBlockFormattingQuirks.h
- layout/formattingContexts/flex/FlexFormattingContext.cpp
- layout/formattingContexts/flex/FlexFormattingContext.h
- layout/formattingContexts/flex/FlexFormattingUtils.cpp
- layout/formattingContexts/flex/FlexFormattingUtils.h
- layout/formattingContexts/grid/AxisConstraint.h
- layout/formattingContexts/grid/GridAreaLines.h
- layout/formattingContexts/grid/GridFormattingContext.cpp
- layout/formattingContexts/grid/GridFormattingContext.h
- layout/formattingContexts/grid/GridItemRect.h
- layout/formattingContexts/grid/GridItemSizingFunctions.cpp
- layout/formattingContexts/grid/GridItemSizingFunctions.h
- layout/formattingContexts/grid/GridLayout.cpp
- layout/formattingContexts/grid/GridLayout.h
- layout/formattingContexts/grid/GridLayoutConstraints.h
- layout/formattingContexts/grid/GridLayoutState.h
- layout/formattingContexts/grid/GridLayoutUtils.cpp
- layout/formattingContexts/grid/GridLayoutUtils.h
- layout/formattingContexts/grid/GridSizeTypes.h
- layout/formattingContexts/grid/GridTypeAliases.h
- layout/formattingContexts/grid/ImplicitGrid.cpp
- layout/formattingContexts/grid/ImplicitGrid.h
- layout/formattingContexts/grid/PlacedGridItem.cpp
- layout/formattingContexts/grid/PlacedGridItem.h
- layout/formattingContexts/grid/TrackSizingAlgorithm.cpp
- layout/formattingContexts/grid/TrackSizingAlgorithm.h
- layout/formattingContexts/grid/TrackSizingFunctions.h
- layout/formattingContexts/grid/UnplacedGridItem.cpp
- layout/formattingContexts/grid/UnplacedGridItem.h
- layout/formattingContexts/grid/UsedTrackSizes.h
- layout/formattingContexts/table/TableFormattingConstraints.h
- layout/formattingContexts/table/TableFormattingContext.cpp
- layout/formattingContexts/table/TableFormattingContext.h
- layout/formattingContexts/table/TableFormattingGeometry.cpp
- layout/formattingContexts/table/TableFormattingGeometry.h
- layout/formattingContexts/table/TableFormattingQuirks.cpp
- layout/formattingContexts/table/TableFormattingQuirks.h
- layout/formattingContexts/table/TableFormattingState.cpp
- layout/formattingContexts/table/TableFormattingState.h
- layout/formattingContexts/table/TableGrid.cpp
- layout/formattingContexts/table/TableGrid.h
- layout/formattingContexts/table/TableLayout.cpp
- layout/layouttree/FormattingContextBoxIterator.h
- layout/layouttree/LayoutBox.cpp
- layout/layouttree/LayoutBox.h
- layout/layouttree/LayoutBoxGeometry.cpp
- layout/layouttree/LayoutBoxGeometry.h
- layout/layouttree/LayoutBoxInlines.h
- layout/layouttree/LayoutChildIterator.h
- layout/layouttree/LayoutContainingBlockChainIterator.h
- layout/layouttree/LayoutDescendantIterator.h
- layout/layouttree/LayoutElementBox.cpp
- layout/layouttree/LayoutElementBox.h
- layout/layouttree/LayoutGeometryRect.h
- layout/layouttree/LayoutInitialContainingBlock.cpp
- layout/layouttree/LayoutInitialContainingBlock.h
- layout/layouttree/LayoutInlineTextBox.cpp
- layout/layouttree/LayoutInlineTextBox.h
- layout/layouttree/LayoutIterator.h
- layout/layouttree/LayoutTreeBuilder.cpp
- layout/layouttree/LayoutTreeBuilder.h

**Steps:** L1 owns modern layout state/tree, formatting contexts except inline, float/layout support and rendering/shapes/**. Classify them as boxlayout, cut paint/runtime calls, and eliminate layout-tree backreferences exposed to rendertree through concrete Layout::Box APIs. Shape geometry keeps its parity; image-based shape facts use the G6 metadata contract. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** block/flex/grid/table formatting, shape-outside, float exclusion, layout-tree lifetime and all format-state invariants. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## L2 — Modern inline formatting and display geometry

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 65 existing files, 25 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- layout/formattingContexts/inline/AbstractLineBuilder.cpp
- layout/formattingContexts/inline/AbstractLineBuilder.h
- layout/formattingContexts/inline/AvailableLineWidthOverride.h
- layout/formattingContexts/inline/InlineContentAligner.cpp
- layout/formattingContexts/inline/InlineContentAligner.h
- layout/formattingContexts/inline/InlineContentBreaker.cpp
- layout/formattingContexts/inline/InlineContentBreaker.h
- layout/formattingContexts/inline/InlineContentCache.h
- layout/formattingContexts/inline/InlineContentConstrainer.cpp
- layout/formattingContexts/inline/InlineContentConstrainer.h
- layout/formattingContexts/inline/InlineFormattingConstraints.h
- layout/formattingContexts/inline/InlineFormattingContext.cpp
- layout/formattingContexts/inline/InlineFormattingContext.h
- layout/formattingContexts/inline/InlineFormattingUtils.cpp
- layout/formattingContexts/inline/InlineFormattingUtils.h
- layout/formattingContexts/inline/InlineItem.cpp
- layout/formattingContexts/inline/InlineItem.h
- layout/formattingContexts/inline/InlineItemsBuilder.cpp
- layout/formattingContexts/inline/InlineItemsBuilder.h
- layout/formattingContexts/inline/InlineLayoutState.h
- layout/formattingContexts/inline/InlineLevelBox.h
- layout/formattingContexts/inline/InlineLevelBoxInlines.h
- layout/formattingContexts/inline/InlineLine.cpp
- layout/formattingContexts/inline/InlineLine.h
- layout/formattingContexts/inline/InlineLineBox.cpp
- layout/formattingContexts/inline/InlineLineBox.h
- layout/formattingContexts/inline/InlineLineBoxBuilder.cpp
- layout/formattingContexts/inline/InlineLineBoxBuilder.h
- layout/formattingContexts/inline/InlineLineBoxVerticalAligner.cpp
- layout/formattingContexts/inline/InlineLineBoxVerticalAligner.h
- layout/formattingContexts/inline/InlineLineBuilder.cpp
- layout/formattingContexts/inline/InlineLineBuilder.h
- layout/formattingContexts/inline/InlineLineTypes.h
- layout/formattingContexts/inline/InlineQuirks.cpp
- layout/formattingContexts/inline/InlineQuirks.h
- layout/formattingContexts/inline/InlineRect.h
- layout/formattingContexts/inline/InlineSoftLineBreakItem.h
- layout/formattingContexts/inline/InlineTextItem.cpp
- layout/formattingContexts/inline/InlineTextItem.h
- layout/formattingContexts/inline/IntrinsicWidthHandler.cpp
- layout/formattingContexts/inline/IntrinsicWidthHandler.h
- layout/formattingContexts/inline/LineLayoutResult.h
- layout/formattingContexts/inline/RangeBasedLineBuilder.cpp
- layout/formattingContexts/inline/RangeBasedLineBuilder.h
- layout/formattingContexts/inline/TextOnlySimpleLineBuilder.cpp
- layout/formattingContexts/inline/TextOnlySimpleLineBuilder.h
- layout/formattingContexts/inline/display/InlineDisplayBox.h
- layout/formattingContexts/inline/display/InlineDisplayBoxInlines.h
- layout/formattingContexts/inline/display/InlineDisplayContent.cpp
- layout/formattingContexts/inline/display/InlineDisplayContent.h
- layout/formattingContexts/inline/display/InlineDisplayContentBuilder.cpp
- layout/formattingContexts/inline/display/InlineDisplayContentBuilder.h
- layout/formattingContexts/inline/display/InlineDisplayLine.h
- layout/formattingContexts/inline/display/InlineDisplayLineBuilder.cpp
- layout/formattingContexts/inline/display/InlineDisplayLineBuilder.h
- layout/formattingContexts/inline/invalidation/InlineDamage.h
- layout/formattingContexts/inline/invalidation/InlineInvalidation.cpp
- layout/formattingContexts/inline/invalidation/InlineInvalidation.h
- layout/formattingContexts/inline/ruby/RubyFormattingContext.cpp
- layout/formattingContexts/inline/ruby/RubyFormattingContext.h
- layout/formattingContexts/inline/text/TextBreakingPositionCache.cpp
- layout/formattingContexts/inline/text/TextBreakingPositionCache.h
- layout/formattingContexts/inline/text/TextBreakingPositionContext.h
- layout/formattingContexts/inline/text/TextUtil.cpp
- layout/formattingContexts/inline/text/TextUtil.h

**Steps:** L2 owns layout/formattingContexts/inline/** including display, invalidation, ruby and text helpers. Publish line/display geometry without recording display lists or owning a painter. Keep shaping in textshape and drawing-cache invalidation behind the observer. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** line breaking, bidi, line height, ellipsis, ruby, intrinsic widths and text measurement cache behavior. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## L3 — Render-to-layout integration and iterators

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 46 existing files, 18 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- layout/integration/LayoutIntegrationBoxGeometryUpdater.cpp
- layout/integration/LayoutIntegrationBoxGeometryUpdater.h
- layout/integration/LayoutIntegrationBoxTreeUpdater.cpp
- layout/integration/LayoutIntegrationBoxTreeUpdater.h
- layout/integration/LayoutIntegrationCoverage.cpp
- layout/integration/LayoutIntegrationCoverage.h
- layout/integration/LayoutIntegrationFormattingContextLayout.cpp
- layout/integration/LayoutIntegrationFormattingContextLayout.h
- layout/integration/LayoutIntegrationUtils.cpp
- layout/integration/LayoutIntegrationUtils.h
- layout/integration/flex/LayoutIntegrationFlexLayout.cpp
- layout/integration/flex/LayoutIntegrationFlexLayout.h
- layout/integration/grid/LayoutIntegrationGridCoverage.cpp
- layout/integration/grid/LayoutIntegrationGridCoverage.h
- layout/integration/grid/LayoutIntegrationGridLayout.cpp
- layout/integration/grid/LayoutIntegrationGridLayout.h
- layout/integration/inline/InlineIteratorBox.cpp
- layout/integration/inline/InlineIteratorBox.h
- layout/integration/inline/InlineIteratorBoxInlines.h
- layout/integration/inline/InlineIteratorBoxLegacyPath.h
- layout/integration/inline/InlineIteratorBoxModernPath.h
- layout/integration/inline/InlineIteratorBoxModernPathInlines.h
- layout/integration/inline/InlineIteratorInlineBox.cpp
- layout/integration/inline/InlineIteratorInlineBox.h
- layout/integration/inline/InlineIteratorLineBox.cpp
- layout/integration/inline/InlineIteratorLineBox.h
- layout/integration/inline/InlineIteratorLineBoxInlines.h
- layout/integration/inline/InlineIteratorLineBoxLegacyPath.h
- layout/integration/inline/InlineIteratorLineBoxLegacyPathInlines.h
- layout/integration/inline/InlineIteratorLineBoxModernPath.h
- layout/integration/inline/InlineIteratorLogicalOrderTraversal.cpp
- layout/integration/inline/InlineIteratorLogicalOrderTraversal.h
- layout/integration/inline/InlineIteratorSVGTextBox.cpp
- layout/integration/inline/InlineIteratorSVGTextBox.h
- layout/integration/inline/InlineIteratorTextBox.cpp
- layout/integration/inline/InlineIteratorTextBox.h
- layout/integration/inline/InlineIteratorTextBoxInlines.h
- layout/integration/inline/LayoutIntegrationInlineContent.cpp
- layout/integration/inline/LayoutIntegrationInlineContent.h
- layout/integration/inline/LayoutIntegrationInlineContentBuilder.cpp
- layout/integration/inline/LayoutIntegrationInlineContentBuilder.h
- layout/integration/inline/LayoutIntegrationLineLayout.cpp
- layout/integration/inline/LayoutIntegrationLineLayout.h
- layout/integration/inline/LayoutIntegrationPagination.cpp
- layout/integration/inline/LayoutIntegrationPagination.h
- layout/integration/inline/LineSelection.h

**Steps:** L3 owns layout/integration/** except InlineContentPainter. Separate LineLayout construction/teardown, box-tree update, geometry update, coverage and inline iterators from paint execution. Expose lower geometry views only; G6 owns the content painter and consumes boxlayout output. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** modern/legacy coverage choices, layout-tree sync, line iterators, pagination, flex/grid integration and renderer removal. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## V — View model and layout lifecycle

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 23 existing files, 11 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/FrameView.cpp
- rendering/FrameView.h
- rendering/FrameViewHost.h
- rendering/LayoutDisallowedScope.cpp
- rendering/LayoutDisallowedScope.h
- rendering/LayoutRepainter.cpp
- rendering/LayoutRepainter.h
- rendering/LayoutScope.cpp
- rendering/LayoutScope.h
- rendering/LocalFrameViewBase.cpp
- rendering/LocalFrameViewBase.h
- rendering/LocalFrameViewLayoutContext.cpp
- rendering/LocalFrameViewLayoutContext.h
- rendering/RelayoutScopeForScrollbarChange.cpp
- rendering/RelayoutScopeForScrollbarChange.h
- rendering/RenderView.cpp
- rendering/RenderView.h
- rendering/ScrollAnchoringController.cpp
- rendering/ScrollAnchoringController.h
- rendering/ScrollbarUpdateScope.cpp
- rendering/ScrollbarUpdateScope.h
- rendering/SubtreeScrollbarChangesState.cpp
- rendering/SubtreeScrollbarChangesState.h

**Steps:** V owns RenderView, FrameView, LocalFrameViewBase, LocalFrameViewLayoutContext, FrameViewHost, anchoring and layout scopes/repainter. Keep viewport/tree facts low, move layout driving/state to boxlayout, paint/compositor creation to upper factories and notifications to G1 interfaces. Preserve nested guards and callback order. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** viewport units, zoom, scrolling/anchoring, layout milestones, print pagination, reentrant/partial layout and destruction ordering. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## H — Layer topology, geometry and damage

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 10 existing files, 3 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/LayerOverlapMap.cpp
- rendering/LayerOverlapMap.h
- rendering/OverlapTestRequestClient.h
- rendering/PaintFrequencyTracker.h
- rendering/RenderLayer.cpp
- rendering/RenderLayer.h
- rendering/RenderLayerInlines.h
- rendering/RenderLayerSVGAdditions.cpp
- rendering/RenderLayerSVGAdditions.h
- rendering/RenderLayerSVGAdditionsInlines.h

**Steps:** H owns RenderLayer and its inlines/SVG additions plus overlap metadata. Replace concrete backing/compositor ownership and calls with the attachment/client; extract painting and effects to its upper adapter without moving layer topology out of rendertree. Coordinate upper accessors with G6, which owns the concrete backing/compositor files. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** z-order, clips, transforms, stacking contexts, filter outsets, overlap, damage and compositing reasons. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## Q — Scrollable layer state and coordination

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 4 existing files, 1 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/RenderLayerScrollableArea.cpp
- rendering/RenderLayerScrollableArea.h
- rendering/ScrollingNodeLayers.h
- rendering/ScrollingNodeRegistry.h

**Steps:** Q owns RenderLayerScrollableArea, ScrollingNodeRegistry and ScrollingNodeLayers. Keep scroll geometry, hit-test/event facts and invalidation low; isolate graphics-layer/backing handles and paint operations. Use G1's registry for actual coordinator services, with no concrete page coordinator access. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** overflow scroll offsets, scrollbars, scroll snap/anchoring, wheel state, asynchronous coordination contracts and layer positions. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## D — Hit testing, selection geometry and diagnostics

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 40 existing files, 13 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/CSSValueKey.h
- rendering/CaretRectComputation.cpp
- rendering/CaretRectComputation.h
- rendering/ClipRect.cpp
- rendering/ClipRect.h
- rendering/CompositingPolicy.h
- rendering/CompositingTriggerFlags.h
- rendering/EventRegion.cpp
- rendering/EventRegion.h
- rendering/GapRects.h
- rendering/HitTestLocation.cpp
- rendering/HitTestLocation.h
- rendering/HitTestRequest.cpp
- rendering/HitTestRequest.h
- rendering/HitTestResult.cpp
- rendering/HitTestResult.h
- rendering/HitTestSource.h
- rendering/HitTestingTransformState.cpp
- rendering/HitTestingTransformState.h
- rendering/LayerFragment.h
- rendering/LayoutType.h
- rendering/Pagination.h
- rendering/PointerEventsHitRules.cpp
- rendering/PointerEventsHitRules.h
- rendering/RenderBoxFragmentInfo.h
- rendering/RenderOverflow.h
- rendering/RenderSelection.cpp
- rendering/RenderSelection.h
- rendering/RenderSelectionGeometry.cpp
- rendering/RenderSelectionGeometry.h
- rendering/RenderTreeAsText.cpp
- rendering/RenderTreeAsText.h
- rendering/RepaintRectCalculation.h
- rendering/ScrollRectToVisibleOptions.h
- rendering/TextAutoSizing.cpp
- rendering/TextAutoSizing.h
- rendering/TextBoxSelectableRange.h
- rendering/TransformOperationData.cpp
- style/values/motion/TransformOperationData.h
- rendering/VisibleRectContext.h

**Steps:** D owns the exact residual pure-data/hit-test/selection/dump files listed in the ownership inventory. Separate geometry-only results and dumps from paint/backing/compositor diagnostics; put the latter in package paint adapters. TextAutoSizing stays behind the configured feature flag, and any enabled path is fully classified. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** hit-test locations/requests/results, caret and selection rectangles, transform mapping, render-tree dump content and ordering. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.

## U — Render-tree construction and normalization

**Start:** after P0 merges; can start before G1 Z-C/Z-D and before G2 closes. **Dependencies:** P0 contracts/tooling only for source implementation; the G6 bridge contracts are consumed through the P0 adapters. There is no dependency on another parallel G5 package. Final native closure needs the lower gates/bridge sources described above. **Estimate:** about half a day; 24 existing files, 12 C++ TUs (including configured-out files in the inventory).

**Owned existing files**, relative to webkit/Source/WebCore (plus only this package's new directories described above):

- rendering/updating/RenderTreeBuilder.cpp
- rendering/updating/RenderTreeBuilder.h
- rendering/updating/RenderTreeBuilderBlock.cpp
- rendering/updating/RenderTreeBuilderBlock.h
- rendering/updating/RenderTreeBuilderBlockFlow.cpp
- rendering/updating/RenderTreeBuilderBlockFlow.h
- rendering/updating/RenderTreeBuilderFirstLetter.cpp
- rendering/updating/RenderTreeBuilderFirstLetter.h
- rendering/updating/RenderTreeBuilderFormControls.cpp
- rendering/updating/RenderTreeBuilderFormControls.h
- rendering/updating/RenderTreeBuilderInline.cpp
- rendering/updating/RenderTreeBuilderInline.h
- rendering/updating/RenderTreeBuilderList.cpp
- rendering/updating/RenderTreeBuilderList.h
- rendering/updating/RenderTreeBuilderMultiColumn.cpp
- rendering/updating/RenderTreeBuilderMultiColumn.h
- rendering/updating/RenderTreeBuilderRuby.cpp
- rendering/updating/RenderTreeBuilderRuby.h
- rendering/updating/RenderTreeBuilderSVG.cpp
- rendering/updating/RenderTreeBuilderSVG.h
- rendering/updating/RenderTreeBuilderTable.cpp
- rendering/updating/RenderTreeBuilderTable.h
- rendering/updating/RenderTreePosition.cpp
- rendering/updating/RenderTreePosition.h

**Steps:** U owns RenderTreeBuilder* and RenderTreePosition*, including block/inline/table/SVG/ruby/list/columns/first-letter/form-control helpers. Keep renderer construction, attachment and normalization in rendertree; G4 P11 owns RenderTreeUpdater* and style/layout orchestration. Consume G3 neutral handles and supplied computed styles, and report layout/paint work through P0 clients. Any helper that actually computes layout is extracted into this package's boxlayout output rather than retained through a tree-builder vtable or static call. Apply design S2/S3/S10 to every owned constructor, destructor, virtual entry, inline helper and state member; keep pure geometry/tree operations low, execute algorithms in boxlayout and drawing in the upper adapter. All new TUs get exact lead-owned build insertions in this package's wiring.txt.

**Preserve:** renderer insertion/removal/reparenting, anonymous wrappers, first-letter, list/ruby/table/column normalization, SVG and form-control tree behavior. Keep the old public entry signatures compiling for parallel callers; do not make a required operation a no-op. Where a helper is called by another owner, keep a forwarding entry and communicate the exact contracted replacement through the lead.

**Verification:** all six targets, changed TUs, quick + full GREEN / 0 lost / F01-F28, unchanged golden; G5 core/layout P/B/L seams and plain bytes before/after, per-package per-TU includes and complete body/stage ownership. Zero direct forbidden dependencies in the package's finished stage files apart from explicitly identified lower-gate/shared bridge backedges; the strict final gate permits no exceptions. Re-run G1/G2 reports on the merged base; list every surviving foreign edge with its owner. See common verification rules above.

**Do not touch:** other packages' files, reserved G2/G4/G6 rows, dom/html/style/svg DOM/platform/loader/page files, shared metadata and golden/harness/test tolerances. An interface extension outside this package is a separate coordinated P0b change, not a second implementation.


## R — final paths and stage/source manifests (late; about half a day)

Start/dependencies: all G5 source packages merged, G1 Z-C/Z-D merged, G2 R merged. G2 Z can still be closing while R reconciles; native extraction verification waits for G2 Z.

Own: final reconciliation of docs/cut/G5-ownership.tsv, G5-native-rendertree.sources and G5-native-boxlayout.sources (ownership transfers from P0 after source packages finish), new docs/cut/g5/r-results.md and r-wiring.txt. Rename-only fixes in G5-owned sources are permitted only after the prior package has merged. No concurrent ownership with a still-running source package; do not move G2/G4/G6 files.

Steps: collect each package's stages.tsv; check every compiled TU/body has exactly one stage and no duplicate native owner. Reconcile G1/G2 relocation names. Confirm every legacy algorithm moved under layout/algorithms and every extracted paint body under paint/g5; any remaining mixed body returns to its source owner. Preserve include basenames/ABI; lead applies Sources.txt/Headers/CMake/layers entries in one window and reconfigures. This is classification/relocation, not a new round of shared behavioral edits.

Verification: six targets, quick and full, G1/G2 gates, G5 report plus per-TU scans; seam sets unchanged by pure moves and zero unclassified files. No crate isolation claim yet.

## N1 — rendertree native crate (late; about half a day)

Start/dependencies: R, G1 complete, G2 complete, G3/G4 native APIs/lower crates ready, G6 font/image bridge sources, G4 P7 style/theme metrics and G6 rendering-metrics adapter and uniquely owned support crates ready. Can prepare its directory alongside N2 after these source prerequisites; it does not wait for G6 paintlist.

Own: crates/rendertree/**, scripts/native/rendertree.{sources,flags}, new docs/cut/g5/n1-{results.md,wiring.txt}. Lead owns workspace Cargo and vendor-script edits. No engine source edits: escaped lower/upper edges go to the corresponding owner.

Steps: implement P0's opaque C ABI, meaningful Rust tree/types/error/lifetime API and examples; vendor only R's native manifest through extract-native.py, excluding support implementation already built once by legal Cargo dependencies. Consume dependency links metadata; no repo/engine-build include path. Cover creation, renderer families, applied-style update, traversal/geometry-state inspection and destruction without Page/layout/paint; missing layout is an explicit capability state. Contract checks exercise registration and teardown; do not substitute a neutral Rust-only model for the native renderer tree.

Verification: cargo test --release -p rendertree; full native/header gate for core (P=B=L=0, including defined/unresolved/init references); scripts/check-isolation.sh rendertree <exact P+B+L+compose regex> <all legal transitive workspace deps>; g5-audit-isolation.py validates the actual current test binaries and archive/library list. Record native/total bytes and sizes. Six integrated targets, quick/full/F01-F28 still green. N1 must merge before N2's final linked verification.

## N2 — boxlayout native crate (late; about half a day)

Start/dependencies: same source/lower/bridge prerequisites as N1. Its C ABI is already fixed by P0, so implementation can proceed in a separate directory alongside N1; final build/link/test and merge require N1 on origin/rust-workspace.

Own: crates/boxlayout/**, scripts/native/boxlayout.{sources,flags}, new docs/cut/g5/n2-{results.md,wiring.txt}. Lead owns workspace/build metadata. No N1 or renderer-family edits.

Steps: implement explicit attach/run/read-results/detach using rendertree handles, viewport/style/resource facts and boxlayout-owned state. Vendor only R's boxlayout manifest and consume rendertree/support link metadata, with no duplicated renderer implementation. Expose meaningful typed geometry/results in Rust. Exercise block/inline/flex/grid/table, fragmented and SVG geometry, mutations/relayout and teardown without any painting or Page. Preserve fixed-point layout values; do not round through a different algorithm in the wrapper.

Verification: cargo test --release -p boxlayout; core remains P=B=L=0, boxlayout P=B=0; dependency graph has only boxlayout -> rendertree. Run check-isolation.sh boxlayout <exact P+B+compose regex> <all legal deps> and current-artifact audit, with no engine tree/build. Record owned and total bytes, sources, external libraries and baseline-vs-native geometry evidence. Six targets and quick/full/F01-F28 green after merging N1.

## Z — closing proof and integrated handoff (last; about half a day)

Dependencies: P0, all 28 source packages, R, N1, N2; G1/G2 complete, G3/G4 lower boundaries complete; G6 required bridge/leaf changes merged; G7 animation ownership agreed. No dependency on G6's completed paintlist/pixpaint crate builds. G6 can consume these G5 crate outputs.

Own: docs/cut/G5-design.md and G5-packages.md final evidence appendices (after P0), docs/cut/g5/z-results.md/z-wiring.txt, G5 gate tooling final fixes only. Lead applies CUT-PLAN/ARCHITECTURE/layers/check-quick/workspace changes. Behavioral defects go to their exclusive source owner; do not silently acquire other gates' directories.

Steps: remove every temporary direct upper fallback, concrete attachment accessor or compatibility path left in native-stage files; classify every new surviving cut and close it with its owner. Run strict g5-gate.sh and both isolation checks, independent native stage examples, six integrated targets, quick/full/viewer/phase1, G1 plumbing and F01-F28. Golden unchanged or grown, 0 lost. Record the measured table before/after, per-stage owned/total bytes, gate counts, crate source manifests and check-isolation output in CUT-PLAN through the lead. Lead wires strict G5 into check-quick in its serialized integration window.

Give G6 the exact paint/g5 source manifest and adapter contracts, and G7 the typed stage pipeline/attachment/error/lifetime API and geometry comparison cases. G7 must still prove full end-to-end crate-pipeline parity using the same golden pass lists. No wrong edge is called integral or solved by merging crates.

## Cross-gate collision risks

| Files / area | Exclusive owner and required scheduling |
|---|---|
| dom/{Document,Node,Element,RendererHandle,computed-style handle} and html/ element factories; SVG DOM/extension code | G3. A1/A2/renderer families change only their rendering-side implementations. Any lower-handle change is a G3/P0 contract request. Do not invent a second renderer handle. |
| style/{StyleResolver,StyleAdjuster,StyleTreeResolver,StyleBuilderState,StyleAnchorPositionEvaluator,StyleComputedStyle*}, style/values/images/** and css query evaluators | G4, with open G2 P1/P5 files still reserved to G2 until it closes. G5 consumes computed styles/facts and sends exact caller/API requests to these owners. The 49 G4-attributed measured cuts are not G5 permission to edit style/. |
| rendering/updating/RenderTreeUpdater* vs RenderTreeBuilder*/RenderTreePosition* | G4 P11 owns the six updater files and compose traversal; G5 U owns the 24 builder/position files and renderer construction/normalization. This matches the newly available G4 design. No directory-wide ownership grant. |
| rendering/style/** (22 current files) | G2 R owns lower value relocation. G5 excludes it from editing and waits for final paths at R. |
| rendering/{RenderObject,RenderElement,RenderBox*,RenderBlock*,RenderInline,RenderText*,RenderView,LocalFrameViewBase,FrameViewHost} | Named G5 packages. G3/G4 should consume their interfaces and request changes; no concurrent edits to those headers. P0's new contracts avoid needing another agent's unmerged member additions. |
| rendering/{RenderLayer*,RenderTheme*,*Painter*,PaintInfo*,GlyphDisplayListCache*,AccessibilityRegionContext,RenderViewTransitionCapture}; layout/integration/inline/InlineContentPainter; SVGTextBoxPainter | Exact split in ownership.tsv: H/Q/V own mixed layer/model files; G6 owns pure painter/backing/compositor files; G4 P7 first owns active RenderTheme/Adwaita/PlatformRenderTheme style extraction, then hands those exact files to G6 for any later paint split. G5 owns its new paint/g5/<pkg> extraction files until merge; G6 consumes them read-only while building its own backend split. |
| layout/** | L1/L2/L3 own algorithms/integration; G6 alone owns InlineContentPainter. G4 moves renderer facts out of style, not layout algorithms into style. Any G4 layout-source ownership proposal must be reconciled before implementation. |
| platform/graphics/{FontCascade,FontCascadeCache,FontCascadeFonts,TextShapingResultAndDisplayList,Image,BitmapImage*,ImageFrame*,NativeImage*,ImageBuffer*,GraphicsContext*}; platform/image-decoders/** | G6 bridge/leaf owner, including draw/cache splits and unique native support. G5 source packages consume the contracts. G6's shared platform work cannot wait for the G5 final gate. |
| loader/cache/CachedImage*, resource handles and related Style::Image adapters | G2 owns until its closing gate; subsequent metadata/drawable bridge needs an explicit G6 exclusive window, with G4 handling style-owned files. No G5 edit here. |
| page/{LocalFrameView,LocalFrameServices,FrameViewServices,PageRuntimeServicesProvider}, page SVG image/CORS/security files | G1 Z-C/Z-D first, then G7/runtime owner. G5 uses existing G1 interfaces and new upper adapters; no page/ edits in parallel source packages. |
| animation/KeyframeEffect.cpp and accelerated animation adapters | Proposed G7 runtime extension ownership; agree with G3/G4. Keep two measured GraphicsLayerAnimation constructions out of the lower closures. |
| Sources.txt, Headers.cmake, all shared CMake/Cargo/vendor/layers/gate wiring | Lead alone. Package-owned wiring.txt files are applied in short serialized windows; no simultaneous per-hunk editing. |
| G1 Z-D's newly relocated rendering/InteractionRegion.h, InlineRunAndOffset.h, RenderedPosition.* | G1 Z-D until merged; then P0 assigns them as lower geometry vs layout implementation based on their actual closure. They are not silently included in a G5 wildcard. |

G4 handoff details (reviewed against its 2026-12-01 design): G4 P2/P4/P6/P8/P10 creates new render facts/anchor/inline/image/grid adapter TUs. Reserve those exact new paths to G4 while it extracts them; G5 R classifies their output bodies, and the G5 consumer owners apply the API changes. Intrinsic/used image sizing needed without painting must be available as lower metadata or boxlayout algorithms. Do not have a G5 renderer/layout TU call compose/StyleImageRenderer directly: that would add a new upward dependency. Drawing/SVG-mask/filter realization goes behind the paint client; natural/used size facts retain a backend-free path. This contract split must be agreed in P0 with G4 P8.

## Records from G3 Z (2026-12-08)

- **Layout slowness found by the D9 fuzz smoke** (`check-phase1.sh`; pre-existing, not a G3 regression; a second input, `docs/cut/evidence/g3z-fuzz-slow-unit-2.html`, renders in 4.1 s in release and takes 34 s under ASan, with the same time in the pre-G3 `9c0377ca` build). The first, `docs/cut/evidence/g3z-fuzz-slow-layout.html` (7.9 KB), takes about 16 s to render in a release build (identical image, `fnv1a=f702d1db6e00e983`, in the `9c0377ca` build of 2026-12-02) and more than libFuzzer's 30 s limit under ASan. It combines `columns: 15`, `grid-template: repeat(auto-fill, fit-content(3%)) / 1em`, `float: inline-end`, `display: flow`, an `<audio controls>` and a `<details open>` with a long unbreakable string. Where the time goes is not analysed here. Owner: G5 (layout and render trees); the fuzz smoke passes when the input is not drawn from the corpus (second 1200 s run: 0 artifacts), so D9 is probabilistic until these inputs are fixed (G3 Z's three runs: timeout, pass, slow-unit).
- Mechanical handoffs that touched G5 files (see `G3-design.md`, "Z: results"): `NodeRendererInlines.h` includes in render, style, layout and page TUs; five `rendering/svg` gradient and pattern renderers (`synchronizeAllLazyAttributes`); `RenderTreeBuilder*.cpp`; `RenderLayerScrollableArea.cpp` and `RenderTreeUpdaterGeneratedContent.cpp` (now call `renderEditingNotifications()`, declared in the new `rendering/RenderEditingNotifications.h`); `RenderTheme.{h,cpp}` (two `FormControlTheme` overrides); new TUs `rendering/RenderEditingNotifications.cpp` (Sources.txt) and `rendering/editing/EditingStyle.cpp` (moved from `dom/editing/`), and the include directory `rendering/editing`.

## Lead decision checklist

Recommendations and rationale are in G5-design section 7. Resolve early: typed dispatcher/native ABI contract, the exact G3/G4/G6 file matrix, mandatory G6 font/image/control-metrics cuts and leaf/shared native ownership, animation/runtime ownership, and numerical budgets based on the legal lower closures. Source work can proceed after P0 while late dependencies merge; final G5 cannot waive any of them.

Ready briefs: ~/briefs/g5-p0.md and ~/briefs/g5-<source-package>.md. Each is generated with its exact owned-file list and the COMMON SETUP copied from ~/briefs/p3.md, branch/worktree names changed to g5-<pkg>, plus G5-specific overrides. Worktrees are created by the lead from origin/rust-workspace; this design task creates none.

LEAD DECISIONS ON THE G5 DESIGN (2026-12-01; binding; no reply needed):
- The typed-dispatch contract is approved.
- Cross-gate ownership is confirmed: G4 keeps the RenderTreeUpdater; G5 owns the builders; the active theme files pass from G4 to G6.
- The missing support crates (gfxtypes, textshape, imgcodec) are created by G6's closing packages. G5's native packages N1 and N2 depend on G6 Z.
- The font and image bridges G5 needs are implemented in G6 packages (text drawing; imgcodec). G5 consumes them after they merge.
- Backend-free image sizing: intrinsic size and metadata come from imgcodec's header parsing (G6), never from the raster backend.
- Size budgets: G5 Z sets them from the measured legal lower closures. The pass criterion is zero forbidden edges plus the recorded size (the same rule as G4).

SHARED BUILD FILES (lead standing rule, 2026-12-01): make the Sources.txt, Headers.cmake and CMake insertions your package needs yourself. Additions only, in alphabetical position inside the right blocks, never the Sources.txt end block, no edits to others' lines. Use one separate "P0b: <pkg> wiring" commit and list it in the PR. Never wait for the lead to apply them.
