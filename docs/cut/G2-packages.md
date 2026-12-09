# G2 implementation packages

G2 makes the css model (stylesheet, rule, selector and value parsing) a standalone component. It must not reach `Document`/`Node`, the loader, `Page`, render or style resolution, and it grows the `cssparse` crate (`docs/cut/G2-design.md`). The integrated renderer stays the parity oracle. Each numbered section is a brief that can be handed to its package agent together with this introduction.

Read `CLAUDE.md` and `docs/CUT-PLAN.md` (including its Scope rule), `docs/cut/G2-design.md` sections 0–5 and its "P0 deviations", and `docs/cut/G1-design.md` D8–D11 (the interface rules G2 follows). Preserve call order, guards, default arguments, lazy evaluation and object lifetimes. Old entry points coexist with the new interfaces only where G2-design D9 names them. Closing step Z removes them.

**Start column:** *now* means the package can start without touching any file changed by the open G1 packages (P3 `g1-p3`, P5 `g1-p5`) or owned by G1's Z3–Z10. This was checked against both branches' changed-file lists (merge-base and head diffs; `~/briefs/g2-files/g1-p{3,5}.files`). The only shared file is `Sources.txt`: P5 appends two lines at its end, and G2 adds lines only inside the css, style and loader/cache blocks. *after X* means the package must wait for that merge.

| Package | Content | Start | Depends on |
|---|---|---|---|
| P0 | interfaces, their implementations, gate scripts, manifest | now | — |
| P1 | resolution context: `CSSToLengthConversionData`, calc, length resolution | after G2 P0 | P0 |
| P2 | media/container query syntax vs evaluation | after G2 P0 | P0 (P1's data class is used through P0's API) |
| P3 | image and font value resources | after G2 P0; see O4 for Z6 | P0 |
| P4 | stylesheet contents and `@import` | after G2 P0 | P0 |
| P5 | parser entry points, value conversions, colors, serializer | after G2 P0 | P0 |
| P6 | per-thread singletons and names decoupling | after G2 P0 | P0 |
| R | relocation of headers and classification into layer directories | after G1 P5, Z8, Z9 | P1–P6 |
| Z | G1-P3 call sites, transitional removal, crate growth, gate | after G1 P3, Z10, R | everything |

P1–P6 own disjoint files (lists below, checked for duplicates). They are independent of each other except through P0's interfaces. Files named here are relative to `webkit/Source/WebCore/`.

**Shared-file rule (as in G1):** interface headers, their adapters and implementations, `Sources.txt`, `Headers.cmake`, CMake files, gate scripts and `docs/layers.txt` belong to the lead/P0. If a package needs a missing operation, it adds it in a separate `P0b: <what>` commit that touches only the interface header and its implementations. New TUs are requested from the lead with their `Sources.txt` block. Never downcast to `LocalFrameView`, never route through `DocumentHost::localFrame()`, and never add a page-runtime include to a lower file.

**Measurement for every package:** `scripts/g2-gate.sh --report-only` (after P0 lands) before and after, with the seam count and target classes for the package's sources. Also the include report of `scripts/g2-model-includes.py` for the package's manifest files. Both numbers must go down and never up. Build the changed TUs, then the six Margen targets, then `check-quick.sh` (ratchet GREEN, F01–F28 passing). Golden lists stay unchanged. P1, P3 and Z also run the full tier.

## P0 — Interfaces, implementations and gate tooling

**Own:** new `css/CSSResolutionContext.h`, `css/CSSResourceSlot.h`, `css/StyleSheetContentsClient.h`; new `style/StyleResolutionContexts.{h,cpp}`; `style/StyleBuilderState.{h,cpp}` (only the context adapter: `BuilderState` owns a `Style::BuilderResolutionContext` member); new `loader/cache/CachedResourceSlot.{h,cpp}`; `css/CSSStyleSheet.{h,cpp}` (implements `StyleSheetContentsClient`); `Headers.cmake`; `Sources.txt` (new entries in the css, style and loader/cache blocks only, never the end block that P5 changes); `scripts/symbol-closure.py` (additive `--forbid-dirs`); new `scripts/g2-gate.sh`, `scripts/g2-model-includes.py`; new `docs/cut/G2-cssmodel-sources.txt`, `docs/cut/G2-design.md` (from the design text, plus "P0 deviations").

**Implement:** the three interface headers exactly as sketched in G2-design 4.1. Copy each calc operation's signature from `css/calc/CSSCalcTree+Evaluation.cpp` and `+Simplification.cpp`, and each import/fetch operation from what `StyleSheetContents.cpp` and `StyleRuleImport.cpp` use of `CachedCSSStyleSheet` today.

- `Style::ResolutionContext` (base of every implementer, style layer) plus `BuilderResolutionContext`, `ElementResolutionContext` (ref-counted; holds `RefPtr<const Element>` and the three styles, as `tryCreateForNonStyleBuildingResolution` does) and `StyleResolutionContext` (style, root, parent and `RenderView`). Each operation's body is the code that `CSSToLengthConversionData`, `Style::computeNonCalcLengthDouble`/`computeUnzoomedNonCalcLengthDouble` and the calc functions run today. Move the code; do not rewrite it. A context without a builder state returns the old "no `styleBuilderState()`" result for each calc operation.
- `CachedResourceSlot<T>` (`T` = `CachedImage`, `CachedFont`, `CachedCSSStyleSheet`) holds the unchanged `CachedResourceHandle<T>`. Also add `CSSImportFetch`'s implementation, with a `CachedStyleSheetClient` adapter that calls `CSSImportFetchClient::importedSheetAvailable`, and the helpers `cachedImage(const CSSResourceSlot&)` and `cachedFont(...)`. `requestImport` builds the request exactly as `StyleRuleImport::requestStyleSheet` does today: options, user-sheet option block, `loadedFromOpaqueSource`, initiator type `css`, `requestCSSStyleSheet`/`requestUserCSSStyleSheet` through the document's `ResourceRequester`.
- `CSSStyleSheet` implements `StyleSheetContentsClient` by forwarding to `ownerNode()`/its document: `encodingParseURL`, `securityOrigin().canRequest(url, OriginAccessPatternsForWebProcess::singleton())`, `addConsoleMessage(MessageSource::Security, MessageLevel::Error, <same text>)`, `sheetLoaded`, `notifyLoadedSheetAndAllCriticalSubresources`, `startLoadingDynamicSheet`.
- Gate: `--forbid-dirs` in `symbol-closure.py`, ported from `~/briefs/g2-files/g2measure.py`, with `g1-gate.sh` output unchanged. `g2-gate.sh [--report-only]` with the root set and G2-F of design section 0 (the style regex is `~/briefs/g2-files/style-rx.txt`; add the three serializer roots and record the new baseline). `g2-model-includes.py [--report-only] [FILE...]` runs the per-TU scan of `extract-native.py` with cssparse's flags over the manifest, or over the given manifest files, and prints violations per file. The manifest starts from `~/briefs/g2-files/cssmodel-manifest-draft.txt`; review the classification of each file named there.

Old call sites stay as they are. P0 only adds code: no `CSSToLengthConversionData`, `StyleRuleImport` or value rewrite. Packages consume the new API.

**Verify:** syntax-check every new header on its own and every changed `.cpp`, build the six targets, quick tier. Record the `g2-gate.sh --report-only` baseline (expected: about 160 seams on the D set, plus whatever the serializer roots add; plain closure 22.5 MB) and the include baseline in "P0 deviations". `g1-gate.sh --report-only` css counts unchanged.

**Do not touch:** `css/ResourceRequester.h` (P5/Z4/Z8), `CachedResourceLoader.h`, `Document.cpp`, `DocumentHost.h`, `DocumentServicesProvider.*`, `LocalFrameServices.*`, html/rendering/layout, the `Sources.txt` end block, golden lists.

## P1 — Resolution context: conversion data, calc, length resolution

**Own:** `css/CSSToLengthConversionData.{h,cpp}`, `css/calc/**`, `css/CSSPrimitiveValue.{h,cpp}`, `css/values/primitives/**` except `CSSURL.*` and `CSSURLModifiers.*`, `style/calc/**`, `style/values/primitives/StyleLengthResolution.{h,cpp}`, the construction sites `style/values/text/StyleLetterSpacing.cpp`, `StyleWordSpacing.cpp`, `animation/WebAnimation.cpp`, `animation/ViewTimeline.cpp`, `svg/SVGLengthContext.cpp`, `css/parser/SizesAttributeParser.cpp`. Other construction sites found by compiling belong to the package that owns the file. Send them the exact replacement, or ask the lead if the file is unowned.

**Implement:** `CSSToLengthConversionData` keeps `m_zoom`, `m_propertyToCompute`, `m_rangeZoomOption`, `CheckedPtr<const CSSResolutionContext> m_context` and `RefPtr<const RefCountedCSSResolutionContext> m_owner`. Delete the `ComputedStyle*`, `RenderView*`, `RefPtr<const Element>` and `BuilderState` members, and the `Element.h` include. Its constructors take a context. The two style-building constructors and `tryCreateForNonStyleBuildingResolution` become style-side factories in `StyleResolutionContexts.h`. `zoom()` returns `m_zoom` or, when unset, `m_context->usedZoom()`, with today's no-style fallback. The viewport factors call `m_context->viewportFactor(kind)`. Calc evaluation and simplification call the context instead of `styleBuilderState()`. `CSSPrimitiveValue::computeLength` and calc canonicalization call `resolveNonCalcLength`/`resolveUnzoomedNonCalcLength`. Style code that needs the styles or the renderer downcasts the context to `Style::ResolutionContext`.

```cpp
// Before
if (!options.conversionData || !options.conversionData->styleBuilderState())
    return std::nullopt;
return protect(options.conversionData->styleBuilderState())->siblingCount();
// After
if (!options.conversionData || !options.conversionData->context())
    return std::nullopt;
return options.conversionData->context()->siblingCount();   // non-builder contexts return nullopt, as before

// Before (StyleLetterSpacing.cpp)
return CSSToLengthConversionData { state.style(), state.rootElementStyle(), state.parentStyle(), renderView, ... };
// After
return Style::conversionDataForLetterSpacing(state);   // factory in StyleResolutionContexts.h, same inputs
```

**Verify:** the seams `~CSSToLengthConversionData → Node::removedLastRef`, `*ViewportFactor → RenderView/BuilderState`, `CSSCalc::* → BuilderState/AnchorPositionEvaluator`, `Style::computeNonCalcLengthDouble → ComputedStyle/RenderView` are gone from `g2-gate.sh --report-only`. `css/CSSToLengthConversionData.h` includes no dom header. Run the full tier: lengths, viewport units (`css/css-values`), container units, anchor positioning, `sibling-index()`, `random()` and font-relative units must match the golden.

**Do not touch:** P0's interface and implementation files (request P0b), `css/query/**` (P2), image/font values (P3), parser files (P5).

## P2 — Media and container queries: syntax vs evaluation

**Own:** `css/query/**`, `css/MediaQueryMatcher.{h,cpp}`, `css/MediaQueryParserContext.{h,cpp}`, `style/ContainerQueryEvaluator.{h,cpp}`; new `style/MediaQueryFeatureEvaluation.cpp` and `style/ContainerQueryFeatureEvaluation.cpp` (request their `Sources.txt` lines from the lead, style block).

**Implement:** `MQ::FeatureSchema` becomes data plus a feature id, and its virtual `evaluate()` is deleted. `CQ::SizeFeatureSchema` and the other CQ subclasses become data in the same way. `FeatureEvaluationContext` and `GenericMediaQueryEvaluator`/`MediaQueryEvaluator` become style-layer types. The files keep their paths until R. Each evaluator body moves unchanged from `MediaQueryFeatures.cpp`/`ContainerQueryFeatures.cpp` into the new style TUs, indexed by feature id. The table is installed at static-initialization time in the style TU, so every integrated-engine evaluation sees it. Parse-only users see `EvaluationResult::Unknown`, which is today's base-class result. `MediaQueryParserContext(const Document&)` becomes a dom-side factory.

```cpp
// Before (css/query/MediaQueryFeatures.cpp)
static const IdentifierSchema& hoverFeatureSchema() { static MainThreadNeverDestroyed<IdentifierSchema> schema { "hover"_s, ..., [](auto& context) { ... context.document->quirks() ... } }; return schema; }
// After: css keeps the schema data; style/MediaQueryFeatureEvaluation.cpp
evaluators[featureIndex(MQ::FeatureID::Hover)] = [](const MQ::Feature& feature, const MQ::FeatureEvaluationContext& context) { /* same body */ };
```

**Verify:** no seam from a schema vtable to `Document`, `Quirks`, `RenderView`, `RenderLayerCompositor`, `Theme`, `FrameView`, `Style::Builder*` or `ComputedStyle`. Every media feature and container feature evaluates identically: `css/mediaqueries`, `css/css-contain/container-queries` in the quick and full tiers, F-tests with dark appearance and `prefers-*`, and the quirks paths (hover/pointer/orientation).

**Do not touch:** calc and conversion data (P1), parser entry points (P5), `StyleEnvironment.h` (G1 interface, Z8).

## P3 — Image and font value resources

**Own:** `css/CSSImageValue.{h,cpp}`, `CSSCursorImageValue.*`, `CSSImageSetValue.*`, `CSSImageSetOptionValue.*`, `CSSCrossfadeValue.*`, `CSSFilterImageValue.*`, `CSSGradientValue.*`, `CSSNamedImageValue.*`, `CSSPaintImageValue.*`, `CSSColorImageValue.*`, `CSSLightDarkImageValue.*`, `CSSFontFaceSrcValue.{h,cpp}`, `CSSFontFace.{h,cpp}`, `CSSValue.{h,cpp}` (traversal and the `EventTarget` include); after P0 merges, `style/StyleBuilderState.{h,cpp}` (the `createStyleImage` dispatch); `style/StylePendingResources.cpp`, `style/values/images/kinds/Style{Cached,Cursor,Invalid,Multi,Crossfade,Filter}Image.{h,cpp}`, `style/values/ui/StyleCursor.cpp`; new `style/StyleImageCreation.cpp` (request its `Sources.txt` line); `svg/SVGFontFaceUriElement.{h,cpp}`, `svg/SVGFontFaceElement.{h,cpp}`. `StyleCachedImage.cpp` and `StyleCrossfadeImage.cpp` are also on G1 Z6's list: lead decision O4.

**Implement:** values hold `RefPtr<CSSResourceSlot>` and a `loadRequested` bit. `loadImage`, `knownToBeOpaque`, every `createStyleImage(const Style::BuilderState&)` and `fontLoadRequest` move to style (`Style::loadImage(CSSImageValue&, ResourceRequester&, const ResourceLoaderOptions&)`, `Style::createStyleImage(const CSS*Value&, const BuilderState&)`) or to the font runtime (`CSSFontFace`). Style images read the resource with resload's `cachedImage(slot)`. `CSSFontFaceSrcLocalValue`'s `WeakPtr<SVGFontFaceElement, WeakPtrImplWithEventTargetData>` becomes a `WeakPtr` to a small cssmodel interface `CSSFontFaceElementReference` (declared in `CSSFontFaceSrcValue.h`), which `SVGFontFaceElement` implements. `CSSImageValue::create(...)` signatures used by html (`HTMLBodyElement`, `HTMLTableElement`, `HTMLTablePartElement`, owned by G1 P3) stay unchanged. Traversal keeps its `CachedResource&` callback type (design D9) and goes through `CSSResourceSlot::traverseSubresources`.

```cpp
// Before (style/values/images/kinds/StyleCachedImage.cpp)
m_cachedImage = m_cssValue->loadImage(loader, options);
// After
m_cachedImage = Style::loadImage(m_cssValue, loader, options);   // stores the slot in the value; one load per value as before
```

**Verify:** no seam to `CachedResourceHandleBase`, `CachedImage*`, `CachedFont`, `SVGFontFaceElement`, `RegisteredEventListener` or `Style::*Image` from the model. `CSSImageValue.h` and `CSSFontFaceSrcValue.h` include no loader header. Full tier: background/border/mask images, `image-set`, cross-fade, filters, cursors, `@font-face` with `src: local()`/`url()`, SVG fonts. Golden unchanged.

**Do not touch:** html files (G1 P3), `css/ResourceRequester.h`, `CachedResourceLoader.h`, `platform/graphics/Image.h` (G1 P5), `page/svgimage/**`.

## P4 — Stylesheet contents and `@import`

**Own:** `css/StyleRuleImport.{h,cpp}`, `css/StyleSheetContents.{h,cpp}`, `css/CSSImportRule.cpp`, `loader/cache/CachedCSSStyleSheet.{h,cpp}`; after P0 merges, `css/CSSStyleSheet.{h,cpp}`.

**Implement:** `StyleSheetContents` stores `StyleSheetContentsClient*` clients. `singleOwnerNode()`/`singleOwnerDocument()` disappear from the model; the CSSOM keeps owner access on `CSSStyleSheet`. `checkLoaded`, `startLoadingDynamicSheet`, `notifyLoadedSheet` and the console messages go through the root's single client. `StyleRuleImport` holds `RefPtr<CSSImportFetch>` and implements `CSSImportFetchClient`. `requestStyleSheet` calls `client->requestImport(...)`, after the unchanged cycle check, which completes URLs through `completeURLForImport`. New overloads `parseAuthorStyleSheet(const CSSImportFetch&, bool sameOrigin)` and `notifyLoadedSheet(const CSSImportFetch&)`. The `CachedCSSStyleSheet*` overloads stay for `HTMLLinkElement` (G1 P3) until Z. `subresourcesAllowReuse` loses its unused `FrameLoader&` parameter (caller `CachedCSSStyleSheet.cpp`). Remove the `RuleSet.h` include if it is unused, or record why it is needed.

```cpp
// Before
CheckedPtr document = m_parentStyleSheet->singleOwnerDocument();
...
m_cachedSheet = protect(document->resourceRequester())->requestUserCSSStyleSheet(WTF::move(request));
// After
CheckedPtr client = m_parentStyleSheet->rootClient();   // the single owner, same assert
...
m_fetch = client->requestImport(WTF::move(absURL), { charset, isUserStyleSheet, loadedFromOpaqueSource }, *this);
```

**Verify:** no seam to `Document`, `Node`, `SecurityOrigin`, `OriginAccessPatterns*`, `CachedCSSStyleSheet`, `CachedResourceClient`, `CachedStyleSheetClient` or `CachedResourceRequest*` from `StyleSheetContents`/`StyleRuleImport`. Run `@import` tests (cycles, user style sheets, cross-origin MIME checks, dynamic imports) and the `css/cssom` reftests in the quick and full tiers.

**Do not touch:** `html/HTMLLinkElement.cpp`, `HTMLStyleElement.cpp` (G1 P3; Z switches them), `css/ResourceRequester.h`.

## P5 — Parser entry points, value conversions, colors and serialization

**Own:** `css/parser/**` except `SizesAttributeParser.cpp` (P1), `css/CSSVariableData.cpp`, `css/CSSRegisteredCustomProperty.h`, `css/ShorthandSerializer.cpp`, `css/values/color/**`, `css/values/primitives/CSSURL.cpp`, `dom/StyledElement.cpp`; new `style/StyleCustomPropertyParsing.cpp` and `style/StyleShorthandSerialization.cpp` (request their `Sources.txt` lines).

**Implement:** S7, S8 and S12 of the design. Specifically:
- `CSSParserContext(const Document&)` and `CSSSelectorParserContext(Document)` become dom-side factories. `Document::cssParserContext()` already exists, and the factory body is the old constructor body.
- `parseInlineStyleDeclaration` takes a context and mode, built in `StyledElement.cpp` from the element as before.
- The `+Font` consumer takes the facts it reads from the `Document` as parameters.
- Typed custom-property computation (`parseTypedCustomPropertyValue/InitialValue` with `Style::Builder`) moves to style. The parser keeps syntax validation.
- `CSSKeywordColor` resolves system colors through `PlatformColorResolutionState` with a style-supplied resolver.
- `CSSLightDarkColor`, `CSSPlatformColorResolutionState.h` and `CSSURL.cpp` lose their `Document`/`StyleForVisitedLink` dependencies.
- `ShorthandSerializer` is templated over its property source; the `Style::Extractor` instantiation moves to style.
- Delete the includes `+Filter`/`+Transform` → `StyleBuilderState`/`StyleComputedStyle` and `CSSParser.cpp` → `Document`/`Element`/`NodeDocument` once they are unused. `NestingLevelIncrementer.h` is html/ and is moved by R.

**Verify:** the seams from `CSSPropertyParser`, `CSSVariableData`, `CSSSubstitutionParser`, `CSSKeywordColor`, `ShorthandSerializer` and the parser contexts to style/dom/rendering are gone. Registered custom properties (`@property`), system colors, `light-dark()`, inline style, `getComputedStyle` shorthands and `cssText` serialization match the golden.

**Do not touch:** calc (P1), query parsing (P2), image values (P3), `StyleSheetContents` (P4).

## P6 — Per-thread singletons and names

**Own:** `platform/ThreadGlobalData.{h,cpp}`, `loader/cache/CachedResourceRequestInitiatorTypes.{h,cpp}`, `dom/QualifiedName.{h,cpp}`, the event-names generator template that defines `eventNames()` (find its script under `dom/`; the header is generated), and the `fontCache()` accessor in `platform/graphics/FontCache.{h,cpp}`.

**Implement:** S13. `ThreadGlobalData` holds type-erased slots with a virtual destructor in a fixed order. Each subsystem defines its accessor in its own layer: `cachedResourceRequestInitiatorTypes()` in loader/cache, `eventNames()` in dom, `QualifiedNameCache` with `QualifiedName`, `fontCache()` in platform/graphics. Keep `destroy()`'s order (`FontCache::invalidate()` first, then `m_destroyed`), lazy creation and `fontCacheIfNotDestroyed()`. Make `QualifiedName` depend only on its own cache slot. That prepares S9 (R moves it).

**Verify:** `ThreadGlobalData::~ThreadGlobalData` reaches no loader, dom or FontCache code in the model closure (seams to `CachedResourceRequestInitiatorTypes`, `FontCache`, `EventNames`, `MainThreadSharedTimer` gone). Run the quick tier, `margen_smoke` with threads (the image decoder threads use `threadGlobalData`), and the full tier.

**Do not touch:** callers of the accessors (they keep their names), html/rendering.

## R — Relocation and classification (after G1 P5, Z8, Z9; lead-run, serial)

`git mv` with unchanged basenames, one group per commit, each followed by a fresh configure (rebundling):
1. Value headers below cssmodel (S11): `rendering/style/RenderStyleConstants.h`, `GridSpan.h`, `GridArea.h` and any other `rendering/style` value header the include report still lists, to `style/values/`; `style/PseudoElementIdentifier.h` stays (a style value type); `LoadedFromOpaqueSource.h` and `ResourceLoaderOptions.h` (+ the fetch-option data headers it includes) to `platform/network/` (`webdata`); `html/NestingLevelIncrementer.h` to `platform/`.
2. SVG path data (S10) to `css/values/shapes/path-data/`.
3. `QualifiedName` and the name tables (S9) to the target chosen in O3.
4. The `css/` split (D1): CSSOM to `dom/cssom/`, font runtime to `style/fonts/`, selector matching to `style/selectors/`, evaluation to `style/query/`.
5. The `resload` family (Z1's assignment): `loader/DefaultResourceLoadPriority.h`, `ResourceLoadInfo.h`, `SubresourceIntegrity.*`, `LinkPreloadResourceClients.h` (G2 decides: resload, since it holds `CachedRawResource`/`CachedScript` clients) to `loader/cache/`; `css/ResourceRequester.*` to `loader/cache/`; `css/StyleEnvironment.h` to `style/`.
6. `docs/layers.txt` gains `cssmodel` and `resload`. `scripts/g2-model-includes.py` switches from the manifest to directories where the move makes that exact.

**Verify:** the include and link reports are unchanged by every move; build, quick and full tiers pass.

## Z — Closing (after G1 P3, G1 Z10, R; lead, serial)

1. `HTMLLinkElement.cpp` switches to `parseAuthorStyleSheet(const CSSImportFetch&, bool)`. `HTMLLinkElement`, `HTMLStyleElement` and `StyledElement` switch to slot-typed traversal. Delete the D9 overloads and the `CachedResource` forward declaration in `CSSResourceSlot.h`.
2. Grow `crates/cssparse`: vendor the manifest with `extract-native.py`, extend the shim (stylesheet, value and selector-list parsing; serialization) and tests, update `UPSTREAM.md`/`MANIFEST.tsv`.
3. `scripts/g2-gate.sh` (not report-only) passes: 0 seams, plain closure ≤ 6 MB, 0 model include violations, `check-isolation.sh cssparse` OK. Wire it into `check-quick.sh`.
4. Full, viewer and Phase 1 tiers; `check-isolation.sh` for htmlparse.
5. Record before/after numbers in `docs/CUT-PLAN.md` and `docs/cut/G2-design.md`.
6. resload: per decision O2, either its gate or its handoff record.
7. **svgdom length resolution (handed over by G3 Z, 2026-12-08; rows 27-33, 36 and 38 of the SV2 inventory in `G3-design.md`).** `svg/SVGLengthContext.cpp` (an SV file; G3 does not edit it) still reaches `Style::ComputedStyleBase::metricsOfPrimaryFont` (`resolveValueToUserUnits`, `resolveValueFromUserUnits`), `Style::computeNonCalcLengthDouble` (`computeNonCalcLength`), `Style::conversionDataForStyle` (`cssConversionData`) and the `Style::PrimitiveNumeric<...>::switchOn` / `UnevaluatedCalculation` templates instantiated by `valueForSizeType<Style::SVGCoordinate|SVGRadius|SVGCenterCoordinate...>`. These are the length-resolution context of G2 P1 (`CSSToLengthConversionData` and the calc evaluation): the SVG length context must take the model-owned conversion data instead of a render view and a computed style. Verify: `scripts/g3-gate.sh --report-only` svgdom shows no seam whose source is `svg/SVGLengthContext.cpp`. Reason it cannot close inside G3: the conversion data and `metricsOfPrimaryFont` are G2 P1 types, and G3's brief bars editing SV-owned files in the closing step.

LEAD DECISIONS ON THE G2 DESIGN (2026-12-01): these are binding.
- O1: the wider forbidden set (no dom, loader, page, render, style building or animation; Style value types allowed) is the G2 bound. P0 records it in docs/CUT-PLAN.md under G2, with the measured starting closure.
- O2: the CachedResource family (resload) is gated within G2, not deferred. Its 50 seams are solved in G2.
- O3: QualifiedName and the name tables go into a new webnames crate. Record it in docs/ARCHITECTURE-PHASE2.md.
- O4: G2 P3 owns style/values/images/kinds/StyleCachedImage.cpp and StyleCrossfadeImage.cpp. G1 Z6 rebases onto it.
- O5: the push guard now allows g2-* (through g7-*) branches.
- O6: cssmodel stays the neutral Rust crate, and cssparse grows natively.
- O7: P0's Sources.txt lines are approved (additions only inside the css, style and loader/cache blocks, never the end block).
