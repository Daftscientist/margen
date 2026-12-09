# G4 implementation packages

> **P0 path note (lead decision, 2026-12-01).** The compose directory and crate are named
> **stylecompose**. Every reserved `compose/...` path below is created as
> `webkit/Source/WebCore/stylecompose/...` (C++ namespace `WebCore::StyleCompose`); the frozen
> ownership is docs/cut/G4-ownership.tsv. The text below is otherwise the approved package plan.

Design only, 2026-12-01. Read ~/briefs/g4-design.md first. The exact starting evidence is ~/briefs/g4-files/; this is a parallel execution plan, not implemented code. Worktrees are created by the lead from **origin/rust-workspace**, branches/worktrees g4-<id>. The design agent creates none and commits nothing.

## Schedule

P0 merges first. P1–P11 then run concurrently subject to the individual prerequisites below; P12 starts crate/ABI preparation at the same time and finalizes after the cut. P10 deliberately waits for G2's completed data relocation. R performs serialized integration/relocation, P12 finalizes extraction, then Z closes the gate.

| Package | Scope | Earliest start/dependencies | Estimate |
| P0 | Interfaces, ownership manifests and gate tooling | NOW; no G1/G2 closing dependency; None; lead serializes build-file/registration edits with the other gates | 3–4 hours |
| P1 | Resolver, Adjuster and document-style facts | After P0 and G2 P1 PR #18 merges; BEFORE G1/G2 close; P0; G2 P1 handoff of BuilderState.cpp initializer. No G1 Z-C/Z-D wait | 3–4 hours |
| P2 | Length contexts and media/container/conditional query facts | After P0 and G2 P1 PR #18 merges; BEFORE G1/G2 close; P0; G2 P1; G2 P2 already merged. No G1 Z-C/Z-D wait | 3–4 hours |
| P3 | Style scope, dependency invalidation and neutral actions | After P0; BEFORE G1/G2 close; P0 only. G3 owns document/style storage and installs the extension | 3–4 hours |
| P4 | Anchor semantic evaluation versus render geometry | After P0; BEFORE G1/G2 close; P0 only; reserve new rendering/anchors with G5. P11 consumes the result | 4–5 hours (largest algorithm package; prioritize early) |
| P5 | Computed serialization and renderer-aware CSSOM used values | After P0 and G2 P5 PR #19 merges; BEFORE G1/G2 close; P0; G2 P5 serializer handoff. No G1 Z-C/Z-D wait | 3–4 hours |
| P6 | Computed-style storage, pure used-value helpers and inline decorations | After P0; BEFORE G1/G2 close; P0 only; P7 owns theme implementation and P10 owns value relocation | 3–4 hours |
| P7 | Renderer-free platform style theme | After P0; BEFORE G1/G2 close; P0 only; lead reserves active RenderTheme files from G5/G6 | 3–4 hours |
| P8 | Image descriptors, clients and upper image realization | After P0 and G1 Z-C; BEFORE G1 Z-D/G2 close; P0; G1 Z-C final ownership handoff of Cached/Crossfade; G2 P3 already merged | 4–5 hours; one atomic image-family API change |
| P9 | Interpolation facts, Styleable identity and animation composition | After P0; BEFORE G1/G2 close; P0 only for source-local work; G3 animation extension contract. G3 owner patches animation/** | 3–4 hours |
| P10 | Residual value classification, grid placement and renderer overloads | AFTER G2 closes (and its R relocation), hence after G1 Z-D; P0; G2 R/Z; package-owned source changes independent of P1–P9/P11 | 3–4 hours |
| P11 | Compose traversal, update application and renderer construction | After P0; BEFORE G1/G2 close; P0 only for moving/encapsulating existing orchestration. G3/lead applies Document entry hook; G5 reserves updater family | 3–4 hours |
| P12 | cssstyle native crate, ABI and isolated contract tests | Scaffolding AFTER P0, BEFORE G1/G2 close; final extraction after cuts and G1/G2/G3 close; P0 for scaffolding; P1–P11, G1 Z-D, G2 Z, G3 close for actual extraction/isolation; R for final moved paths | 3–4 hours active work, split into preparation/finalization |
| R | Serialized relocation and boundary call-site reconciliation | AFTER implementation source packages, G1 Z-D, G2 close and G3 owner handoff; P1–P11; G1/G2 close; G3 API cut ready. Then P12 final extraction | 2–3 hours; mechanical integration |
| Z | Final gate and integrated parity | LAST, after R/P12 and G1/G2/G3 close; All G4 packages; G1 Z-D; G2 Z; G3 closure. G5/G6 caller handoffs and minimal renderer service contracts integrated | 2–3 hours if no new seam; survivors go to their assigned package |

**Can start now:** P0. **Can start after P0 without either G1 or G2 closing:** P3, P4, P6, P7, P9, P11, P12 preparation. P1/P2 additionally need G2 P1 to merge; P5 needs G2 P5; those are individual PR handoffs, not whole-gate waits. P8 additionally waits for G1 Z-C; it can run before G1 Z-D and G2 closing. P10 waits for G2 closing. R/P12-final/Z wait for G1 Z-D, G2 and G3 boundary completion. If a listed PR has merged by launch, start immediately from its integrated state.

The half-day estimates are active agent time including focused verification, not a promise of wall time while builds queue. Start large P4/P8 early; run independent source work while the global build lock queues. Do not serialize all refactoring behind relocation or crate extraction. Target: P0/contracts Tuesday, parallel cuts Wednesday–Thursday, G1/G2/G3 handoffs and R Friday, extraction/integration Saturday, final parity Sunday 2026-12-06. The lead can move dates earlier with capacity; do not weaken gates for the deadline.

## Exclusive ownership and shared integration

P0 creates/fixes the new interface and tooling files only. It hands existing consumer files to the package table; no package edits another package's files. Existing paths follow git moves by their recorded owner. The generated ~/briefs/g4-files/ownership.tsv is the expanded current-tree inventory; ~/briefs/g4-files/edge-owners.tsv records every one of the 498 measured edges. New files named below are reserved even before creation.

Interfaces and shared build/docs files have one writer, the lead/P0, followed by explicit transfer to R/Z. Consumers submit exact patch text/lines and signatures. The inherited COMMON SETUP's P0b rule is overridden: only the current interface owner commits those patches, in separate P0b commits with the requesting package recorded. Other agents continue independent files. There is no concurrent editing exception for a small initializer.

Foreign dom/html/svg/animation files belong to G3; other rendering/layout files belong to G5; graphics/paint backend files belong to G6; runtime/facade bootstrap belongs to G7 or the lead until then. Package authors supply exact call-site patches to those owners and list pending patches in handback. Readiness to merge requires the owned code to compile and preserve integrated parity via explicitly tracked upper compatibility, not an unlinked replacement implementation. R deletes all compatibility and must apply every handoff before isolation.

## Verification V (required for every package)

1. Record your own successful baseline build HEAD, core/wider scripts/g4-gate.sh --report-only output, exact source-attributed seam rows, and scripts/g4-style-includes.py --report-only for your lower files/public headers. P0 records the baseline instead. P12 reports contract/root/isolation status; upper-only packages report the separate compose audit.
2. Syntax-check changed TUs/headers, then build margen_render margen_reftest margen_features margen_snapshot margen_drive margen_smoke in your worktree. Build real integrated adapters as well as lower code.
3. Merge current origin/rust-workspace before final verification, resolve conflicts keeping both operations, and rebuild. Delete only your worktree's stale build/reftests/manifest.jsonl, then run check-quick.sh and check-full.sh detached: ratchet GREEN, zero lost golden tests, F01–F28 passing. Never edit golden lists/tolerances/harness to obtain parity.
4. Re-run core/wider G4 and per-TU includes after. Owned direct upper dependencies must be removed or explicitly tracked for R; no new unowned seam. Total seams can remain transitive until G3; document that exact chain. Moving a mixed helper upward may change attribution, so raw totals need the edge ledger, not an unsupported monotonic-count assertion.
5. Confirm G1 PAGE/includes and G2 css/resload counts do not regress on the same rebuilt tree. Run G3/G5/G6 report tooling if available when touching a shared contract; do not require unimplemented scripts. P10/R/P12/Z repeat lower-crate isolation after shared value/extraction changes. Serialize check-isolation invocations with the lead because its /tmp paths are global.
6. Include logs, exact counts/roots, parity results, P0b and foreign patch handoffs in the PR. **Wait for your own builds by polling; do not end your turn while a build or test you need is running.**

Strict G4 closure has no STOP boundary for DOM/resource/animation/page reentry and no implementation allowlist. Hypothetical after-cuts MB is diagnostic only. G4 Z requires G3 closing as well as G1/G2; source packages do not wait for whole G3.

## P0 — Interfaces, ownership manifests and gate tooling

**Own exclusively:**

- NEW style/StyleRenderInputs.h
- NEW style/StyleRenderFactsProvider.h
- NEW style/StyleActionClient.h (P0b P11b: renamed from StyleInvalidationClient.h)
- NEW style/StyleAnchorInputs.h
- NEW style/StyleTheme.h
- NEW style/StyleImageInputs.h
- NEW style/StyleUsedValueInputs.h
- NEW style/StyleAnimationInputs.h
- NEW compose/G4StyleServices.{h,cpp} (additive live adapter bootstrap and legacy theme forwarding)
- NEW scripts/g4-gate.sh
- NEW scripts/g4-style-includes.py
- NEW docs/cut/G4-cssstyle-sources.txt
- NEW docs/cut/G4-compose-sources.txt
- NEW docs/cut/G4-transitional-entries.tsv
- NEW docs/cut/G4-design.md
- NEW docs/cut/G4-packages.md
- NEW docs/cut/G4-ownership.tsv
- platform/graphics/RenderingResourceIdentifier.h (neutral marker type only; preserve public alias)
- NEW style/StyleResolutionResult.h
- NEW style/StyleResolutionSession.h

**Start:** NOW; no G1/G2 closing dependency. **Dependencies:** None; lead serializes build-file/registration edits with the other gates. **Size:** 3–4 hours.

1. Copy the approved design/package documents into docs/cut. Freeze D1–D8 contracts, including lower change/result records and the lower part of TreeResolutionState in StyleResolutionSession, copying actual scalar/enumeration signatures from their current callers. Include no Render, Layout namespace or runtime header in a lower contract; syntax-check each new public header standalone.
2. Add interfaces and plain inputs without rewriting existing algorithms. Add upper legacy forwarding adapters for staged consumers (in particular the theme), preserving existing behavior until P7 extracts it. Explicitly initialize the integrated adapters through the lead-applied bootstrap; a lower style session receives its inputs/provider explicitly. Reserve separate adapter TUs for P1–P11; avoid modifying their existing files. Define real detached-document absence semantics. Use explicit compose initialization, with the lead/G7 applying the single Engine bootstrap hook; do not rely on an unreferenced static initializer in a thin archive.
3. Implement design section 3 gate tooling. Core render/layout baseline must reproduce measurement.json before widening the final forbidden set. Inventory all current group_of() rendering/layout subgroups rather than omitting a new directory. Report the wider transitive runtime/compose gate separately and rebaseline it.
4. In RenderingResourceIdentifier.h rename the opaque generator marker to GraphicsResourceIdentifierType while preserving the public RenderingResourceIdentifier alias, atomic semantics and single shared generator. It is platform graphics identity, not a render class: all five matching metadata edges must disappear through this semantic data naming correction, with no whitelist. Also fix namespace-owner attribution generically in the gate: Style::LineWidth is not rendering/line/LineWidth. Prefer qualified owner/source provenance and Style-prefixed headers, not argument types or bare basenames; preserve old and corrected baselines and add meaningful classifier cases. The lead owns shared-tool changes.
5. Freeze exact lower and compose source manifests, final API-root correspondence, transitional entry owners and the generated ownership TSV. Confirm G3's document/style/animation extension signatures with the lead; consumers work through those contracts.
6. The lead applies additive Sources.txt/Headers.cmake/CMake and Cargo workspace changes in one serialized integration patch. This package supplies exact lines/blocks and header lists; it does not race G1 Z-D/G2 R in those files. Shared symbol/include/isolation tool fixes are also lead-applied, with G1/G2 regressions measured.
Done: all contracts compile, existing engine parity is unchanged, ownership has no duplicate file, core and wider baseline reports are archived, and every implementation package can consume a declared API.

**Verification:** V for P0: new-header syntax checks, six-target build, quick+full/F01–F28, before/after core 498-seam reproduction on the census tree and refreshed own-build baseline, include baseline, G1/G2 nonregression. Interfaces may leave G4 RED.

## P1 — Resolver, Adjuster and document-style facts

**Own exclusively:**

- style/StyleResolver.{h,cpp}
- style/StyleAdjuster.{h,cpp}
- style/StyleBuilder.{h,cpp}
- style/StyleBuilderCustom.h
- style/StyleBuilderState.{h,cpp}
- style/StyleBuilderStateInlines.h
- style/UserAgentStyle.{h,cpp}
- style/StyleResolveForDocument.{h,cpp}
- NEW compose/StyleResolverInputsAdapter.{h,cpp}

**Start:** After P0 and G2 P1 PR #18 merges; BEFORE G1/G2 close. **Dependencies:** P0; G2 P1 handoff of BuilderState.cpp initializer. No G1 Z-C/Z-D wait. **Size:** 3–4 hours.

1. Replace renderer reads in Resolver/Adjuster with D1 inputs while preserving every guard, parent-box style and quirks branch. Keep root/body/initial-containing-block propagation calculation in style and return changes.
2. Move renderer application and pagination column progression to the owned compose adapter, consumed by P11. Route theme operations through D5; keep compatibility only in upper forwarding definitions listed for R.
3. Remove direct NodeRenderStyle/RenderView/RenderBox/RenderScrollbar/RenderTheme headers where lower facts suffice. BuilderState consumes P2's neutral length context and provider. Use P0 contracts without changing P2's files.
4. Preserve font loading laziness and existing detached-document defaults. Done: no owned lower TU directly calls a renderer/layout/theme implementation; all original behavior branches have an input/action equivalent.

**Verification:** V plus root/body propagation, print/zoom/pagination, forms/theme, SVG adjustment and inherited/quirks style cases. P7 may merge later; the declared integrated theme adapter must preserve parity meanwhile.

## P2 — Length contexts and media/container/conditional query facts

**Own exclusively:**

- style/StyleResolutionContexts.{h,cpp}
- style/ContainerQueryEvaluator.{h,cpp}
- style/ContainerQueryFeatureEvaluation.cpp
- style/MediaQueryFeatureEvaluation.cpp
- style/IfConditionEvaluator.{h,cpp}
- style/values/primitives/StyleLengthResolution.{h,cpp}
- NEW rendering/style-inputs/StyleQueryFactsAdapter.{h,cpp}

**Start:** After P0 and G2 P1 PR #18 merges; BEFORE G1/G2 close. **Dependencies:** P0; G2 P1; G2 P2 already merged. No G1 Z-C/Z-D wait. **Size:** 3–4 hours.

1. Keep CSSResolutionContext's G2 interface stable. Remove RenderView members/accessors from its style implementers; use viewport facts and a neutral container/anchor provider. Keep owning element refs and live style/font access.
2. Convert FeatureEvaluationContext's renderer access to D1 ContainerQueryFacts. css/query/GenericMediaQueryEvaluator.h owns MQ::FeatureEvaluationContext today (GenericMediaQueryTypes.h only forward-declares it). G2 R/lead owns those headers: send the exact renderer-to-facts field patch there for a serialized P0 interface commit before adopting it; never race its relocation.
3. Compute size/media/scroll/compositor-dependent inputs in the new upper adapter. Distinguish Unknown, no renderer, no parent, ineligible containment and a real zero-sized box.
4. Update anchor calls to D4. Done: four viewport factors, CQ units, MQ/CQ/if() evaluations use no render/header types, and their dependency flags and lazy side effects match the old code.

**Verification:** V plus viewport variants/zoom, font and container units, unknown queries, logical axes, parent/containment eligibility, media features and conditional values. Report StyleResolutionContexts/feature source seam rows separately.

## P3 — Style scope, dependency invalidation and neutral actions

**Own exclusively:**

- style/StyleScope.{h,cpp}
- style/StyleDocumentScope.{h,cpp}
- style/ChildChangeInvalidation.{h,cpp}
- style/StyleRelations.{h,cpp}
- NEW compose/StyleScopeInvalidationAdapter.{h,cpp}

**Start:** After P0; BEFORE G1/G2 close. **Dependencies:** P0 only. G3 owns document/style storage and installs the extension. **Size:** 3–4 hours.

1. Replace renderView container/anchor/position-try registry walks with provider-supplied identity/fact lists. Fetch computed style through the G3 style extension, not renderer->style().
2. Scope computes invalidation sets; the upper adapter performs setNeedsLayout and render-view notifications through D3. Preserve invalidation order and exact affected subtrees/pseudos.
3. Separate viewport/anchor layout snapshots from stylesheet/rule-set lifetime. Keep schedule batching and callbacks unchanged.
Done: owned lower TUs contain no render traversal or renderer mutation; container/anchor/viewport dependency invalidation still takes effect in the integrated engine.

**Verification:** V plus dynamic class/child/stylesheet changes, viewport-unit animation invalidation, container query and anchor/position-try invalidation. Do not substitute global unconditional invalidation for the old dependency algorithm.

## P4 — Anchor semantic evaluation versus render geometry

**Own exclusively:**

- style/AnchorPositionEvaluator.{h,cpp}
- NEW rendering/anchors/G4AnchorGeometry.{h,cpp}
- NEW rendering/anchors/G4AnchorScrollSnapshots.{h,cpp}
- NEW compose/StyleAnchorSessionAdapter.{h,cpp}

**Start:** After P0; BEFORE G1/G2 close. **Dependencies:** P0 only; reserve new rendering/anchors with G5. P11 consumes the result. **Size:** 4–5 hours (largest algorithm package; prioritize early).

1. Extract AnchorScrollSnapshot/AnchorStickySnapshot/AnchorScrollAdjuster and Render*-typed maps from the mixed header/TU into the upper rendering files. Move existing algorithms, preserving numeric operations and weak-pointer lifetime.
2. Keep property legality, name/fallback semantics and style-time arithmetic below; evaluate/evaluateSize consume D4 facts. Extract containing-block/transform/clipping/scroll/sticky renderer walks and layout registry mutations above.
3. Bridge resolution stages through neutral session ids/element-pseudo identities. Maintain default/implicit/scoped anchors, chained/cyclic anchors, stage progress and successful position-option history. P11 owns interleave/resume calls.
4. Provide G5 the exact include/type/call replacements for layout consumers; G5/lead applies them in its files. Own no RenderBox/LayoutContext source.
Done: AnchorPositionEvaluator's public lower API has no Render* types, and every former render-typed entry has a named upper owner with live integration.

**Verification:** V plus anchor(), anchor-size(), chained/cyclic/missing anchors, position-try ordering, RTL/vertical writing, transformed containing blocks, scrolled/sticky anchors and visibility clipping. Compare stage transitions and before/after invalidation behavior; no feature stubs.

## P5 — Computed serialization and renderer-aware CSSOM used values

**Own exclusively:**

- style/StyleExtractor.{h,cpp}
- style/StyleExtractorCustom.h
- style/StyleExtractorGenerated.h
- style/StyleExtractorState.h
- NEW style/ComputedStyleSerializer.{h,cpp}
- NEW compose/StyleUsedValueExtractor.{h,cpp}
- NEW compose/StyleUsedValueExtractorCustom.h

**Start:** After P0 and G2 P5 PR #19 merges; BEFORE G1/G2 close. **Dependencies:** P0; G2 P5 serializer handoff. No G1 Z-C/Z-D wait. **Size:** 3–4 hours.

1. Split the mixed Extractor family along D7. Preserve its layout/update policy and every renderer-dependent custom extractor in compose; provide lower ComputedStyleSerializer for renderer-free computed properties.
2. The used-value input adapter supplies boxes, tracks, margins, SVG non-box geometry, transforms, reference boxes and animated snapshots. Do not replace used values with computed values.
3. Update generated extractor ownership/config through lead/R (the generator is shared); do not hand-edit a build-generated output. A tracked custom/generated template belongs here only if it exists in source.
4. Send DOM CSSOM caller changes to G3's owner. Keep temporary upper forwarding definitions until the caller handoff is integrated.
Done: computed serializer is a real cssstyle root with no layout, while integrated getComputedStyle keeps its property-specific used-value behavior.

**Verification:** V plus cssText/shorthands, percentage width and margins, margin-trim, grid used tracks/subgrid, matrix serialization, animated properties and SVG geometry. Report old/new root correspondence; root removal without the replacement callable is failure.

## P6 — Computed-style storage, pure used-value helpers and inline decorations

**Own exclusively:**

- style/computed/**
- style/StyleDifference.{h,cpp}
- style/StyleChange.{h,cpp}
- style/StyleChangedAnimatableProperties*
- style/InlineTextBoxStyle.{h,cpp}
- NEW rendering/line/G4InlineTextBoxStyle.{h,cpp}
- NEW rendering/style-inputs/StyleComputedValueAdapter.{h,cpp}

**Start:** After P0; BEFORE G1/G2 close. **Dependencies:** P0 only; P7 owns theme implementation and P10 owns value relocation. **Size:** 3–4 hours.

1. Make usedClear/usedFloat take the enum plus containing-block WritingMode, and move render overloads above style. Remove dead InlineTextBoxStyle inclusion from StyleDifference.
2. Move actual inline-run/renderer decoration calculations to rendering/line; retain only style-data arithmetic below. P0 supplies exact declarations to G5 consumers.
3. Replace RenderTheme calls in computed defaults, outline/accent/focus and custom getters with D5 theme values. Keep comparison/difference flags and copy-on-write data identity.
4. Identify rendering/style value dependencies with P10/G2 R; do not relocate their files here. Avoid edits to shared css generator scripts; send exact generation inputs to R/lead.
Done: constructed/copied/compared/dropped computed styles and their public inline headers have no render/layout dependency.

**Verification:** V plus float/clear writing modes, focus outline metrics, decoration geometry, computed equality/diff/repaint decisions, clone/drop of styles containing grid/counters/images, and no new G2 model edges.

## P7 — Renderer-free platform style theme

**Own exclusively:**

- rendering/RenderTheme.{h,cpp}
- rendering/adwaita/RenderThemeAdwaita.{h,cpp}
- rendering/PlatformRenderTheme.h
- style/values/color/StyleColor.cpp
- style/values/color/StyleKeywordColor.cpp
- NEW style/theme/StyleThemeBackend.{h,cpp}
- NEW style/theme/StyleThemeAdwaita.{h,cpp}

**Start:** After P0; BEFORE G1/G2 close. **Dependencies:** P0 only; lead reserves active RenderTheme files from G5/G6. **Size:** 3–4 hours.

1. Extract style-only system colors, metrics, UA CSS, appearance/control style adjustments and their shared caches into renderer-free lower implementations behind D5. Keep active platform conditionals and invalidation semantics.
2. RenderTheme/Adwaita forwards those operations downward; renderer painting and render-derived paint facts remain above style. Preserve one cache/source of truth.
3. P1/P6 own their consumers. Supply a real isolated theme default, independent of Page/RenderTheme registration; never use generic color/metric approximations.
4. Ask G6/lead to apply any backend call-site changes outside the reserved files.
Done: cssstyle style defaults and controls have platform-identical behavior and no RenderTheme symbol/header; active renderer theme remains functional.

**Verification:** V plus light/dark/system/visited/selection/accent colors, all active form controls, UA CSS, focus ring widths and platform color invalidation. Link an isolated style-theme root so the test cannot pass by omitting theme work.

## P8 — Image descriptors, clients and upper image realization

**Own exclusively:**

- style/values/images/kinds/**
- style/StyleImageCreation.{h,cpp}
- style/StylePendingResources.{h,cpp}
- NEW rendering/style-images/G4StyleImageClient.{h,cpp}
- NEW compose/StyleImageRenderer.{h,cpp}
- NEW compose/StyleImageEffects.{h,cpp}

**Start:** After P0 and G1 Z-C; BEFORE G1 Z-D/G2 close. **Dependencies:** P0; G1 Z-C final ownership handoff of Cached/Crossfade; G2 P3 already merged. **Size:** 4–5 hours; one atomic image-family API change.

1. Rebase onto G1 Z-C's final image virtuals and G2 resource slots. Convert the complete Image virtual family atomically to neutral descriptor/resource/client facts; remove RenderObject inclusion and inline renderer ownership.
2. Retain equality, computed value serialization, loading/selection and intrinsic metadata below. Move renderer client notifications, used sizing, SVG mask/resource lookup, paint/filter realization and render caches to the upper files.
3. Use a neutral client identity and out-of-line/virtual lifetime for opaque cache attachments. Preserve multi-image delegation and resource handle revalidation. G6 owns CSSFilterRenderer/GraphicsContext/Skia/ImageBuffer internals; send patches there rather than editing them.
4. Render callers use StyleImageRenderer. G5/G6/lead apply their call-site substitutions outside your files. Track every temporary renderer-typed virtual/forwarder for removal before isolation.
Done: an image-bearing computed style can be built, inspected and dropped in cssstyle without any renderer/paint backend; integrated images match existing pixels and notifications.

**Verification:** V plus background/border/mask/cursor, image-set, cross-fade, gradients, filters, SVG-as-image/masks, invalid/failed resources and repeated load/revalidation. Verify first-line/color/scale/context values and exact client add/remove lifetime.

## P9 — Interpolation facts, Styleable identity and animation composition

**Own exclusively:**

- style/StyleInterpolation*
- style/Styleable.{h,cpp}
- style/StyleableInlines.h
- style/values/transforms/StyleTransform.{h,cpp}
- style/values/transforms/StyleTransformList.{h,cpp}
- NEW compose/StyleableRenderAdapter.{h,cpp}
- NEW compose/StyleAnimationCoordinator.{h,cpp}

**Start:** After P0; BEFORE G1/G2 close. **Dependencies:** P0 only for source-local work; G3 animation extension contract. G3 owner patches animation/**. **Size:** 3–4 hours.

1. Replace Interpolation::Client::renderer with D8 reference-box/current-style inputs. Preserve transform prefix, noninvertible matrix and discrete fallback paths, additive/accumulative iteration and zoom.
2. Separate stable Styleable/WeakStyleable identity from fromRenderer/renderer mapping, view-transition capture and render notifications. Move the latter into owned compose helpers with new upper owners.
3. Move animation scheduling/list management/interleaving operations into the coordinator; style consumes sampled computed-style values through G3's animation extension. G3 owns animation/** and DOM storage and applies the supplied caller changes.
4. Keep style arithmetic/types below; no concrete timeline/effect construction in cssstyle.
Done: pure interpolation and identity are callable without render/animation runtime, and integrated host-clock animation retains its lists/events and renderer effects.

**Verification:** V plus transition start/finish/cancel, before/after/starting style, pseudo animations, box-dependent transform blending, scroll/view timelines, opacity/compositor decisions and view-transition capture; no frozen animation fallback.

## P10 — Residual value classification, grid placement and renderer overloads

**Own exclusively:**

- style/values/grid/StyleGridPositionsResolver.{h,cpp}
- style/values/viewport/StyleZoomPrimitives*
- style/StyleTransformResolver.{h,cpp}
- style/values/primitives/StylePrimitiveNumericTypes+Evaluation.h
- NEW rendering/grid/G4GridPositionsResolver.{h,cpp}
- NEW rendering/style-inputs/StyleRenderValueOverloads.{h,cpp}
- style/values/grid/StyleGridTemplateAreas.{h,cpp}
- style/values/shapes/StylePathOperationWrappers.{h,cpp}
- style/values/masking/StyleClipPath.{h,cpp}
- style/values/motion/StyleOffsetPath.{h,cpp}

**Start:** AFTER G2 closes (and its R relocation), hence after G1 Z-D. **Dependencies:** P0; G2 R/Z; package-owned source changes independent of P1–P9/P11. **Size:** 3–4 hours.

1. Consume G2 R's real data moves. Audit every remaining rendering/style value dependency; identify any additional pure data move for R rather than duplicating G2-owned relocation.
2. Move RenderGrid/subgrid ancestry placement logic to rendering/grid. Keep grid value parsing/storage/serialization below, without changing line/span algorithms.
3. Make local SVG clip/motion-path references resolve through G3's neutral SVG/resource extension; keep URL/fragment/scoping and path data below, concrete SVG/render resource realization above. Preserve remote-reference behavior and missing-target invalidation.
4. Split zoom and transform helpers: plain style/zoom/reference-rectangle math below, renderer overloads above. Remove stale Render headers in numeric evaluation.
5. Lead/R updates any remaining pure data path/generator mapping and G5 consumer calls.
Done: shared values retain identity and byte/serialization behavior, and no value/helper TU in cssstyle requires a renderer.

**Verification:** V plus subgrid/named areas/implicit lines, counters, grid value equality/serialization, zoom rounding and transform reference boxes. Re-run G2 cssparse/resload isolation and gates after touching shared model helpers.

## P11 — Compose traversal, update application and renderer construction

**Own exclusively:**

- style/StyleTreeResolver.{h,cpp}
- style/StyleTreeResolverInlines.h
- style/StyleUpdate.{h,cpp}
- style/TreeResolutionState.h
- rendering/updating/RenderTreeUpdater*
- NEW compose/StylePipeline.{h,cpp}
- NEW compose/StylePipelineUpdate.{h,cpp}

**Start:** After P0; BEFORE G1/G2 close. **Dependencies:** P0 only for moving/encapsulating existing orchestration. G3/lead applies Document entry hook; G5 reserves updater family. **Size:** 3–4 hours.

1. Move TreeResolver, Update and the RenderTreeUpdater family (including GeneratedContent/ViewTransition helpers) into compose with explicit upper ownership/names. Leave RenderTreeBuilder and RenderTreePosition in rendering under G5.
2. Keep a lower, render-free update record contract from P0. Compose owns rebuild roots, renderer application, animation application, position-try loops, deferred descendants and callback suspension.
3. Adapt providers/actions after each layout generation. Preserve existing orchestration as the integrated implementation while P1–P9 merge; do not replace it with a new algorithm.
4. G3/lead owns Document.cpp/NodeRenderStyle invocation changes, G7 owns Engine bootstrap. Supply exact patches and the call order. P11 may build with tracked upper compatibility forwards until R.
Done: no lower resolver/Scope calls TreeResolver/updater; compose calls style then renderer services downward and preserves interleaving and reconstruction behavior.

**Verification:** V plus display:none/contents, generated content, first-letter/line, marker/backdrop/pseudo reconstruction, SVG renderer updates, anchor/CQ interleaving/resumption, mutation and callback order. Include gate distinguishes compose positives from cssstyle negatives.

## P12 — cssstyle native crate, ABI and isolated contract tests

**Own exclusively:**

- NEW crates/cssstyle/**
- NEW scripts/native/cssstyle.flags
- NEW scripts/native/cssstyle-sources.txt
- NEW examples/resolve-css/**
- NEW docs/cut/G4-isolation-evidence.md

**Start:** Scaffolding AFTER P0, BEFORE G1/G2 close; final extraction after cuts and G1/G2/G3 close. **Dependencies:** P0 for scaffolding; P1–P11, G1 Z-D, G2 Z, G3 close for actual extraction/isolation; R for final moved paths. **Size:** 3–4 hours active work, split into preparation/finalization.

1. Prepare crate Cargo/build/shim/Rust handle APIs and exact native source inventory using the approved manifests. Lead owns workspace/Cargo.lock and shared build-helper edits. Build meaningful compileable contract scaffolding against current declared lower crate APIs; do not vendor the 22 MB coupled engine to make scaffolding link.
2. Native/Rust boundary uses plain copied data/opaque handles; inputs are document/model and explicit facts/theme/provider, results are computed style/change records. Release all owned handles through exported drop functions.
3. After prerequisites and R, derive native vendoring with extract-native.py's real flags. Populate MANIFEST.tsv/UPSTREAM.md/forwarding.tsv; use declared lower crate metadata and avoid duplicate copies of cssparse/resload/DOM support objects.
4. Run isolated resolve/serialize/drop and multi-document lifetime tests plus query/anchor facts contract tests. Integrate the resolve-css example without Page or renderer. Validate the actual shim roots are in the linked cssstyle test.
Done: cssstyle builds/tests from its vendored closure and declared lower crates with no webkit tree, render crate, engine build or paint backend.

**Verification:** V on engine/shim integration; fail-closed check-isolation cssstyle with actual dependencies and linked-root evidence. Record native archive/linked binary bytes, classes and dynamic libraries, and duplicate-symbol/provenance checks. This package is not complete at scaffolding.

## R — Serialized relocation and boundary call-site reconciliation

**Own exclusively:**

- Transferred P0 source manifests and transitional-entry ledger
- Shared Sources.txt/Headers.cmake/CMakeLists mappings (lead serializes all changes)
- Shared docs/layers.txt and native generation/extraction mappings (lead)
- Residual pure-data files enumerated by P10 after G2 R (explicit handoff before editing)

**Start:** AFTER implementation source packages, G1 Z-D, G2 close and G3 owner handoff. **Dependencies:** P1–P11; G1/G2 close; G3 API cut ready. Then P12 final extraction. **Size:** 2–3 hours; mechanical integration.

1. Reconcile all owner-supplied foreign call-site patches with G3/G5/G6/G7; those owners commit their files or explicitly transfer them, never two owners at once.
2. Relocate upper source/header families into compose/render directories with unchanged behavior; update Sources/Headers/configure/generator mappings. Remove every transitional declaration/definition through a recorded handoff to its package owner. Eliminate lower headers exposing renderer types.
3. Move only residual pure values not already moved by G2 R. Reconfigure to remove stale unified bundles and forwarding headers. Preserve lower declarations for style/model operations; upper functions get upper owners/names.
4. Publish final exact TU/public-header manifests. Done: no transitional entry, duplicated ownership, obsolete path, stale generated dependency or missing live adapter remains.

**Verification:** V after fresh configuration, G1/G2/G3 nonregression, core+wider G4 seam/include reports and source-manifest completeness. Do not delete root patterns instead of supplying lower replacement roots.

## Z — Final gate and integrated parity

**Own exclusively:**

- Transferred G4 gate/document evidence from P0
- docs/CUT-PLAN.md G4 result row (lead serializes)
- docs/PHASE1-PROGRESS.md G4 entry (lead serializes)
- scripts/check-quick.sh G4 enforcement hook (lead serializes)

**Start:** LAST, after R/P12 and G1/G2/G3 close. **Dependencies:** All G4 packages; G1 Z-D; G2 Z; G3 closure. G5/G6 caller handoffs and minimal renderer service contracts integrated. **Size:** 2–3 hours if no new seam; survivors go to their assigned package.

1. Merge current origin/rust-workspace, configure/build fresh, run the final core and expanded G4 gates and root-coverage audit. Analyze every remaining edge with --why and send it to its owner; no exceptions/STOP set.
2. Require zero transitive includes from all manifest TUs and public headers, zero missing roots/deps, actual cssstyle isolation OK with no upper symbols/Cargo deps and clean declared system libraries.
3. Run quick/full, F01–F28, unchanged-or-grown golden lists, integrated compose fixture and the renderer-free resolve-css example; check G1/G2/G3 remain green.
4. Record original 22.49 MB/498 and both include baselines alongside rebuilt before/after and isolated sizes. Wire the strict G4 gate into quick after it passes.
Done only when every pass criterion in design section 3 is met and every package/cross-gate patch is integrated.

**Verification:** All V checks plus strict scripts/g4-gate.sh (not report-only), real cssstyle isolation and final parity. Never claim completion from after-cuts closure or a renderer-free test that did not link the style shim.

## Cross-gate collision risks

| Files/area | Other owner/risk | Schedule and single-writer rule |
|---|---|---|
| dom/Document.{h,cpp}, Element/Node/PseudoElement, NodeRenderStyle.h, DocumentInlines.h, DOM CSSOM | G3's style/render handles, style lifetime and runtime entry hooks | G3 owns every edit. G4 P1/P3/P5/P9/P11 send exact neutral provider/storage/compose invocation patches; G4 never bulk-edits dom/. Z waits for actual merged hooks |
| style/Styleable.*, StyleableInlines.h; animation/** | G3 animation/style extension cut | Reserve the style-side files to G4 P9; G3 owns animation/** and DOM. Share the stable identity/extension contract in P0; no competing Styleable refactor |
| style/StyleResolutionContexts.*, StyleLengthResolution.*, StyleBuilderState.cpp | G2 P1 PR #18 and its initializer; G2 R subsequent moves | P1/P2 wait for G2 P1 merge, then exact handoff. G2 R owns moves and replays them around active G4 edits; retain both interfaces |
| style/StyleExtractor*, serializer generation, CSSOM callers | G2 P5 PR #19; G3 CSSOM; G2 R classification | P5 starts after PR #19, G3 applies CSSOM callers; lead/R serializes generator/move changes |
| style/values/images/kinds/StyleCachedImage.cpp, StyleCrossfadeImage.cpp and Image virtuals | G1 Z-C; G2 P3; G5/G6 image client and paint consumers | Z-C merges last changes first (G2 P3 already merged), then G4 P8 owns all style image family. G5/G6 own their callers and G6 backends |
| rendering/RenderTheme.*, rendering/adwaita/RenderThemeAdwaita.*, PlatformRenderTheme.h | G5 render files and G6 paint split | Reserve exact files to G4 P7 until its style extraction merges; G6 applies backend changes afterwards/on that base |
| rendering/updating/RenderTreeUpdater*, style/StyleTreeResolver*, StyleUpdate*, TreeResolutionState | G5 tree construction; G3 Document update code; G7 compose | G4 P11 owns updater family; G5 owns RenderTreeBuilder*/RenderTreePosition*. G3 owns Document hook; G7 owns compose bootstrap. Record every source move in manifests |
| style/computed/**, InlineTextBoxStyle.*, StyleDifference/Change/ChangedAnimatableProperties | G5 render-style helpers, G6 decoration/paint calls | Reserve to G4 P6; consumers receive changed signatures. New rendering/line/G4InlineTextBoxStyle.* belongs P6; existing layout/line code stays G5 |
| style/AnchorPositionEvaluator.*, new rendering/anchors/G4* | G5 layout/anchor positioning, RenderBox/RenderLayer, LocalFrameViewLayoutContext | G4 P4 owns mixed extraction and new adapter TUs; G5 owns existing render/layout consumers. Exchange declarations before editing |
| ContainerQueryFeatureEvaluation/MediaQueryFeatureEvaluation and query contexts | G2 P2/R; G5 renderer geometry | G4 P2 owns style files after existing G2 merges; G2/lead owns still-css/ context definitions until relocation; G5 owns geometry producers |
| rendering/style/GridSpan, GridArea, CounterDirectives, Border/Outline and RenderStyleConstants; style values/grid, viewport zoom | G2 R, G5 grid/layout; potentially G6 border painting | G2 R owns common values first, P10 after G2 close owns residual helper split; G5/G6 keep their algorithm callers |
| platform/graphics/RenderingResourceIdentifier.h | G6 graphics identity; G4 regex currently also catches its neutral marker | G4 P0 owns the one-header marker rename, retaining the alias and shared atomic generator; G6 consumes it without a parallel edit |
| platform/graphics/{Image,ImageBuffer,GraphicsContext,Font*}, CSSFilterRenderer, SVGImageCache | G1 Z-C image factory; G2 resload; G6 paint | G4 edits none; P8 supplies descriptor/context changes to owners. P12 vendors only declared lower metadata/font/image support |
| page/LocalFrameServices, FrameViewServices, DocumentServicesProvider, PageRuntimeServicesProvider, Page/LocalFrame*, page/svgimage | G1 Z-C/Z-D then G7 | G4 adds no edits. Existing runtime service operations are supplied by their owner; use explicit style/provider contracts, never frame downcasts |
| Source/Margen/Engine.cpp; Sources.txt, Headers.cmake, CMake, Cargo workspace/lock; docs/layers; native generators; check-quick | All gates/G7 | Lead is sole writer; accumulate exact additive patches, apply one serialized commit, transfer final path sync to R and enforcement to Z |
| crates/domtree, cssparse, resload, rendertree, boxlayout, paintlist, pixpaint | G2/G3/G5/G6 crate extraction, duplicate native symbols | P12 consumes published links metadata; no editing sibling crates without explicit ownership handoff |

## Lead decisions

Accept/reject design L1–L6: separate stylecompose name/G7 ownership, above file reservations, G3 closing dependency, G2-first data relocation, and zero-edge/zero-header acceptance with measured size (no invented MB ceiling). L6 additionally reserves P0's neutral graphics identity marker and the G2 resource-cache activity cut/producer hook. Recommended answers are yes to all. These decisions affect scheduling and final names; P0 and unrelated source inspection can begin while the lead reconciles the cross-gate schedule.

LEAD DECISIONS ON THE G4 DESIGN (2026-12-01; binding; no reply needed): all recommendations in g4-design.md are approved.
- The compose directory and crate are named stylecompose. This also answers G3's O5.
- The file reservations are approved as listed.
- G4's final closure depends on G3 closing.
- G2's relocation (G2 R) goes first; G4 relocates after it.
- Pass criterion: zero forbidden edges, with the measured size recorded against the bound.
- The graphics-marker and cache-activity ownership handoffs go as recommended.

SHARED BUILD FILES (lead standing rule, 2026-12-01): make the Sources.txt, Headers.cmake and CMake insertions your package needs yourself. Additions only, in alphabetical position inside the right blocks, never the Sources.txt end block, no edits to others' lines. Use one separate "P0b: <pkg> wiring" commit and list it in the PR. Never wait for the lead to apply them.

## Records from G3 Z (2026-12-08)

G3's closing step moved or added the following style-side pieces. None changes a G4 gate rule; each is listed so that G4 R and P12 account for it.

1. **New TU `style/StyleDOMServices+ComputedStyle.cpp`** (Sources.txt, `@no-unify`; like `style/StyleDOMServices.cpp` it is not in `G4-cssstyle-sources.txt`: the DOM-layer implementations belong to the compose side, G3 design section 3). It implements the `DOMStyleLayer` operations `computedPropertyValue`, `computedPropertyValueSerialization`, `computedPropertyDeprecatedCSSOMValue`, `computedCustomPropertyValue*`, `computedCopyProperties`, `computedCustomPropertyCount`, `computedCustomPropertyKeyAt` and `computedCustomPropertyEntries`: the `Style::Extractor` reads that `dom/cssom/CSSComputedStyleDeclaration.cpp` and `dom/cssom/typedom/ComputedStylePropertyMapReadOnly.cpp` made, moved unchanged (`T-P5-extractor` consumers: both classes now call the `DOMStyleLayer`, so P5's adapter replaces the bodies in this one file). `StyleDOMServices.cpp` also gained `parseIntersectionObserverMargin` (the body of the former `IntersectionObserver.cpp` `parseMargin`), `systemColorFromKeyword` (`Style::colorFromKeyword`) and a cached default `FontCascade`.
2. **Moved into `style/`, so into the cssstyle manifest** (both have no caller in dom, html, xml or svg): `style/DOMCSSRegisterCustomProperty.{h,cpp}` and `style/query/MediaQueryList.{h,cpp,idl}` (from `dom/cssom/`). They are listed in `G4-cssstyle-sources.txt`; the IDL moved with the header in `CMakeLists.txt`.
3. **`dom/editing/EditingStyle.{h,cpp}` moved to `rendering/editing/`** (not in a manifest, like the other ED files). Its style half (`Style::Extractor` reads, `Style::Resolver::styleRulesForElement`, `Style::fontSizeForKeyword`, the `appleColorFilter` read of the renderer's style) stays as it was; when G4 R decides how editing reads computed style, it changes this one TU. G3 Z37 closes with this move: no dom or html file includes `EditingStyle.h` any more (the dead include of `dom/editing/markup.cpp` is gone).
4. **`style/values/**` headers that still include upper-layer headers**. They are the "gateways" of the G3 include gate: the domtree and markdom files that reached them are cut by other means (see `G3-design.md`, "Z: results"), so the G3 gate counts 0, but the headers themselves are G4's: `StyleSingleAnimationRange.h` -> `animation/TimelineRangeValue.h`; `StyleScrollFunction.h` -> `animation/ScrollAxis.h`; `StyleViewTimelineInsetItem.h` -> `animation/WebAnimationTypes.h`; `StylePathOperationWrappers.h` -> `rendering/PathOperation.h`; `StyleSingleTransitionProperty.h` -> `animation/WebAnimationUtilities.h`; `StyleSingleAnimationName.h` -> `style/ScopedName.h`; `StyleImage.h` -> `rendering/RenderObject.h`; `StyleKeyword+Mappings.h` -> `AnchorPositionEvaluator.h`, `StyleBuilderState.h`, `animation/ScrollAxis.h` (and through it `StyleKeyword+Logging.h`, `+Serialization.h`, `+CSSValueConversion.h`, `+CSSValueCreation.h`); `StylePrimitiveNumericTypes+CSSValueConversion.h` -> `style/StyleBuilderChecking.h`. P1 and P10 are the packages that own these headers (the lower successors of the values they declare); `g4-gate.sh` includes report them.
5. `CSSOM` computed-style classes stay in `dom/cssom/` (domtree) per G2 design; only their `Style::Extractor` calls are behind the layer. `css/ShorthandSerializer.h` forward-declares `Style::SingleAnimationRangeType` instead of including `StyleSingleAnimationRange.h` (so every includer of the serializer no longer reaches `animation/TimelineRangeValue.h`).

