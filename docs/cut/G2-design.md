# G2 design: the css model as its own crate

Status: G2 P0 implementation, 2026-12-01; P1–P6 consume the interfaces added here. This document covers gate G2 of `docs/CUT-PLAN.md`: stylesheet, rule, selector and value parsing work without `Document`/`Node`/loader/`Page`, and the `cssparse` crate grows from the tokenizer to stylesheets. The package briefs are in `docs/cut/G2-packages.md`. The layering rule is the one in CUT-PLAN: `support < tokenizers < cssmodel < dom < style < render < paint < pagerun`. The Scope rule (2026-11-25) applies: every coupling found here has an owner and a structural fix. None is allowlisted and no component is merged into another.

Measurements were taken on 2026-12-01 from the build `g1-z2/build/g1`. It was built from `8cd95bdb`, whose tree is identical to `rust-workspace` `f65b19c8` (`git diff 8cd95bdb f65b19c8` is empty): P0, P1, P2, P4, P6, P7, P8, Z1 and Z2 are merged. P3 (`g1-p3`, PR #10) and P5 (`g1-p5`, PR #5) are open. The measuring scripts and their raw output are on the container in `~/briefs/g2-files/` (appendix).

## 0. What G2 measures

G1 measured the css component with two roots and a forbidden set of PAGE ∪ STOP. G2 needs a wider root set and a wider forbidden set, for two reasons. A css model that reaches `Style::BuilderState`, `RenderView` or `Element` is not standalone under the rule of direction. And G1's STOP set (the `CachedResource` family) is exactly what G2 removes.

**Roots** (the css model's entry points): `CSSParser::parseStyleSheet`, `parseValue`, `parseDeclarationList`, `parseCustomPropertyValue`, `parseRule`, `CSSSelectorParser::parseSelectorList`, `StyleSheetContents::parseString`. P0 adds the serializers (`StyleProperties::asText`, `CSSSelectorList::selectorsText`, `CSSValue::cssText`) and re-measures. `ShorthandSerializer` is expected to bring in `Style::Extractor` (S12).

**Forbidden set** (G2-F). Symbols are attributed to a directory by `symbol-closure.py`'s own `group_of()`:

| Group | Contents |
|---|---|
| DOM | directories `dom`, `html` (+`parser`, `shadow`), `svg`, `xml`, `editing`, `accessibility`, `history` |
| Runtime and loader | `page`, `loader` (all of it, including the `loader/cache` CachedResource family), i.e. G1's PAGE ∪ STOP |
| Render | `rendering` (+`svg`, `updating`, `line`, `style`, `shapes`), `layout` |
| Animation | `animation` |
| Style resolution | regex: `Style::` resolution and style-image classes (`Builder`, `BuilderState`, `BuilderContext`, `ComputedStyle*`, `MatchResult*`, `Resolver`, `Scope`, `TreeResolver`, `Update`, `RuleSet*`, `PropertyCascade`, `SubstitutionResolver`, `CustomPropertyRegistry`, `Extractor*`, `Adjuster`, `PendingResources`, `AnchorPositionEvaluator`, `ContainerQueryEvaluator`, `IfConditionEvaluator`, `CustomFunctionRegistry`, the style images `Image`, `CachedImage`, `CrossfadeImage`, `FilterImage`, `GeneratedImage`, `GradientImage`, `ImageSet`, `MultiImage`, `CursorImage`, `NamedImage`, `PaintImage`, `ColorImage`, `InvalidImage`, `FilterReference`, the `*Data` style storage, `Styleable`, `MediaQueryEvaluator`) — the exact regex is `~/briefs/g2-files/style-rx.txt` |

`Style::` **value types** (`style/values/**` and `style/calc/**` types such as `Style::Length`, `Style::Color`, `Style::Calculation`) are not forbidden. `docs/ARCHITECTURE-PHASE2.md` places them inside the css component ("`Style` value types 191 (these belong inside the component, not foreign)"). Section 3 explains how the conversion code that is mixed into the same files is separated.

## 1. Measured starting point

### 1.1 Link closure

| Measurement (7 roots) | Seams (cut edges) | Closure |
|---|---|---|
| Plain closure, nothing cut | – | **22.51 MB** of 31.3 MB (71.9 %) — the css roots still reach the whole engine |
| A: CUT-PLAN set literally (DOM + runtime/loader + render forbidden, style allowed) | 352 | 5.91 MB after cuts |
| B: A + `style/` and `animation/` by directory | 450 | 5.50 MB (leaks: `group_of()` files `Style::FilterImage`/`GeneratedImage`/`GradientImage` under `platform/graphics` because those basenames also exist there; the paint stack then comes back in) |
| C: A + the whole `Style::` namespace | 165 | 3.79 MB |
| **D: G2-F (section 0), the proposed gate set** | **160** | **4.32 MB** |

The G2 bound is "≤ 6 MB". With every seam of D cut, the closure is 4.32 MB, so the bound is reachable without trimming the model itself. A only looks close to the bound (5.91 MB), because it lets the css model keep `Style::Builder*`, style images, `ComputedStyle` and through them fonts, images and paint.

Seams of D by target (what the css model must stop reaching), 160 edges:

| Target | Edges | Main sources |
|---|---|---|
| `Style::BuilderState` 15, `Style::Builder` 7, `ComputedStyle(Base)` 14, `MatchResult` 3, `AnchorPositionEvaluator` 3, `ContainerQueryEvaluator` 1, `adjustValueForPageZoom` 1 | 42 (style) | calc evaluation/simplification (`CSSCalc::simplify`, `evaluateWithoutFallback`, `resolveRandomBaseValue`), `CSSToLengthConversionData::*ViewportFactor`, `Style::computeNonCalcLengthDouble`, CQ `StyleFeatureSchema::evaluate*` |
| `QualifiedName` 14 | dom | `CSSSelector`, `MutableCSSSelector`, `CSSSelectorParser::consume*`, `CSSParser::parsePageSelector` |
| `Node` 8 (all `Node::removedLastRef`), `Document` 8, `RegisteredEventListener` 1, `Quirks` 4 | dom | `~CSSToLengthConversionData` (holds `RefPtr<const Element>`), `StyleSheetContents::checkLoaded/startLoadingDynamicSheet/parseAuthorStyleSheet` (`RefPtr<Node>` owner), `StyleRuleImport::requestStyleSheet` (`Document::ensureResourceRequester`, `encodingParseURL`), MQ hover/pointer/orientation evaluation (`Document::ensureQuirks`), `~CSSFontFaceSrcLocalValue` (`WeakPtr<SVGFontFaceElement, WeakPtrImplWithEventTargetData>`) |
| `CachedResource*`, `CachedResourceClient`, `CachedStyleSheetClient`, `CachedCSSStyleSheet`, `CachedResourceRequest*`, `ResourceLoaderOptions`, `CrossOriginEmbedderPolicy`, `CachedResourceHandleBase` | 27 (loader) | `StyleRuleImport` (request, client vtable, destructor), `StyleSheetContents::parseAuthorStyleSheet/notifyLoadedSheet`, `~CachedResourceHandleBase` (image/font values), `ThreadGlobalData` (`CachedResourceRequestInitiatorTypes`), `ResourceRequester::defaultOptions` |
| `RenderView` 11, `RenderElement` 2, `RenderLayerCompositor` 1, `FrameView` 2 | 22 (rendering) | viewport units in `CSSToLengthConversionData`/`StyleLengthResolution`, MQ `transform-3d`/size features, CQ size features, `screenDepth(Widget*)` |
| `GridSpan` 6, `GridArea` 2 | 8 (rendering/style) | `CSS::addRow`, grid-template serialization |
| `SVGPathByteStream` 11, `buildSVGPathByteStreamFromString`, `buildStringFromByteStream` | 13 (svg) | `path()` in basic shapes and `d` |
| `SecurityOrigin` 2, `SecurityContext` 1, `OriginAccessPatterns`/`UserContentURLPattern` 4 | 6 (page) | import same-origin checks, `OriginAccessPatternsForWebProcess` |

Representative chains (`symbol-closure.py --why`, full graph, no cuts):

1. `parseStyleSheet → StyleSheetContents::parserAppendRule → StyleRuleImport::requestStyleSheet → Document::ensureResourceRequester` (and `→ StyleSheetContents::startLoadingDynamicSheet → Node::removedLastRef`).
2. `parseRule → consumeFontFeatureValuesRuleBlock → CSS::UnevaluatedCalcBase::evaluateDeprecated → CSSCalc::Value::doubleValue(NoConversionDataRequiredToken) → ~CSSToLengthConversionData → Node::removedLastRef`: a parse-time calc evaluation reaches the DOM through the destructor of an empty optional.
3. `consumeContainerRule → ContainerQueryParser → NeverDestroyed<CQ::Features::StyleFeatureSchema> → vtable → StyleFeatureSchema::evaluate → Style::Builder::resolveCustomPropertyForContainerQueries → … → Style::BuilderState::createStyleImage → CSSImageValue::createStyleImage → Style::CachedImage → CachedImage::currentFrameKnownToBeOpaque`. The same path continues through `BuilderState::updateFont → Document::ensureFontSelector → CSSFontSelector → CSSFontFaceSource::load → CachedFont`. The media/container-query **parser** pulls in all of evaluation, because each feature schema's vtable carries its `evaluate()`.
4. `consumeMediaRule → MQ::Features::allSchemas() → colorFeatureSchema evaluate → screenDepthPerComponent(Widget*) → FrameView::hostWindow`, and `prefersContrast → Theme::singleton()`.
5. `requestStyleSheet → threadGlobalDataSlow → ThreadGlobalData::~ThreadGlobalData → FontCache::~FontCache` (and `MainThreadSharedTimer`, `EventNames`): the per-thread singleton destroys every subsystem's cache inline.

### 1.2 Include closure

Counted from Ninja's dependency records of the same build (`~/briefs/g2-files/g2inc.py`). There are 45 active objects with css sources (unified bundles over 359 `css/**/*.cpp`). Objects that include at least one header of an upper layer: dom 43 (147 distinct headers), loader 39 (49), page 37 (39), rendering 36 (74), style resolution 35 (84), animation 35, editing 33, svg 27 (81), html 21 (38). Per object this cannot be attributed: a bundle mixes model files with CSSOM files.

Direct includes per file (`g2direct.py`, plain `#include` scan): 153 of 856 `css/**` files include an upper-layer header directly (dom 99, style 54, rendering 19, loader 19, html 6, page 6, svg 5). Classified as in section 3, the **model** has 593 files (241 `.cpp`), and 53 of them include upward. The other 100 are CSSOM (69 of 213 files), font runtime (10 of 17), selector matching (5 of 5), evaluation (5 of 11) and generator fixtures under `css/scripts/test` (11 of 17). The 53 model files and their owners are in `~/briefs/g2-files/cssmodel-manifest-draft.txt`. Every one of them has an owning package in `G2-packages.md`.

### 1.3 The resource family (`resload`)

`docs/cut/G1-data-headers.md` (Z1) proposes a `resload` crate for the CachedResource family and makes G2 the relocation owner. Measured the same way from `CachedImage`/`CachedCSSStyleSheet`/`CachedFont` construction and `~CachedResourceHandleBase`, with DOM, runtime (FrameLoader, DocumentLoader, CachedResourceLoader, ResourceLoader, SubresourceLoader, LoaderStrategy, PlatformStrategies, LocalFrame, Page), render, animation and style resolution forbidden: 50 seams, 2.72 MB after cuts. Targets: `SVGImageCache` 7 (Z6), `FrameLoader` 4, `ResourceLoader` 4, `CachedResourceLoader` 2, `PlatformStrategies` 2, `SubresourceLoader` 1, `LocalFrame` 1 (the loading runtime), `HTMLMetaCharsetParser` 5 (TextResourceDecoder), `RegisteredEventListener`/`EventListenerMap` 6, `QualifiedName` 2, `CSSSelector`/`CSSFontFaceSrcLocalValue` (downward, resload → cssmodel, through the parsed-sheet cache). Section 7, item 10 covers what this means for G2.

## 2. Decisions

- **D1. The css model is a set of translation units, not the `css/` directory.** `css/` contains four components: the model (parser, values, rules, selectors, stylesheet contents, calc trees, query *syntax*), CSSOM wrappers (dom level), font loading runtime (style level), and selector matching and query evaluation (style level). G2 classifies every file in a manifest, `docs/cut/G2-cssmodel-sources.txt` (draft: `~/briefs/g2-files/cssmodel-manifest-draft.txt`). Files move into directories that match their layer only in the relocation package R, once `Sources.txt` and `layers.txt` are free (section 6). Until then classification is by manifest, as P8 did for the D5 models.
- **D2. Style value types belong to cssmodel; conversion does not.** `Style::` value types and their CSS-only operations (serialization, blending of values, calc trees) are in the model. Anything that needs a `Style::BuilderState`, `ComputedStyle`, element or renderer belongs to the style layer: `ToStyle` conversions, `createStyleImage`, typed custom-property computation, container and anchor evaluation, and length resolution against a style. Where one file mixes both, the conversion half moves to a style-side `+Conversion` file. That is WebKit's existing naming pattern (`StyleCalculationTree+Conversion.cpp`).
- **D3. The model reaches style facts through one abstract context.** `CSSResolutionContext` (cssmodel, S1) replaces the `ComputedStyle*`, `RenderView*`, `RefPtr<const Element>` and `CheckedPtr<Style::BuilderState>` members of `CSSToLengthConversionData`. Every fact that is read lazily today stays lazy (a context call), so evaluation order and font loading do not change.
- **D4. Values hold loaded resources as opaque slots.** `CSSResourceSlot` (cssmodel, S2) is an abstract, reference-counted object destroyed through its vtable. `resload` implements it around the unchanged `CachedResourceHandle<T>`. The CUT-PLAN wording ("`CachedResourceHandle` becomes an interface") cannot be implemented literally (section 7, item 2).
- **D5. Stylesheet contents talk to their owners through `StyleSheetContentsClient`.** The client (cssmodel, S3) replaces `Vector<CSSStyleSheet*> m_clients`, `singleOwnerNode()` and `singleOwnerDocument()` inside the model. `CSSStyleSheet` (CSSOM) implements it by forwarding to its owner node and document. `@import` fetches go through the client and return a `CSSImportFetch` slot (S4).
- **D6. Query syntax and query evaluation are split.** Feature schemas become data in cssmodel: name, type, value type, identifiers, dependencies, and a stable feature id. Evaluation functions are a style-layer table indexed by feature id (S6). A parse-only user gets `EvaluationResult::Unknown`, which is today's base-class result.
- **D7. Names and small value headers that the model needs move below it.** `QualifiedName` and the generated name tables, the SVG path-data utilities, and the `rendering/style` value headers used by the model (`RenderStyleConstants.h`, `GridSpan.h`, `GridArea.h`) move below cssmodel. Each move is a `git mv` with the same basename, so includers do not change. They are done in package R, after P5 (G1) frees `rendering/**` and `Sources.txt` (S9–S11).
- **D8. Interfaces follow G1's D11:** pure abstract, no data, no out-of-line non-virtual members, forward-declared types only, `AbstractRefCounted`/`AbstractCanMakeCheckedPtr` bases as available in this WTF revision. The single home for a cssmodel interface is `css/`.
- **D9. Transitional overloads are allowed only where a caller is in an open G1 package's files.** `parseAuthorStyleSheet(const CachedCSSStyleSheet*, const SecurityOrigin*)` (caller `HTMLLinkElement.cpp`, P3) and the `traverseSubresources(Function<bool(const CachedResource&)>)` signature (callers `HTMLLinkElement`/`HTMLStyleElement`, P3) stay until G1 P3 merges. Closing step Z removes them. Each is listed in the package's handback.

## 3. The crate boundary

| Component | Files (draft classification) | Layer and target crate |
|---|---|---|
| cssmodel | 593 files: `css/parser/**` except `SizesAttributeParser`; `css/calc/**`; `css/values/**`; `css/query/` syntax (`GenericMediaQueryParser`, `MediaQueryParser`, `ContainerQueryParser`, `MediaQuery.h`, `ContainerQuery`, `GenericMediaQueryTypes.h`, `GenericMediaQuerySerialization`, feature schemas after S6); `CSSValue` and every `CSS*Value`; `StyleProperties`/`Mutable`/`Immutable`; `StyleRule*`; `StyleSheetContents`; `CSSSelector*`/`MutableCSSSelector`; `CSSParserContext`; `CSSProperty*`; `CSSVariableData`, `CSSCustomPropertyValue`; `CSSToLengthConversionData` (after S1); `ShorthandSerializer` (specified half, S12); plus `style/values/**` and `style/calc/**` value types (D2) | `cssmodel`, physically grown inside `crates/cssparse` (the CUT-PLAN name) |
| CSSOM | 213 files: `typedom/**`, `deprecated-cssom/**`, `CSSStyleSheet`, `CSSRule`/`CSSRuleList` and every `CSS*Rule` wrapper, `*Descriptors`, `CSSStyleDeclaration`, `CSSStyleProperties`, `PropertySetCSS*`, `CSSComputedStyleDeclaration`, `StyleSheet(List)`, `MediaList`, `MediaQueryList(Event)`, `DOMCSS*`, `DOMMatrix*`, `StyleMedia`, `StyleAttributeMutationScope` | dom (crate `domtree`, relocated to `dom/cssom/` in R) |
| font runtime | `CSSFontFace`, `CSSFontFaceSet`, `CSSFontFaceSource`, `CSSFontSelector`, `CSSSegmentedFontFace(Cache)`, `FontFace`, `FontFaceSet`, `CSSCounterStyleRegistry` | style (`cssstyle`, `style/fonts/` in R) |
| selector matching | `SelectorChecker`, `SelectorCheckerTestFunctions`, `SelectorFilter` | style (`style/selectors/` in R) |
| evaluation | `query/MediaQueryEvaluator`, `GenericMediaQueryEvaluator`, the evaluation half of `*QueryFeatures` (S6), `MediaQueryMatcher`, `parser/SizesAttributeParser`, the style-side resolution contexts | style (`style/query/` in R) |
| G1 interfaces now in `css/` | `ResourceRequester.h` (all signatures are loader types), `StyleEnvironment.h` | after G2 no model code uses them: `ResourceRequester` moves to resload (`loader/cache/`), and `StyleEnvironment` moves to `style/` (R, after Z8) |

The manifest is checked in both directions: the include check (5.2) runs over exactly the manifest's TUs, and the isolation build (5.3) vendors exactly those TUs. A missing TU fails the isolation link, and an extra one fails the include check.

## 4. Seams and their solutions

Each row names the interface or restructuring, the package that owns it (`docs/cut/G2-packages.md`) and the behaviour that must be preserved.

| # | Seam (measured) | Solution | Owner | Behaviour to preserve |
|---|---|---|---|---|
| S1 | `CSSToLengthConversionData` holds `ComputedStyle*`×3, `RenderView*`, `RefPtr<const Element>`, `CheckedPtr<Style::BuilderState>`. Its destructor reaches `Node::removedLastRef`, viewport factors reach `RenderView`, calc reaches `BuilderState` (sibling-index/count, random, anchor, anchor-size, invalid-at-computed-value-time) and `AnchorPositionEvaluator` | `css/CSSResolutionContext.h` (below). The data keeps `m_zoom`, `m_propertyToCompute`, `m_rangeZoomOption` and a context pointer (+ optional owning ref). Style-only accessors (`style()`, `rootStyle()`, `parentStyle()`, `renderView()`, `elementForContainerUnitResolution()`, `styleBuilderState()`, `fontCascadeForFontUnits()`) leave the class. Style code obtains them from the concrete `Style::ResolutionContext` with a checked downcast | P0 (interface and the three style implementations), P1 (rewrite of the data class, calc, `CSSPrimitiveValue`, length resolution, construction sites) | lazy reads stay lazy (font metrics may load fonts; `usedZoom()` is read from the live style); `setUsesViewportUnits()` is called before the `RenderView` null check; a missing builder state yields the same `nullopt`/fallback as today in each calc function; `tryCreateForNonStyleBuildingResolution` keeps the element alive for the life of every copy |
| S2 | `CSSImageValue::m_cachedImage` (`optional<CachedResourceHandle<CachedImage>>`), `CSSFontFaceSrcResourceValue::m_cachedFont`; `~CachedResourceHandleBase → CachedResource::unregisterHandle`; `loadImage(ResourceRequester&)`, `fontLoadRequest(ScriptExecutionContext&)`, `knownToBeOpaque(RenderElement&)`, `createStyleImage(BuilderState&)` on 11 value classes | `css/CSSResourceSlot.h`; values store `RefPtr<CSSResourceSlot>` and a `loadRequested` bit (the `optional` meant "attempted"). `resload` implements `CachedResourceSlot<T>` around the existing handle (`loader/cache/CachedResourceSlot.h`), plus helpers `cachedImage(const CSSImageValue&)` and `cachedFont(...)`. Loading, opacity and style-image creation move to style (`Style::loadImage(CSSImageValue&, ResourceRequester&, options)`, `Style::createStyleImage(const CSS*Value&, const BuilderState&)`) and to the font runtime (`CSSFontFace`). The `SVGFontFaceElement` back-reference becomes a `WeakPtr` to a cssmodel interface `CSSFontFaceElementReference` that the element implements | P0 (slot interface and resload implementation), P3 (values, style images, font runtime, SVG font-face element) | one load per value, as today (the slot is shared by every `Style::CachedImage` created from the value); handle lifetime equals value lifetime (the slot owns the handle, so revalidation still swaps the resource behind it); `traverseSubresources` visits the same resources in the same order |
| S3 | `StyleSheetContents::m_clients` (`CSSStyleSheet*`), `singleOwnerNode()`/`singleOwnerDocument()` (`checkLoaded`, `startLoadingDynamicSheet`, console messages, import requests) | `css/StyleSheetContentsClient.h`: `hasOwner`, `completeURLForImport` (= `Document::encodingParseURL`), `isSameOriginRequest(URL)` (= `securityOrigin()->canRequest(url, OriginAccessPatternsForWebProcess::singleton())`), `reportStyleSheetNotParsed(reason, url)`, `ownerSheetLoaded()` (= `ownerNode->sheetLoaded()`), `notifyLoadedSheetAndAllCriticalSubresources(bool)`, `startLoadingDynamicSheet()`, `requestImport(...)`. `CSSStyleSheet` implements it | P0 (interface and `CSSStyleSheet` implementation), P4 (rewrite of `StyleSheetContents`) | "single owner" is still the root's first client with the same assert; `checkLoaded` order (parent first, then owner); every console message text unchanged |
| S4 | `StyleRuleImport` derives a `CachedStyleSheetClient` member, holds `CachedResourceHandle<CachedCSSStyleSheet>`, builds `CachedResourceRequest`/`ResourceLoaderOptions` (user-sheet option block), reads `cachedResourceRequestInitiatorTypes().css`, calls `requestCSSStyleSheet`/`requestUserCSSStyleSheet` | `CSSImportFetch : CSSResourceSlot` (`isCORSSameOrigin`, `sheetText(hint, &validMIME, &httpOK)`, `mimeTypeAllowedByNosniff`, `url`) and `CSSImportFetchClient::importedSheetAvailable(href, baseURL, charset, const CSSImportFetch&)`, both in `StyleSheetContentsClient.h`. `requestImport(URL&&, CSSImportRequest{charset, isUserStyleSheet, loadedFromOpaqueSource}, client)` is implemented in resload (`CachedResourceSlot.cpp`), which builds the request exactly as `requestStyleSheet` does today | P0 (implementation), P4 (`StyleRuleImport`) | cycle check on `baseURL`/`originalURL` before any request; client removed before re-request; `startLoadingDynamicSheet` only when the parent finished loading and is the root; failure path `setLoadErrorOccured` then `checkLoaded` |
| S5 | `parseAuthorStyleSheet(const CachedCSSStyleSheet*, const SecurityOrigin*)`, `notifyLoadedSheet(const CachedCSSStyleSheet*)`, `subresourcesAllowReuse(CachePolicy, FrameLoader&)` (the `FrameLoader&` is unused), `traverseSubresources(Function<bool(const CachedResource&)>)` | new overloads taking `const CSSImportFetch&` and `bool sameOrigin`; `FrameLoader&` parameter deleted (caller `CachedCSSStyleSheet.cpp`); traversal visits `CSSResourceSlot`s; the `CachedResource&` overloads stay until G1 P3 merges (D9) | P4 (new overloads, `CachedCSSStyleSheet`), Z (`HTMLLinkElement`, `HTMLStyleElement` callers, removal) | MIME hint rule (strict mode or cross-origin ⇒ strict); "Did not parse stylesheet" messages |
| S6 | MQ/CQ `FeatureSchema` virtual `evaluate()` (173 schema sites in `MediaQueryFeatures.cpp`, 82 in `ContainerQueryFeatures.cpp`); `FeatureEvaluationContext` holds `WeakRef<const Document>`, `CSSToLengthConversionData`, `CheckedPtr<const RenderElement>`; evaluation reads `Quirks`, `RenderView`, `RenderLayerCompositor`, `Theme`, `screenDepth(Widget*)`, `Style::Builder` | schemas become data with a feature id; `FeatureEvaluationContext` and `GenericMediaQueryEvaluator`/`MediaQueryEvaluator` move to style; the style layer installs an evaluator table indexed by id (`style/MediaQueryFeatureEvaluation.cpp`, `style/ContainerQueryFeatureEvaluation.cpp`) | P2 | identical results per feature, including quirks (hover/pointer/orientation), unknown features, dynamic dependency flags; schema lookup by name unchanged; evaluator table installed before the first style resolution (static init in the style TU, as `allSchemas()` is today) |
| S7 | `CSSParserContext(const Document&)`, `CSSSelectorParserContext(Document)`, `MediaQueryParserContext(Document)`, `CSSParser::parseInlineStyleDeclaration(const String&, const Element&)`, `+Font` consumer `dynamicDowncast<Document>(ScriptExecutionContext)` | context construction from a document becomes dom-side factories (`Document::cssParserContext()` already exists; `makeCSSParserContext(const Document&, URL, charset)`, `makeSelectorParserContext(const Document&)`); `parseInlineStyleDeclaration` takes a `CSSParserContext` and mode, with the element-to-context step in `StyledElement.cpp`; the font consumer takes the needed facts (settings-derived flags) as parameters | P5 (`MediaQueryParserContext`: P2) | context fields computed from the same document fields (`isHTMLDocument`, quirks, security origin, settings) |
| S8 | `CSSPropertyParser::parseTypedCustomPropertyValue/InitialValue` produce `Style::CustomProperty` through `Style::Builder`; `CSSSubstitutionParser`, `CSSVariableData`, `CSSRegisteredCustomProperty.h` use `StyleCustomProperty`/`ComputedStyle`; `+Filter`/`+Transform` consumers include `StyleBuilderState`/`ComputedStyle`; `CSSKeywordColor` → `RenderTheme::systemColor`; `CSSLightDarkColor`/`CSSPlatformColorResolutionState` → `StyleForVisitedLink`, `Document`; `CSSURL.cpp` → `Document::baseURL` | typed computation moves to style (`style/StyleCustomPropertyParsing.cpp`); the parser keeps syntax validation and produces CSS values; system-color resolution goes through the existing `PlatformColorResolutionState` with a style-supplied resolver; URL completion takes a base URL | P5 | same computed values and invalid-at-computed-value-time results; system colors identical (golden reftests) |
| S9 | `CSSSelector`/`MutableCSSSelector`/`CSSSelectorParser` store and destroy `QualifiedName` (dom); generated `HTMLNames`/`SVGNames` tables | `QualifiedName`, `QualifiedNameCache` and generated name tables relocate below cssmodel (decision O3); P6 first makes `QualifiedName` independent of the `ThreadGlobalData` aggregate (S13) | P6 (decoupling), R (move) | name identity and interning unchanged |
| S10 | `path()`/`d` parsing builds `SVGPathByteStream` via `buildSVGPathByteStreamFromString` (svg/) | SVG path-data utilities (`SVGPathByteStream`, `SVGPathParser`, `SVGPathUtilities`, `SVGPathConsumer`, `SVGPathBuilder`, `SVGPathSource*`, `SVGPathStringBuilder`, `SVGPathByteStreamBuilder/Source`) relocate to `css/values/shapes/path-data/` (lowest user decides, G1 rule) | R | byte-identical path streams |
| S11 | model headers include `rendering/style/RenderStyleConstants.h` (`CSSSelector.h`, `CSSRayValue.h`, `CSSScrollValue.h`, `CSSViewValue.h`, two consumers), `GridSpan.h`, `GridArea.h`; `style/PseudoElementIdentifier.h`; loader data `LoadedFromOpaqueSource.h`, `ResourceLoaderOptions.h` (`CSSParserContext.h`, `CSSURLModifiers`); `html/NestingLevelIncrementer.h` | value headers relocate below cssmodel (`style/values/`); `LoadedFromOpaqueSource`/`ResourceLoaderOptions` go to `webdata` (`platform/network/`, Z1's target crate); `NestingLevelIncrementer` to `wtf`-level support (`platform/`) | R (after G1 P5: `rendering/**` is P5's until it merges) | none (header moves) |
| S12 | `ShorthandSerializer` uses `Style::Extractor` (computed-style shorthands) | template the serializer over its property source; the specified path (`StyleProperties`) stays in cssmodel, the `Style::Extractor` instantiation moves to style | P5 | serialization strings unchanged (WPT cssom tests in the golden) |
| S13 | `ThreadGlobalData` owns `CachedResourceRequestInitiatorTypes`, `EventNames`, `QualifiedNameCache`, MIME registry data, `FontCache` as `unique_ptr` members; its inline destructor reaches every subsystem | per-subsystem slots with a virtual destructor (`ThreadGlobalSlot`), accessor functions defined in their own layer (`cachedResourceRequestInitiatorTypes()` in loader/cache, `eventNames()` in dom, `fontCache` in platform/graphics); `destroy()` keeps invalidating the font cache first | P6 | destruction order (`FontCache::invalidate` before `m_destroyed`), lazy creation, `fontCacheIfNotDestroyed()` semantics |
| S14 | `OriginAccessPatternsForWebProcess` → `UserContentURLPattern` (page), `SecurityOrigin::canRequest`, `SecurityContext::securityOrigin` from the import path | disappears from the model with S3/S4 (the client performs the check) | P4 | — |
| S15 | `ResourceRequester::defaultOptions` → `ResourceLoaderOptions` (loader) is in `css/ResourceRequester.cpp` | `ResourceRequester` leaves css (section 3); no model TU links it after S2/S4 | R (after Z8, which owns the header) | — |

### 4.1 Interface sketches (P0)

```cpp
// css/CSSResolutionContext.h (cssmodel)
namespace WebCore {
class CSSToLengthConversionData; class FloatSize;
enum class CSSViewportUnitKind : uint8_t { Default, Small, Large, Dynamic };

// Facts that length resolution and calc() need from the style being built. Implemented only by the style layer
// (every implementer derives from Style::ResolutionContext, so style code may downcast). All calls are lazy.
class CSSResolutionContext : public AbstractCanMakeCheckedPtr {
public:
    virtual ~CSSResolutionContext() = default;
    virtual float usedZoom() const = 0;                          // today: m_style->usedZoom() when m_zoom is unset
    virtual bool evaluationTimeZoomEnabled() const = 0;
    virtual double resolveNonCalcLength(double, CSS::LengthUnit, const CSSToLengthConversionData&) const = 0;           // body: Style::computeNonCalcLengthDouble
    virtual double resolveUnzoomedNonCalcLength(double, CSS::LengthUnit, const CSSToLengthConversionData&) const = 0;   // body: computeUnzoomedNonCalcLengthDouble path
    virtual FloatSize viewportFactor(CSSViewportUnitKind) const = 0;   // records viewport-unit use first, as today
    virtual void setUsesContainerUnits() const = 0;
    // calc() functions; a context without a builder state returns what the old "no styleBuilderState()" branch returned
    virtual std::optional<unsigned> siblingCount() const = 0;
    virtual std::optional<unsigned> siblingIndex() const = 0;
    virtual std::optional<double> randomBaseValue(const CSSCalc::Random::Sharing&) const = 0;
    virtual std::optional<double> evaluateAnchor(const CSSCalc::Anchor&, const CSSCalc::EvaluationOptions&) const = 0;
    virtual std::optional<double> evaluateAnchorSize(const CSSCalc::AnchorSize&, const CSSCalc::EvaluationOptions&) const = 0;
    virtual void setCurrentPropertyInvalidAtComputedValueTime() const = 0;
};
// Owning variant for conversions that outlive their creator (tryCreateForNonStyleBuildingResolution).
class RefCountedCSSResolutionContext : public CSSResolutionContext, public AbstractRefCounted { };
}
// CSSToLengthConversionData keeps: CheckedPtr<const CSSResolutionContext> m_context; RefPtr<const RefCountedCSSResolutionContext> m_owner;
// std::optional<float> m_zoom; std::optional<CSSPropertyID> m_propertyToCompute; CSS::RangeZoomOptions m_rangeZoomOption.
// Implementers (style/StyleResolutionContexts.{h,cpp}): Style::BuilderResolutionContext (member of BuilderState),
// Style::ElementResolutionContext (ref-counted; holds RefPtr<const Element> and the three styles),
// Style::StyleResolutionContext (style + root/parent + RenderView, for ContainerQueryEvaluator, SizesAttributeParser, the em helper).
```

The exact calc signatures follow the code in `CSSCalcTree+Evaluation.cpp` and `+Simplification.cpp` (16 and 13 `styleBuilderState()` uses), and P0 copies them. `CSS::LengthUnit` and `CSSCalc::*` are cssmodel types.

```cpp
// css/CSSResourceSlot.h (cssmodel)
class CachedResource;   // transitional, D9: only the traversal callback type names it
class CSSResourceSlot : public AbstractRefCounted {   // released through the vtable: no CachedResourceHandle code in cssmodel
public:
    virtual ~CSSResourceSlot() = default;
    virtual bool traverseSubresources(NOESCAPE const Function<bool(const CachedResource&)>&) const = 0;
};

// css/StyleSheetContentsClient.h (cssmodel)
struct CSSImportRequest { String charset; bool isUserStyleSheet { false }; LoadedFromOpaqueSource loadedFromOpaqueSource; };
class CSSImportFetch : public CSSResourceSlot {
public:
    virtual URL url() const = 0;
    virtual bool isCORSSameOrigin() const = 0;
    virtual bool mimeTypeAllowedByNosniff() const = 0;
    virtual String sheetText(bool strictMIMETypeCheck, bool* hasValidMIMEType, bool* hasHTTPStatusOK) const = 0;
};
class CSSImportFetchClient : public AbstractCanMakeCheckedPtr {
public:
    virtual void importedSheetAvailable(const String& href, const URL& baseURL, ASCIILiteral charset, const CSSImportFetch&) = 0;
};
class StyleSheetContentsClient : public AbstractCanMakeCheckedPtr {
public:
    virtual bool hasOwner() const = 0;
    virtual URL completeURLForImport(const String&) const = 0;
    virtual bool isSameOriginRequest(const URL&) const = 0;
    virtual void reportStyleSheetNotParsed(StyleSheetRejection, const URL&) = 0;
    virtual bool ownerSheetLoaded() = 0;
    virtual void notifyLoadedSheetAndAllCriticalSubresources(bool errorOccurred) = 0;
    virtual void startLoadingDynamicSheet() = 0;
    virtual RefPtr<CSSImportFetch> requestImport(URL&&, const CSSImportRequest&, CSSImportFetchClient&) = 0;   // null = request failed
};
```

`LoadedFromOpaqueSource` is a Z1 allow-data header that S11 relocates to `webdata`. `StyleSheetRejection` is a new enum covering the three console-message cases of `parseAuthorStyleSheet`.

## 5. Gate measurement

"The css model crate closure contains no Document/Node/loader/Page" is four checks, all in a new `scripts/g2-gate.sh [--report-only]` (P0):

### 5.1 Link (integrated build)

`symbol-closure.py --seams` from the root set (section 0) against G2-F. P0 adds a `--forbid-dirs DIR,...` option to `symbol-closure.py`. It is additive and attributes symbols with the existing `group_of()`; `g1-gate.sh` does not change. The design measurement used a private copy of exactly this logic (`~/briefs/g2-files/g2measure.py`). The gate also reports the plain closure (`symbol-closure.py` without `--seams`).

**Pass:** 0 seams, and plain closure ≤ 6.0 MB (today: 160 seams, 22.51 MB). G1's `g1-css` PAGE count must not grow while G2 runs (289 at `75183424`; P0 re-measures the base).

Lead decision O2 also makes `g2-gate.sh` measure **resload** from the `CachedImage`, `CachedFont`, `CachedCSSStyleSheet` constructors and `~CachedResourceHandleBase`. It forbids the DOM/runtime/render/animation directories and the same style-resolution regex, plus the loading-runtime classes `FrameLoader`, `DocumentLoader`, `CachedResourceLoader`, `ResourceLoader`, `SubresourceLoader`, `LoaderStrategy`, `PlatformStrategies` and `LocalFrame`. The CachedResource family itself and cssmodel remain allowed as required by the layer order; no symbol allowlist is used. **Pass: zero resload seams** (its plain and cut closures are reported; no separate numeric size bound was assigned). The checked-in gate reproduces the saved reference graph's **50 seams / 2.72 MB after cuts**, as well as CSS's ten-root **162 seams / 4.43 MB after cuts**. G2's link gate fails if either component has forbidden seams.

### 5.2 Include (per translation unit)

`scripts/g2-model-includes.py` runs a per-TU dependency scan over the manifest's `.cpp` files. It uses the scan of `extract-native.py` with the cssparse flags file, so unified bundles do not mix model and CSSOM files the way Ninja's per-object records do (1.2). It fails on any header under `dom/`, `html/`, `svg/`, `xml/`, `page/`, `loader/`, `editing/`, `accessibility/`, `history/`, `rendering/`, `layout/`, `animation/`, or `style/` outside `style/values/**` and `style/calc/**`. There is no allowlist. Data headers that the model needs are moved (S9–S11), not allowed. **Pass:** 0 (today: 53 model files include upward directly; the transitive count is reported by P0).

### 5.3 Isolation (the crate)

Closing step Z grows `crates/cssparse`. It vendors the manifest TUs with `extract-native.py`, extends the shim (parse a stylesheet, parse a value, parse a selector list, serialize each) and its tests, and runs `scripts/check-isolation.sh cssparse 'WebCore::(Document|Node|Element|ContainerNode|Cached[A-Za-z]*|ResourceLoader|MemoryCache|Page|LocalFrame|Frame|Render[A-Za-z]*|FontCascade|Style::(Builder|BuilderState|ComputedStyle|Resolver|Scope))|Skia|SkCanvas' margen-wtf margen-build`. **Pass:** ISOLATION OK, 0 forbidden symbols, test binary size recorded.

### 5.4 Parity

Build the six Margen targets, then quick tier GREEN and F01–F28 after every package. Run the full tier after P1, P3 and at Z. `check-viewer.sh` and `check-phase1.sh` at Z. Golden lists unchanged.

Script changes: `symbol-closure.py` (`--forbid-dirs`, additive), new `g2-gate.sh`, new `g2-model-includes.py`, new `docs/cut/G2-cssmodel-sources.txt`. At Z: `g2-gate.sh` without `--report-only`, wired into `check-quick.sh` after G1's include check.

## 6. Order of work and G1 dependencies

Open G1 work (from `~/briefs/z-plan.md` and the branch file lists in `~/briefs/g2-files/g1-p{3,5}.files`): P3 (83 files, html plus shared interfaces), P5 (133 files: rendering/layout, `Document.cpp`, `css/ResourceRequester.h`, `CachedResourceLoader.h`, `Image.h`, `SVGImage`, `Sources.txt` end block), and Z3–Z10.

| G2 step | Waits for | Why |
|---|---|---|
| P0 interfaces, implementations, gate scripts | nothing (new files; `Sources.txt` additions in the css/style/loader-cache blocks only; P5 appends at the file end) | — |
| P1 resolution context | G2 P0 | — |
| P2 query split | G2 P0 (uses P1's data class; the two agree on P0's constructor API) | — |
| P3 value resources | G2 P0; Z6 coordination | Z6 edits `StyleCachedImage.cpp`/`StyleCrossfadeImage.cpp` (SVGImage edges). Decision O4 |
| P4 sheets and imports | G2 P0 | keeps the `CachedCSSStyleSheet` overloads for `HTMLLinkElement` (D9) |
| P5 parser and conversions | G2 P0 | — |
| P6 support singletons and names | G2 P0 | — |
| R relocation | G1 P5 (`rendering/**`, `Sources.txt`), Z8 (`ResourceRequester.h`, `StyleEnvironment.h`), Z9 (relocation convention, `layers.txt`, gate model lists) | header moves need the files free and one classification scheme |
| Z closing | G1 P3 (`HTMLLinkElement`, `HTMLStyleElement`), Z10, R, P1–P6 | removes D9 overloads; crate; gate |

G1's Z3 (`DocumentHost` load facts), Z4 (`ContentSecurityPolicy`, `PingLoader`, CORS; it adds `ResourceRequester::sendPing`), Z5, Z7 and Z10 do not touch G2's files. Z6 does: see O4.

## 7. What the current architecture cannot do as planned, and the refactor that makes it possible

1. **The CUT-PLAN forbidden set is too narrow.** With only Document/Node/loader/Page cut (measurement A), the model keeps `Style::Builder`, `ComputedStyle`, style images and `RenderView` reachable. Those pull fonts, images and paint back in, and they violate the rule of direction. **Refactor:** G2-F (section 0) with S1, S6 and S8. The bound stays ≤ 6 MB. Decision O1 asks the lead to record the wider set in CUT-PLAN.
2. **`CachedResourceHandle` cannot become an interface.** It is a non-virtual RAII base whose destructor calls `CachedResource::unregisterHandle`. `CachedResource` is its friend because it tracks the handles of a resource under revalidation (`m_handlesToRevalidate`) and swaps the resource behind each of them when revalidation completes. The template API has 58 uses in 36 files. **Refactor:** leave the handle in resload and put an opaque, vtable-released `CSSResourceSlot` into the values (S2). The slot owns the handle, so revalidation swapping and lifetime are unchanged.
3. **Feature schemas carry evaluation in their vtables.** Any parser that looks up a schema links every evaluator, and with them `Document`, `RenderView`, `Theme`, `Quirks` and `Style::Builder` (chains 3 and 4). **Refactor:** S6.
4. **The model points back at the CSSOM.** `StyleSheetContents` stores `CSSStyleSheet*` clients and walks to their owner node. **Refactor:** S3.
5. **Selectors are built from DOM names.** `QualifiedName` and the generated name tables live in `dom/`. **Refactor:** S9 (decision O3 for the target).
6. **`ThreadGlobalData` aggregates every subsystem's per-thread state** and destroys it inline. **Refactor:** S13.
7. **`css/` is four components, and unified bundles mix them**, so Ninja's per-object include records cannot measure the model. **Refactor:** the manifest (D1), a per-TU scan (5.2), and relocation into layer directories (R).
8. **CSS `path()` depends on SVG.** **Refactor:** S10.
9. **The model uses `rendering/style` and loader data headers.** **Refactor:** S11, after G1 P5.
10. **`resload` was not originally a gated component in CUT-PLAN.** Z1 nevertheless made G2 its relocation owner, and G2's interfaces make resload the implementer of cssmodel interfaces. The layer order becomes `cssmodel < resload < dom`. resload itself still reaches the loading runtime (50 seams: FrameLoader, ResourceLoader, CachedResourceLoader, SubresourceLoader, PlatformStrategies, LocalFrame) and SVG-as-image (`SVGImageCache`, Z6). **Refactor:** a loader-strategy interface owned by the runtime (CachedResource asks a `ResourceLoadDriver` to load; `CachedResourceLoader` implements it), and Z6's SVG image factory. Binding decision O2 adopts the G2 resload bound; P0 records it in CUT-PLAN and enforces it in g2-gate.sh. All 50 starting seams are solved within G2.
11. **`ResourceRequester` (G1 P0) sits in `css/` but is loader-typed.** After S2 and S4 no model code uses it. **Refactor:** it moves to resload in R, after Z8 reconciles its operations.
12. **`ShorthandSerializer` is shared by specified and computed serialization.** **Refactor:** S12.
13. **The pre-push hook allows only `g1-*`, `pkg-*` and `agent/*` branches.** G2 branches named `g2-*` cannot be pushed until the lead extends the hook (O5).

## 8. Lead decisions (resolved 2026-12-01)

- **O1.** Record G2-F (section 0) as the G2 forbidden set in CUT-PLAN, including style resolution, render and animation, with Style value types allowed per ARCHITECTURE-PHASE2. Recommended.
- **O2.** resload: (a) gate it in G2 (bound: no PAGE/DOM/render/style symbols, closure reported), adding a package for the load-driver interface after Z6; or (b) define a separate gate before G3. Recommended: (a), because G2 already relocates the family and implements its slots.
- **O3.** Target of `QualifiedName` and the name tables: (a) a new `webnames` crate below `tokenizers` (used by htmlparse's future tree builder and by cssmodel); or (b) inside `cssparse`. Recommended: (a).
- **O4.** Z6 vs G2 P3 on `StyleCachedImage.cpp`/`StyleCrossfadeImage.cpp`: (a) G2 P3 owns them now and Z6 rebases (Z6 is small and waits for Z-B anyway); or (b) P3 waits for Z6. Recommended: (a).
- **O5.** Extend the pre-push hook to allow `g2-*` branches (or name the branches `pkg-g2-*`). The briefs assume `g2-*`.
- **O6.** Crate naming: CUT-PLAN says "grows the `cssparse` crate", while ARCHITECTURE-PHASE2 lists `cssmodel` as a separate replaceability crate. Recommended: the native model grows inside `cssparse`, and `cssmodel` stays the neutral Rust model crate that ARCHITECTURE describes.
- **O7.** The `Sources.txt` additions in P0 (new TUs in the css, style and loader/cache blocks) are lead-owned edits under G1's shared-file rule. P5 only appends to the end block, so they merge without conflict.

Binding outcomes (supersede the recommendations above): O1 adopts G2-F and records its starting measurement in CUT-PLAN; O2 gates all 50 resload seams within G2; O3 selects the new `webnames` crate (recorded in ARCHITECTURE-PHASE2); O4 gives G2 P3 `StyleCachedImage.cpp` and `StyleCrossfadeImage.cpp`, with G1 Z6 rebasing onto it; O5 permits g2-* through g7-* pushes; O6 keeps `cssmodel` neutral and grows native `cssparse`; O7 approves P0's additions inside the existing Sources.txt blocks. G1 P3 has since merged at `639abaa7`; final P0 verification merges current rust-workspace first.

## Appendix: how it was measured

On the container, in `~/briefs/g2-files/`:

```sh
# graph cache from the current build (read-only use of g1-z2/build/g1)
python3 ~/projects/webcore-htmlcss-cut/scripts/symbol-closure.py --build ../g1-z2/build/g1 --src webkit \
  --cache ~/briefs/g2-files/graph.pkl --list 40 $(cat roots.txt)                  # plain closure: closure-css-now.txt
python3 g2measure.py graph.pkl ~/projects/webcore-htmlcss-cut/webkit D --roots $(cat roots.txt) \
  --forbid-dirs "$(cat fd-A.txt),WebCore/animation" --forbid-rx "$(cat style-rx.txt)"   # A.txt, B.txt, C.txt, D.txt likewise
python3 scripts/symbol-closure.py ... --why '^WebCore::Node::removedLastRef' $(cat roots.txt)   # chains in 1.1
python3 g2inc.py ~/projects/g1-z2/build/g1 --list      # inc-now.txt (Ninja deps, per object)
python3 g2direct.py <WebCore>  > direct-now.tsv        # direct includes per css file
python3 g2classify.py <WebCore> direct-now.tsv cssmodel-manifest-draft.txt
```

`g2measure.py` is `symbol-closure.py --seams` with two additions: forbidding by `group_of()` directory, and a per-directory breakdown of the closure after the cuts. P0 ports the first addition into `symbol-closure.py`.

## P0 deviations

- The existing `Style::ResolutionContext` in `StyleResolver.h` is a resolver input aggregate used by animation and style resolution. Naming the new abstract base that way breaks those callers. Its name is **`Style::LengthResolutionContext`**; all three implementers derive from it. P1 must use that name for style-side access.
- `RefCountedCSSResolutionContext` is the pure abstract ownership interface, separate from the checked `CSSResolutionContext` view, avoiding a diamond when `ElementResolutionContext` derives from `StyleResolutionContext`. Conversion data keeps the two views of the same object; release remains virtual and model-only. P1 must declare the owning ref before the checked view so destruction clears the checked pointer before releasing the last owning ref. The element context retains `RefPtr<const Element>` and the same three borrowed style pointers; builder root/parent pointers are captured at construction, while used zoom and font metrics remain lazy.
- `hasBuilderState()` preserves calc's early guards *before* evaluating random/calc-mix operands or anchor fallbacks. Anchor operations evaluate only the anchor; callers retain the original fallback and invalid-at-computed-value-time order. An additive `evaluateDouble(const CSSCalc::Child&, ...)` wrapper exposes the existing recursive evaluator for anchor percentage sides; the original function bodies/call sites remain unchanged in P0.
- `CSSImportFetch` also exposes `errorOccurred()`, `start()` and `stop()`. A request does not register its client: P4 must notify a dynamic-sheet owner, set loading, then start, preserving synchronous cache-hit callbacks. `CSSImportFetchClient` also derives from `AbstractRefCounted`: the loader adapter forwards temporary callback protection to both the fetch and original import-rule client. P4 must implement its ref/deref overrides and stop the fetch before destroying the client. Stop unregisters even if other slot references survive. The callback adapter stores a `CheckedRef<CSSImportFetchClient>` so destroying a client without stopping is diagnosed rather than using an unchecked reference.
- The optional `previousFetch` argument to `requestImport` is stopped **after request construction and initiator assignment, before the user-sheet options/fetch**, exactly where the old `StyleRuleImport` removes its client. P4 must pass its previous fetch rather than stopping it before requesting. P4 must first check `canRequestImports()` at the old document/host guard, before URL resolution and cycle checks, and return silently when false. With that precondition, a null `requestImport()` result means request failure. Cycle checks remain with P4 and precede this operation; request options and the defensive host check remain copied into resload.
- `CSSResourceSlot::kind()` distinguishes image, font, stylesheet and import-fetch slots. The resload image/font helpers use `RELEASE_ASSERT` on the kind before casting; the template permits only its three supported cached-resource types.
- The manifest keeps all 593 classified draft CSS files and the three new interface headers. Review corrected the previous agent's directory-wide Style additions: conversion-only implementations/helpers, length-resolution helpers, calc conversion and runtime image wrappers stay in style (the excluded files and reasons are recorded as manifest comments). Pure Style value/calc operations remain included; mixed TUs keep their pure portions and P1/P3/P5 plus R split the style-only operations before closing. No include allowlist is used. The initial overbroad scan (1,184 files / 474 TUs) was 347 violating TUs / 31,295 file-header pairs / 461 distinct forbidden headers; final P0 establishes the corrected-manifest baseline below.
- P0 rewrites **zero existing call sites**: old data/import/value entry points stay intact for P1–P6. The new adapters duplicate or delegate to the original operations until those packages move the bodies. Two new TUs are registered inside their existing loader/cache and style Sources.txt blocks; the end block is untouched.

The merged-tree evidence and the G1 STOP no-growth discrepancy are recorded below.

### P0 verification (merged tree, 2026-12-01)

Merged `origin/rust-workspace` `639abaa7` with merge commit `31306ce4` (no rebase or force push). Verification driver `build/p0-final-verify.sh` completed with exit 0. No pending build/test runs remain. New implementation: seven files (five headers/two TUs), eight existing C++/registration files extended; zero old call sites rewritten; no P0b commits. Entire PR: 23 files.

- Five new headers checked separately, with the normal `config.h` prefix; all five changed/new `.cpp` files also syntax-check: **10/10 OK**.
- Six targets: `margen_render margen_reftest margen_features margen_snapshot margen_drive margen_smoke`, **PASS**, build finished in 1151s. Exact tail:

```text
[286/292] Linking CXX static library lib/libWebCore.a
[287/292] Linking CXX executable bin/margen_render
[288/292] Linking CXX executable bin/margen_smoke
[289/292] Linking CXX executable bin/margen_reftest
[290/292] Linking CXX executable bin/margen_features
[291/292] Linking CXX executable bin/margen_snapshot
[292/292] Linking CXX executable bin/margen_drive
build finished in 1151s
```

- Deleted `build/reftests/manifest.jsonl` before **each** tier. Quick and full ratchets GREEN, 0 lost; all F01–F29 pass in both tiers. Golden lists, tolerances, harness and check scripts unchanged. Exact summaries:

```text
Quick:
golden: 480   current: 484   lost: 0   newly passing: 4
GREEN
--- full: 29 passing, 0 failing
golden: 29   current: 29   lost: 0   newly passing: 0
GREEN
QUICK TIER OK
Full:
golden: 14876   current: 14982   lost: 0   newly passing: 106
GREEN
--- full: 29 passing, 0 failing
golden: 29   current: 29   lost: 0   newly passing: 0
GREEN
FULL TIER OK
```

| Measurement | Reference / before | Final P0 baseline |
|---|---|---|
| G2 CSS, ten roots | 162 seams; 22.51 MB plain; 4.43 MB after cuts | 162 seams; 22.52 MB plain; 4.42 MB after cuts |
| G2 resload | 50 seams; 22.51 MB plain; 2.72 MB after cuts | 50 seams; 22.52 MB plain; 2.71 MB after cuts |
| P0-owned model-source seams | 2 | 2: `AnchorPositionEvaluator` 1, `BuilderState` 1 (existing evaluator; P1 owns the rewrite) |
| Model include scan | Overbroad carried-over manifest: 347/474 TUs, 31,295 file/header pairs, 461 distinct headers | Corrected 1,106-file / 408-TU manifest: 282/408 TUs, 23,059 file/header pairs, 461 distinct headers |
| P0-owned manifest inputs (three interface headers plus calc evaluation TU) | 2/4 files, 102 pairs, 101 distinct headers | 2/4 files, 101 pairs, 100 distinct headers |
| G1 CSS PAGE | 141 on the merged base | 141 (unchanged) |
| G1 CSS STOP | 354 on the merged base | 374 (**+20; discrepancy below**) |

P0's new `CSSResolutionContext.h` and `CSSResourceSlot.h` each have **zero** upward includes; `StyleSheetContentsClient.h` has one (`LoadedFromOpaqueSource.h`, R's data-header relocation); the existing calc evaluator has 100. G2 remains RED as expected for its initial interface package: P1–P6, R/Z and the resload load-driver work own the remaining cuts. Manifest reclassification is not claimed as removal of coupling; mixed-file upward dependencies remain measured.

**Verification discrepancy requiring lead review:** the brief's literal requirement that *all* G1 CSS counts remain unchanged is not met. The design's section 5.1 PAGE ratchet is met (141 → 141). STOP rises 354 → 374: `CachedResourceHandleBase` 218 → 232, `CachedResource` 59 → 63, `CachedCSSStyleSheet` 5 → 7; other STOP classes are unchanged. Comparing seam lists shows 21 added edges, all from the new `CachedCSSImportFetch`/`requestCSSImport` implementations in resload, and one old `Style::filterBlend` handle-constructor edge absent in the rebuilt graph (net +20). These adapters coexist with the old callers by the P0-only-additions rule. No G1 regex/output, old call site or golden is changed to conceal this diagnostic. The new implementation adds no G2 model seams (162 → 162). This STOP no-growth discrepancy is explicitly handed to the lead; it is not represented as a passing criterion.


### PR #11 review fixes (2026-12-01)

Findings 2–5 are addressed in separate commits: `be5f8300` (P0b import eligibility contract), `1529de8d` (checked callback client reference), `aa4fe49a` (P0b resource kinds and release-checked casts), and `5546837f` (lead confirmation of the layer direction). Zero existing import/value call sites rewritten. Finding 1 remains the lead-owned G1 STOP classification follow-up; `g1-gate.sh` is unchanged.

`git fetch origin && git merge origin/rust-workspace` reported already up to date at `639abaa7`. Verification driver `build/pr11-fixes-verify.sh` completed with exit 0:

- All six Margen targets built successfully in 618s (74 steps, ending with all six executables linked); five standalone headers and five changed/new C++ files passed syntax checks, 10/10.
- Fresh manifest before each tier. Quick: golden 480, current 484, lost 0, newly passing 4, GREEN. Full: golden 14876, current 14982, lost 0, newly passing 106, GREEN. Both feature runs: 29 passing, 0 failing, GREEN.
- G2 before/after unchanged: CSS 162 seams, 22.52 MB plain, 4.42 MB after cuts; resload 50 seams, 22.52 MB plain, 2.71 MB after cuts. Existing P0-owned model-source seams remain 2 (AnchorPositionEvaluator 1 and BuilderState 1).
- Include before/after unchanged: 282/408 TUs, 23059 file/header violations, 461 distinct forbidden headers. P0-owned manifest inputs: 2/4 files, 101 pairs, 100 distinct headers. CSSResourceSlot and CSSResolutionContext still have zero upward includes; StyleSheetContentsClient still has only LoadedFromOpaqueSource.
- G1 CSS PAGE 141 and STOP 374, both unchanged from the reviewed head. G2 remains RED at its initial package baseline; these review fixes add no seams or include violations. No golden, tolerance, harness, or check-script changes.

## R results (2026-12-02)

Package R relocated the shared headers and sources into the directories of their layers (S9 to S11, D1, the resload family, and the 19 `page/` allowlist entries); the full record, the path map (`docs/cut/G2-R-moves.tsv`), the reclassifications and the handoffs are in `docs/cut/G2-R-relocation.md`. `scripts/g2-gate.sh --report-only` on the merged tree, against the base fcb5bed1:

| | before | after |
|---|---|---|
| G2 css seams (plain closure / after cuts) | 37 (4.20 MB / 4.01 MB) | 0 (4.19 MB / 4.19 MB) |
| G2 resload seams (plain closure / after cuts) | 45 (22.54 MB / 2.71 MB) | 43 (22.56 MB / 2.67 MB) |
| model include scan: violating files, file-header pairs, distinct headers (same files and same forbidden set as at the base) | 213 of 408, 16,871, 336 | 204 of 426, 16,017, 307 |
| model include scan: violations into the css components that left `css/` (CSSOM, font runtime, selector matching, query evaluation) | not counted | 1,242 pairs, 48 headers (G2 Z) |

The model is now a set of directories (`css/` without `css/scripts/`, `style/values/`, `style/calc/`, minus the style images and the recorded style-only files), and `g2-model-includes.py` checks the manifest against it. The 14 QualifiedName seams, the 13 SVG path data seams and the 10 `rendering/style` seams are gone; the generated name tables count as the webnames crate.

## Z results (2026-12-08)

Closing package Z (branch `g2-z`). `scripts/g2-gate.sh` (strict) exits 0 and is wired into `check-quick.sh`: zero css seams, plain closure 4.19 MB (bound 6 MB), model include scan zero, `scripts/check-isolation.sh cssparse` OK. **resload is not at zero**: it is recorded as the handoff that G2 package Z item 6 allows (`docs/cut/G2-resload-handoff.md`), and the gate fails if its 33 seams grow (Z solved rows 1, 7 and 8 of the inventory: 43 to 33). Decision O2 (all resload seams solved in G2) is therefore **not met**; the load-driver package named in that note closes it.

| | before Z (merged base, `build/g2-gate-before.log`) | after Z |
|---|---|---|
| G2 css seams (plain closure / after cuts) | 0 (4.19 MB / 4.19 MB) | 0 (4.19 MB / 4.19 MB) |
| G2 resload seams (plain closure / after cuts) | 43 (22.59 MB / 2.67 MB) | 33 (22.62 MB / 2.71 MB), handoff ceiling |
| model include scan: violating files, file/header pairs, distinct headers | 206 of 426, 17,995, 361 | **0 of 425, 0, 0** |
| of which into the relocated CSSOM, font runtime, selector and query directories | 1,242 pairs, 48 headers (R baseline) | 0 |
| `scripts/g1-gate.sh` | exit 0, 0 violations | exit 0, 0 violations, 249 lower-layer objects (G2 boundary: 12 pairs into 7 headers, reported) |
| `crates/cssparse` | tokenizer, 44 vendored files | parser and serializer, 457 translation units, 1,403 vendored files (10.8 MB); isolation test binary 6.6 MB, 0 forbidden symbols |

What Z changed:

- **Include scan 17,995 to 0.** Eighty unused upward includes were deleted (each deletion checked by a syntax check of its TU). BuilderState conversions of 25 style value TUs moved to `style/conversion/*+Conversion.cpp`; `StylePrimitiveNumericTypes+Conversions.h` no longer includes `StyleBuilderState.h` (its BuilderState reads are out of line in `style/conversion/StyleConversionData+BuilderState.cpp`). `MutableStyleProperties` owns its CSSOM wrapper through `css/CSSOMWrapperHandle.h` (accessors in `dom/cssom/StyleProperties+CSSOM.cpp`); `CSS::SerializationContext` keeps the per-style-sheet replacement URLs behind `StyleSheetReplacementURLs` (`dom/cssom/CSSSerializationContext+CSSOM.cpp`); `toCounterStyleSystemEnum` lives in the model; the font-format/font-tech queries of `@supports` go through `platform/graphics/FontFormatSupport.h`. Moves (`docs/cut/G2-Z-moves.tsv`): `DeprecatedGlobalSettings` to `platform/`, `PseudoElementIdentifier`, `ScopedName` and `StyleScopeOrdinal` to `style/values/`, `CSSRegisteredCounterStyle` to `style/fonts/`.
- **cssparse grows (O6).** `scripts/native/cssparse.sources` lists the 425 model TUs, the generated property, value, colour and selector tables, the name tables (QualifiedName and its cache) and the platform sources the link needs (colour conversion and serialization, timers, thread globals). The Rust API is `parse_value`, `parse_declarations`, `parse_selector_list` and `parse_stylesheet`; the tests assert WebKit's own serialization. WebCore atoms belong to their thread, so one engine thread serves every call and plays the main thread. Building the crate standalone found three things the unified engine build hid, all fixed in the engine sources: files that compiled only through an earlier bundle include, `StyleRuleBase` destruction living in a CSSOM translation unit, and a font-backend include in two parsers.
- **PR #18 follow-ups (1) to (7)** are in the style layer (commits `baa3028c`, `b117ce00`). **Transitional removal:** the D9 `CachedCSSStyleSheet` overloads of `StyleSheetContents` are deleted, `HTMLLinkElement` parses through the import fetch (`55ae830a`).
- **Tooling:** `extract-native.py` forwards a generated header exported twice to its DerivedSources original; `vendor-crates.sh` honours `BUILD_DIR`; `margen-build` keeps PAL's directory off the quoted-include path and adds the vendored Skia header root; `check-isolation.sh` no longer dies of SIGPIPE on its class listing.

Not done in Z, with owners:

- **resload (33 seams; rows 2 to 6 of the inventory):** the load-driver package, `docs/cut/G2-resload-handoff.md` (lead, after G1 Z6).
- **SV2's G2-owned seams (9): closed in Z on the merged SV2.** `SVGLengthContext` reads the element style through the SVG style layer (`DOMSVGStyleLayer` length operations: conversion data, `computeNonCalcLength`, x-height; null-layer absolute units; the P0b commits `2bea3dfe` and `e6f7c7d1`, mechanical caller handoff `0cb04455`), which removes the `computeNonCalcLength`, `cssConversionData` and two `metricsOfPrimaryFont` seams. The five `valueForSizeType` instantiations referenced `UnevaluatedCalculation<...>::range` (a `static constexpr` member bound to a by-value parameter, emitted as a weak data symbol in every user TU); `UnevaluatedCalculation::evaluate` now passes the range through a `consteval` accessor. `scripts/g3-gate.sh` on the merged tree: the svgdom list has 0 `SVGLengthContext` seams and 33 seams in all (38 before). The G3 gate is still RED for its own seams (G3 Z).
- **webnames crate (O3):** QualifiedName and the generated name tables are vendored inside cssparse for now; extracting them into `crates/webnames` is the remaining step of O3.
- **`g3-d3` merge: done.** `StyleScopeOrdinal.h` stays in `style/values/` (the model's `ScopedName.h` includes it); D3's stylesheet-owner edits to `HTMLLinkElement`, `HTMLStyleElement` and `StyledElement` are kept as merged. `Headers.cmake` took both sides in the merge of origin/rust-workspace (G4 P6 added `style/InlineTextBoxStyle.h`).\n# G2 design: the css model as its own crate

Status: G2 P0 implementation, 2026-12-01; P1–P6 consume the interfaces added here. This document covers gate G2 of `docs/CUT-PLAN.md`: stylesheet, rule, selector and value parsing work without `Document`/`Node`/loader/`Page`, and the `cssparse` crate grows from the tokenizer to stylesheets. The package briefs are in `docs/cut/G2-packages.md`. The layering rule is the one in CUT-PLAN: `support < tokenizers < cssmodel < dom < style < render < paint < pagerun`. The Scope rule (2026-11-25) applies: every coupling found here has an owner and a structural fix. None is allowlisted and no component is merged into another.

Measurements were taken on 2026-12-01 from the build `g1-z2/build/g1`. It was built from `8cd95bdb`, whose tree is identical to `rust-workspace` `f65b19c8` (`git diff 8cd95bdb f65b19c8` is empty): P0, P1, P2, P4, P6, P7, P8, Z1 and Z2 are merged. P3 (`g1-p3`, PR #10) and P5 (`g1-p5`, PR #5) are open. The measuring scripts and their raw output are on the container in `~/briefs/g2-files/` (appendix).

## 0. What G2 measures

G1 measured the css component with two roots and a forbidden set of PAGE ∪ STOP. G2 needs a wider root set and a wider forbidden set, for two reasons. A css model that reaches `Style::BuilderState`, `RenderView` or `Element` is not standalone under the rule of direction. And G1's STOP set (the `CachedResource` family) is exactly what G2 removes.

**Roots** (the css model's entry points): `CSSParser::parseStyleSheet`, `parseValue`, `parseDeclarationList`, `parseCustomPropertyValue`, `parseRule`, `CSSSelectorParser::parseSelectorList`, `StyleSheetContents::parseString`. P0 adds the serializers (`StyleProperties::asText`, `CSSSelectorList::selectorsText`, `CSSValue::cssText`) and re-measures. `ShorthandSerializer` is expected to bring in `Style::Extractor` (S12).

**Forbidden set** (G2-F). Symbols are attributed to a directory by `symbol-closure.py`'s own `group_of()`:

| Group | Contents |
|---|---|
| DOM | directories `dom`, `html` (+`parser`, `shadow`), `svg`, `xml`, `editing`, `accessibility`, `history` |
| Runtime and loader | `page`, `loader` (all of it, including the `loader/cache` CachedResource family), i.e. G1's PAGE ∪ STOP |
| Render | `rendering` (+`svg`, `updating`, `line`, `style`, `shapes`), `layout` |
| Animation | `animation` |
| Style resolution | regex: `Style::` resolution and style-image classes (`Builder`, `BuilderState`, `BuilderContext`, `ComputedStyle*`, `MatchResult*`, `Resolver`, `Scope`, `TreeResolver`, `Update`, `RuleSet*`, `PropertyCascade`, `SubstitutionResolver`, `CustomPropertyRegistry`, `Extractor*`, `Adjuster`, `PendingResources`, `AnchorPositionEvaluator`, `ContainerQueryEvaluator`, `IfConditionEvaluator`, `CustomFunctionRegistry`, the style images `Image`, `CachedImage`, `CrossfadeImage`, `FilterImage`, `GeneratedImage`, `GradientImage`, `ImageSet`, `MultiImage`, `CursorImage`, `NamedImage`, `PaintImage`, `ColorImage`, `InvalidImage`, `FilterReference`, the `*Data` style storage, `Styleable`, `MediaQueryEvaluator`) — the exact regex is `~/briefs/g2-files/style-rx.txt` |

`Style::` **value types** (`style/values/**` and `style/calc/**` types such as `Style::Length`, `Style::Color`, `Style::Calculation`) are not forbidden. `docs/ARCHITECTURE-PHASE2.md` places them inside the css component ("`Style` value types 191 (these belong inside the component, not foreign)"). Section 3 explains how the conversion code that is mixed into the same files is separated.

## 1. Measured starting point

### 1.1 Link closure

| Measurement (7 roots) | Seams (cut edges) | Closure |
|---|---|---|
| Plain closure, nothing cut | – | **22.51 MB** of 31.3 MB (71.9 %) — the css roots still reach the whole engine |
| A: CUT-PLAN set literally (DOM + runtime/loader + render forbidden, style allowed) | 352 | 5.91 MB after cuts |
| B: A + `style/` and `animation/` by directory | 450 | 5.50 MB (leaks: `group_of()` files `Style::FilterImage`/`GeneratedImage`/`GradientImage` under `platform/graphics` because those basenames also exist there; the paint stack then comes back in) |
| C: A + the whole `Style::` namespace | 165 | 3.79 MB |
| **D: G2-F (section 0), the proposed gate set** | **160** | **4.32 MB** |

The G2 bound is "≤ 6 MB". With every seam of D cut, the closure is 4.32 MB, so the bound is reachable without trimming the model itself. A only looks close to the bound (5.91 MB), because it lets the css model keep `Style::Builder*`, style images, `ComputedStyle` and through them fonts, images and paint.

Seams of D by target (what the css model must stop reaching), 160 edges:

| Target | Edges | Main sources |
|---|---|---|
| `Style::BuilderState` 15, `Style::Builder` 7, `ComputedStyle(Base)` 14, `MatchResult` 3, `AnchorPositionEvaluator` 3, `ContainerQueryEvaluator` 1, `adjustValueForPageZoom` 1 | 42 (style) | calc evaluation/simplification (`CSSCalc::simplify`, `evaluateWithoutFallback`, `resolveRandomBaseValue`), `CSSToLengthConversionData::*ViewportFactor`, `Style::computeNonCalcLengthDouble`, CQ `StyleFeatureSchema::evaluate*` |
| `QualifiedName` 14 | dom | `CSSSelector`, `MutableCSSSelector`, `CSSSelectorParser::consume*`, `CSSParser::parsePageSelector` |
| `Node` 8 (all `Node::removedLastRef`), `Document` 8, `RegisteredEventListener` 1, `Quirks` 4 | dom | `~CSSToLengthConversionData` (holds `RefPtr<const Element>`), `StyleSheetContents::checkLoaded/startLoadingDynamicSheet/parseAuthorStyleSheet` (`RefPtr<Node>` owner), `StyleRuleImport::requestStyleSheet` (`Document::ensureResourceRequester`, `encodingParseURL`), MQ hover/pointer/orientation evaluation (`Document::ensureQuirks`), `~CSSFontFaceSrcLocalValue` (`WeakPtr<SVGFontFaceElement, WeakPtrImplWithEventTargetData>`) |
| `CachedResource*`, `CachedResourceClient`, `CachedStyleSheetClient`, `CachedCSSStyleSheet`, `CachedResourceRequest*`, `ResourceLoaderOptions`, `CrossOriginEmbedderPolicy`, `CachedResourceHandleBase` | 27 (loader) | `StyleRuleImport` (request, client vtable, destructor), `StyleSheetContents::parseAuthorStyleSheet/notifyLoadedSheet`, `~CachedResourceHandleBase` (image/font values), `ThreadGlobalData` (`CachedResourceRequestInitiatorTypes`), `ResourceRequester::defaultOptions` |
| `RenderView` 11, `RenderElement` 2, `RenderLayerCompositor` 1, `FrameView` 2 | 22 (rendering) | viewport units in `CSSToLengthConversionData`/`StyleLengthResolution`, MQ `transform-3d`/size features, CQ size features, `screenDepth(Widget*)` |
| `GridSpan` 6, `GridArea` 2 | 8 (rendering/style) | `CSS::addRow`, grid-template serialization |
| `SVGPathByteStream` 11, `buildSVGPathByteStreamFromString`, `buildStringFromByteStream` | 13 (svg) | `path()` in basic shapes and `d` |
| `SecurityOrigin` 2, `SecurityContext` 1, `OriginAccessPatterns`/`UserContentURLPattern` 4 | 6 (page) | import same-origin checks, `OriginAccessPatternsForWebProcess` |

Representative chains (`symbol-closure.py --why`, full graph, no cuts):

1. `parseStyleSheet → StyleSheetContents::parserAppendRule → StyleRuleImport::requestStyleSheet → Document::ensureResourceRequester` (and `→ StyleSheetContents::startLoadingDynamicSheet → Node::removedLastRef`).
2. `parseRule → consumeFontFeatureValuesRuleBlock → CSS::UnevaluatedCalcBase::evaluateDeprecated → CSSCalc::Value::doubleValue(NoConversionDataRequiredToken) → ~CSSToLengthConversionData → Node::removedLastRef`: a parse-time calc evaluation reaches the DOM through the destructor of an empty optional.
3. `consumeContainerRule → ContainerQueryParser → NeverDestroyed<CQ::Features::StyleFeatureSchema> → vtable → StyleFeatureSchema::evaluate → Style::Builder::resolveCustomPropertyForContainerQueries → … → Style::BuilderState::createStyleImage → CSSImageValue::createStyleImage → Style::CachedImage → CachedImage::currentFrameKnownToBeOpaque`. The same path continues through `BuilderState::updateFont → Document::ensureFontSelector → CSSFontSelector → CSSFontFaceSource::load → CachedFont`. The media/container-query **parser** pulls in all of evaluation, because each feature schema's vtable carries its `evaluate()`.
4. `consumeMediaRule → MQ::Features::allSchemas() → colorFeatureSchema evaluate → screenDepthPerComponent(Widget*) → FrameView::hostWindow`, and `prefersContrast → Theme::singleton()`.
5. `requestStyleSheet → threadGlobalDataSlow → ThreadGlobalData::~ThreadGlobalData → FontCache::~FontCache` (and `MainThreadSharedTimer`, `EventNames`): the per-thread singleton destroys every subsystem's cache inline.

### 1.2 Include closure

Counted from Ninja's dependency records of the same build (`~/briefs/g2-files/g2inc.py`). There are 45 active objects with css sources (unified bundles over 359 `css/**/*.cpp`). Objects that include at least one header of an upper layer: dom 43 (147 distinct headers), loader 39 (49), page 37 (39), rendering 36 (74), style resolution 35 (84), animation 35, editing 33, svg 27 (81), html 21 (38). Per object this cannot be attributed: a bundle mixes model files with CSSOM files.

Direct includes per file (`g2direct.py`, plain `#include` scan): 153 of 856 `css/**` files include an upper-layer header directly (dom 99, style 54, rendering 19, loader 19, html 6, page 6, svg 5). Classified as in section 3, the **model** has 593 files (241 `.cpp`), and 53 of them include upward. The other 100 are CSSOM (69 of 213 files), font runtime (10 of 17), selector matching (5 of 5), evaluation (5 of 11) and generator fixtures under `css/scripts/test` (11 of 17). The 53 model files and their owners are in `~/briefs/g2-files/cssmodel-manifest-draft.txt`. Every one of them has an owning package in `G2-packages.md`.

### 1.3 The resource family (`resload`)

`docs/cut/G1-data-headers.md` (Z1) proposes a `resload` crate for the CachedResource family and makes G2 the relocation owner. Measured the same way from `CachedImage`/`CachedCSSStyleSheet`/`CachedFont` construction and `~CachedResourceHandleBase`, with DOM, runtime (FrameLoader, DocumentLoader, CachedResourceLoader, ResourceLoader, SubresourceLoader, LoaderStrategy, PlatformStrategies, LocalFrame, Page), render, animation and style resolution forbidden: 50 seams, 2.72 MB after cuts. Targets: `SVGImageCache` 7 (Z6), `FrameLoader` 4, `ResourceLoader` 4, `CachedResourceLoader` 2, `PlatformStrategies` 2, `SubresourceLoader` 1, `LocalFrame` 1 (the loading runtime), `HTMLMetaCharsetParser` 5 (TextResourceDecoder), `RegisteredEventListener`/`EventListenerMap` 6, `QualifiedName` 2, `CSSSelector`/`CSSFontFaceSrcLocalValue` (downward, resload → cssmodel, through the parsed-sheet cache). Section 7, item 10 covers what this means for G2.

## 2. Decisions

- **D1. The css model is a set of translation units, not the `css/` directory.** `css/` contains four components: the model (parser, values, rules, selectors, stylesheet contents, calc trees, query *syntax*), CSSOM wrappers (dom level), font loading runtime (style level), and selector matching and query evaluation (style level). G2 classifies every file in a manifest, `docs/cut/G2-cssmodel-sources.txt` (draft: `~/briefs/g2-files/cssmodel-manifest-draft.txt`). Files move into directories that match their layer only in the relocation package R, once `Sources.txt` and `layers.txt` are free (section 6). Until then classification is by manifest, as P8 did for the D5 models.
- **D2. Style value types belong to cssmodel; conversion does not.** `Style::` value types and their CSS-only operations (serialization, blending of values, calc trees) are in the model. Anything that needs a `Style::BuilderState`, `ComputedStyle`, element or renderer belongs to the style layer: `ToStyle` conversions, `createStyleImage`, typed custom-property computation, container and anchor evaluation, and length resolution against a style. Where one file mixes both, the conversion half moves to a style-side `+Conversion` file. That is WebKit's existing naming pattern (`StyleCalculationTree+Conversion.cpp`).
- **D3. The model reaches style facts through one abstract context.** `CSSResolutionContext` (cssmodel, S1) replaces the `ComputedStyle*`, `RenderView*`, `RefPtr<const Element>` and `CheckedPtr<Style::BuilderState>` members of `CSSToLengthConversionData`. Every fact that is read lazily today stays lazy (a context call), so evaluation order and font loading do not change.
- **D4. Values hold loaded resources as opaque slots.** `CSSResourceSlot` (cssmodel, S2) is an abstract, reference-counted object destroyed through its vtable. `resload` implements it around the unchanged `CachedResourceHandle<T>`. The CUT-PLAN wording ("`CachedResourceHandle` becomes an interface") cannot be implemented literally (section 7, item 2).
- **D5. Stylesheet contents talk to their owners through `StyleSheetContentsClient`.** The client (cssmodel, S3) replaces `Vector<CSSStyleSheet*> m_clients`, `singleOwnerNode()` and `singleOwnerDocument()` inside the model. `CSSStyleSheet` (CSSOM) implements it by forwarding to its owner node and document. `@import` fetches go through the client and return a `CSSImportFetch` slot (S4).
- **D6. Query syntax and query evaluation are split.** Feature schemas become data in cssmodel: name, type, value type, identifiers, dependencies, and a stable feature id. Evaluation functions are a style-layer table indexed by feature id (S6). A parse-only user gets `EvaluationResult::Unknown`, which is today's base-class result.
- **D7. Names and small value headers that the model needs move below it.** `QualifiedName` and the generated name tables, the SVG path-data utilities, and the `rendering/style` value headers used by the model (`RenderStyleConstants.h`, `GridSpan.h`, `GridArea.h`) move below cssmodel. Each move is a `git mv` with the same basename, so includers do not change. They are done in package R, after P5 (G1) frees `rendering/**` and `Sources.txt` (S9–S11).
- **D8. Interfaces follow G1's D11:** pure abstract, no data, no out-of-line non-virtual members, forward-declared types only, `AbstractRefCounted`/`AbstractCanMakeCheckedPtr` bases as available in this WTF revision. The single home for a cssmodel interface is `css/`.
- **D9. Transitional overloads are allowed only where a caller is in an open G1 package's files.** `parseAuthorStyleSheet(const CachedCSSStyleSheet*, const SecurityOrigin*)` (caller `HTMLLinkElement.cpp`, P3) and the `traverseSubresources(Function<bool(const CachedResource&)>)` signature (callers `HTMLLinkElement`/`HTMLStyleElement`, P3) stay until G1 P3 merges. Closing step Z removes them. Each is listed in the package's handback.

## 3. The crate boundary

| Component | Files (draft classification) | Layer and target crate |
|---|---|---|
| cssmodel | 593 files: `css/parser/**` except `SizesAttributeParser`; `css/calc/**`; `css/values/**`; `css/query/` syntax (`GenericMediaQueryParser`, `MediaQueryParser`, `ContainerQueryParser`, `MediaQuery.h`, `ContainerQuery`, `GenericMediaQueryTypes.h`, `GenericMediaQuerySerialization`, feature schemas after S6); `CSSValue` and every `CSS*Value`; `StyleProperties`/`Mutable`/`Immutable`; `StyleRule*`; `StyleSheetContents`; `CSSSelector*`/`MutableCSSSelector`; `CSSParserContext`; `CSSProperty*`; `CSSVariableData`, `CSSCustomPropertyValue`; `CSSToLengthConversionData` (after S1); `ShorthandSerializer` (specified half, S12); plus `style/values/**` and `style/calc/**` value types (D2) | `cssmodel`, physically grown inside `crates/cssparse` (the CUT-PLAN name) |
| CSSOM | 213 files: `typedom/**`, `deprecated-cssom/**`, `CSSStyleSheet`, `CSSRule`/`CSSRuleList` and every `CSS*Rule` wrapper, `*Descriptors`, `CSSStyleDeclaration`, `CSSStyleProperties`, `PropertySetCSS*`, `CSSComputedStyleDeclaration`, `StyleSheet(List)`, `MediaList`, `MediaQueryList(Event)`, `DOMCSS*`, `DOMMatrix*`, `StyleMedia`, `StyleAttributeMutationScope` | dom (crate `domtree`, relocated to `dom/cssom/` in R) |
| font runtime | `CSSFontFace`, `CSSFontFaceSet`, `CSSFontFaceSource`, `CSSFontSelector`, `CSSSegmentedFontFace(Cache)`, `FontFace`, `FontFaceSet`, `CSSCounterStyleRegistry` | style (`cssstyle`, `style/fonts/` in R) |
| selector matching | `SelectorChecker`, `SelectorCheckerTestFunctions`, `SelectorFilter` | style (`style/selectors/` in R) |
| evaluation | `query/MediaQueryEvaluator`, `GenericMediaQueryEvaluator`, the evaluation half of `*QueryFeatures` (S6), `MediaQueryMatcher`, `parser/SizesAttributeParser`, the style-side resolution contexts | style (`style/query/` in R) |
| G1 interfaces now in `css/` | `ResourceRequester.h` (all signatures are loader types), `StyleEnvironment.h` | after G2 no model code uses them: `ResourceRequester` moves to resload (`loader/cache/`), and `StyleEnvironment` moves to `style/` (R, after Z8) |

The manifest is checked in both directions: the include check (5.2) runs over exactly the manifest's TUs, and the isolation build (5.3) vendors exactly those TUs. A missing TU fails the isolation link, and an extra one fails the include check.

## 4. Seams and their solutions

Each row names the interface or restructuring, the package that owns it (`docs/cut/G2-packages.md`) and the behaviour that must be preserved.

| # | Seam (measured) | Solution | Owner | Behaviour to preserve |
|---|---|---|---|---|
| S1 | `CSSToLengthConversionData` holds `ComputedStyle*`×3, `RenderView*`, `RefPtr<const Element>`, `CheckedPtr<Style::BuilderState>`. Its destructor reaches `Node::removedLastRef`, viewport factors reach `RenderView`, calc reaches `BuilderState` (sibling-index/count, random, anchor, anchor-size, invalid-at-computed-value-time) and `AnchorPositionEvaluator` | `css/CSSResolutionContext.h` (below). The data keeps `m_zoom`, `m_propertyToCompute`, `m_rangeZoomOption` and a context pointer (+ optional owning ref). Style-only accessors (`style()`, `rootStyle()`, `parentStyle()`, `renderView()`, `elementForContainerUnitResolution()`, `styleBuilderState()`, `fontCascadeForFontUnits()`) leave the class. Style code obtains them from the concrete `Style::ResolutionContext` with a checked downcast | P0 (interface and the three style implementations), P1 (rewrite of the data class, calc, `CSSPrimitiveValue`, length resolution, construction sites) | lazy reads stay lazy (font metrics may load fonts; `usedZoom()` is read from the live style); `setUsesViewportUnits()` is called before the `RenderView` null check; a missing builder state yields the same `nullopt`/fallback as today in each calc function; `tryCreateForNonStyleBuildingResolution` keeps the element alive for the life of every copy |
| S2 | `CSSImageValue::m_cachedImage` (`optional<CachedResourceHandle<CachedImage>>`), `CSSFontFaceSrcResourceValue::m_cachedFont`; `~CachedResourceHandleBase → CachedResource::unregisterHandle`; `loadImage(ResourceRequester&)`, `fontLoadRequest(ScriptExecutionContext&)`, `knownToBeOpaque(RenderElement&)`, `createStyleImage(BuilderState&)` on 11 value classes | `css/CSSResourceSlot.h`; values store `RefPtr<CSSResourceSlot>` and a `loadRequested` bit (the `optional` meant "attempted"). `resload` implements `CachedResourceSlot<T>` around the existing handle (`loader/cache/CachedResourceSlot.h`), plus helpers `cachedImage(const CSSImageValue&)` and `cachedFont(...)`. Loading, opacity and style-image creation move to style (`Style::loadImage(CSSImageValue&, ResourceRequester&, options)`, `Style::createStyleImage(const CSS*Value&, const BuilderState&)`) and to the font runtime (`CSSFontFace`). The `SVGFontFaceElement` back-reference becomes a `WeakPtr` to a cssmodel interface `CSSFontFaceElementReference` that the element implements | P0 (slot interface and resload implementation), P3 (values, style images, font runtime, SVG font-face element) | one load per value, as today (the slot is shared by every `Style::CachedImage` created from the value); handle lifetime equals value lifetime (the slot owns the handle, so revalidation still swaps the resource behind it); `traverseSubresources` visits the same resources in the same order |
| S3 | `StyleSheetContents::m_clients` (`CSSStyleSheet*`), `singleOwnerNode()`/`singleOwnerDocument()` (`checkLoaded`, `startLoadingDynamicSheet`, console messages, import requests) | `css/StyleSheetContentsClient.h`: `hasOwner`, `completeURLForImport` (= `Document::encodingParseURL`), `isSameOriginRequest(URL)` (= `securityOrigin()->canRequest(url, OriginAccessPatternsForWebProcess::singleton())`), `reportStyleSheetNotParsed(reason, url)`, `ownerSheetLoaded()` (= `ownerNode->sheetLoaded()`), `notifyLoadedSheetAndAllCriticalSubresources(bool)`, `startLoadingDynamicSheet()`, `requestImport(...)`. `CSSStyleSheet` implements it | P0 (interface and `CSSStyleSheet` implementation), P4 (rewrite of `StyleSheetContents`) | "single owner" is still the root's first client with the same assert; `checkLoaded` order (parent first, then owner); every console message text unchanged |
| S4 | `StyleRuleImport` derives a `CachedStyleSheetClient` member, holds `CachedResourceHandle<CachedCSSStyleSheet>`, builds `CachedResourceRequest`/`ResourceLoaderOptions` (user-sheet option block), reads `cachedResourceRequestInitiatorTypes().css`, calls `requestCSSStyleSheet`/`requestUserCSSStyleSheet` | `CSSImportFetch : CSSResourceSlot` (`isCORSSameOrigin`, `sheetText(hint, &validMIME, &httpOK)`, `mimeTypeAllowedByNosniff`, `url`) and `CSSImportFetchClient::importedSheetAvailable(href, baseURL, charset, const CSSImportFetch&)`, both in `StyleSheetContentsClient.h`. `requestImport(URL&&, CSSImportRequest{charset, isUserStyleSheet, loadedFromOpaqueSource}, client)` is implemented in resload (`CachedResourceSlot.cpp`), which builds the request exactly as `requestStyleSheet` does today | P0 (implementation), P4 (`StyleRuleImport`) | cycle check on `baseURL`/`originalURL` before any request; client removed before re-request; `startLoadingDynamicSheet` only when the parent finished loading and is the root; failure path `setLoadErrorOccured` then `checkLoaded` |
| S5 | `parseAuthorStyleSheet(const CachedCSSStyleSheet*, const SecurityOrigin*)`, `notifyLoadedSheet(const CachedCSSStyleSheet*)`, `subresourcesAllowReuse(CachePolicy, FrameLoader&)` (the `FrameLoader&` is unused), `traverseSubresources(Function<bool(const CachedResource&)>)` | new overloads taking `const CSSImportFetch&` and `bool sameOrigin`; `FrameLoader&` parameter deleted (caller `CachedCSSStyleSheet.cpp`); traversal visits `CSSResourceSlot`s; the `CachedResource&` overloads stay until G1 P3 merges (D9) | P4 (new overloads, `CachedCSSStyleSheet`), Z (`HTMLLinkElement`, `HTMLStyleElement` callers, removal) | MIME hint rule (strict mode or cross-origin ⇒ strict); "Did not parse stylesheet" messages |
| S6 | MQ/CQ `FeatureSchema` virtual `evaluate()` (173 schema sites in `MediaQueryFeatures.cpp`, 82 in `ContainerQueryFeatures.cpp`); `FeatureEvaluationContext` holds `WeakRef<const Document>`, `CSSToLengthConversionData`, `CheckedPtr<const RenderElement>`; evaluation reads `Quirks`, `RenderView`, `RenderLayerCompositor`, `Theme`, `screenDepth(Widget*)`, `Style::Builder` | schemas become data with a feature id; `FeatureEvaluationContext` and `GenericMediaQueryEvaluator`/`MediaQueryEvaluator` move to style; the style layer installs an evaluator table indexed by id (`style/MediaQueryFeatureEvaluation.cpp`, `style/ContainerQueryFeatureEvaluation.cpp`) | P2 | identical results per feature, including quirks (hover/pointer/orientation), unknown features, dynamic dependency flags; schema lookup by name unchanged; evaluator table installed before the first style resolution (static init in the style TU, as `allSchemas()` is today) |
| S7 | `CSSParserContext(const Document&)`, `CSSSelectorParserContext(Document)`, `MediaQueryParserContext(Document)`, `CSSParser::parseInlineStyleDeclaration(const String&, const Element&)`, `+Font` consumer `dynamicDowncast<Document>(ScriptExecutionContext)` | context construction from a document becomes dom-side factories (`Document::cssParserContext()` already exists; `makeCSSParserContext(const Document&, URL, charset)`, `makeSelectorParserContext(const Document&)`); `parseInlineStyleDeclaration` takes a `CSSParserContext` and mode, with the element-to-context step in `StyledElement.cpp`; the font consumer takes the needed facts (settings-derived flags) as parameters | P5 (`MediaQueryParserContext`: P2) | context fields computed from the same document fields (`isHTMLDocument`, quirks, security origin, settings) |
| S8 | `CSSPropertyParser::parseTypedCustomPropertyValue/InitialValue` produce `Style::CustomProperty` through `Style::Builder`; `CSSSubstitutionParser`, `CSSVariableData`, `CSSRegisteredCustomProperty.h` use `StyleCustomProperty`/`ComputedStyle`; `+Filter`/`+Transform` consumers include `StyleBuilderState`/`ComputedStyle`; `CSSKeywordColor` → `RenderTheme::systemColor`; `CSSLightDarkColor`/`CSSPlatformColorResolutionState` → `StyleForVisitedLink`, `Document`; `CSSURL.cpp` → `Document::baseURL` | typed computation moves to style (`style/StyleCustomPropertyParsing.cpp`); the parser keeps syntax validation and produces CSS values; system-color resolution goes through the existing `PlatformColorResolutionState` with a style-supplied resolver; URL completion takes a base URL | P5 | same computed values and invalid-at-computed-value-time results; system colors identical (golden reftests) |
| S9 | `CSSSelector`/`MutableCSSSelector`/`CSSSelectorParser` store and destroy `QualifiedName` (dom); generated `HTMLNames`/`SVGNames` tables | `QualifiedName`, `QualifiedNameCache` and generated name tables relocate below cssmodel (decision O3); P6 first makes `QualifiedName` independent of the `ThreadGlobalData` aggregate (S13) | P6 (decoupling), R (move) | name identity and interning unchanged |
| S10 | `path()`/`d` parsing builds `SVGPathByteStream` via `buildSVGPathByteStreamFromString` (svg/) | SVG path-data utilities (`SVGPathByteStream`, `SVGPathParser`, `SVGPathUtilities`, `SVGPathConsumer`, `SVGPathBuilder`, `SVGPathSource*`, `SVGPathStringBuilder`, `SVGPathByteStreamBuilder/Source`) relocate to `css/values/shapes/path-data/` (lowest user decides, G1 rule) | R | byte-identical path streams |
| S11 | model headers include `rendering/style/RenderStyleConstants.h` (`CSSSelector.h`, `CSSRayValue.h`, `CSSScrollValue.h`, `CSSViewValue.h`, two consumers), `GridSpan.h`, `GridArea.h`; `style/PseudoElementIdentifier.h`; loader data `LoadedFromOpaqueSource.h`, `ResourceLoaderOptions.h` (`CSSParserContext.h`, `CSSURLModifiers`); `html/NestingLevelIncrementer.h` | value headers relocate below cssmodel (`style/values/`); `LoadedFromOpaqueSource`/`ResourceLoaderOptions` go to `webdata` (`platform/network/`, Z1's target crate); `NestingLevelIncrementer` to `wtf`-level support (`platform/`) | R (after G1 P5: `rendering/**` is P5's until it merges) | none (header moves) |
| S12 | `ShorthandSerializer` uses `Style::Extractor` (computed-style shorthands) | template the serializer over its property source; the specified path (`StyleProperties`) stays in cssmodel, the `Style::Extractor` instantiation moves to style | P5 | serialization strings unchanged (WPT cssom tests in the golden) |
| S13 | `ThreadGlobalData` owns `CachedResourceRequestInitiatorTypes`, `EventNames`, `QualifiedNameCache`, MIME registry data, `FontCache` as `unique_ptr` members; its inline destructor reaches every subsystem | per-subsystem slots with a virtual destructor (`ThreadGlobalSlot`), accessor functions defined in their own layer (`cachedResourceRequestInitiatorTypes()` in loader/cache, `eventNames()` in dom, `fontCache` in platform/graphics); `destroy()` keeps invalidating the font cache first | P6 | destruction order (`FontCache::invalidate` before `m_destroyed`), lazy creation, `fontCacheIfNotDestroyed()` semantics |
| S14 | `OriginAccessPatternsForWebProcess` → `UserContentURLPattern` (page), `SecurityOrigin::canRequest`, `SecurityContext::securityOrigin` from the import path | disappears from the model with S3/S4 (the client performs the check) | P4 | — |
| S15 | `ResourceRequester::defaultOptions` → `ResourceLoaderOptions` (loader) is in `css/ResourceRequester.cpp` | `ResourceRequester` leaves css (section 3); no model TU links it after S2/S4 | R (after Z8, which owns the header) | — |

### 4.1 Interface sketches (P0)

```cpp
// css/CSSResolutionContext.h (cssmodel)
namespace WebCore {
class CSSToLengthConversionData; class FloatSize;
enum class CSSViewportUnitKind : uint8_t { Default, Small, Large, Dynamic };

// Facts that length resolution and calc() need from the style being built. Implemented only by the style layer
// (every implementer derives from Style::ResolutionContext, so style code may downcast). All calls are lazy.
class CSSResolutionContext : public AbstractCanMakeCheckedPtr {
public:
    virtual ~CSSResolutionContext() = default;
    virtual float usedZoom() const = 0;                          // today: m_style->usedZoom() when m_zoom is unset
    virtual bool evaluationTimeZoomEnabled() const = 0;
    virtual double resolveNonCalcLength(double, CSS::LengthUnit, const CSSToLengthConversionData&) const = 0;           // body: Style::computeNonCalcLengthDouble
    virtual double resolveUnzoomedNonCalcLength(double, CSS::LengthUnit, const CSSToLengthConversionData&) const = 0;   // body: computeUnzoomedNonCalcLengthDouble path
    virtual FloatSize viewportFactor(CSSViewportUnitKind) const = 0;   // records viewport-unit use first, as today
    virtual void setUsesContainerUnits() const = 0;
    // calc() functions; a context without a builder state returns what the old "no styleBuilderState()" branch returned
    virtual std::optional<unsigned> siblingCount() const = 0;
    virtual std::optional<unsigned> siblingIndex() const = 0;
    virtual std::optional<double> randomBaseValue(const CSSCalc::Random::Sharing&) const = 0;
    virtual std::optional<double> evaluateAnchor(const CSSCalc::Anchor&, const CSSCalc::EvaluationOptions&) const = 0;
    virtual std::optional<double> evaluateAnchorSize(const CSSCalc::AnchorSize&, const CSSCalc::EvaluationOptions&) const = 0;
    virtual void setCurrentPropertyInvalidAtComputedValueTime() const = 0;
};
// Owning variant for conversions that outlive their creator (tryCreateForNonStyleBuildingResolution).
class RefCountedCSSResolutionContext : public CSSResolutionContext, public AbstractRefCounted { };
}
// CSSToLengthConversionData keeps: CheckedPtr<const CSSResolutionContext> m_context; RefPtr<const RefCountedCSSResolutionContext> m_owner;
// std::optional<float> m_zoom; std::optional<CSSPropertyID> m_propertyToCompute; CSS::RangeZoomOptions m_rangeZoomOption.
// Implementers (style/StyleResolutionContexts.{h,cpp}): Style::BuilderResolutionContext (member of BuilderState),
// Style::ElementResolutionContext (ref-counted; holds RefPtr<const Element> and the three styles),
// Style::StyleResolutionContext (style + root/parent + RenderView, for ContainerQueryEvaluator, SizesAttributeParser, the em helper).
```

The exact calc signatures follow the code in `CSSCalcTree+Evaluation.cpp` and `+Simplification.cpp` (16 and 13 `styleBuilderState()` uses), and P0 copies them. `CSS::LengthUnit` and `CSSCalc::*` are cssmodel types.

```cpp
// css/CSSResourceSlot.h (cssmodel)
class CachedResource;   // transitional, D9: only the traversal callback type names it
class CSSResourceSlot : public AbstractRefCounted {   // released through the vtable: no CachedResourceHandle code in cssmodel
public:
    virtual ~CSSResourceSlot() = default;
    virtual bool traverseSubresources(NOESCAPE const Function<bool(const CachedResource&)>&) const = 0;
};

// css/StyleSheetContentsClient.h (cssmodel)
struct CSSImportRequest { String charset; bool isUserStyleSheet { false }; LoadedFromOpaqueSource loadedFromOpaqueSource; };
class CSSImportFetch : public CSSResourceSlot {
public:
    virtual URL url() const = 0;
    virtual bool isCORSSameOrigin() const = 0;
    virtual bool mimeTypeAllowedByNosniff() const = 0;
    virtual String sheetText(bool strictMIMETypeCheck, bool* hasValidMIMEType, bool* hasHTTPStatusOK) const = 0;
};
class CSSImportFetchClient : public AbstractCanMakeCheckedPtr {
public:
    virtual void importedSheetAvailable(const String& href, const URL& baseURL, ASCIILiteral charset, const CSSImportFetch&) = 0;
};
class StyleSheetContentsClient : public AbstractCanMakeCheckedPtr {
public:
    virtual bool hasOwner() const = 0;
    virtual URL completeURLForImport(const String&) const = 0;
    virtual bool isSameOriginRequest(const URL&) const = 0;
    virtual void reportStyleSheetNotParsed(StyleSheetRejection, const URL&) = 0;
    virtual bool ownerSheetLoaded() = 0;
    virtual void notifyLoadedSheetAndAllCriticalSubresources(bool errorOccurred) = 0;
    virtual void startLoadingDynamicSheet() = 0;
    virtual RefPtr<CSSImportFetch> requestImport(URL&&, const CSSImportRequest&, CSSImportFetchClient&) = 0;   // null = request failed
};
```

`LoadedFromOpaqueSource` is a Z1 allow-data header that S11 relocates to `webdata`. `StyleSheetRejection` is a new enum covering the three console-message cases of `parseAuthorStyleSheet`.

## 5. Gate measurement

"The css model crate closure contains no Document/Node/loader/Page" is four checks, all in a new `scripts/g2-gate.sh [--report-only]` (P0):

### 5.1 Link (integrated build)

`symbol-closure.py --seams` from the root set (section 0) against G2-F. P0 adds a `--forbid-dirs DIR,...` option to `symbol-closure.py`. It is additive and attributes symbols with the existing `group_of()`; `g1-gate.sh` does not change. The design measurement used a private copy of exactly this logic (`~/briefs/g2-files/g2measure.py`). The gate also reports the plain closure (`symbol-closure.py` without `--seams`).

**Pass:** 0 seams, and plain closure ≤ 6.0 MB (today: 160 seams, 22.51 MB). G1's `g1-css` PAGE count must not grow while G2 runs (289 at `75183424`; P0 re-measures the base).

Lead decision O2 also makes `g2-gate.sh` measure **resload** from the `CachedImage`, `CachedFont`, `CachedCSSStyleSheet` constructors and `~CachedResourceHandleBase`. It forbids the DOM/runtime/render/animation directories and the same style-resolution regex, plus the loading-runtime classes `FrameLoader`, `DocumentLoader`, `CachedResourceLoader`, `ResourceLoader`, `SubresourceLoader`, `LoaderStrategy`, `PlatformStrategies` and `LocalFrame`. The CachedResource family itself and cssmodel remain allowed as required by the layer order; no symbol allowlist is used. **Pass: zero resload seams** (its plain and cut closures are reported; no separate numeric size bound was assigned). The checked-in gate reproduces the saved reference graph's **50 seams / 2.72 MB after cuts**, as well as CSS's ten-root **162 seams / 4.43 MB after cuts**. G2's link gate fails if either component has forbidden seams.

### 5.2 Include (per translation unit)

`scripts/g2-model-includes.py` runs a per-TU dependency scan over the manifest's `.cpp` files. It uses the scan of `extract-native.py` with the cssparse flags file, so unified bundles do not mix model and CSSOM files the way Ninja's per-object records do (1.2). It fails on any header under `dom/`, `html/`, `svg/`, `xml/`, `page/`, `loader/`, `editing/`, `accessibility/`, `history/`, `rendering/`, `layout/`, `animation/`, or `style/` outside `style/values/**` and `style/calc/**`. There is no allowlist. Data headers that the model needs are moved (S9–S11), not allowed. **Pass:** 0 (today: 53 model files include upward directly; the transitive count is reported by P0).

### 5.3 Isolation (the crate)

Closing step Z grows `crates/cssparse`. It vendors the manifest TUs with `extract-native.py`, extends the shim (parse a stylesheet, parse a value, parse a selector list, serialize each) and its tests, and runs `scripts/check-isolation.sh cssparse 'WebCore::(Document|Node|Element|ContainerNode|Cached[A-Za-z]*|ResourceLoader|MemoryCache|Page|LocalFrame|Frame|Render[A-Za-z]*|FontCascade|Style::(Builder|BuilderState|ComputedStyle|Resolver|Scope))|Skia|SkCanvas' margen-wtf margen-build`. **Pass:** ISOLATION OK, 0 forbidden symbols, test binary size recorded.

### 5.4 Parity

Build the six Margen targets, then quick tier GREEN and F01–F28 after every package. Run the full tier after P1, P3 and at Z. `check-viewer.sh` and `check-phase1.sh` at Z. Golden lists unchanged.

Script changes: `symbol-closure.py` (`--forbid-dirs`, additive), new `g2-gate.sh`, new `g2-model-includes.py`, new `docs/cut/G2-cssmodel-sources.txt`. At Z: `g2-gate.sh` without `--report-only`, wired into `check-quick.sh` after G1's include check.

## 6. Order of work and G1 dependencies

Open G1 work (from `~/briefs/z-plan.md` and the branch file lists in `~/briefs/g2-files/g1-p{3,5}.files`): P3 (83 files, html plus shared interfaces), P5 (133 files: rendering/layout, `Document.cpp`, `css/ResourceRequester.h`, `CachedResourceLoader.h`, `Image.h`, `SVGImage`, `Sources.txt` end block), and Z3–Z10.

| G2 step | Waits for | Why |
|---|---|---|
| P0 interfaces, implementations, gate scripts | nothing (new files; `Sources.txt` additions in the css/style/loader-cache blocks only; P5 appends at the file end) | — |
| P1 resolution context | G2 P0 | — |
| P2 query split | G2 P0 (uses P1's data class; the two agree on P0's constructor API) | — |
| P3 value resources | G2 P0; Z6 coordination | Z6 edits `StyleCachedImage.cpp`/`StyleCrossfadeImage.cpp` (SVGImage edges). Decision O4 |
| P4 sheets and imports | G2 P0 | keeps the `CachedCSSStyleSheet` overloads for `HTMLLinkElement` (D9) |
| P5 parser and conversions | G2 P0 | — |
| P6 support singletons and names | G2 P0 | — |
| R relocation | G1 P5 (`rendering/**`, `Sources.txt`), Z8 (`ResourceRequester.h`, `StyleEnvironment.h`), Z9 (relocation convention, `layers.txt`, gate model lists) | header moves need the files free and one classification scheme |
| Z closing | G1 P3 (`HTMLLinkElement`, `HTMLStyleElement`), Z10, R, P1–P6 | removes D9 overloads; crate; gate |

G1's Z3 (`DocumentHost` load facts), Z4 (`ContentSecurityPolicy`, `PingLoader`, CORS; it adds `ResourceRequester::sendPing`), Z5, Z7 and Z10 do not touch G2's files. Z6 does: see O4.

## 7. What the current architecture cannot do as planned, and the refactor that makes it possible

1. **The CUT-PLAN forbidden set is too narrow.** With only Document/Node/loader/Page cut (measurement A), the model keeps `Style::Builder`, `ComputedStyle`, style images and `RenderView` reachable. Those pull fonts, images and paint back in, and they violate the rule of direction. **Refactor:** G2-F (section 0) with S1, S6 and S8. The bound stays ≤ 6 MB. Decision O1 asks the lead to record the wider set in CUT-PLAN.
2. **`CachedResourceHandle` cannot become an interface.** It is a non-virtual RAII base whose destructor calls `CachedResource::unregisterHandle`. `CachedResource` is its friend because it tracks the handles of a resource under revalidation (`m_handlesToRevalidate`) and swaps the resource behind each of them when revalidation completes. The template API has 58 uses in 36 files. **Refactor:** leave the handle in resload and put an opaque, vtable-released `CSSResourceSlot` into the values (S2). The slot owns the handle, so revalidation swapping and lifetime are unchanged.
3. **Feature schemas carry evaluation in their vtables.** Any parser that looks up a schema links every evaluator, and with them `Document`, `RenderView`, `Theme`, `Quirks` and `Style::Builder` (chains 3 and 4). **Refactor:** S6.
4. **The model points back at the CSSOM.** `StyleSheetContents` stores `CSSStyleSheet*` clients and walks to their owner node. **Refactor:** S3.
5. **Selectors are built from DOM names.** `QualifiedName` and the generated name tables live in `dom/`. **Refactor:** S9 (decision O3 for the target).
6. **`ThreadGlobalData` aggregates every subsystem's per-thread state** and destroys it inline. **Refactor:** S13.
7. **`css/` is four components, and unified bundles mix them**, so Ninja's per-object include records cannot measure the model. **Refactor:** the manifest (D1), a per-TU scan (5.2), and relocation into layer directories (R).
8. **CSS `path()` depends on SVG.** **Refactor:** S10.
9. **The model uses `rendering/style` and loader data headers.** **Refactor:** S11, after G1 P5.
10. **`resload` was not originally a gated component in CUT-PLAN.** Z1 nevertheless made G2 its relocation owner, and G2's interfaces make resload the implementer of cssmodel interfaces. The layer order becomes `cssmodel < resload < dom`. resload itself still reaches the loading runtime (50 seams: FrameLoader, ResourceLoader, CachedResourceLoader, SubresourceLoader, PlatformStrategies, LocalFrame) and SVG-as-image (`SVGImageCache`, Z6). **Refactor:** a loader-strategy interface owned by the runtime (CachedResource asks a `ResourceLoadDriver` to load; `CachedResourceLoader` implements it), and Z6's SVG image factory. Binding decision O2 adopts the G2 resload bound; P0 records it in CUT-PLAN and enforces it in g2-gate.sh. All 50 starting seams are solved within G2.
11. **`ResourceRequester` (G1 P0) sits in `css/` but is loader-typed.** After S2 and S4 no model code uses it. **Refactor:** it moves to resload in R, after Z8 reconciles its operations.
12. **`ShorthandSerializer` is shared by specified and computed serialization.** **Refactor:** S12.
13. **The pre-push hook allows only `g1-*`, `pkg-*` and `agent/*` branches.** G2 branches named `g2-*` cannot be pushed until the lead extends the hook (O5).

## 8. Lead decisions (resolved 2026-12-01)

- **O1.** Record G2-F (section 0) as the G2 forbidden set in CUT-PLAN, including style resolution, render and animation, with Style value types allowed per ARCHITECTURE-PHASE2. Recommended.
- **O2.** resload: (a) gate it in G2 (bound: no PAGE/DOM/render/style symbols, closure reported), adding a package for the load-driver interface after Z6; or (b) define a separate gate before G3. Recommended: (a), because G2 already relocates the family and implements its slots.
- **O3.** Target of `QualifiedName` and the name tables: (a) a new `webnames` crate below `tokenizers` (used by htmlparse's future tree builder and by cssmodel); or (b) inside `cssparse`. Recommended: (a).
- **O4.** Z6 vs G2 P3 on `StyleCachedImage.cpp`/`StyleCrossfadeImage.cpp`: (a) G2 P3 owns them now and Z6 rebases (Z6 is small and waits for Z-B anyway); or (b) P3 waits for Z6. Recommended: (a).
- **O5.** Extend the pre-push hook to allow `g2-*` branches (or name the branches `pkg-g2-*`). The briefs assume `g2-*`.
- **O6.** Crate naming: CUT-PLAN says "grows the `cssparse` crate", while ARCHITECTURE-PHASE2 lists `cssmodel` as a separate replaceability crate. Recommended: the native model grows inside `cssparse`, and `cssmodel` stays the neutral Rust model crate that ARCHITECTURE describes.
- **O7.** The `Sources.txt` additions in P0 (new TUs in the css, style and loader/cache blocks) are lead-owned edits under G1's shared-file rule. P5 only appends to the end block, so they merge without conflict.

Binding outcomes (supersede the recommendations above): O1 adopts G2-F and records its starting measurement in CUT-PLAN; O2 gates all 50 resload seams within G2; O3 selects the new `webnames` crate (recorded in ARCHITECTURE-PHASE2); O4 gives G2 P3 `StyleCachedImage.cpp` and `StyleCrossfadeImage.cpp`, with G1 Z6 rebasing onto it; O5 permits g2-* through g7-* pushes; O6 keeps `cssmodel` neutral and grows native `cssparse`; O7 approves P0's additions inside the existing Sources.txt blocks. G1 P3 has since merged at `639abaa7`; final P0 verification merges current rust-workspace first.

## Appendix: how it was measured

On the container, in `~/briefs/g2-files/`:

```sh
# graph cache from the current build (read-only use of g1-z2/build/g1)
python3 ~/projects/webcore-htmlcss-cut/scripts/symbol-closure.py --build ../g1-z2/build/g1 --src webkit \
  --cache ~/briefs/g2-files/graph.pkl --list 40 $(cat roots.txt)                  # plain closure: closure-css-now.txt
python3 g2measure.py graph.pkl ~/projects/webcore-htmlcss-cut/webkit D --roots $(cat roots.txt) \
  --forbid-dirs "$(cat fd-A.txt),WebCore/animation" --forbid-rx "$(cat style-rx.txt)"   # A.txt, B.txt, C.txt, D.txt likewise
python3 scripts/symbol-closure.py ... --why '^WebCore::Node::removedLastRef' $(cat roots.txt)   # chains in 1.1
python3 g2inc.py ~/projects/g1-z2/build/g1 --list      # inc-now.txt (Ninja deps, per object)
python3 g2direct.py <WebCore>  > direct-now.tsv        # direct includes per css file
python3 g2classify.py <WebCore> direct-now.tsv cssmodel-manifest-draft.txt
```

`g2measure.py` is `symbol-closure.py --seams` with two additions: forbidding by `group_of()` directory, and a per-directory breakdown of the closure after the cuts. P0 ports the first addition into `symbol-closure.py`.

## P0 deviations

- The existing `Style::ResolutionContext` in `StyleResolver.h` is a resolver input aggregate used by animation and style resolution. Naming the new abstract base that way breaks those callers. Its name is **`Style::LengthResolutionContext`**; all three implementers derive from it. P1 must use that name for style-side access.
- `RefCountedCSSResolutionContext` is the pure abstract ownership interface, separate from the checked `CSSResolutionContext` view, avoiding a diamond when `ElementResolutionContext` derives from `StyleResolutionContext`. Conversion data keeps the two views of the same object; release remains virtual and model-only. P1 must declare the owning ref before the checked view so destruction clears the checked pointer before releasing the last owning ref. The element context retains `RefPtr<const Element>` and the same three borrowed style pointers; builder root/parent pointers are captured at construction, while used zoom and font metrics remain lazy.
- `hasBuilderState()` preserves calc's early guards *before* evaluating random/calc-mix operands or anchor fallbacks. Anchor operations evaluate only the anchor; callers retain the original fallback and invalid-at-computed-value-time order. An additive `evaluateDouble(const CSSCalc::Child&, ...)` wrapper exposes the existing recursive evaluator for anchor percentage sides; the original function bodies/call sites remain unchanged in P0.
- `CSSImportFetch` also exposes `errorOccurred()`, `start()` and `stop()`. A request does not register its client: P4 must notify a dynamic-sheet owner, set loading, then start, preserving synchronous cache-hit callbacks. `CSSImportFetchClient` also derives from `AbstractRefCounted`: the loader adapter forwards temporary callback protection to both the fetch and original import-rule client. P4 must implement its ref/deref overrides and stop the fetch before destroying the client. Stop unregisters even if other slot references survive. The callback adapter stores a `CheckedRef<CSSImportFetchClient>` so destroying a client without stopping is diagnosed rather than using an unchecked reference.
- The optional `previousFetch` argument to `requestImport` is stopped **after request construction and initiator assignment, before the user-sheet options/fetch**, exactly where the old `StyleRuleImport` removes its client. P4 must pass its previous fetch rather than stopping it before requesting. P4 must first check `canRequestImports()` at the old document/host guard, before URL resolution and cycle checks, and return silently when false. With that precondition, a null `requestImport()` result means request failure. Cycle checks remain with P4 and precede this operation; request options and the defensive host check remain copied into resload.
- `CSSResourceSlot::kind()` distinguishes image, font, stylesheet and import-fetch slots. The resload image/font helpers use `RELEASE_ASSERT` on the kind before casting; the template permits only its three supported cached-resource types.
- The manifest keeps all 593 classified draft CSS files and the three new interface headers. Review corrected the previous agent's directory-wide Style additions: conversion-only implementations/helpers, length-resolution helpers, calc conversion and runtime image wrappers stay in style (the excluded files and reasons are recorded as manifest comments). Pure Style value/calc operations remain included; mixed TUs keep their pure portions and P1/P3/P5 plus R split the style-only operations before closing. No include allowlist is used. The initial overbroad scan (1,184 files / 474 TUs) was 347 violating TUs / 31,295 file-header pairs / 461 distinct forbidden headers; final P0 establishes the corrected-manifest baseline below.
- P0 rewrites **zero existing call sites**: old data/import/value entry points stay intact for P1–P6. The new adapters duplicate or delegate to the original operations until those packages move the bodies. Two new TUs are registered inside their existing loader/cache and style Sources.txt blocks; the end block is untouched.

The merged-tree evidence and the G1 STOP no-growth discrepancy are recorded below.

### P0 verification (merged tree, 2026-12-01)

Merged `origin/rust-workspace` `639abaa7` with merge commit `31306ce4` (no rebase or force push). Verification driver `build/p0-final-verify.sh` completed with exit 0. No pending build/test runs remain. New implementation: seven files (five headers/two TUs), eight existing C++/registration files extended; zero old call sites rewritten; no P0b commits. Entire PR: 23 files.

- Five new headers checked separately, with the normal `config.h` prefix; all five changed/new `.cpp` files also syntax-check: **10/10 OK**.
- Six targets: `margen_render margen_reftest margen_features margen_snapshot margen_drive margen_smoke`, **PASS**, build finished in 1151s. Exact tail:

```text
[286/292] Linking CXX static library lib/libWebCore.a
[287/292] Linking CXX executable bin/margen_render
[288/292] Linking CXX executable bin/margen_smoke
[289/292] Linking CXX executable bin/margen_reftest
[290/292] Linking CXX executable bin/margen_features
[291/292] Linking CXX executable bin/margen_snapshot
[292/292] Linking CXX executable bin/margen_drive
build finished in 1151s
```

- Deleted `build/reftests/manifest.jsonl` before **each** tier. Quick and full ratchets GREEN, 0 lost; all F01–F29 pass in both tiers. Golden lists, tolerances, harness and check scripts unchanged. Exact summaries:

```text
Quick:
golden: 480   current: 484   lost: 0   newly passing: 4
GREEN
--- full: 29 passing, 0 failing
golden: 29   current: 29   lost: 0   newly passing: 0
GREEN
QUICK TIER OK
Full:
golden: 14876   current: 14982   lost: 0   newly passing: 106
GREEN
--- full: 29 passing, 0 failing
golden: 29   current: 29   lost: 0   newly passing: 0
GREEN
FULL TIER OK
```

| Measurement | Reference / before | Final P0 baseline |
|---|---|---|
| G2 CSS, ten roots | 162 seams; 22.51 MB plain; 4.43 MB after cuts | 162 seams; 22.52 MB plain; 4.42 MB after cuts |
| G2 resload | 50 seams; 22.51 MB plain; 2.72 MB after cuts | 50 seams; 22.52 MB plain; 2.71 MB after cuts |
| P0-owned model-source seams | 2 | 2: `AnchorPositionEvaluator` 1, `BuilderState` 1 (existing evaluator; P1 owns the rewrite) |
| Model include scan | Overbroad carried-over manifest: 347/474 TUs, 31,295 file/header pairs, 461 distinct headers | Corrected 1,106-file / 408-TU manifest: 282/408 TUs, 23,059 file/header pairs, 461 distinct headers |
| P0-owned manifest inputs (three interface headers plus calc evaluation TU) | 2/4 files, 102 pairs, 101 distinct headers | 2/4 files, 101 pairs, 100 distinct headers |
| G1 CSS PAGE | 141 on the merged base | 141 (unchanged) |
| G1 CSS STOP | 354 on the merged base | 374 (**+20; discrepancy below**) |

P0's new `CSSResolutionContext.h` and `CSSResourceSlot.h` each have **zero** upward includes; `StyleSheetContentsClient.h` has one (`LoadedFromOpaqueSource.h`, R's data-header relocation); the existing calc evaluator has 100. G2 remains RED as expected for its initial interface package: P1–P6, R/Z and the resload load-driver work own the remaining cuts. Manifest reclassification is not claimed as removal of coupling; mixed-file upward dependencies remain measured.

**Verification discrepancy requiring lead review:** the brief's literal requirement that *all* G1 CSS counts remain unchanged is not met. The design's section 5.1 PAGE ratchet is met (141 → 141). STOP rises 354 → 374: `CachedResourceHandleBase` 218 → 232, `CachedResource` 59 → 63, `CachedCSSStyleSheet` 5 → 7; other STOP classes are unchanged. Comparing seam lists shows 21 added edges, all from the new `CachedCSSImportFetch`/`requestCSSImport` implementations in resload, and one old `Style::filterBlend` handle-constructor edge absent in the rebuilt graph (net +20). These adapters coexist with the old callers by the P0-only-additions rule. No G1 regex/output, old call site or golden is changed to conceal this diagnostic. The new implementation adds no G2 model seams (162 → 162). This STOP no-growth discrepancy is explicitly handed to the lead; it is not represented as a passing criterion.


### PR #11 review fixes (2026-12-01)

Findings 2–5 are addressed in separate commits: `be5f8300` (P0b import eligibility contract), `1529de8d` (checked callback client reference), `aa4fe49a` (P0b resource kinds and release-checked casts), and `5546837f` (lead confirmation of the layer direction). Zero existing import/value call sites rewritten. Finding 1 remains the lead-owned G1 STOP classification follow-up; `g1-gate.sh` is unchanged.

`git fetch origin && git merge origin/rust-workspace` reported already up to date at `639abaa7`. Verification driver `build/pr11-fixes-verify.sh` completed with exit 0:

- All six Margen targets built successfully in 618s (74 steps, ending with all six executables linked); five standalone headers and five changed/new C++ files passed syntax checks, 10/10.
- Fresh manifest before each tier. Quick: golden 480, current 484, lost 0, newly passing 4, GREEN. Full: golden 14876, current 14982, lost 0, newly passing 106, GREEN. Both feature runs: 29 passing, 0 failing, GREEN.
- G2 before/after unchanged: CSS 162 seams, 22.52 MB plain, 4.42 MB after cuts; resload 50 seams, 22.52 MB plain, 2.71 MB after cuts. Existing P0-owned model-source seams remain 2 (AnchorPositionEvaluator 1 and BuilderState 1).
- Include before/after unchanged: 282/408 TUs, 23059 file/header violations, 461 distinct forbidden headers. P0-owned manifest inputs: 2/4 files, 101 pairs, 100 distinct headers. CSSResourceSlot and CSSResolutionContext still have zero upward includes; StyleSheetContentsClient still has only LoadedFromOpaqueSource.
- G1 CSS PAGE 141 and STOP 374, both unchanged from the reviewed head. G2 remains RED at its initial package baseline; these review fixes add no seams or include violations. No golden, tolerance, harness, or check-script changes.

## R results (2026-12-02)

Package R relocated the shared headers and sources into the directories of their layers (S9 to S11, D1, the resload family, and the 19 `page/` allowlist entries); the full record, the path map (`docs/cut/G2-R-moves.tsv`), the reclassifications and the handoffs are in `docs/cut/G2-R-relocation.md`. `scripts/g2-gate.sh --report-only` on the merged tree, against the base fcb5bed1:

| | before | after |
|---|---|---|
| G2 css seams (plain closure / after cuts) | 37 (4.20 MB / 4.01 MB) | 0 (4.19 MB / 4.19 MB) |
| G2 resload seams (plain closure / after cuts) | 45 (22.54 MB / 2.71 MB) | 43 (22.56 MB / 2.67 MB) |
| model include scan: violating files, file-header pairs, distinct headers (same files and same forbidden set as at the base) | 213 of 408, 16,871, 336 | 204 of 426, 16,017, 307 |
| model include scan: violations into the css components that left `css/` (CSSOM, font runtime, selector matching, query evaluation) | not counted | 1,242 pairs, 48 headers (G2 Z) |

The model is now a set of directories (`css/` without `css/scripts/`, `style/values/`, `style/calc/`, minus the style images and the recorded style-only files), and `g2-model-includes.py` checks the manifest against it. The 14 QualifiedName seams, the 13 SVG path data seams and the 10 `rendering/style` seams are gone; the generated name tables count as the webnames crate.

## Z results (2026-12-08)

Closing package Z (branch `g2-z`). `scripts/g2-gate.sh` (strict) exits 0 and is wired into `check-quick.sh`: zero css seams, plain closure 4.19 MB (bound 6 MB), model include scan zero, `scripts/check-isolation.sh cssparse` OK. **resload is not at zero**: it is recorded as the handoff that G2 package Z item 6 allows (`docs/cut/G2-resload-handoff.md`), and the gate fails if its 33 seams grow (Z solved rows 1, 7 and 8 of the inventory: 43 to 33). Decision O2 (all resload seams solved in G2) is therefore **not met**; the load-driver package named in that note closes it.

| | before Z (merged base, `build/g2-gate-before.log`) | after Z |
|---|---|---|
| G2 css seams (plain closure / after cuts) | 0 (4.19 MB / 4.19 MB) | 0 (4.19 MB / 4.19 MB) |
| G2 resload seams (plain closure / after cuts) | 43 (22.59 MB / 2.67 MB) | 33 (22.62 MB / 2.71 MB), handoff ceiling |
| model include scan: violating files, file/header pairs, distinct headers | 206 of 426, 17,995, 361 | **0 of 425, 0, 0** |
| of which into the relocated CSSOM, font runtime, selector and query directories | 1,242 pairs, 48 headers (R baseline) | 0 |
| `scripts/g1-gate.sh` | exit 0, 0 violations | exit 0, 0 violations, 249 lower-layer objects (G2 boundary: 12 pairs into 7 headers, reported) |
| `crates/cssparse` | tokenizer, 44 vendored files | parser and serializer, 457 translation units, 1,403 vendored files (10.8 MB); isolation test binary 6.6 MB, 0 forbidden symbols |

What Z changed:

- **Include scan 17,995 to 0.** Eighty unused upward includes were deleted (each deletion checked by a syntax check of its TU). BuilderState conversions of 25 style value TUs moved to `style/conversion/*+Conversion.cpp`; `StylePrimitiveNumericTypes+Conversions.h` no longer includes `StyleBuilderState.h` (its BuilderState reads are out of line in `style/conversion/StyleConversionData+BuilderState.cpp`). `MutableStyleProperties` owns its CSSOM wrapper through `css/CSSOMWrapperHandle.h` (accessors in `dom/cssom/StyleProperties+CSSOM.cpp`); `CSS::SerializationContext` keeps the per-style-sheet replacement URLs behind `StyleSheetReplacementURLs` (`dom/cssom/CSSSerializationContext+CSSOM.cpp`); `toCounterStyleSystemEnum` lives in the model; the font-format/font-tech queries of `@supports` go through `platform/graphics/FontFormatSupport.h`. Moves (`docs/cut/G2-Z-moves.tsv`): `DeprecatedGlobalSettings` to `platform/`, `PseudoElementIdentifier`, `ScopedName` and `StyleScopeOrdinal` to `style/values/`, `CSSRegisteredCounterStyle` to `style/fonts/`.
- **cssparse grows (O6).** `scripts/native/cssparse.sources` lists the 425 model TUs, the generated property, value, colour and selector tables, the name tables (QualifiedName and its cache) and the platform sources the link needs (colour conversion and serialization, timers, thread globals). The Rust API is `parse_value`, `parse_declarations`, `parse_selector_list` and `parse_stylesheet`; the tests assert WebKit's own serialization. WebCore atoms belong to their thread, so one engine thread serves every call and plays the main thread. Building the crate standalone found three things the unified engine build hid, all fixed in the engine sources: files that compiled only through an earlier bundle include, `StyleRuleBase` destruction living in a CSSOM translation unit, and a font-backend include in two parsers.
- **PR #18 follow-ups (1) to (7)** are in the style layer (commits `baa3028c`, `b117ce00`). **Transitional removal:** the D9 `CachedCSSStyleSheet` overloads of `StyleSheetContents` are deleted, `HTMLLinkElement` parses through the import fetch (`55ae830a`).
- **Tooling:** `extract-native.py` forwards a generated header exported twice to its DerivedSources original; `vendor-crates.sh` honours `BUILD_DIR`; `margen-build` keeps PAL's directory off the quoted-include path and adds the vendored Skia header root; `check-isolation.sh` no longer dies of SIGPIPE on its class listing.

Not done in Z, with owners:

- **resload (33 seams; rows 2 to 6 of the inventory):** the load-driver package, `docs/cut/G2-resload-handoff.md` (lead, after G1 Z6).
- **SV2's G2-owned seams (9): closed in Z on the merged SV2.** `SVGLengthContext` reads the element style through the SVG style layer (`DOMSVGStyleLayer` length operations: conversion data, `computeNonCalcLength`, x-height; null-layer absolute units; the P0b commits `2bea3dfe` and `e6f7c7d1`, mechanical caller handoff `0cb04455`), which removes the `computeNonCalcLength`, `cssConversionData` and two `metricsOfPrimaryFont` seams. The five `valueForSizeType` instantiations referenced `UnevaluatedCalculation<...>::range` (a `static constexpr` member bound to a by-value parameter, emitted as a weak data symbol in every user TU); `UnevaluatedCalculation::evaluate` now passes the range through a `consteval` accessor. `scripts/g3-gate.sh` on the merged tree: the svgdom list has 0 `SVGLengthContext` seams and 33 seams in all (38 before). The G3 gate is still RED for its own seams (G3 Z).
- **webnames crate (O3):** QualifiedName and the generated name tables are vendored inside cssparse for now; extracting them into `crates/webnames` is the remaining step of O3.
- **Merge note for `g3-d3`:** D3 moves `StyleScopeOrdinal.h` to `dom/selectors/`, Z moves it to `style/values/` (the model's `ScopedName.h` includes it). The merge is a rename/rename conflict plus list conflicts in `Headers.cmake` and `G4-cssstyle-sources.txt`; resolve it by keeping `style/values/StyleScopeOrdinal.h` (D3's includers use the basename). D3's `HTMLLinkElement`, `HTMLStyleElement` and `StyledElement` edits merge without conflict (`git merge-tree` shows only the include line of `HTMLLinkElement.cpp` as auto-merged); nothing of D3 was undone.

