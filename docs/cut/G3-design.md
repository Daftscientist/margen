# G3 design: dom without style, render, svg, animation, accessibility

Status: design, 2026-12-01; no package started. This document covers gate G3 of `docs/CUT-PLAN.md`: the DOM (`Document`, nodes, attributes, mutation, events, HTML elements, the DOM half of the editing model) stands alone below style, and the parsers populate it from above. It produces the crates `domtree` and `markdom` (decision O2 adds `svgdom`). The packages are in `g3-packages.md` (`docs/cut/G3-packages.md`). Layer order (CUT-PLAN): `support < tokenizers < cssmodel < resload < dom < style < render < paint < pagerun`. The Scope rule (2026-11-25) applies: every coupling below has an owner and a structural fix; none is allowlisted, and no component is merged into another.

Measurements: 2026-12-01, read-only, on `/home/leo/projects/g1-zb/build/g1`, built from `53ebcfac`, whose tree is identical to `rust-workspace` `9a941945` (`git diff 53ebcfac 9a941945` is empty). G1: everything up to Z-B merged, Z-C open. G2: P0, P2, P3, P4, P6 merged; P1 (#18) and P5 (#19) open. Scripts and raw output are on the container in `~/briefs/g3-files/` (appendix).

## 0. What G3 measures

**Components and roots.**

| Component | Roots (demangled, regex) |
|---|---|
| `domtree` | `Document::create(`, `Document::createElement(`, `Document::createTextNode(`, `ContainerNode::appendChild/insertBefore/removeChild/replaceChild(`, `Element::setAttribute(`, `Element::removeAttribute(`, `Node::cloneNode(`, `Node::setTextContent(`, `Node::textContent(`, `ContainerNode::querySelector(`, `Node::removedLastRef(`, `Document::~Document(` (20 symbols) |
| `markdom` | `HTMLDocumentParser::create(`, `::insert(`, `::append(`, `XMLDocumentParser::XMLDocumentParser(`, `Element::setInnerHTML(`, `serializeFragment(` (10 symbols) |
| `svgdom` (O2) | `SVGElementFactory::createElement(`, `SVGElement::attributeChanged(` (3 symbols) |

**Forbidden set G3-F** (a seam into it is a G3 defect):

| Group | Definition |
|---|---|
| Page runtime | G1's `PAGE` regex (`g1-gate.sh` `CLASSES`) |
| Loading runtime | G2's `LOAD_RUNTIME` (`FrameLoader`, `DocumentLoader`, `CachedResourceLoader`, `ResourceLoader`, `SubresourceLoader`, `LoaderStrategy`, `PlatformStrategies`, `LocalFrame`) |
| Style | everything in `WebCore::Style::` **except** the value and calc types (classes declared in `style/values/**` and `style/calc/**`, which G2 D2 places in cssmodel), plus the style-level parts of `css/` that G2 D1 classifies as style: font runtime (`CSSFontSelector`, `CSSFontFace*`, `CSSSegmentedFontFace*`, `FontFace`, `FontFaceSet`, `CSSCounterStyleRegistry`), `MediaQueryEvaluator`, `MediaQueryMatcher`, and `SelectorChecker`/`SelectorFilter` unless decision O4 moves matching into dom |
| Render | `group_of()` directories `rendering/**` and `layout`, plus `page/scrolling` |
| Animation | directory `animation` |
| Accessibility | classes declared in `accessibility/**` (by class list, not by the `AX` name prefix: `group_of()` files `platform/LocalizedStrings` functions such as `AXAutoFillContactsLabel` under accessibility; those 20 edges in the raw measurement are false positives) |
| SVG | directory `svg` (`domtree`/`markdom` only), except the generated name tables `SVGNames`, `XLinkNames`, `XMLNames`, `XMLNSNames`, `HTMLNames`, `MathMLNames` (they go to `webnames`, G2 O3) |
| Paint | `GraphicsContext*`, `GraphicsLayer*`, `DisplayList::`, `ImageBuffer*`, `TextureMapper*`, `BitmapTexture*` |
| Parsers (`domtree` only) | `HTMLDocumentParser*`, `HTMLTreeBuilder`, `HTMLConstructionSite*`, `HTMLParserScheduler`, `HTMLPreloadScanner`, `HTMLElementStack`, `XMLDocumentParser`, `XMLErrors`, `TextDocumentParser`, `ImageDocumentParser`, fragment-parsing functions (`createFragmentForInnerOuterHTML`, `createFragmentForMarkup`, `createContextualFragment`) |

**Boundary set (STOP; reported, never a G3 failure).** Lower crates are not traversed: cssmodel (the classes of `docs/cut/G2-cssmodel-sources.txt`; at design time all of `css/**` and the `Style::` value/calc types and `CSS::`/`CSSCalc::` namespaces), resload (G1's `STOP` regex), webnames. An edge into the boundary is a legal downward dependency; G2's gate owns what lies behind it.

## 1. Measured starting point

### 1.1 Link closure (`~/briefs/g3-files/f-domtree.txt`, `b-markdom.txt`, `b-domtree-svgok.txt`, `f-svgdom.txt`)

| Measurement | Seams into G3-F | Boundary cuts | Closure |
|---|---|---|---|
| `domtree`, plain (nothing cut) | – | – | **22.48 MB** of 31.3 MB (71.8 %): the DOM roots reach the whole engine |
| `domtree`, G3-F + parsers forbidden, boundary stopped | **820** (800 real + 20 `AX*` string false positives) | 347 (cssmodel 330, WTF templates 11, platform/graphics 8) | **4.88 MB** after cuts |
| `markdom` (parsers allowed), same sets | 844 | 341 | 5.34 MB after cuts |
| `domtree` with `svg/` allowed | 883 | 546 | **7.24 MB** after cuts (SVG adds 2.4 MB: SVG must leave domtree) |
| raw run without the boundary (cssmodel counted inside) | 960 | – | 8.29 MB after cuts |

The bound "dom closure ≤ 6 MB" is reachable for the closure measured **above the lower-crate boundary** (4.88 MB today with every seam cut). The plain closure of domtree plus cssmodel cannot reach 6 MB, because cssmodel alone is about 4.4 MB after G2 (decision O1).

Seams of `domtree` by coupling (G3-F targets, 820):

| # | Coupling | Seams | Main targets | Main sources |
|---|---|---|---|---|
| C1 | Style invalidation scopes | 207 | `Style::PseudoClassChangeInvalidation` 158 (ctor/dtor/`computeInvalidation`), `ChildChangeInvalidation` 44, `AttributeChangeInvalidation` 12, `Class`/`Id` 5 | `ContainerNode` 48, `Element` 34, `HTMLSelectElement` 25, `HTMLInputElement` 24, `ValidatedFormListedElement` 12, `CharacterData` 8, `HTMLElement`, form elements |
| C2 | Style scope and stylesheet collection | 84 | `Style::Scope` 79 (`forNode` 18, `removePendingSheet` 10, `didChangeActiveStyleSheetCandidates` 10, `addPendingSheet` 6, ...), `Style::DocumentScope` 10, `StyleSheetContentsCache` 3 | `Document` 20, `HTMLLinkElement` 18, `Element` 16, `InlineStyleSheetOwner` 15, `ProcessingInstruction` 9, `ShadowRoot` 7 |
| C3 | Style driving and computed-style storage | 105 | `RenderTreeUpdater` 12, `Style::Update` 9, `Style::PostResolutionCallbackDisabler` 8, `Style::*Data` storage (`DataRef<...>::access`, destructors) ~30, `MatchResult` 6, `Resolver` 4, `TreeResolver` 3, `resolveForDocument`, `determineChanges` | `Document` 31, `Element` 10, `html/shadow` custom-style elements (`SelectFallbackButtonElement`, `TextControlInner*`, `TextControlPlaceholderElement`) ~20 |
| C4 | Renderer objects: creation, update notifications, geometry, editing-model line boxes | 229 | `RenderObject` 84 (`repaint` 21, `absoluteBoundingBoxRect` 8, `scheduleLayout`, `setLayerNeedsFullRepaint`, `markContainingBlocksForLayout`, `absoluteToLocal`), `RenderTheme` 17, `RenderElement` 12 (`createFor`), `RenderView` 11, `InlineIterator` 11, `RenderText` 10, `RenderListBox` 10, `RenderSearchField` 7, `RenderImage`, `RenderLayer`, `LegacyInlineBox` | `Element` 24, `Document` 18, `HTMLSelectElement` 17, `Position` 17, `SliderThumbElement` 13, `TextIterator` 12, input types ~30 |
| C6 | Layout lifecycle and view | 22 | `LocalFrameViewBase` 11, `LocalFrameViewLayoutContext` 11 | `Document` 21 |
| C8 | SVG | 115 | `SVGElement` 24 (`synchronizeAttribute`, `correspondingUseElement`, `getBoundingBox`), `SVGDocumentExtensions` 9, 81 element constructors through `SVGElementFactory` | `SVGElementFactory` 81 (reached from `Document::createElement`), `Element` 18, `ContainerNode` 5, `Document` 5, `EventDispatcher`/`EventPath` 4, `TreeScope` 1 |
| C9 | Animation | 17 | `ElementAnimationRareData` 6, `StyleOriginatedTimelinesController` 5, `AnimationTimelinesController` 2, `KeyframeEffectStack`, `WebAnimation` | `Styleable` 5, `Document` 4, `Element` 3, `ContentVisibilityDocumentState` 2 |
| C11 | Page leftovers | 2 | `Page` | `createPotentialAccessControlRequest` (G1 Z-C removes them) |
| C12 | Paint reached through platform leaf code | 6 | `GraphicsContext*`, `DisplayList`, `ImageBuffer` | `BitmapImage`/`BitmapImageSource` (`Image::nullImage` from `CachedImage::image`), `TextMeasurementCache`, `ScrollbarThemeComposite` (reached only through renderer vtables, falls with C4) |
| C18 | Parsers reached from the DOM | 3 | `XMLDocumentParser::XMLDocumentParser`, `HTMLDocumentParser::create`, `HTMLDocumentParser::isOnStackOfOpenElements` | `Document::createParser` (vtable), `HTMLDocument::createParser`, `HTMLLinkElement::processInternalResourceLink` |
| – | other (style helpers) | 13 | `Style::SelectorMatchingState`, `Style::commitRelations`, `deprecatedQueuePostResolutionCallback`, `computedFontSizeFromSpecifiedSize`, `fontSizeForKeyword`, `adjustedFontSize`, `canonicalizeLength`, `LegacyRootInlineBox` | `Document` 3, `SelectorDataList`, `HTMLFormControlElement`, `HTMLInputElement`, `parseMargin` |
| – | `AX*` localized strings | 20 | `AXAutoFill*Label`, `AXDateField*Text` (functions in `platform/LocalizedStrings.cpp`) | false positive of `group_of()`; the gate uses class lists (section 5) |

The raw run (cssmodel counted as forbidden) also showed the font runtime (`CSSFontSelector` 6: `Document` creates it and registers for invalidation; `DocumentFontLoader`), `SelectorChecker` 2 (`SelectorDataList::matches` and `:has()` invalidation) and `MediaQueryMatcher` 1 (`Document`): coupling C15/C16 below. They sit in `css/` and are hidden by the design-time boundary; the gate's manifest-based boundary (section 5) counts them.

Representative chains (`symbol-closure.py --why`):

1. `Document::createElement → Element::create → vtable for Element → Element::createElementRenderer → RenderElement::createFor → vtable for RenderFlexibleBox → RenderBox::overflowChangesMayAffectLayout → ScrollbarTheme::nativeTheme → ScrollbarThemeComposite`: the element vtable carries renderer creation, so creating any element links the render tree and its themes.
2. `Document::createElement → HTMLImageElement::create → vtable → HTMLImageElement::didAttachRenderers → RenderImage::setImageSizeForAltText → FontCascade::width`: element lifecycle hooks call renderer behaviour.
3. `Document::createElement → Element::create → vtable → Element::updateFocusAppearance → VisibleSelection::validate → Position::upstream → InlineIterator`: the editing model reads line boxes (C4, decision O3).
4. `ContainerNode::removeChild → Style::ChildChangeInvalidation::invalidateForHasAfterMutation → ... → SelectorChecker::match`: mutation runs style invalidation inline.
5. `Document::createElement → SVGElementFactory::createElement → SVGUnknownElement vtable → SVGElement::title → Element::innerText → plainText → TextIterator::advance`: SVG and `innerText` both reach layout-dependent text extraction.
6. `Document::~Document → vtable for Document → Document::createParser → XMLDocumentParser::XMLDocumentParser`: the document creates its own parser (C18).

### 1.2 Include closure

Ninja dependency records (`~/briefs/g3-files/g3inc.py`, same build): **49 active objects** whose sources are in `dom/`, `html/` or `xml/` (unified bundles) have **6,016 header dependencies** on upper layers, **419 distinct headers**: rendering 2,107 (44 objects, 158 headers), style outside `values`/`calc` 2,061 (45, 100), svg 1,033 (38, 92), animation 529 (44, 42), layout 246 (18, 26), accessibility 40 (40, 1).

Direct includes per file (`g3direct.py`, `direct-now.tsv`): **123 of 896** `dom`/`html`/`xml` files include an upper header directly: dom 61 (style 35, rendering 33, svg 18, animation 8, layout 1, accessibility 1), html 60 (rendering 54, style 40, svg 2, layout 1), xml 2. Most-included: `PseudoClassChangeInvalidation.h` 24, `StyleComputedStyle+GettersInlines.h` 23, `StyleResolver.h` 18, `RenderTheme.h` 17, `LocalFrameViewBase.h` 16, `RenderElement.h` 15, `RenderObjectInlines.h` 15, `FrameViewHost.h` 11, `RenderBoxInlines.h` 11, `RenderView.h` 11, `StyleComputedStyle+SettersInlines.h` 11.

### 1.3 Element virtuals that belong to upper layers

| Virtual (on `Element`/`Node`) | Overrides outside dom | Layer of the body |
|---|---|---|
| `createElementRenderer(Style::ComputedStyle&&, const RenderTreePosition&)` | html 12 files, svg 28 | render |
| `rendererIsNeeded(const Style::ComputedStyle&)` | html 3 (`InputType`, `HTMLInputElement`, `HiddenInputType`), svg 11, dom `PseudoElement` | dom decision over style facts |
| `childShouldCreateRenderer(const Node&)` | html 5, svg 11 | dom decision (structure only) |
| `resolveCustomStyle(const Style::ResolutionContext&, const ComputedStyle*)` | html/shadow 5, svg 1 | style |
| `will/didAttachRenderers`, `will/didDetachRenderers`, `will/didRecalcStyle` | html 11, svg 2 | notifications; bodies call renderers |
| `isReplaced(const ComputedStyle*)` | html 2, svg 1 | dom decision over style facts |

## 2. Decisions (design)

- **D1. Upper layers attach to the DOM through registered layer providers.** G1 D3 introduced `DocumentServicesProvider` for the page runtime. G3 adds one provider per upper layer in a dom-level registry, `dom/DOMLayerRegistry.h`: `DOMStyleLayer`, `DOMRenderLayer`, `DOMAnimationLayer`, `DOMMarkupLayer` (parsers) and per-namespace `ElementNamespaceProvider`s (SVG, MathML is disabled). Registration is explicit, never a new static initialiser (an archive member with only a static initialiser can be dropped by the linker): a page-layer `registerEngineDOMLayers()` (new `page/EngineDOMLayers.cpp`) calls `registerStyleLayer()`, `registerRenderLayer()`, `registerAnimationLayer()`, `registerMarkupLayer()`, `registerSVGNamespace()`; it is called from `Page::Page` next to `PageRuntimeServicesProvider::registerOnce()` (`page/Page.cpp:413`) and from inside `registerOnce()`, which the existing lazy bootstrap (`DocumentServicesProvider::registerMarkupProviderInitializer`) runs for documents created before any page. Each standalone crate shim calls the registration functions of the layers it links. With no provider registered, dom uses null implementations in `dom/DOMLayerRegistry.cpp` that return today's "no renderer / no style" results, so `domtree` works on its own.
- **D2. The document holds per-layer extension objects, not upper-layer types.** `dom/DocumentExtension.h` defines `class DocumentExtension { public: virtual ~DocumentExtension(); }` and `enum class DocumentExtensionSlot : uint8_t { Style, Render, Animation, SVG, Count }`. `Document` owns `std::array<std::unique_ptr<DocumentExtension>, Count>` created lazily by the slot's provider. The members `m_styleScope` (`Style::DocumentScope`), `m_pendingRenderTreeUpdate`, `m_renderView`, `m_initialContainingBlockStyle`, `m_cachedInitialStyle`, `m_fontSelector`, `m_constantPropertyMap`, `m_svgExtensions`, `m_timeline`, `m_timelinesController`, `m_styleOriginatedTimelinesController`, `m_activeViewTransition`/`m_inboundViewTransitionParams` and `m_contentVisibilityDocumentState` move into the extension of their layer. The same pattern gives `TreeScope` (style scope of a shadow root, SVG resources map) and `ElementRareData` (animation data) an opaque extension slot with a virtual destructor.
- **D3. Node holds an opaque renderer handle.** `dom/RendererHandle.h` declares `class RendererHandle` (no data; a vtable of the DOM-facing renderer operations, section 4.3). `RenderObject` derives from it first, so `Node::m_renderer` changes type to `RendererHandle*` with no size or layout change. `Node::renderer()`, `renderBox()`, `renderBoxModelObject()` stay declared in `Node.h` but their inline definitions move to `rendering/NodeRendererInlines.h` (the G1 D10 technique, enforced by `-Werror=undefined-inline`). Lower code calls `rendererHandle()` and the handle's virtuals.
- **D4. Renderer creation is a render-layer factory keyed by a dom enum.** `Element` gets `virtual ElementRendererKind rendererKind() const` (a dom enum mined from today's overrides; default `Generic`). The render layer's `createRendererForElement(Element&, Style::ComputedStyle&&, const RenderTreePosition&)` (`rendering/updating/ElementRendererFactory.cpp`) switches on it and calls the moved bodies. `createElementRenderer` disappears from `Element` at Z. During G3, the factory's default case still calls the old virtual (transitional), so packages land in any order.
- **D5. Computed style storage is an opaque handle owned by the style layer.** `dom/ComputedStyleHandle.h`: a move-only owner of `Style::ComputedStyle` (incomplete in dom) whose destructor calls a destroy function the style layer registers (D1). `ElementRareData::m_computedStyle`, `Document::m_cachedInitialStyle` and similar members use it. Reads of style fields by DOM semantics (`display`, `visibility`, `usedUserModify`, `usedUserSelect`, `effectiveInert`, `contentVisibility`, `writingMode`, `usedAppearance`, about 35 facts mined from 31 files) go through `dom/ComputedStyleFacts.h`, an abstract facts interface the style layer implements over `const Style::ComputedStyle&`. Lower code never includes `StyleComputedStyle+GettersInlines.h`.
- **D6. Style invalidation is a dom-level RAII protocol with a style-layer client.** `dom/StyleChangeInvalidation.h` re-declares `PseudoClassChangeInvalidation`, `ChildChangeInvalidation`, `AttributeChangeInvalidation`, `ClassChangeInvalidation`, `IdChangeInvalidation`, `CustomStatesChangeInvalidation` in namespace `WebCore` with today's constructor signatures. Each keeps the inline `element.needsStyleInvalidation()` guard and calls `DOMStyleLayer::invalidation()` (`StyleInvalidationClient`, abstract): `begin*(…) → token` before the change, `end(token)` after it. The style layer's implementation (`style/StyleDOMInvalidationClient.cpp`) keeps today's `Style::*ChangeInvalidation` objects in a slot pool indexed by the token. Scopes may end in any order (some live in `Vector`s), so the pool is not a stack.
- **D7. Style scopes are dom interfaces implemented by `Style::Scope`.** `dom/TreeScopeStyleSheets.h` (abstract): the operations dom and html call today (section 4.1), `Document::styleScope()`/`ShadowRoot::styleScope()` return it, and `Style::Scope::forNode(node)` becomes `node.treeScope().styleSheets()`. `Style::Scope` and `Style::DocumentScope` derive from it and keep their names and bodies.
- **D8. The document drives style and layout through an update-driver interface.** `dom/DocumentUpdateDriver.h` (abstract): `updateStyleIfNeeded()`, `resolveStyle(ResolveStyleType)`, `updateLayout(OptionSet<LayoutOptions>, const Element*)`, `updateLayoutIgnorePendingStylesheets(...)`, `updateLayoutIfDimensionsOutOfDate(Element&, OptionSet<DimensionsCheck>)`, `scheduleFullStyleRebuild()`, `styleForElementIgnoringPendingStylesheets(...) → ComputedStyleHandle`, `createRenderTree()`, `destroyRenderTree()`, `hasPendingRenderTreeUpdate()`, `postResolutionCallbacksAreSuspended()`/`suspend`/`resume`. The bodies of `Document::resolveStyle`, `updateRenderTree`, `createRenderTree`, `destroyRenderTree`, `updateLayout*` move unchanged into the implementation in the compose component that G4 creates (decision O5); until G4 names it, the TU is `rendering/updating/DocumentUpdateDriver.cpp`. `Document`'s public methods keep their names and forward, so the ~40 dom/html callers do not change.
- **D9. Geometry, hit testing and scrolling go through a layout-query interface.** `dom/DocumentLayoutQueries.h` (abstract, render implements): bounding boxes and quads for nodes and ranges, `offset*`/`client*`/`scroll*` getters and setters, `scrollIntoView`, `elementFromPoint`/`elementsFromPoint`/`caretPositionFromPoint`, `absoluteToLocal`, and the text-geometry operations listed in 4.3. CSSOM View members on `Element`, `Range`, `TreeScope` and `MouseRelatedEvent` call it after the same `updateLayout*` call they make today.
- **D10. Form-control theme facts are an html interface.** `html/FormControlTheme.h` (abstract) has the `RenderTheme` operations that html calls (mined: about 20 such as `shouldHaveSpinButton`, `shouldHaveCapsLockIndicator`, `sliderTickSize`, `dataListButton*`, `focusRingColor`, `placeholder*`, `popupOptionSupportsTextIndent`). `RenderTheme` implements it; the render layer registers the singleton.
- **D11. SVG elements are a namespace extension.** `dom/ElementNamespaceProvider.h`: `createElement(const QualifiedName&, Document&, bool createdByParser)` and `createKnownElement(...)` by namespace, registered by svg (`SVGElementFactory`) and looked up by `Document::createElement`/`createElementNS`. Non-virtual SVG calls from dom become `Element` virtuals that `SVGElement` overrides: `synchronizeLazyAttribute(const QualifiedName&)` (today `SVGElement::synchronizeAttribute` behind `isSVGElement()`), `eventRetargetingHost()` (today `correspondingUseElement` in `EventPath`/`EventDispatcher`), `boundingBoxForBindings()` (today `getBoundingBox`). `SVGDocumentExtensions` becomes the SVG `DocumentExtension`; `TreeScope`'s `SVGResourcesMap` becomes its tree-scope extension.
- **D12. Animation is a document extension.** The timelines controllers and `DocumentTimeline` live in the animation extension; `ElementAnimationRareData` hangs off `ElementRareData` through the element extension slot (D2). `Styleable` stays in `style/`; dom stops calling it (its callers in `Document` and `Element` go through `DOMAnimationLayer`).
- **D13. Parsers are created through the markup layer.** `dom/DOMMarkupLayer.h`: `createParser(Document&)` for the document kinds (HTML, XML/XHTML, text, image), fragment parsing (`innerHTML`, `outerHTML`, `insertAdjacentHTML`, `createContextualFragment`, `DocumentFragment::parseHTML/parseXML`), and `isOnStackOfOpenElements(const Document&, const Element&)` for `HTMLLinkElement`. `Document::createParser` and the `HTMLDocument`/`XMLDocument`/`TextDocument`/`ImageDocument` overrides forward to it. Serialization (`markup.cpp`, `MarkupAccumulator`) has no parser dependency and stays in domtree.
- **D14. Interfaces follow G1 D11** (pure abstract, no data, forward-declared types only, `AbstractRefCounted`/`AbstractCanMakeCheckedPtr` bases). Their home is `dom/` (html for D10). Null implementations live in `dom/DOMLayerRegistry.cpp`.
- **D15. Transitional paths are allowed only so packages land in any order** (D4's factory default, the old `Style::*ChangeInvalidation` headers kept until every caller switched, `Node::renderer()` still declared). Closing step Z deletes every one of them, and each package lists what it leaves.

## 3. The crate boundary

| Component | Contents | Target crate |
|---|---|---|
| domtree | `dom/**` except the parser glue (`ScriptableDocumentParser`, `DocumentParser` stays: it is the abstract parser base), `html/**` except `html/parser/**`, `xml/` except `xml/parser/**`, the DOM half of the editing model after decision O3, CSSOM after G2 R (`dom/cssom/`), `dom/` data headers moved by G1 Z-D | `domtree` |
| markdom | `html/parser/**` (tree builder, construction site, document parser; the tokenizer stays in `htmlparse`), `xml/parser/**`, `XMLErrors`, `TextDocumentParser`, `ImageDocumentParser`, the `DOMMarkupLayer` implementation | `markdom` |
| svgdom (O2) | `svg/**` except `svg/graphics` (already moved to `page/svgimage` by G1 D7) and the SVG render classes in `rendering/svg` | `svgdom` |
| upper-layer implementations created by G3 | `style/StyleDOMServices.cpp`, `style/StyleDOMInvalidationClient.cpp`, `rendering/RenderDOMServices.cpp`, `rendering/updating/ElementRendererFactory*.cpp`, `rendering/updating/DocumentUpdateDriver.cpp` (moves to G4's compose component), `animation/DocumentAnimationExtension.cpp` | `cssstyle`, `rendertree`, compose |

The manifests are `docs/cut/G3-domtree-sources.txt` and `docs/cut/G3-markdom-sources.txt` (P0 drafts them from `direct-now.tsv` and the directory lists; Z finalises them). They are checked in both directions, as in G2 (5.2/5.3).

## 4. Couplings and their solutions

Each row names the interface or restructuring, the owner package (`G3-packages.md`) and the behaviour that must be preserved.

| # | Coupling | Solution | Owner | Behaviour to preserve |
|---|---|---|---|---|
| C1 | 74 `Style::PseudoClassChangeInvalidation` sites, 7 `ChildChangeInvalidation`, 4 `AttributeChangeInvalidation`, `Class`/`Id`/`CustomStates` scopes in dom/html; inline constructors and destructors call style | D6: dom RAII classes + `StyleInvalidationClient` (P0); style implementation with a slot pool (IS); call sites switch from `Style::X` to `X` (N1, N2, H1, H2, H3) | P0, IS, N1, N2, H1–H3 | invalidation before the change and after it, in the same order; `needsStyleInvalidation()` short-circuit inline; `InvalidationScope` argument; `:has()` invalidation after mutation; no allocation per scope after warm-up |
| C2 | `Style::Scope`/`DocumentScope` used by `Document`, `ShadowRoot`, `TreeScope`, `HTMLLinkElement`, `HTMLStyleElement`, `InlineStyleSheetOwner`, `ProcessingInstruction`, `ExtensionStyleSheets`, `StyledElement`; `Style::Scope::forNode` (18) | D7: `TreeScopeStyleSheets` (P0, about 35 operations: `addStyleSheetCandidateNode`, `removeStyleSheetCandidateNode`, `addPendingSheet`, `removePendingSheet`, `hasPendingSheet(s)`, `hasPendingSheetsBeforeBody`, `didChangeActiveStyleSheetCandidates`, `didChangeStyleSheetContents`, `didChangeStyleSheetEnvironment`, `didChangeExtensionStyleSheets`, `flushPendingUpdate`, `hasPendingUpdate`, `establishPreferredStylesheetSetName`, `setPreferredStylesheetSetName`, `invalidateMatchedDeclarationsCache`, `clearResolver`, `evaluateMediaQueriesForViewportChange`/`AppearanceChange`, `didChangeViewportSize`, `usesStyleBasedEditability`, `usesHasPseudoClass`, view-transition style hooks, ...); `Style::Scope` derives from it (IS); call sites (D1, D3, N2) | P0, IS, D1, D3, N2 | pending-sheet counting and the "before body" rule; `flushPendingUpdate` timing; console and loading order of link/style sheets; `:host` scoping |
| C3 | `Document` runs style and builds renderers (`resolveStyle`, `updateRenderTree`, `Style::Update`, `RenderTreeUpdater`, `PostResolutionCallbackDisabler`); computed-style storage (`ElementRareData::m_computedStyle`, `Document::m_cachedInitialStyle`, `m_initialContainingBlockStyle`) and field reads; `resolveCustomStyle` bodies in 5 html/shadow files and `SVGElement` | D8 update driver (P0 interface; D1 moves the bodies); D5 handle + facts (P0, IS, call sites N1/N2/H*); custom-style bodies move to `style/StyleCustomStyleResolvers.cpp` keyed by `Element::customStyleKind()` (owning package moves its element's body; IS owns the table) | P0, IS, D1, N1, N2, H1, H2, SV | same resolution order and `Style::Change` results; post-resolution callbacks suspended across the same spans; `computedStyle()` for `display:none` elements cached the same way; custom style identical (golden form-control reftests) |
| C4a | Renderer creation virtuals (`createElementRenderer` 12 html + 28 svg, `rendererIsNeeded`, `childShouldCreateRenderer`, `isReplaced`) | D4: `rendererKind()` + render-layer factory (IR owns the switch; each element package moves its bodies into its own `rendering/updating/ElementRendererFactory+<Group>.cpp`); structural decisions that read only facts stay in dom via `ComputedStyleFacts` | IR, H1, H2, H3, SV | identical renderer class per element and style (render tree dumps in the full tier) |
| C4b | Element → renderer notifications (`repaint` 21, `updateFromElement`, `setNeedsLayout*`, `RenderListBox::selectionChanged`, `RenderSearchField::updateCancelButtonVisibility`, `RenderImage::setImageSizeForAltText`, `RenderProgress::updateFromElement`, slider/text-control renderer calls, `RenderElement::establishesTopLayer*Change`) | D3: `RendererHandle` virtuals: `repaint()`, `setNeedsLayout(...)`, `setNeedsLayoutAndInvalidateContentLogicalWidths()`, `elementStateDidChange(ElementRendererUpdate)` (enum: `SelectionChanged`, `CancelButtonVisibility`, `AltTextChanged`, `ProgressValue`, `TopLayerWillChange`, `TopLayerDidChange`, `ImageOverlay`, ...), `isSkippedContent()`, `theme()`-free; each render subclass overrides `elementStateDidChange` with today's body (IR adds the base, element packages switch callers and add the overrides in render-side TUs they own) | P0, IR, N1, H1–H3 | same repaint and layout invalidation per state change |
| C4c | Editing model reads line boxes (`Position::upstream/downstream`, `isCandidate`, `TextIterator`, `SimplifiedBackwardsTextIterator`, `VisibleUnits`, `RenderedPosition`, `InlineIterator`): about 55 seams | decision O3 (recommended (b): split; the render-dependent editing model moves above render, DOM APIs reach it through `DocumentLayoutQueries`/`DocumentEditing`) | ED | caret positions, word/line movement, `innerText`, `plainText` identical (editing feature tests, golden) |
| C5 | Style-field reads in DOM semantics (`isFocusable`, `computeEditability`, `willRespondToMouseClickEvents`, text-direction, heading offsets, form validation visibility) | D5 facts interface (P0); IS implements; call sites in N1/N2/H*/D2 | P0, IS, callers | identical results (each fact reads the same field as today) |
| C6 | `Document` → `LocalFrameViewBase`, `LocalFrameViewLayoutContext`, `RenderView` (layout scheduling, `needsLayout`, repaint region accumulator, render view ownership) | D8 driver (layout operations) and the render extension (owns `RenderView`); `Document::renderView()` becomes a render-layer inline accessor (D10 technique) | D1, IR | layout timing; `RenderView` lifetime ends where `destroyRenderTree` ends it today |
| C7 | `RenderTheme::singleton()` from html (17) | D10 `FormControlTheme` | P0, IR, H1, H2 | identical control metrics and colours |
| C8 | SVG from dom (115) | D11 namespace provider, `Element` virtuals, SVG document/tree-scope extensions (P0 interfaces; SV implements on the svg side; N1/N2/D1 switch the dom callers) | P0, SV, N1, N2, D1 | element identity per namespace; lazy SVG attribute synchronisation before reads; `<use>` event retargeting; SVG resources map lifetime |
| C9 | Animation (17) | D12 (P0 interface; AN implements; D1/N1 switch callers) | P0, AN, D1, N1 | timeline creation order; animation data destroyed with the element's rare data |
| C10 | – (false positive) | the gate's accessibility class list replaces the `AX` prefix rule | P0 | – |
| C11 | `createPotentialAccessControlRequest → Page` | G1 Z-C (in progress) | G1 Z-C | – |
| C12 | `Image::nullImage → BitmapImage → BitmapImageSource → ImageBuffer` (resload/imgcodec reach paint); `RenderImage → FontCascade → TextMeasurementCache → DisplayList` (falls with C4); `ScrollbarThemeComposite` (falls with C4) | the `Image` edge is a G2 resload / G6 paint seam: `CachedImage::image()`'s null image must not construct a bitmap source (a static `Image` null object without decoder) | cross-gate: G2 resload (O2 bound) or G6, lead assigns (decision O8) | `nullImage()` identity and size |
| C15 | Font runtime: `Document` creates `CSSFontSelector`, registers invalidation callbacks; `DocumentFontLoader` | `Document` holds `RefPtr<FontSelector>` (the existing abstract platform base) created by `DOMStyleLayer::createFontSelector(Document&)`; font-load scheduling moves into the style extension | P0, IS, D1 | font loading order and invalidation |
| C16 | `SelectorDataList` (querySelector/matches/closest) → `SelectorChecker` | decision O4 (recommended: matching moves to dom, `dom/selectors/`, its style/render reads inverted) | D3 (dom side), coordinated with G2 R step 4 | identical matching, including `:has()`, `:host`, scrollbar pseudo-classes |
| C17 | 13 "other" style helpers reached from dom (`computedFontSizeFromSpecifiedSize`, `fontSizeForKeyword`, `adjustedFontSize`, `canonicalizeLength`, `commitRelations`, `deprecatedQueuePostResolutionCallback`, `SelectorMatchingState`) | each moves behind the interface of its caller: font-size helpers through `ComputedStyleFacts`/`DOMStyleLayer` (`HTMLFontElement`/`parseMargin` legacy attribute mapping), post-resolution callbacks through D8 | owner of the calling file | same values |
| C18 | DOM creates parsers (3 edges) | D13 markup layer | P0, MD, D1, D3 | parser kind per document type; `document.open/write` behaviour |
| C19 | Include closure: 6,016 upper-header dependencies in 49 objects; 123 files | each package removes the includes of its files once the code no longer needs them; `NodeRenderStyle.h`, `ContainerNodeInlines.h`, `ElementInlines.h`, `ElementRareData.h`, `Document.h` lose their upper includes in N1/N2/D1 | every package | – |

### 4.1 Interface sketches (P0)

```cpp
// dom/DOMLayerRegistry.h (domtree)
namespace WebCore {
class DOMStyleLayer; class DOMRenderLayer; class DOMAnimationLayer; class DOMMarkupLayer; class ElementNamespaceProvider;
class DOMLayerRegistry {   // process-wide; set once by registration functions (D1), read without locking afterwards
public:
    static DOMStyleLayer& style();           // never null: null implementation until registered
    static DOMRenderLayer& render();
    static DOMAnimationLayer& animation();
    static DOMMarkupLayer& markup();
    static ElementNamespaceProvider* namespaceProvider(const AtomString& namespaceURI);   // null: unknown namespace -> Element
    static void registerStyleLayer(DOMStyleLayer&);
    static void registerRenderLayer(DOMRenderLayer&);
    static void registerAnimationLayer(DOMAnimationLayer&);
    static void registerMarkupLayer(DOMMarkupLayer&);
    static void registerNamespaceProvider(const AtomString&, ElementNamespaceProvider&);
};
}

// dom/DocumentExtension.h
class DocumentExtension { public: virtual ~DocumentExtension(); };   // out-of-line in DocumentExtension.cpp (dom)
enum class DocumentExtensionSlot : uint8_t { Style, Render, Animation, SVG };

// dom/DOMStyleLayer.h
class DOMStyleLayer {
public:
    virtual ~DOMStyleLayer() = default;
    virtual std::unique_ptr<DocumentExtension> createDocumentExtension(Document&) = 0;
    virtual std::unique_ptr<TreeScopeStyleSheets> createShadowRootStyleSheets(ShadowRoot&) = 0;
    virtual TreeScopeStyleSheets& documentStyleSheets(Document&) = 0;       // the DocumentScope inside the extension
    virtual StyleInvalidationClient& invalidation() = 0;
    virtual const ComputedStyleFacts& facts() const = 0;
    virtual void destroyComputedStyle(Style::ComputedStyle*) = 0;          // ComputedStyleHandle's deleter
    virtual RefPtr<FontSelector> createFontSelector(Document&) = 0;
    virtual DocumentUpdateDriver& updateDriver(Document&) = 0;              // implemented by compose (O5) through the render layer's registration
};

// dom/StyleInvalidationClient.h
class StyleInvalidationClient {
public:
    using Token = uint32_t;                                                 // 0 = nothing to do at end()
    virtual Token beginPseudoClassChange(Element&, std::span<const std::pair<CSSSelector::PseudoClass, PseudoClassChangeValue>>, InvalidationScope) = 0;
    virtual Token beginAttributeChange(Element&, const QualifiedName&, const AtomString& oldValue, const AtomString& newValue) = 0;
    virtual Token beginClassChange(Element&, const SpaceSplitString& oldClasses, const SpaceSplitString& newClasses) = 0;
    virtual Token beginIdChange(Element&, const AtomString& oldId, const AtomString& newId) = 0;
    virtual Token beginCustomStatesChange(Element&, ...) = 0;              // P0 copies the signature from CustomStatesChangeInvalidation.h
    virtual Token beginChildChange(ContainerNode&, const ContainerNode::ChildChange&) = 0;
    virtual void end(Token) = 0;
protected:
    ~StyleInvalidationClient() = default;
};

// dom/StyleChangeInvalidation.h (dom; replaces style/PseudoClassChangeInvalidation.h etc. for lower callers)
class PseudoClassChangeInvalidation {
public:
    PseudoClassChangeInvalidation(Element&, CSSSelector::PseudoClass, bool value, InvalidationScope = InvalidationScope::All);
    // ... the four constructors of Style::PseudoClassChangeInvalidation, same arguments
    ~PseudoClassChangeInvalidation() { if (m_token) DOMLayerRegistry::style().invalidation().end(m_token); }
private:
    StyleInvalidationClient::Token m_token { 0 };                           // stays 0 when !element.needsStyleInvalidation()
};

// dom/RendererHandle.h (RenderObject's first base)
class RendererHandle {
public:
    virtual void repaint() const = 0;
    virtual void setNeedsLayout(MarkingBehavior) = 0;
    virtual void setNeedsLayoutAndInvalidateContentLogicalWidths() = 0;
    virtual void elementStateDidChange(ElementRendererUpdate) = 0;          // default body in RenderObject: nothing
    virtual bool isSkippedContent() const = 0;
    // P0 adds the remaining DOM-facing operations mined from dom/html (section 1.3, C4b); geometry is in DocumentLayoutQueries
protected:
    ~RendererHandle() = default;                                            // renderers are destroyed by the render layer only
};

// dom/ComputedStyleHandle.h
class ComputedStyleHandle {                                                 // move-only owner; Style::ComputedStyle is incomplete here
public:
    ComputedStyleHandle() = default;
    explicit ComputedStyleHandle(Style::ComputedStyle* style) : m_style(style) { }
    ComputedStyleHandle(ComputedStyleHandle&&);
    ~ComputedStyleHandle() { if (m_style) DOMLayerRegistry::style().destroyComputedStyle(m_style); }
    const Style::ComputedStyle* get() const { return m_style; }
    Style::ComputedStyle* release();
private:
    Style::ComputedStyle* m_style { nullptr };
};
```

`TreeScopeStyleSheets`, `ComputedStyleFacts`, `DocumentUpdateDriver`, `DocumentLayoutQueries`, `FormControlTheme`, `ElementNamespaceProvider`, `DOMRenderLayer`, `DOMAnimationLayer` and `DOMMarkupLayer` follow the same rules. P0 derives every operation list from the code: each operation is one that a dom/html/xml file calls today (the mined lists in 4 are the starting point; P0's handback lists the final signatures).

## 5. Gate measurement: `scripts/g3-gate.sh [--report-only]` (P0)

### 5.1 Link

Three `symbol-closure.py` runs on the integrated build, with a shared private cache (`build/closure/g3-graph.pkl`, deleted at start as in `g2-gate.sh`):

1. `domtree` roots (section 0), forbidden = G3-F including parsers, boundary = cssmodel ∪ resload ∪ webnames.
2. `markdom` roots, forbidden = G3-F without parsers, same boundary plus domtree's own classes allowed.
3. `svgdom` roots (O2), forbidden = G3-F without svg, same boundary.

P0 adds two options to `symbol-closure.py`, both additive (`g1-gate.sh` and `g2-gate.sh` output unchanged): `--stop RX` / `--stop-dirs` (boundary nodes, not traversed, reported as "boundary cuts" and excluded from the seam count) and `--allow RX` (never forbidden). They are ported from `~/briefs/g3-files/g3measure.py`. The style value allowlist is derived at run time from the class names declared in `style/values/**` and `style/calc/**`; the accessibility list from `accessibility/**`; the cssmodel boundary from the classes of `docs/cut/G2-cssmodel-sources.txt` (the basename of each manifest header). The gate prints seams by coupling (the C-table classifier in `~/briefs/g3-files/cat.py`) and by source file owner.

**Pass:** 0 G3-F seams for domtree and markdom (today 820 / 844); closure above the boundary ≤ 6.0 MB for each (today 4.88 / 5.34 MB, measured with all seams cut; the bound is checked with nothing cut); svgdom per O2. Plain closures are reported (today 22.48 MB). G1's `g1-dom` PAGE count and G2's counts must not grow.

### 5.2 Include

`scripts/g3-dom-includes.py [--report-only] [FILE...]` runs the per-TU dependency scan of `extract-native.py` over the domtree and markdom manifests (one TU at a time, so unified bundles do not hide anything), and fails on any header under `style/` (outside `style/values/**`, `style/calc/**`), `rendering/`, `layout/`, `svg/` (domtree), `animation/`, `accessibility/`, `page/`, `loader/` outside resload, `editing/` runtime, and, for domtree, `html/parser/` and `xml/parser/`. No allowlist. **Pass:** 0. Today: 123 files include upward directly; 49 objects, 6,016 transitive dependencies (P0 records the per-TU baseline).

### 5.3 Isolation

Closing step Z creates `crates/domtree` and `crates/markdom` (vendored by `extract-native.py` from the manifests, a shim that builds a document, mutates it, queries selectors, serialises it; markdom parses HTML and XHTML into it) and runs `check-isolation.sh domtree 'WebCore::(Render[A-Za-z]*|Style::(Resolver|Scope|TreeResolver|Builder|BuilderState|ComputedStyle|Update)|LocalFrameView[A-Za-z]*|Page|LocalFrame|FrameLoader|AXObjectCache|SVG[A-Za-z]*Element|DocumentTimeline|WebAnimation|HTMLTreeBuilder|HTMLDocumentParser)|Skia|SkCanvas' margen-wtf margen-build webnames cssparse` (and resload once G2 makes it a crate), likewise for markdom with `htmlparse` and `domtree` as dependencies. **Pass:** ISOLATION OK, 0 forbidden symbols, binary sizes recorded.

### 5.4 Parity

After every package: the six Margen targets build, quick tier GREEN, F01–F28 pass, golden unchanged. Full tier after P0-dependent implementer packages (IS, IR), after D1, N1, ED and at Z. `check-viewer.sh` and `check-phase1.sh` at Z. Editing feature tests and form-control reftests are the sensitive ones (C3, C4c, C7).

Script changes: `symbol-closure.py` (`--stop`, `--allow`, additive), new `g3-gate.sh`, new `g3-dom-includes.py`, new manifests. At Z: `g3-gate.sh` without `--report-only`, wired into `check-quick.sh` after G2's gate.

## 6. Order of work and dependencies on G1, G2 and other gates

| G3 step | Waits for | Why |
|---|---|---|
| P0 interfaces, null implementations, registry, gate, manifests | nothing (new files; dom-block `Sources.txt` lines) | – |
| IS (style implementations), IR (render implementations), N1, N2, H1, H2, H3, D2, SV, AN, MD | G3 P0 | disjoint files; none is on an open branch (`g1-zc`, `g2-p1`, `g2-p5`) or moved by G1 Z-D / G2 R |
| D1 Document, D3 stylesheet owners | G3 P0 and G2 P5 (`Document.cpp`, `ExtensionStyleSheets.cpp`, `InlineStyleSheetOwner.cpp`, `ProcessingInstruction.cpp`, `StyledElement.cpp`, `SelectorQuery.cpp`, `HTMLLinkElement.cpp`, `ColorInputType.cpp`) | G2 P5 changes those files; D3 also coordinates with G2 Z (O7) |
| ED editing model | G1 Z-D (moves the editing models to `dom/editing/`) and decision O3 | Z-D's `git mv` of the same files |
| Z closing | everything above, G1 Z-D, G2 R and G2 Z (crates `cssparse`/webnames/resload exist; CSSOM relocated) | the crates depend on G2's crates |

Element-level packages land in any order thanks to D15; consumer packages verify behaviour after IS and IR merged (they merge `origin/rust-workspace` before final verification, as every package does).

**Cross-gate.** G4 (style separated from render; `TreeResolver`/`RenderTreeUpdater` move to a compose component) and G3 D8 touch the same code: G3 moves `Document`'s style/layout driving bodies into the update driver; G4 decides where the compose component lives (O5). G5 (render without page runtime) and G3 IR both edit `RenderObject.h`, `RenderTheme.h` and add render TUs. G2 R step 4 places selector matching (O4). G6 owns `Image`/`ImageBuffer` (C12, O8). The collision list is in `g3-packages.md`.

## 7. What the current architecture cannot do as planned, and the refactor that makes it possible

1. **Element classes carry renderer creation in their vtables**, so creating any element links the render tree (chain 1). **Refactor:** D4.
2. **The DOM runs style invalidation inline** through 90 RAII scopes whose constructors and destructors are style code. **Refactor:** D6; the scopes keep their call sites and timing.
3. **`Document` owns and drives style and layout** (`Style::DocumentScope`, `Style::Update`, `RenderView`, `RenderTreeUpdater`, layout context). **Refactor:** D2 (extensions own the objects) and D8 (driver).
4. **The editing model is half DOM, half layout.** G1 D5 classified it as DOM-level; measured, about 55 of its edges read line boxes. **Refactor:** decision O3.
5. **SVG is wired into `Document`, `Element`, `EventPath` and `TreeScope` with non-virtual calls.** **Refactor:** D11.
6. **The document creates its own parser**, and an element asks the parser's stack of open elements. **Refactor:** D13.
7. **"dom closure ≤ 6 MB" counts cssmodel** unless the bound is defined above the crate boundary (O1).
8. **`group_of()` attributes `AX*` localized-string functions to accessibility** (20 false seams). **Refactor:** the gate uses class lists from the directories (5.1).

## 8. Open decisions for the lead

- **O1. Definition of the 6 MB bound.** (a) the domtree closure above the lower-crate boundary (cssmodel, resload, webnames not traversed) ≤ 6 MB, with the plain closure reported; or (b) the plain closure ≤ 6 MB, which needs cssmodel itself to shrink below about 1.5 MB. **Recommended: (a).** Record it in CUT-PLAN under G3, with the starting numbers 820 seams / 22.48 MB plain / 4.88 MB after cuts.
- **O2. Where SVG elements live.** (a) a new crate `svgdom` above domtree, gated in G3 with the same forbidden set (minus svg); packages SV and SV2 (section in `g3-packages.md`) solve its couplings with D3/D4/D5/D11; or (b) SVG elements gated later (G5). **Recommended: (a)**, because the same interfaces solve it and the Scope rule forbids writing it off. Measured (`~/briefs/g3-files/f-svgdom.txt`; roots reach domtree, so the dom seams are included): 859 seams, 6.89 MB above the boundary with all seams cut. Compared with domtree (820 / 4.88 MB), SVG adds about 2 MB and roughly 140 seams of its own: renderer creation and SVG renderer calls (`LegacyRenderSVG*`, `RenderLayerModelObject`, about 60), style driving (`Style::Extractor` 10 for presentation attributes, `Resolver`, `MatchResult`, about 70), paint (`GraphicsContext`/`ImageBuffer` 11, from filter and pattern elements), `SVGResourcesCache` and `SVGImage`. The bound for svgdom: 0 G3-F seams (svg allowed) and closure above the domtree/cssmodel boundary ≤ 3 MB.
- **O3. The editing model.** (a) keep VisiblePosition/VisibleUnits/TextIterator in dom and invert their line-box reads through a text-layout interface (large interface mirroring `InlineIterator`; performance and fidelity risk); or (b) split: `Position`, `Range` boundary logic, `markup` and DOM-only text extraction stay in domtree; the render-dependent part (`VisiblePosition`, `VisibleUnits`, `VisibleSelection` validation, `TextIterator`'s rendered-text mode, `RenderedPosition`, `Position::upstream/downstream/isCandidate`) moves above render (`rendering/editing/`), and DOM APIs that need it (`innerText`, focus selection restore, text-control selection) call it through `DocumentLayoutQueries`/`DocumentEditing`. **Recommended: (b).** It revises G1 D5 for these files, so G1 Z-D should move only the DOM-only half to `dom/editing/` (or move all and let ED move the rest up).
- **O4. Selector matching.** `querySelector`/`matches`/`closest` need it in dom; G2 R step 4 plans `style/selectors/`. **Recommended:** dom (`dom/selectors/`, lowest user decides), with its style/render reads (scrollbar pseudo-classes, `:has()` invalidation state) inverted; G2 R step 4 changes its target.
- **O5. Compose component directory.** G3 D8 and G4 both need it. **Recommended:** G4's design names it; until then G3 uses `rendering/updating/DocumentUpdateDriver.cpp` and G4 moves the file.
- **O6. Registration.** Explicit registration through `registerEngineDOMLayers()` from `Page::Page` and `PageRuntimeServicesProvider::registerOnce()` (the latter is a `g1-zc` file: P0 adds that one line only after Z-C merges, otherwise the lead does), and from the crate shims (D1); no new static initialisers. Recommended.
- **O7. `HTMLLinkElement.cpp`, `HTMLStyleElement.cpp`, `StyledElement.cpp` vs G2 Z.** G2 Z step 1 switches them to the slot-typed API. **Recommended:** G3 D3 runs after G2 P5 and before G2 Z; G2 Z (lead, small) rebases.
- **O8. `Image::nullImage` → paint (C12).** Owner: G2 (resload bound, O2 of G2) or G6. **Recommended:** G2's resload package, because the edge starts in `CachedImage::image()`.
- **O9.** The `Sources.txt` additions of G3 (dom block for P0; new style/render/animation TUs requested by packages) are lead-owned lines, as G2 O7.
- **O10.** The push guard already allows `g3-*` branches (G2 O5 extended it to `g2-*` through `g7-*`). Confirm.

## Appendix: how it was measured

On the container, in `~/briefs/g3-files/` (read-only use of `g1-zb/build/g1`):

```sh
S=~/projects/webcore-htmlcss-cut; W=$S/webkit
python3 $S/scripts/symbol-closure.py --build ~/projects/g1-zb/build/g1 --src $W --cache graph.pkl --find '^WebCore::Document::create\('   # builds graph.pkl
python3 $S/scripts/symbol-closure.py --build x --src $W --cache graph.pkl --list 40 $(cat roots-domtree.txt roots-markdom.txt) > plain-both.txt
bash run4.sh      # f-domtree: G3-F + parsers forbidden, cssmodel boundary stopped (g3measure.py --stop-rx/--stop-dirs)
bash run3.sh      # b-domtree, b-markdom, b-domtree-svgok
bash run5.sh      # f-svgdom
python3 cat.py f-domtree.txt                         # coupling categories
python3 g3inc.py ~/projects/g1-zb/build/g1 ~/projects/g1-zb/webkit/Source/WebCore   # inc-now.txt
python3 g3direct.py $W/Source/WebCore direct-now.tsv # per-file direct includes
python3 $S/scripts/symbol-closure.py --build x --src $W --cache graph.pkl --why '<target>' $(cat roots-domtree.txt)   # chains
```

`g3measure.py` is G2's `g2measure.py` plus a boundary (STOP) set whose cut edges are reported separately.

## P0 deviations

(Filled in by P0.)

## Lead decisions (2026-12-01, binding)

- O1: the domtree 6 MB bound is measured above the lower-crate boundary (the css model it legally depends on is excluded from the measured size).
- O2: new svgdom crate, gated in G3, with a 3 MB bound.
- O3: split the editing model; its layout-dependent half moves above render. This revises G1 decision D5; record it in G3 P0's docs.
- O4: selector matching lives in dom (not style/selectors/).
- O5: G4's design names the compose directory. Use the G4 design's name when it lands (~/briefs/g4-design.md).
- O6: upper layers register explicitly from Page::Page, with no new static initializers.
- O7: D3 runs before G2 Z.
- O8: the Image::nullImage edge is owned by G2 Z.
- O9: the Sources.txt lines in the briefs are approved.
- O10: the push guard allows g3-* branches.
- G6 P9 owns svg/SVGPreserveAspectRatioValue.*; G3 must not touch it.

**Shared build files** (lead standing rule, 2026-12-01): make the Sources.txt, Headers.cmake and CMake insertions your package needs yourself. Additions only, in alphabetical position inside the right blocks, never the Sources.txt end block, no edits to others' lines. Use one separate "P0b: <pkg> wiring" commit and list it in the PR. Never wait for the lead to apply them.
