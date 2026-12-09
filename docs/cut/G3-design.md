# G3 design: dom without style, render, svg, animation, accessibility

Status: design, 2026-12-01; P0 implemented (see "P0 deviations"). This document covers gate G3 of `docs/CUT-PLAN.md`: the DOM (`Document`, nodes, attributes, mutation, events, HTML elements, the DOM half of the editing model) stands alone below style, and the parsers populate it from above. It produces the crates `domtree` and `markdom` (decision O2 adds `svgdom`). The packages are in `g3-packages.md` (`docs/cut/G3-packages.md`). Layer order (CUT-PLAN): `support < tokenizers < cssmodel < resload < dom < style < render < paint < pagerun`. The Scope rule (2026-11-25) applies: every coupling below has an owner and a structural fix; none is allowlisted, and no component is merged into another.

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
| Style | everything in `WebCore::Style::` **except** the value and calc types (classes declared in `style/values/**` and `style/calc/**`, which G2 D2 places in cssmodel), plus the style-level parts of `css/` that G2 D1 classifies as style: font runtime (`CSSFontSelector`, `CSSFontFace*`, `CSSSegmentedFontFace*`, `FontFace`, `FontFaceSet`, `CSSCounterStyleRegistry`), `MediaQueryEvaluator`, `MediaQueryMatcher`. `SelectorChecker`/`SelectorFilter` are not in the set: decision O4 places matching in dom; their own upward reads are still measured |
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
- **D11. SVG elements are a namespace extension.** `dom/ElementNamespaceProvider.h`: `createElement(const QualifiedName&, Document&, bool createdByParser)` and `createKnownElement(...)` by namespace, registered by svg (`SVGElementFactory`) and looked up by `Document::createElement`/`createElementNS`. Non-virtual SVG calls from dom become `Element` virtuals that `SVGElement` overrides: `synchronizeLazyAttribute(const QualifiedName&)` (today `SVGElement::synchronizeAttribute` behind `isSVGElement()`), `eventRetargetingHost()` (today `correspondingUseElement` in `EventPath`/`EventDispatcher`), `svgLayoutBoundingBox(SVGLayoutBoxQuery)` (today the `elementWithSVGLayoutBox` and `hasAssociatedSVGLayoutBox` guards plus `getBoundingBox`; see "SV deviations"). `SVGDocumentExtensions` becomes the SVG `DocumentExtension`; `TreeScope`'s `SVGResourcesMap` becomes its tree-scope extension.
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
| C4b | Element → renderer notifications (`repaint` 21, `updateFromElement`, `setNeedsLayout*`, `RenderListBox::selectionChanged`, `RenderSearchField::updateCancelButtonVisibility`, `RenderImage::setImageSizeForAltText`, `RenderProgress::updateFromElement`, slider/text-control renderer calls, `RenderElement::establishesTopLayer*Change`) | D3: `RendererHandle` virtuals: `repaint()`, `setNeedsLayout(...)`, `setNeedsLayoutAndInvalidateLogicalWidths()`, `elementStateDidChange(ElementRendererUpdate)` (enum: `SelectionChanged`, `CancelButtonVisibility`, `AltTextChanged`, `ProgressValue`, `TopLayerWillChange`, `TopLayerDidChange`, `ImageOverlay`, ...), `isContentSkipped()`, `theme()`-free; each render subclass overrides `elementStateDidChange` with today's body (IR adds the base, element packages switch callers and add the overrides in render-side TUs they own) | P0, IR, N1, H1–H3 | same repaint and layout invalidation per state change |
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
    virtual void setNeedsLayoutAndInvalidateLogicalWidths() = 0;
    virtual void elementStateDidChange(ElementRendererUpdate) = 0;          // default body in RenderObject: nothing
    virtual bool isContentSkipped() const = 0;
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

## SV deviations

Recorded by G3 SV (branch `g3-sv`, PR #31).

1. **`boundingBoxForBindings` does not exist.** The D11 operation is `virtual std::optional<std::optional<FloatRect>> Element::svgLayoutBoundingBox(SVGLayoutBoxQuery) const`, default outer `nullopt`, overridden by `SVGElement`. Outer `nullopt` means the element is not an SVG layout box for that query and the caller continues with the box model path. Otherwise the inner value is `getBoundingBox()`: an engaged but empty inner value still selects the SVG geometry path (empty quads, zero size) instead of the box model, which is how `<linearGradient>` and `<stop>` behave today.
2. **The query selects the guard.** Today's two consumers do not use the same guard, so `dom/Element.h` declares `enum class SVGLayoutBoxQuery : uint8_t { ElementGeometry, ResizeObservation }`: `ElementGeometry` reproduces `elementWithSVGLayoutBox` (`dom/Element.cpp`: `hasAssociatedSVGLayoutBox()` and the renderer is not a `RenderSVGInline`); `ResizeObservation` reproduces `ResizeObservation::computeObservedSizes` (`hasAssociatedSVGLayoutBox()` alone, which includes `RenderSVGInline`, so `<tspan>` and `<textPath>` report their bounding box). `getBoundingClientRect`, `getClientRects` and the other `Element.cpp` sites use `ElementGeometry`; `ResizeObservation` uses `ResizeObservation`. Dom cannot test the renderer type itself (D11), so a migrating package must pick the query that matches its current guard and must not substitute one for the other.
3. **LBSE.** `hasAssociatedSVGLayoutBox()` is false for every element when `LayerBasedSVGEngineEnabled` is on (a runtime setting) and for the legacy outer `<svg>` root, so both queries return outer `nullopt` in those cases.
4. **Evidence.** `margen_g1_plumbing` compares both queries with the live guards for the legacy `<svg>` root, `<tspan>`, `<linearGradient>`, `<stop>`, `<rect>`, `<circle>`, a `display:none` subtree and an HTML element, and repeats the comparison with the LBSE setting on.
5. **Nothing calls the virtual in WebCore yet.** The four `Element.cpp` sites and `ResizeObservation` still downcast; N1 and D2 migrate them.

## P0 deviations

Recorded by G3 P0 (branch `g3-p0`, 2026-12-01, base `224faa97`). Lead decision O3 **revises G1 decision D5**: the editing model is split, and its layout-dependent half (`VisiblePosition`, `VisibleUnits`, `VisibleSelection` validation, `TextIterator`'s rendered-text mode, `RenderedPosition`, `Position::upstream/downstream/isCandidate`) moves above render; only the DOM-only half (`Position`, `Range` boundary logic, `markup`, DOM-only text extraction) is DOM-level. G1 Z-D may move all of the editing models into `dom/editing/`; ED then moves the layout-dependent half up.

### Files

New, in dom (domtree): `DOMLayerRegistry.{h,cpp}` (registry, every null implementation, the five transitional no-op registration functions), `DocumentExtension.{h,cpp}`, `DOMStyleLayer.h`, `DOMRenderLayer.h`, `DOMAnimationLayer.h`, `DOMMarkupLayer.h`, `TreeScopeStyleSheets.h`, `StyleInvalidationClient.h`, `StyleChangeInvalidation.{h,cpp}`, `RendererHandle.h`, `ElementRendererKind.h`, `ElementRendererUpdate.h`, `ComputedStyleHandle.{h,cpp}`, `ComputedStyleFacts.h`, `DocumentUpdateDriver.h`, `DocumentLayoutQueries.h`, `ElementNamespaceProvider.h`; html: `FormControlTheme.h`; render: `rendering/updating/ElementRendererFactory.{h,cpp}`; page: `page/EngineDOMLayers.{h,cpp}`. Changed: `page/Page.cpp` (one call and its include), `Sources.txt` (6 lines in the dom, page and rendering/updating blocks), `Headers.cmake` (18 lines), `scripts/symbol-closure.py` (additive options). New scripts `g3-gate.sh`, `g3-classify.py`, `g3-dom-includes.py`; manifests `docs/cut/G3-{domtree,markdom,svgdom}-sources.txt`.

### Final interface lists (mined from today's dom/html/xml/svg callers)

- **`DOMLayerRegistry`**: `style()`, `render()`, `animation()`, `markup()` (never null: null implementation until registered), `namespaceProvider(namespaceURI)` (null for an unknown namespace), `register*()`. Free functions `registerStyleLayer()`, `registerRenderLayer()`, `registerAnimationLayer()`, `registerMarkupLayer()`, `registerSVGNamespace()` are no-ops in `DOMLayerRegistry.cpp` until IS, IR, AN, MD and SV delete them in their `P0b:` commits.
- **`DocumentExtension.h`**: `DocumentExtension` (slots `Style, Render, Animation, SVG`), plus `TreeScopeExtension` (slot `SVG`) and `ElementExtension` (slot `Animation`), all with out-of-line virtual destructors in `DocumentExtension.cpp`.
- **`DOMStyleLayer`**: `createDocumentExtension`, `createShadowRootStyleSheets(ShadowRoot&)`, `documentStyleSheets(Document&) → TreeScopeStyleSheets&`, `documentStyleSheetSet(Document&) → DocumentStyleSheets&`, `invalidation()`, `facts()`, `destroyComputedStyle`, `createFontSelector(Document&) → RefPtr<FontSelector>`, `updateDriver(Document&)`.
- **`TreeScopeStyleSheets`** (Style::Scope's signatures; `AbstractCanMakeCheckedPtr`, because `HTMLLinkElement` holds a `CheckedPtr` to the scope): `addStyleSheetCandidateNode(Node&, bool)`, `removeStyleSheetCandidateNode`, `establishPreferredStylesheetSetName(const Element&, const CSSStyleSheet&)`, `addPendingSheet`/`removePendingSheet`/`hasPendingSheet` for `const Element&` and `const ProcessingInstruction&`, `hasPendingSheets`, `hasPendingSheetsBeforeBody`, `usesStyleBasedEditability`, `usesHasPseudoClass`, `didChangeActiveStyleSheetCandidates`, `didChangeStyleSheetContents`, `didChangeViewportSize`, `invalidateMatchedDeclarationsCache`, `hasPendingUpdate`, `flushPendingUpdate`, `clearResolver` (20 operations). **`DocumentStyleSheets`** (Style::DocumentScope only): `setPreferredStylesheetSetName`, `evaluateMediaQueriesForViewportChange`, `evaluateMediaQueriesForAppearanceChange`, `didChangeStyleSheetEnvironment`, `didChangeExtensionStyleSheets`, `clearViewTransitionStyles`, `addViewTransitionKeyframes(Ref<StyleRuleKeyframes>&&)` (7).
- **`StyleInvalidationClient`**: `beginPseudoClassChange(Element&, PseudoClass, bool, Style::InvalidationScope)`, `beginPseudoClassChangeAnyValue(Element&, PseudoClass)`, `beginPseudoClassChanges(Element&, initializer_list<pair<PseudoClass, bool>>)`, `beginPseudoClassChangesAnyValue(Element&, initializer_list<PseudoClass>)`, `beginAttributeChange(Ref<Element>&&, …)`, `beginClassChange(Ref<Element>&&, …)`, `beginIdChange(Ref<Element>&&, …)`, `beginChildChange(ContainerNode&, const ChildChange&)`, `invalidateAfterFinishedParsingChildren(Element&)`, `end(Token)`. **`StyleChangeInvalidation.h`**: `PseudoClassChangeInvalidation` (the four constructors and `AnyValue` of the style class, plus `emplace()` for `std::optional`), `AttributeChangeInvalidation`, `ClassChangeInvalidation`, `IdChangeInvalidation`, `ChildChangeInvalidation` (+ static `invalidateAfterFinishedParsingChildren`), all on a move-only base `StyleChangeInvalidationScope` holding the token.
- **`RendererHandle`**: `repaint() const`, `setNeedsLayout()`, `setNeedsLayoutAndInvalidateLogicalWidths()`, `elementStateDidChange(ElementRendererUpdate)`, `isContentSkipped() const`, `computedStyle() const` (names per the IR deviations below).
- **`ElementRendererUpdate`** (13): `UpdateFromElement`, `SelectionChanged`, `CancelButtonVisibility`, `SearchPopupShow`, `SearchPopupHide`, `SearchPopupDidHide`, `AltTextChanged`, `ImageSizeForAltText`, `ProgressValue`, `TableCellSpanChanged`, `TopLayerWillChange`, `TopLayerDidChange`, `ImageOverlay`.
- **`ElementRendererKind`** (42): `Generic`; html `HTMLBRElement`, `HTMLButtonElement`, `HTMLFieldSetElement`, `HTMLImageElement`, `HTMLInputElement`, `HTMLMeterElement`, `HTMLProgressElement`, `HTMLSelectElement`, `HTMLTextAreaElement`, `HTMLWBRElement`, `SliderContainerElement`, `TextControlInnerContainer`, `TextControlInnerTextElement`; the 26 svg classes of SV2's list plus `SVGSVGElement` and `SVGUseElement` (SV's files).
- **`ComputedStyleFacts`** (33): `display`, `isVisibilityVisible`, `isUsedVisibilityVisible`, `effectiveInert`, `isOpacityTransparent`, `isContentVisibilityVisible`, `isContentVisibilityAuto`, `isUsedContentVisibilityHidden`, `isUsedContentVisibilityAuto`, `autoRevealsWhenFound`, `hasSizeContainment`, `hasUsedAppearance`, `usedAppearance`, `writingMode`, `unicodeBidi`, `isUsedUserModifyReadOnly`, `isUsedUserModifyReadWrite`, `isUsedUserModifyReadWritePlaintextOnly`, `isUsedUserSelectAll`, `isUsedUserSelectNone`, `isUserDragElement`, `isTouchActionAuto`, `isTextCombineNone`, `isTextOverflowEllipsis`, `isCursorTypePointer`, `isPositionFixed`, `usesViewportUnits`, `isOverflowVisible`, `isWidthAuto`, `isWidthPercent`, `fontCascade`, `visitedDependentColorApplyingColorFilter`, `visitedDependentBackgroundColorApplyingColorFilter`.
- **`DocumentUpdateDriver`** (one per document): `resolveStyle(ResolveStyleType)`, `updateStyleIfNeeded`, `updateStyleIfNeededIgnoringPendingStylesheets`, `scheduleFullStyleRebuild`, `updateLayout(OptionSet<LayoutOptions>, const Element*)`, `updateLayoutIgnorePendingStylesheets(…)`, `updateLayoutIfDimensionsOutOfDate(Element&, OptionSet<DimensionsCheck>, OptionSet<LayoutOptions>)`, `styleForElementIgnoringPendingStylesheets(…) → ComputedStyleHandle`, `createRenderTree`, `destroyRenderTree`, `hasPendingRenderTreeUpdate`, `postResolutionCallbacksAreSuspended`, `suspendPostResolutionCallbacks(bool drain) → token`, `resumePostResolutionCallbacks(token)`, `deprecatedQueuePostResolutionCallback`.
- **`DocumentLayoutQueries`**: `offsetLeft/Top/Width/Height`, `offsetParent`, `clientLeft/Top/Width/Height`, `scrollLeft/Top`, `setScrollLeft/Top`, `scrollWidth/Height`, `currentCSSZoom`, `boundingClientRect(Element&)`, `clientRects(Element&)`, `boundingBoxInRootViewCoordinates`, `absoluteEventBounds`, `nodeFromPoint(TreeScope&, …)`, `elementsFromPoint(TreeScope&, …)`, `caretPositionFromPoint(Document&, …)`, `clientRects(const Range&)`, `boundingClientRect(const Range&)`, `absoluteToLocal(const Node&, const DoublePoint&, CoordinateTransforms)`, `localToAbsolute(const Node&, const FloatPoint&, CoordinateTransforms)` (added on the PR #21 review: the renderer coordinate mappings of N2, H1, H2 and H3; `CoordinateTransforms` is a dom enum standing for `MapCoordinatesMode::UseTransforms` or no mode; null is the identity).
- **`DOMRenderLayer`**: `createDocumentExtension`, `layoutQueries(Document&)`, `formControlTheme()`, `tearDownRenderers(Element&)`, `tearDownRenderersForShadowRootInsertion(Element&)`, `tearDownRenderersAfterSlotChange(Element&)`, `tearDownRenderer(Text&)`.
- **`FormControlTheme`** (17, RenderTheme's signatures): `shouldHaveSpinButton`, `shouldHaveCapsLockIndicator`, `supportsMeter`, `popsMenuByArrowKeys`, `popsMenuBySpaceOrReturn`, `popupMenuSize`, `popupInternalPaddingBox`, `sliderTickOffsetFromTrackCenter`, `sliderTickSize`, `sliderTickSnappingThreshold`, `hasSwitchHapticFeedback`, `switchAnimationHeldDuration`, `switchAnimationVisuallyOnDuration`, `switchPointerTrackingMagnitudeProportion`, `datePlaceholderTextColor`, `createColorWellSwatchSubtree`, `setColorWellSwatchBackground`.
- **`DOMAnimationLayer`**: `createDocumentExtension`, `createElementExtension`, `timeline(Document&) → DocumentTimeline*`, `getAnimations(Document&)`, `getAnimations(Element&, const std::optional<GetAnimationsOptions>&)`, `elementWasRemoved(Element&)`, `detachFromDocument(Document&)`, `documentDidResolveStyle(Document&)`, `contentVisibilityDidRevealSubtree(const Element&)` (added on the PR #21 review: the animation loop of `ContentVisibilityDocumentState::updateAnimations`, which D2 forwards after its skipped-state guard; AN implements it).
- **`DOMMarkupLayer`**: `createXMLParser(Document&, policy)`, `createHTMLParser(HTMLDocument&, policy)`, `createTextParser(HTMLDocument&)`, `supportsXMLVersion`, `parseHTMLFragment`, `parseXMLFragment`, `createFragmentForInnerOuterHTML`, `createContextualFragment`, `isOnStackOfOpenElements(const Document&, Element&)`.
- **`ElementNamespaceProvider`**: `createElement(const QualifiedName&, Document&, bool)`, `createKnownElement(…)`, `createDocumentExtension`, `createTreeScopeExtension`.

### Deviations from the design sketch (section 4.1)

1. **Pseudo-class invalidation takes the style class's four constructor forms**, not a span of `(PseudoClass, PseudoClassChangeValue)`: `Style::PseudoClassChangeInvalidation` takes `initializer_list`s, which cannot be rebuilt from a runtime span, so IS can construct today's object unchanged from each form. There is no `beginCustomStatesChange`: no `CustomStatesChangeInvalidation` exists; `CustomStateSet` uses `PseudoClass::State` with `AnyValue`. Attribute, class and id take `Ref<Element>&&` as their style classes do. A dom scope that is disabled (`!needsStyleInvalidation()`) does not keep the `Ref<Element>` for its lifetime as the style object does; every call site passes an element that the caller itself keeps alive (`*this` or a protected local), so object lifetimes are unchanged. Moved-from dom scopes (in `Vector`s) carry token 0 and end nothing; IS keeps the style object in its pool, so it is never moved.
2. **`Style::InvalidationScope`** stays in `style/StyleValidity.h`, an enum-only header that dom reaches today through `Node.h`; `StyleInvalidationClient.h` forward-declares it (`enum class InvalidationScope : uint8_t`). N2 moves the header (data header, G1 technique) when it removes `Node.h`'s upper includes.
3. **Stylesheet interfaces are split** into `TreeScopeStyleSheets` and `DocumentStyleSheets` (document-only operations), with two accessors on `DOMStyleLayer`, to avoid a diamond under `Style::DocumentScope : Style::Scope`. Not in the interface, although dom calls them today: `resolver()` (`Element::styleResolver`, `Document::styleForPage`, `Document::viewTransitionRule`, `ViewTransition`), `customPropertyRegistry()`, `counterStyleRegistry()`, `Style::Scope::forOrdinal()` (`ViewTransition`). They return style-layer objects whose methods the dom caller then needs, so those callers move up with their packages (N1, D1, D2) or add a narrow `P0b:` operation. `InlineStyleSheetOwner`'s `WeakPtr<Style::Scope>` cannot be expressed on a data-free interface; D3 decides (for example a `WeakPtr` to the tree scope).
4. **`RendererHandle` operations take no render-layer enums**: `repaint()` and `setNeedsLayout()` are the forms dom/html call (`ForceRepaint::No`, `MarkingBehavior::MarkContainingBlockChain`); the sketch's `setNeedsLayout(MarkingBehavior)` would need `rendering/RenderObjectEnums.h` in dom for the default. Because `RenderObject::repaint` and `setNeedsLayout` have default arguments, redeclaring them as overrides in `RenderObject` would make `renderer->repaint()` ambiguous; IR implements the handle in a rendering-side adapter base. `style()` is added (dom reads `renderer->style()` today; facts take the style).
5. **`ElementRendererUpdate`** has the mined notifications: the design's `SelectionChanged`, `CancelButtonVisibility`, `AltTextChanged`, `ProgressValue`, `TopLayerWillChange`, `TopLayerDidChange`, `ImageOverlay`, plus `UpdateFromElement`, `ImageSizeForAltText`, `SearchPopupShow`, `SearchPopupHide`, `SearchPopupDidHide`, `TableCellSpanChanged`. Notifications with arguments (`RenderImage::setImageDevicePixelRatio(float)`, `RenderImage::areaElementFocusChanged(HTMLAreaElement*)`, `RenderListBox::scrollToRevealElementAtListIndex(int)`, `RenderSearchField::updatePopup(name, searches)`) are left to their packages (`P0b:` handle operations).
6. **`ComputedStyleFacts` are predicates** where today's caller compares with a render-layer enum (`rendering/style/RenderStyleConstants.h`: `Visibility`, `ContentVisibility`, `UserSelect`, `UserModify`, `UserDrag`, `TextCombine`, `TextOverflow`, `CursorType`, `PositionType`); facts of lower types return the value (`Style::Display`, `StyleAppearance`, `WritingMode`, `UnicodeBidi`, `FontCascade`, `Color`). Reads inside `resolveCustomStyle` and `createElementRenderer` bodies are not facts (those bodies move up), nor are Quirks' fixed-length reads (`height().tryFixed()`, `paddingTop()`; D2 moves those quirk bodies with their `RenderView` reads).
7. **`DocumentUpdateDriver` includes `Document.h`** for the nested `Document::ResolveStyleType`/`UpdateLayoutResult` (same layer). Post-resolution callbacks are a token pair (`suspend…`/`resume…`) plus `deprecatedQueuePostResolutionCallback`, because `Style::PostResolutionCallbackDisabler` keeps per-scope state.
8. **`DocumentLayoutQueries`** has no `scrollTo`/`scrollBy`/`scrollIntoView*`: their option types (`ScrollToOptions`, `ScrollIntoViewOptions`) are page-layer headers; N1 adds those operations with the data-header moves they need.
9. **`FormControlTheme`** leaves out `adjustTextControlInner{Container,Text,Placeholder}Style` (called from `resolveCustomStyle` bodies, which move to the style layer) and `innerSpinButtonLayout(const RenderElement&)` (its caller, `SpinButtonElement`, reads the renderer; H1 moves that read).
10. **`DOMRenderLayer`'s teardown** mirrors `RenderTreeUpdater`'s four static entry points that dom calls, instead of one operation with `TeardownType` (a render-layer enum).
11. **`DOMAnimationLayer::timeline()`** returns a pointer (null without an animation layer; a reference cannot have a null implementation); `getAnimations(Element&, …)` takes `const std::optional<GetAnimationsOptions>&` because `GetAnimationsOptions` (in `animation/`) is incomplete in dom.
12. **`DOMMarkupLayer` creates parsers per document kind** (XML, HTML, text) with the parser factories' signatures, plus `supportsXMLVersion` (`Document::setXMLVersion`). `ImageDocumentParser` is defined inside `html/ImageDocument.cpp` as a `RawDataDocumentParser` (domtree code), so it needs no markup operation; the gate keeps its name in the parser group (design section 0) and Z reviews it. The null markup layer returns a `RawDataDocumentParser` that ignores its bytes and its string input (`insert`, `append`: no-ops instead of the base class's `ASSERT_NOT_REACHED`, so `document.write` without a markup layer drops its text; finishing it finishes the document) and empty fragments.
13. **`ElementNamespaceProvider`** also creates the namespace's document and tree-scope extensions (SVG, D11).
14. **`ElementRendererFactory`**: `Element::rendererKind()` does not exist before N1, so the factory uses a transitional classifier (`transitionalRendererKind`, `is<>` checks most derived first) that N1 replaces with `element.rendererKind()`. `TextControlInnerContainer` has no type predicate: until N1 it is classified `Generic` (the same virtual runs either way), and `createRendererForTextControlInnerContainer` takes an `Element&`.
15. **`page/EngineDOMLayers.h`** is new (the declaration `Page.cpp` includes). The second call, inside `PageRuntimeServicesProvider::registerOnce()`, is not added: `g1-zc` (open) owns that file; the lead adds it after Z-C. Until then documents created before any `Page` see the null layers, which changes nothing while every registration is a no-op.
16. **Null implementations** of the style facts that take a `Style::ComputedStyle` are `RELEASE_ASSERT_NOT_REACHED()`: without a style layer no computed style exists. The null theme's `popupMenuSize` and `popupInternalPaddingBox` are not: a style layer can be registered without a render layer, so they answer as `RenderTheme`'s base class does (`PopupMenuStyle::Size::Normal`, zero padding on every side). `destroyComputedStyle` asserts the handle is empty. The null update driver drops `deprecatedQueuePostResolutionCallback` callbacks (no resolution ever happens to run them after). The null form-control theme answers with `RenderTheme`'s base-class behaviour: the constants of `RenderTheme.h`, and for `shouldHaveSpinButton`, `datePlaceholderTextColor` and `setColorWellSwatchBackground` the base bodies themselves, moved to `FormControlThemeBase` (`html/FormControlTheme.cpp`) and called by both `RenderTheme` and the null theme. The null `absoluteEventBounds` clears both output flags before returning an empty rect, as `Element::absoluteEventBounds` does.

### Gate (`scripts/g3-gate.sh`) deviations

- The forbidden style and paint groups are matched on the **symbol's owner** (anchored, like the accessibility and parser groups), not anywhere in the demangled name: otherwise every `Element` virtual with a `Style::` or `GraphicsContext` argument type is a seam (about 800 false seams).
- Class lists come from **definitions** only (`class X {`/`class X :`), not forward declarations: accessibility headers forward-declare `Node`, `Element`, `Document`.
- The boundary is cssmodel (class names of `G2-cssmodel-sources.txt` headers, the `Style::` value/calc types defined in `style/values` and `style/calc`, `CSS::`/`CSSCalc::`/`CSSPropertyParserHelpers::`), resload (G1's `STOP`) and the webnames tables (`HTMLNames`, `SVGNames`, … are boundary, not traversed). The design-time measurement derived the `Style::` value list with forward declarations, which hid `Style::ComputedStyle` storage as "value"; now that storage counts under C3.
- svgdom (O2) is measured **above domtree**: the dom/html/xml directories are boundary for it, so its seams are SVG's own (the design-time 859 included domtree's). The generated `SVGElementFactory` and its static per-tag constructor functions have no source file, so `group_of()` files them under their `Document&`/`QualifiedName&` arguments (dom); the svgdom run exempts them (`--allow`).
- `symbol-closure.py --stop`: boundary nodes are skipped during the seam search (they never use one of the 6000 seam iterations), and the boundary cuts are listed once at the end, as every edge from the final component (all seams cut) into the boundary. Without `--stop`/`--allow` the code path and output are unchanged.
- markdom's XML root is `XMLDocumentParser::XMLDocumentParser(` (design table; `create` is inline).

### Build wiring

`page/EngineDOMLayers.cpp` is `@no-unify`: inserted into a page bundle it shifted the page bundles, so that `VisualViewport.cpp` and `SecurityOrigin*.cpp` (lower-classified by `check-layer-includes.py`) shared bundles with page-runtime files, and the G1 include count rose from 404 to 473 without any include change. The dom and rendering/updating TUs are unified (their bundle shifts move 3 G1 violations: 6 on base, 3 now).

### Baselines (P0 tree)

Measured on the P0 tree (`BUILD_DIR=build/g1`), `scripts/g3-gate.sh --report-only`; the base `224faa97` (P0's build files reverted, same scripts) in brackets.

| Component | G3-F seams | Boundary cuts | Above the boundary, nothing cut | After all cuts | Plain closure |
|---|---|---|---|---|---|
| domtree | **874** [875] | 1407 [1408] | 18.95 MB [18.95] (bound 6.0) | 4.75 MB [4.74] | 22.48 MB |
| markdom | **903** [904] | 2994 [2995] | 18.95 MB [18.95] (bound 6.0) | 5.64 MB [5.64] | 22.47 MB |
| svgdom (above domtree) | **166** [166] | 14544 [14544] | 11.91 MB [11.91] (bound 3.0) | 3.90 MB [3.90] | 22.47 MB |

Seams by coupling (`g3-classify.py`): domtree C1 207, C2 88, C3 174, C4 209 (including the editing model's line-box reads, C4c), C6 21, C7 18, C8 115, C9 17, C11 2, C12 3, C15 6, C16 2, C18 3, other 9; markdom C1 223, C2 100, C3 176, C4 209, C6 22, C7 18, C8 116, C9 20, C11 2, C12 3, C15 6, other 8; svgdom C2 3, C3 78, C4 51, C11 2, C12 11, C15 4, other 17. Compared with the design-time 820: no accessibility false positives (C10 0, was 20); C15 fonts (6) and C16 selector matching (2) are counted because the boundary is the cssmodel manifest, not all of `css/`; C3 is 174 (was 105) because `Style::ComputedStyle` storage was hidden as a "value type" at design time (forward declarations in `style/values`). No seam has its source in a P0 file (no P0 symbol appears in any G1, G2 or G3 seam report).

Per-TU include baseline (`scripts/g3-dom-includes.py --report-only`, every manifest `.cpp`): domtree **288/338 files, 18606 file/header violations, 545 distinct headers** (rendering 4874, style 4100, page 2545, loader 2543, editing 1589, svg 1394, animation 1012, layout 302, html/parser 157, accessibility 87, xml/parser 3); markdom **14/16 files, 620 violations, 97 distinct headers**. P0's own TUs: `DOMLayerRegistry.cpp` 24, `StyleChangeInvalidation.cpp` 10, `ComputedStyleHandle.cpp` 0, `DocumentExtension.cpp` 0; every one of the 34 comes through `Document.h`, `Element.h` or `ContainerNode.h`/`Node.h` (D1, N1, N2); no P0 header includes an upper-layer header directly. Design-time count for comparison: 123 of 896 files with direct upper includes, 6,016 transitive dependencies in 49 bundles.

G1 and G2 (`--report-only`, P0 [base]): G1 dom/style/render 5/5/5 PAGE cuts [5/5/5], css 0 [0], STOP 344/341/341 [same], axregion exception holds; G1 includes 209 objects, **401** violations [209, 404]. G2 css 37 seams, 4.20 MB plain, 4.01 MB after cuts [same]; G2 resload 49 seams [49], 2.715095 MB after cuts [2.714325], 5945 sections [5945]: +770 bytes from the inline (COMDAT) copies the graph picks after the dom and rendering bundles shifted; no P0 symbol can be in that closure (P0's symbols are in resload's forbidden dom, rendering and page directories).

### Transitional paths left (D15)

- `ElementRendererFactory.cpp`: every `createRendererFor<Kind>()` calls the old virtual `Element::createElementRenderer`; `transitionalRendererKind()` stands in for `Element::rendererKind()`. `RenderTreeUpdater` still calls the virtual (IR switches it).
- The five registration functions are no-ops in `DOMLayerRegistry.cpp` (IS, IR, AN, MD, SV replace them).
- The `Style::*ChangeInvalidation` classes and every old call site stay; no caller uses the new interfaces yet.

## IR deviations

Recorded by G3 IR (branch `g3-ir`, 2026-12-02, base `89b0f8f2` merged with G5 P0).

- **RendererHandle names (P0b).** `RenderObject` has non-virtual members with exactly the P0 names and signatures of `isSkippedContent() const`, `style() const` and `setNeedsLayoutAndInvalidateContentLogicalWidths()`; deriving from the handle would have made them virtual (and `style()` is the hottest accessor of the render tree). The handle names are now `isContentSkipped()`, `computedStyle()` and `setNeedsLayoutAndInvalidateLogicalWidths()`; `repaint()` and `setNeedsLayout()` keep their names (RenderObject's members have default arguments, so they hide rather than override; the two declarations carry `IGNORE_CLANG_WARNINGS_BEGIN("overloaded-virtual")`). Callers that use a `RenderObject*` are unchanged.
- **`RenderObjectHandle`** (rendering/RenderObject.h) is the rendering-side adapter base: `RenderObject : RenderObjectHandle : RendererHandle`, first base, so the vptr is shared and `sizeof(RenderObject)` is unchanged. Its five operations are defined in `rendering/RenderDOMServices.cpp` and forward to the RenderObject members with today's default arguments. `RenderObject::elementStateDidChange(ElementRendererUpdate)` does nothing; renderer classes override it when their packages move the notification bodies.
- **`RenderTheme : FormControlTheme`.** All 17 operations carry `override`. `popupInternalPaddingBox`, `datePlaceholderTextColor` and `switchPointerTrackingMagnitudeProportion` were non-virtual and are virtual now (the only members whose dispatch changed; none is on a hot path).
- **`DocumentLayoutQueries`** (`rendering/RenderDOMServices.cpp`): every operation is the body of its dom member after the member's own layout update, copied unchanged (the dom members keep running their bodies until N1, N2, D2 and H1-H3 switch them; those packages delete the dom bodies, D15). Two operations start where the member's first update is not a layout update: `currentCSSZoom` (the member calls `updateStyleIfNeeded()` first) and `setScrollLeft/Top` (the member logs first). `caretPositionFromPoint(Document&, ...)` is the whole member body, including its mid-body `updateLayoutIgnorePendingStylesheets()`. Helper functions that are file-local in `Element.cpp` and `TreeScope.cpp` are copied into the same file (`adjustContentsScrollPositionOrSizeForZoom`, `convertToNonSubpixelValue`, `localZoomForRenderer`, `adjustOffsetForZoomAndSubpixelLayout`, `owningSelectElement`, `listBoxElementBoundingBox`, `elementWithSVGLayoutBox`, `shouldObtainBoundsFromBoxModel`, `layoutOverflowRectContainsAllDescendants`, `absolutePointIfNotClipped`). `Element.h` gets `friend class RenderDOMServices;` for the private members these bodies call (`absoluteEventBounds`, `setHasEverHadSmoothScroll`).
- **`DOMRenderLayer`**: `createDocumentExtension` returns an empty `RenderDocumentExtension` (D1 moves `RenderView` and the pending render tree update into it); the four teardown operations call `RenderTreeUpdater`'s static entry points; `formControlTheme()` is `RenderTheme::singleton()`; `registerRenderLayer()` registers the `RenderDOMServices` singleton (P0b, replaces the P0 no-op).
- **`rendering/NodeRendererInlines.h`** holds `toRenderer(RendererHandle*)`/`toHandle(RenderObject*)` and the text of the four accessor definitions. `Node::renderer()` (in-class in `Node.h`) and `Document::renderView()` (in-class in `Document.h`) cannot leave their headers before N2 and D1: a definition that needs the complete `RenderObject` cannot move while 64 dom and html files call `renderer()` without a render include, and IR may not add a render include to a lower file. `renderBox()` and `renderBoxModelObject()` (in `NodeInlines.h`, which already includes `RenderBox.h`) would need a new `NodeRendererInlines.h` include there, which adds one forbidden header to every domtree TU that includes `NodeInlines.h`. N2 (`m_renderer` becomes `RendererHandle*`, accessors declared only) and D1 (`m_renderView` moves into the render extension) move the four definitions into this header in their own commits and add the include to the upper TUs the compiler names.
- **`RenderTreeUpdater::createRenderer`** calls `createRendererForElement()`; the factory's per-kind functions still call the old virtual (P0's transitional bodies), so behaviour is unchanged.

### IR: transitional paths left (D15)

- The dom bodies behind each `DocumentLayoutQueries` operation (their packages delete them).
- `Node::renderer()`, `renderBox()`, `renderBoxModelObject()`, `Document::renderView()` definitions in dom (N2, D1).
- The factory's calls of `Element::createElementRenderer` (N1, H1, H2, H3, SV2).
- `friend class RenderDOMServices` in `Element.h` (goes with the dom bodies).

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

## IS deviations

Recorded by G3 IS (branch `g3-is`, 2026-12-02, base `8b42fd14`).

- **`StyleDOMServices`** (`style/StyleDOMServices.{h,cpp}`, `WebCore` namespace like IR's `RenderDOMServices`) implements `DOMStyleLayer` and `ComputedStyleFacts` in one singleton. `documentStyleSheets`/`documentStyleSheetSet` return `document.styleScope()`; `createShadowRootStyleSheets` returns `makeUnique<Style::Scope>(shadowRoot)` as `ShadowRoot` does; each fact is the getter and comparison its DOM caller uses today; `destroyComputedStyle` deletes as `std::unique_ptr<Style::ComputedStyle>` does; `createFontSelector` is `CSSFontSelector::create(document)`. `createDocumentExtension` returns an empty `StyleDocumentExtension` (D1 moves the style members into it).
- **`updateDriver(Document&)`**: the driver belongs to the compose component (D8, O5), above style. `StyleDOMServices::setUpdateDriverProvider(DocumentUpdateDriver& (*)(Document&))` is the hook D1 calls when it creates `DocumentUpdateDriver.cpp`; until then `updateDriver()` is a `RELEASE_ASSERT` (no DOM caller asks for the driver before D1 switches `Document`'s members to forward to it). A forwarding driver over today's `Document` members was rejected: once D1 makes those members forward to the driver, a missing registration would recurse instead of failing loudly.
- **`Style::Scope`** gains `OVERRIDE_ABSTRACT_CAN_MAKE_CHECKEDPTR(CanMakeCheckedPtr<Scope>)` besides the base class and the markers (required by the interface's `AbstractCanMakeCheckedPtr` base). No member of `Style::DocumentScope` hides one of the 20 `TreeScopeStyleSheets` operations, so dispatch is unchanged.
- **`StyleDOMInvalidationClient`**: a free-list pool of heap-allocated slots, each a `std::variant` of `std::monostate` and the five `Style::*ChangeInvalidation` classes, constructed in place by `begin*()` and reset to `monostate` by `end()`. The slot is taken before the style object is constructed and returned to the free list only after it is destroyed, so re-entrant begins and ends during invalidation get other slots; slots never move (the style objects hold references and are not movable). Tokens are slot index + 1.
- **`CustomStyleKind` (P0b)**: the table needs a dom key that P0 did not declare. `dom/CustomStyleKind.h` has `None` plus one enumerator per class that overrides `resolveCustomStyle` today (`DataListButtonElement`, `DateTimeFieldElement`, `SearchFieldCancelButtonElement`, `SearchFieldResultsButtonElement`, `SelectFallbackButtonElement`, `SliderThumbElement`, `TextControlInnerContainer`, `TextControlInnerElement`, `TextControlInnerTextElement`, `TextControlPlaceholderElement`, `SVGElement`). N1 adds `Element::customStyleKind()` returning it.
- **`style/StyleCustomStyleResolvers.{h,cpp}`**: `Style::customStyleResolver(CustomStyleKind)` (a switch; H1, H2 and SV each add one `case` line pointing at the body they move into their own `StyleCustomStyleResolvers+<Group>.cpp`) and `Style::resolveCustomStyle(CustomStyleKind, Element&, const ResolutionContext&, const ComputedStyle*)`, which runs the registered body or, while none is registered, the element's virtual. `StyleTreeResolver` (G4's file, not IS's) keeps calling the virtual; switching it to the table is left to the package that removes the virtual (Z, with G4).
- **Wiring**: the three new TUs are `@no-unify`, so no existing style bundle shifts (the P0 lesson with `EngineDOMLayers.cpp`).
- **Verification**: `margen_g1_plumbing` gains `checkStyleLayer()` (no new target): registry identity, stylesheet interfaces, invalidation parity between the dom RAII classes and the `Style::` classes (four pseudo-class forms, an attribute change made inside the scope, two scopes ended out of stack order), facts, handle and font selector.

### IS: transitional paths left (D15)

- The `Style::*ChangeInvalidation` classes and all their dom/html call sites (N1, N2, H1-H3 switch the callers; the classes stay for style-internal use, and the pool constructs them).
- The custom-style table is empty and falls back to `Element::resolveCustomStyle` (H1, H2, SV move the bodies; Z removes the fallback and the virtual).
- `Document` and `ShadowRoot` still construct and hold their `Style::Scope` objects directly and call them by their style types (D1, N2, D3 switch them to `DOMStyleLayer` and `TreeScopeStyleSheets`); `Document` still creates its `CSSFontSelector` (D1).
- `updateDriver()` has no provider until D1 registers the compose driver.

## AN deviations

Recorded by G3 AN (branch `g3-an`, 2026-12-02; PR #29 review fixes follow the lead's `pr29-decisions.md`).

- `animation/DocumentAnimationExtension.{h,cpp}` owns the three lazily created document animation objects and the per-pseudo-element `ElementAnimationRareData` map. Controller detach runs before releasing `m_timeline`. The extension is compiled in the normal unified animation bundle; its file-static resolver and helper names have an animation-specific prefix (F5).
- The layer carries the original operation bodies from Document, Element, ShadowRoot and ContentVisibilityDocumentState, preserving guards, layout/style updates, lifetime protection and animation ordering. P0b operations remain `getAnimations(ShadowRoot&)`, `keyframesRuleDidChange(Document&, const String&)` and `cancelBackdropAnimations(Element&)`.
- **Resolver contract (F1/F2).** `DocumentAnimationExtension::setResolvers(existing, ensure)` installs both callbacks together. Existing reads the slot and returns null if absent. Ensure creates it with `createDocumentExtension`, stores it in the document's Animation slot and returns non-null; this contract is documented in `DocumentExtension.h`. `timeline(Document&)`, `ensureTimelinesController(Document&)` and `ensureStyleOriginatedTimelinesController(Document&)` use ensure; existing-state queries never create slots. Legacy storage is selected ONLY while no resolver is installed. Installed-but-absent queries and detach do nothing; no call returns to Document's legacy accessors. `ElementAnimationExtension::setResolver` reads existing slots only; absent means no effect stack, with no legacy fallback. D1/N1 install their callbacks with their slot implementations.
- **Animation caller ownership (F1).** Per lead decision AN switches all animation-directory state accessors now: DocumentTimeline (constructor registration and controller lookup), CSSAnimation, ScrollTimeline, ViewTimeline, KeyframeEffect, AnimationTimelinesController, WebAnimation (including creation) and StyleOriginatedAnimation (timeline initialization). StyleOriginatedTimelinesController has no direct Document state accessors to switch. G2's packages are merged; G2 Z rebases on these changes. Before resolver installation the statics preserve legacy behavior. Afterwards DocumentTimeline registers in the extension's controller.
- **Plumbing (F3).** `margen_g3_an_plumbing` compares timing notifications with `ContentVisibilityDocumentState::updateAnimations` on the same hidden/revealed subtree, verifies skipped-state guards and exclusion of outside animations, observes deferred named-timeline attachment through both style-resolution paths, compares removal on the same element after resetting the fixture, runs legacy detach on a throwaway document, tests lazy absent slots and ensuring resolvers, observes extension controller suspension reaching its timeline, and registers a detach observer that checks the owning timeline still exists during detach and is released afterwards. It also retains the original registry, query ordering, shadow tree, keyframe, backdrop and per-pseudo-element checks. The lead will add the target to `check-quick.sh`; AN does not edit check scripts. **D1, N1 and Z must build and run this target** when switching or removing transitional paths.

### AN: transitional paths left (D15)

These duplicates remain only until their owning G3 package switches the lower callers; Z deletes residual bodies and legacy fallbacks. Every item below is tracked, including storage and teardown.

- **D1 — Document.cpp / Document.h:** `Document::timeline`, `ensureTimelinesController`, `ensureStyleOriginatedTimelinesController`, `hasProgressBasedScrollDrivenAnimation`, `matchingAnimations`, `getAnimations` and `keyframesRuleDidChange` (original Document.cpp:7933–8040). Move `m_timeline`, `m_timelinesController` and `m_styleOriginatedTimelinesController` to the Animation extension slot and install both resolvers. Replace the teardown pair (original :837–840, controller detach then timeline release) and the `documentDidResolveStyle` call (:2595–2596). Move Page-only controller pass-throughs (`updateAnimationsAndSendEvents`, `updateStaleScrollTimelines`, `runPostRenderingUpdateAnimationTasks`) as described in D12.
- **N2 — ShadowRoot.cpp:** the complete `ShadowRoot::getAnimations` body.
- **N1 — Element.cpp / PseudoElement.cpp:** `Element::getAnimations`, the backdrop animation block in `Element::removeFromTopLayer` (original :4400–4407), and animation removal notifications in `Element::removedFromAncestor` and `PseudoElement::clearHostElement`.
- **D2 — ContentVisibilityDocumentState.cpp:** the loop in `ContentVisibilityDocumentState::updateAnimations` (original :266–276). Keep the skipped-state guard in the caller.
- **N1 — ElementRareData.h:** `hasAnimationRareData`, `animationRareData`, `ensureAnimationRareData` and `m_animationRareData` (original :100–102, :238, :310–323). Install the existing-slot resolver with the element Animation slot. Preserve the `UseType::Animations` memory report (original :187); the extension has no counterpart for this report, so N1 must query its `hasAnimationRareData()`.
- **G4 (style updater package) — exact caller switch:** `style/StyleTreeResolver.cpp:863`, `createAnimatedElementUpdate`, calls `ensureStyleOriginatedTimelinesController`; :972, `createAnimatedElementUpdate`, reads `existingTimeline`. `style/Styleable.cpp:314`, `elementWasRemoved`, and :340, `cancelStyleOriginatedAnimations`, read `styleOriginatedTimelinesController`; :867, `updateCSSScrollTimelines`, and :904, `updateCSSViewTimelines`, ensure that controller. Switch these six expressions to the corresponding DocumentAnimationExtension statics. AN does not own these files; the lead records this ownership in G3-packages.md and G4 briefs. These changes must accompany D1 integration so style and animation share one controller.
- **D1 / page runtime owners:** Page and LocalFrame's legacy Document animation accessor calls must use the extension or migrated pass-throughs when D1 removes Document storage. AN has switched every animation-directory caller; no such caller remains assigned implicitly to D1.
- **Z:** delete the resolver-uninstalled legacy fallbacks in DocumentAnimationExtension.cpp after D1/N1 land. Existing callbacks must remain non-creating; ensuring callbacks must return a stored slot, never a temporary extension.
- **G7:** move `registerAnimationLayer()`'s bootstrap caller from `registerEngineDOMLayers()` in Page::Page to MargenComposition.cpp as planned. Registration remains one named function.

- **Exact page/view-transition sites (lead, from the PR #29 re-review):** `dom/ViewTransition.cpp:649` (`protect(document())->timeline()`; owner D2, or D1 if `Document::timeline()` forwards to the extension); `page/Page.cpp:2583, 3172, 3193, 3561` and `page/LocalFrame.cpp:584, 874` (`timelinesController()`; owner D1). After D1 moves the storage, each must read the extension's timeline/controller, never a second copy.

## N1 deviations

Recorded by G3 N1 (branch `g3-n1`, 2026-12-02, base `fcb5bed1`).

### What moved where

- **C1.** `Element`, `CustomStateSet` and `ElementTextDirection` use the dom RAII scopes of `dom/StyleChangeInvalidation.h` (30 call sites); `Attr.cpp` dropped an unused invalidation include.
- **CSSOM View.** `offset*`, `client*`, `scroll*`, `currentCSSZoom`, `getBoundingClientRect`, `getClientRects`, `boundsInRootViewSpace`, `boundingBoxInRootViewCoordinates`, `absoluteEventBounds`, `screenRect`, `scrollIntoView` (both forms), `scrollIntoViewIfNeeded`, `scrollIntoViewIfNotVisible` and the box part of `scrollTo` keep their `updateLayout*` calls and forward to `DocumentLayoutQueries`. The bodies live in `rendering/RenderDOMServices.cpp` (IR copied most of them; N1 added the scroll, root-view and screen bodies and deleted the dom copies). `Element::boundingAbsoluteRectWithoutLayout()` is gone (nothing in dom called it); its body is a file-static function of `RenderDOMServices.cpp`.
- **SVG.** `synchronizeAttribute`/`synchronizeAllAttributes` call the `synchronizeLazyAttribute`/`synchronizeAllLazyAttributes` virtuals that SV declared (`const_cast` at the const callers). The four `elementWithSVGLayoutBox` sites left `Element.cpp` with the geometry bodies; their copies in `RenderDOMServices.cpp` now ask `svgLayoutBoundingBox(SVGLayoutBoxQuery::ElementGeometry)` instead of downcasting. `isNonceable` and `absoluteLinkURL` test the SVG tag by node flag and local name (`hasSVGTagName`), `nonce` and `lang` use `isHTMLElement() || isSVGElement()`.
- **Style.** `needsStyleInvalidation` reads `DOMStyleLayer::styleSheetsForNode(*this).usesHasPseudoClass()`; `resolveComputedStyle` and `resolvePseudoElementStyle` forward to `DOMStyleLayer`, whose implementation (`StyleDOMServices`, friend of `Element`) is the moved body. The facts replace every style-field read (`hasFocusableStyle`, `hasDisplayContents`/`hasDisplayNone`, `checkVisibility`, `setActive`, `setHovered`, `renderOrDisplayContentsStyle`). `ElementRareData::m_computedStyle` and `m_displayContentsOrNoneStyle` are `ComputedStyleHandle`; the setters keep a `std::unique_ptr<Style::ComputedStyle>&&` overload so that the style layer does not change.
- **Renderer.** Every renderer member call goes through `RendererHandle` (`repaint`, `computedStyle`, `isContentSkipped`, `mayRepaintInsideViewport`, `elementStateDidChange(TopLayerWillChange/DidChange)`); the handle comes from `DOMRenderLayer::rendererHandle(const Node&)`. `Element.cpp` keeps only `renderer()` null tests.
- **Animation.** The 22 animation members of `Element` (`keyframeEffectStack`, `animations`, transitions, `lastStyleChangeEventStyle`, ...) are defined in `animation/ElementAnimationAccessors.cpp` over `ElementRareData`'s `ElementExtensionSlot::Animation` (`ElementAnimationExtension`, created by `DOMAnimationLayer::createElementExtension`). `Element::getAnimations` forwards to the layer; `removedFromAncestor`, `PseudoElement::clearHostElement` and `removeFromTopLayer` use `elementWasRemoved` and `cancelBackdropAnimations`.
- **Renderer creation.** `Element::rendererKind()` (default `Generic`) and `Element::customStyleKind()` (default `None`) are new virtuals; the factory's `switch` uses `element.rendererKind()` (the transitional classifier is deleted). `Element::createElementRenderer` and `PseudoElement::rendererIsNeeded` are defined in `rendering/updating/ElementRendererFactory+Element.cpp`, with `Element::storeDisplayContentsOrNoneStyle` (a by-value `unique_ptr<ComputedStyle>`) and `RenderElement::elementStateDidChange` (the top-layer notifications).

### Deviations from the brief

1. **`Element::rendererIsNeeded` stays in dom.** Its body is `display().doesGenerateBox()`, a fact (design 1.3: "dom decision over style facts"); moving it would only add a vtable seam. `isReplaced` is an inline `return false`. `PseudoElement::rendererIsNeeded` moved (it reads the keyframe effect stack and a style helper).
2. **`Element::resolveCustomStyle`'s default is defined in `style/ElementStyleMembers.cpp`**, with `styleResolver()` and `resolveStyle()` (nothing in dom calls them): `std::optional<Style::UnadjustedStyle>` needs the complete style type, so the definition cannot stay in dom. It is a virtual, so `vtable for Element` refers to the style TU until Z removes the virtual (H1, H2 and SV move their overrides into the custom-style table first).
3. **Animation resolver.** `ElementAnimationExtension::setResolver` is not installed by `registerAnimationLayer()`: `g3_an_plumbing` installs its own resolver, and the AN fallback (`element.keyframeEffectStack({})`) now reads the same slot, so the result is identical either way. Z installs the production resolver and deletes the fallback. (See the PR for the plumbing changes N1 made.)
4. **`ElementAnimationRareData` memory report** (`DUMP_NODE_STATISTICS`) tests the slot instead of the map: the slot is created in the same call that adds the first map entry.
5. **Data headers moved into dom** (`git mv`, basename includes unchanged): `rendering/ScrollRectToVisibleOptions.h`, `rendering/HitTestRequest.h`, `rendering/HitTestSource.h`, `rendering/RenderPtr.h` (all pure data; `Element.h` names them in declarations). The page/ data headers `Element.h` still reaches (`ScrollBehavior.h`, `FocusDirection.h`, `scrolling/ScrollingNodeID.h`) are G2 Z's (G1-data-headers.md); `style/PseudoElementIdentifier.h` and `rendering/style/RenderStyleConstants.h` are G2 R's; `platform/animation/CompositeOperation.h` is G6 P2's; `style/StyleValidity.h` is N2's (through `Node.h`).
6. **`Element.h` includes no new header.** `rendererKind()` and `customStyleKind()` are declared out of line over the opaque enums `ElementRendererKind` and `CustomStyleKind` (each overrider includes the enum header it returns): every header added to `Element.h` is one more forbidden header for each of the 147 cssmodel files that reach it, and the G2 include report counts it (three small headers were +441 file/header pairs).
7. **`isInTopLayerOrBackdrop`** is declared in `Element.h` and defined at the end of `style/computed/StyleComputedStyle+GettersInlines.h` (its callers are in rendering and style), so `ElementInlines.h` includes no style header.

### P0b operations (all declared exactly once; null implementation in `DOMLayerRegistry.cpp`)

`DOMRenderLayer::rendererHandle`, `suspendWidgetHierarchyUpdates`/`resumeWidgetHierarchyUpdates` (with `dom/WidgetHierarchyUpdatesScope.h`, the dom RAII that N2 and D1 use for their `WidgetHierarchyUpdatesSuspensionScope` sites; `RenderWidget.h` gained the two static operations); `RendererHandle::mayRepaintInsideViewport` (named differently from `RenderElement::mayCauseRepaintInsideViewport`, which it would otherwise override); `FormControlTheme::supportsHover`; `DocumentLayoutQueries::scrollIntoViewWithOptions`, `scrollIntoViewAligned`, `scrollIntoViewIfNeeded`, `scrollIntoViewIfNotVisible`, `scrollBoxTo`, `innerTextOfContents` (the `plainText` call of `Element::innerText`; ED moves its body above render), `boundsInRootViewSpace`, `screenRect`; `DOMStyleLayer::styleSheetsForNode`, `resolveComputedStyle`, `resolvePseudoElementStyle` (`Element::ResolveComputedStyleMode` is now a namespace-scope enum in `Element.h`; `DOMStyleLayer.h` declares it opaque); `ComputedStyleFacts::pseudoElementStyle`; `StyleInvalidationClient::invalidateShadowParts` (free function `invalidateShadowParts` in `StyleChangeInvalidation.h`); `ElementNamespaceProvider::childShouldCreateRendererUnderForeignParent`; `DocumentHost::hasEverSetVisibilityAdjustment`.

### N1: transitional paths left (D15)

- `Element::createElementRenderer` (virtual; the factory's Generic and per-kind cases call it) and `Element::resolveCustomStyle` (virtual; the table falls back to it): both removed by Z after H1, H2, H3, SV and SV2 override `rendererKind()`/`customStyleKind()` and move their bodies.
- `friend class RenderDOMServices` and `friend class StyleDOMServices` in `Element.h`: the moved scroll and style-resolution bodies use private members; they stay while those bodies live in the layers.
- `DOMRenderLayer::rendererHandle`, `DOMStyleLayer::styleSheetsForNode`: N2 replaces them with `Node::rendererHandle()` and `TreeScope::styleSheets()` when it changes `Node::m_renderer` and `TreeScope`.
- The element resolver of the animation layer (deviation 3).
- `Document` members that `Element.cpp` still calls and D1 forwards to the update driver: `updateLayout*`, `updateStyleIfNeeded`, `styleScope()`.

### N1: evidence

`scripts/g3-gate.sh --report-only` (base `fcb5bed1` -> N1): domtree 836 -> 706 seams (C1 209 -> 169, C2 56 -> 39, C3 173 -> 144, C4 203 -> 176, C6 22 -> 20, C8 100 -> 96, C9 17 -> 6), markdom 854 -> 724, svgdom 163 -> 163. Seams whose source symbol is `Element::*`, `PseudoElement::*`, `ElementRareData::*`, `Attr::*`, `CustomStateSet::*` or `ElementTextDirection::*`: 100 -> 3 (0 in `dom/Element.cpp`, which had 99 and no longer appears in the by-source table). The three are `Element::createElementRenderer` (defined in the render TU, reached through `vtable for Element`) and `Element::styleResolver`/`Element::resolveStyle` (defined in the style TU, reached only through `SVGElement::resolveCustomStyle`): the gate attributes a seam to the symbol's owner name, so a body relocated to an upper TU is still an `Element::` source while something in the closure references it. The first two disappear with Z's removal of the virtual; the SVG path disappears when SV moves `resolveCustomStyle` into the table.
`g3-dom-includes.py --report-only` over the six N1 manifest files: 634 -> 158 file/header violations (362 -> 81 distinct headers). What is left comes through headers of other packages (`ContainerNodeInlines.h`, `NodeInlines.h`, `Document.h`, `TreeScope.h`: N2, D1) and the data headers of deviation 5.

## N2 deviations

Recorded by G3 N2 (branch `g3-n2`, 2026-12-02, base `269084c8`).

### What moved where

- **C1.** `ContainerNode` (4 sites) and `CharacterData` (2 sites) use the dom `ChildChangeInvalidation` of `dom/StyleChangeInvalidation.h`; the 7 `WidgetHierarchyUpdatesSuspensionScope` sites of `ContainerNode` use the dom `WidgetHierarchyUpdatesScope`.
- **Renderer.** `Node::m_renderer` is a `RendererHandle*`; `Node::rendererHandle()` is the new inline read. `renderStyle()` (`NodeRenderStyle.h`, which now includes only `Node.h` and `RendererHandle.h`) reads `computedStyle()` through the handle. `Node::absoluteBoundingRect` forwards to `DocumentLayoutQueries::absoluteBoundingRect`, `convertToPage`/`convertFromPage` to `localToAbsolute`/`absoluteToLocal` (the node's own-renderer check stays in dom). The eight teardown sites of `ContainerNode`, `Node::setManuallyAssignedSlot` and `SlotAssignment` call `DOMRenderLayer::tearDownRenderer(s)*`. `Text::createTextRenderer` stays a member of `Text` and is defined in the new `rendering/updating/ElementRendererFactory+Text.cpp` (`@no-unify`).
- **Facts.** `computeEditabilityFromComputedStyle` reads `isUsedUserSelectAll` and the three `isUsedUserModify*` facts; `canStartSelection` reads `isUserDragElement` and `isUsedUserSelectNone`. `willRespondToMouseClickEvents` takes its style pointer unchanged (it reads no field itself).
- **TreeScope.** The SVG resources map is the SVG tree-scope extension: `TreeScope::extension(slot)` / `ensureExtension(slot)` (created by `ElementNamespaceProvider::createTreeScopeExtension`), the 11 `TreeScope::*SVGResource*` members and `SVGResourcesMap` are gone, and their 41 call sites in 13 svg/rendering files use `svgTreeScopeExtension(treeScope)` (new inline in `svg/SVGDOMNamespace.h`, which keeps the lazy creation of the old `svgResourcesMap()`). `nodeFromPoint` and `elementsFromPoint` forward to `DocumentLayoutQueries` (the early `hasLivingRenderTree()` return of `elementFromPoint` stays); `TreeScope::styleSheets()` returns the shadow root's collection or `DOMStyleLayer::documentStyleSheets`.
- **ShadowRoot.** Owns `std::unique_ptr<TreeScopeStyleSheets>` created by `DOMStyleLayer::createShadowRootStyleSheets` (accessor `styleSheetCollection()`; `ShadowRoot::styleSheets()` is the DOM `StyleSheetList` and keeps its name). `ShadowRoot::styleScope()` stays for the style layer's callers as an inline declared in `ShadowRoot.h` and defined in `style/StyleScope.h` (G1 D10 technique; `static_cast<Style::Scope&>`). `ShadowRoot::getAnimations()` is defined in `animation/ElementAnimationAccessors.cpp` over `DOMAnimationLayer::getAnimations(ShadowRoot&)` (its return type needs the complete animation types). The `m_styleScope->document() == &newDocument` assert of `moveShadowRootToNewDocument` is dropped: it checked `Style::Scope`'s constructor.
- **Events.** `EventPath::eventTargetRespectingTargetRules` asks `Element::eventRetargetingHost()` (node flag first, so non-SVG nodes skip the virtual call); `ContainerNode::rebuildSVGExtensionsElementsIfNecessary` keeps its two guards (document has an SVG extension, shadow host is not a `<use>`: tested by `elementName() == ElementNames::SVG::use`) and calls `ElementNamespaceProvider::rebuildElements`. `Node::removedLastRef` calls `detachAllLazyProperties()` for SVG nodes. `MouseRelatedEvent` no longer names `LocalFrameViewBase`: the window conversions are `EventView` operations (`DOMWindow` implements them over its frame view; `eventFrameView()` is removed), the target-relative offset and layer location are `DocumentLayoutQueries::mouseEventRelativeLocation`. `Range::getClientRects` and `Range::boundingClientRect` forward to `clientRects(const Range&)` and `boundingClientRect(const SimpleRange&)`.
- **Data header.** `style/StyleValidity.h` (three enums, no includes; `Node.h` names `Style::Validity`) moved to `dom/` with a decision row in `G1-data-headers.md`.

### Deviations from the brief

1. **The accessor definitions stay in dom** (the lead's ordering note): about 50 dom/html files outside N2 (D1, D2, H1-H3, ED) still call `renderer()`, `renderBox()` or `renderBoxModelObject()` without a render include, so moving the definitions would fail `-Werror=undefined-inline` in files this package does not own. `Node::renderer()` stays inline in `Node.h` and converts the handle back with a `reinterpret_cast<RenderObject*>`: that is the same address because `RenderObject` derives from `RenderObjectHandle : RendererHandle` as its first, primary base (single polymorphic chain, offset 0 in the Itanium ABI); `Node::setRenderer` asserts it and `margen_g1_plumbing` (`checkNodeLayer`) checks it on the renderers of an element, a text node and the document. `renderBox()` and `renderBoxModelObject()` stay in `NodeInlines.h` and `ContainerNode::renderer()` in `ContainerNodeInlines.h`, so these two headers keep `RenderBox.h` and `RenderElement.h`. `Node.h` and `ContainerNode.h` include no upper header.
2. **`EventDispatcher.cpp` keeps `LocalFrameViewBase.h`**: `RefPtr protectedView { document->frameView() }` keeps the view alive across dispatch, and `Document::frameView()` belongs to D1 (a view-retaining interface is D1's design, with the layout-context couplings of C6).
3. **`MouseRelatedEvent.h` changed** (not in the package list): its three private-in-practice static helpers took `LocalFrameViewBase*`; they take `EventView*` now (no other user).
4. **Three files outside the package list changed for compilation or for the switched callers**: `editing/ReplaceSelectionCommand.cpp` (one include: it relied on `NodeRenderStyle.h` for `RenderObjectStyle.h`), `page/DOMWindow.{h,cpp}` (the `EventView` implementation), and the 13 svg/rendering files of the tree-scope callers (SV's brief gave N2 these call sites).
5. **No header is added to `TreeScope.h`'s closure**: the first version included `DocumentExtension.h` and raised the G2 include count by 144 pairs and one header (every css model file reaches `TreeScope.h`); `TreeScope.h` forward-declares `TreeScopeExtension` and `TreeScopeExtensionSlot` and sizes the array as `1`, checked by a `static_assert` in `TreeScope.cpp`.
6. **Dead branches**: the `ENABLE(PAN_SCROLLING)` and iOS touch branches of `Node::defaultEventHandler` still name `RenderBox`; neither is compiled in Margen, so they carry no seam and no include, and they are left as they are.

### N2: P0b operations (declared once; null implementation in `DOMLayerRegistry.cpp`)

`ElementNamespaceProvider::rebuildElements(Document&)` (SVG provider implements it); `DocumentLayoutQueries::absoluteBoundingRect(Node&, bool*)`, `mouseEventRelativeLocation(Node&, ...)` (struct `MouseEventRelativeLocation`) and `boundingClientRect(const SimpleRange&)` (`RenderDOMServices` implements them with the bodies they replaced); `EventView::hasEventFrameView`, `windowToDocumentPoint`, `documentToClientPoint`, `documentToClientOffset`, `documentToAbsoluteScaleFactor`, `contentsToRootView` (`DOMWindow` implements them, no null object exists for `EventView`). Wiring commit: `Headers.cmake` (`dom/StyleValidity.h` replaces `style/StyleValidity.h`), `Sources.txt` (`rendering/updating/ElementRendererFactory+Text.cpp @no-unify`), `G3-domtree-sources.txt`, `G1-data-headers.md`.

### N2: transitional paths left (D15)

- The definitions of `Node::renderer()`, `renderBox()`, `renderBoxModelObject()` and `ContainerNode::renderer()` in dom (deviation 1); Z moves them to `rendering/NodeRendererInlines.h` (`toRenderer`) after D2, H1-H3 and ED switched their callers, and drops `RenderBox.h` and `RenderElement.h` from `NodeInlines.h` and `ContainerNodeInlines.h`.
- `DOMRenderLayer::rendererHandle(const Node&)` and `DOMStyleLayer::styleSheetsForNode(const Node&)` (N1's operations): `Element.cpp` still uses them; replace them with `Node::rendererHandle()` and `node.treeScope().styleSheets()` and delete the operations.
- `Document::svgExtensionsIfExists()` is still the guard of `rebuildSVGExtensionsElementsIfNecessary` (D1 moves the extension into its slot).
- `Style::Scope::forNode` stays for the style layer; the dom/html callers (`HTMLLinkElement`, `HTMLStyleElement`, `InlineStyleSheetOwner`, ...) switch to `treeScope().styleSheets()` with D1/D3.
- `EventDispatcher.cpp`'s `LocalFrameViewBase.h` (deviation 2).

### N2: evidence

`scripts/g3-gate.sh --report-only` (base `269084c8` -> N2): domtree 707 -> 637 seams (C1 169 -> 129, C2 39 -> 35, C3 143 -> 133, C4 178 -> 174, C6 20 -> 19, C8 96 -> 85), markdom 725 -> 639, svgdom 163 -> 163. Seams whose source symbol is in the N2 files: 65 -> 0 (`ContainerNode` 43, `MouseRelatedEvent` 5, `Node` 4, `CharacterData` 4, `ShadowRoot` 4, `EventDispatcher` 2, `EventPath` 2, `TreeScope` 1). `g3-dom-includes.py --report-only` over the 12 N2 `.cpp` files: 1306 -> 363 file/header violations (312 -> 94 distinct headers); what is left comes through `Document.h` (D1), `ContainerNodeInlines.h`/`NodeInlines.h` (deviation 1) and the page/loader data headers with owners. `g1-gate.sh --report-only`: 0 PAGE cuts, STOP 343/340/340/0, includes 0 violations (220 objects); `g2-gate.sh --report-only`: css 37 seams, resload 45 seams, includes `213/408 files; 16871 file/header violations; 336 distinct forbidden headers`, identical to the base. `check-quick.sh`: plumbing (G1 incl. the new `checkNodeLayer`, SV, IS, AN) PASS, ratchet `golden: 480 current: 484 lost: 0` GREEN, features 29 passing. `check-full.sh`: `18120 tests, golden: 14876 current: 14982 lost: 0 newly passing: 106` GREEN, `FULL TIER OK`.


## D2 deviations

Recorded by G3 D2 (branch `g3-d2`, 2026-12-03, base `ba3a0508`; implemented by GPT-6.1 Sol (Codex), finished and verified on the merged tree by Claude Sonnet 5.5). The tree was merged with `origin/rust-workspace` (`0d72c668`, G4 P3/P4) and `origin/g3-d1` (D1 not yet landed). Both D1 and D2 declared `ElementNamespaceProvider::createNamespaceDocument` identically; the merge keeps one declaration.


### What moved where

All 17 D2 service implementation files were migrated. They contain 35 registry dispatch expressions, alongside renderer-handle repaint/skipped-state reads and the SVG resize query.

- Markers use layout queries for selection-height text quads, replaced-renderer classification and overflow clipping. An abstract marker-frame context retains the host and frame view across the same layout update as before; subframe clipping is read after that update.
- Resize observations keep the SVG guard in DOM with SVGLayoutBoxQuery::ResizeObservation, including the engaged-but-empty SVG box case. Box/logical-box sizes, padding offsets and diagnostic renderer output are render queries. Fragment search uses style facts and block/text-renderer queries.
- Content visibility preserves its skipped-state guard before DOMAnimationLayer::contentVisibilityDidRevealSubtree; renderer skipped state and computed-style reads use existing handle/facts protocols. Find-reveal and view-transition type invalidation also use the DOM interfaces.
- View-transition capture algorithms, paint-order traversal, snapshots and captured style storage live in rendering/RenderViewTransition.{h,cpp}. ViewTransition and transferred ViewTransitionParams own capture state through DocumentExtension. Lifecycle/API calls dispatch through DOMRenderLayer. Selector consumers receive ordered names and lightweight capture facts (class spans, old-image presence and new-element presence), without seeing snapshots or computed style. Frame processing obtains its timeline from AN's registered animation layer, never legacy document storage.
- Constant-property values are owned and destroyed by style-owned ConstantPropertyStorage; DOM builds the same variable data and preserves invalidation timing. The null storage drops writes; reading a map of style values requires a style provider, like the existing null computed-style facts.
- Namespace-provider operations preserve SVG document construction, visited-link hashing and script-element classification. The animation-specific quirk body lives in animation/DOMServiceQuirks.cpp; its DOM quirk predicate has external linkage.
- The active image-overlay container query moved to render. Existing disabled IMAGE_ANALYSIS, DRAG_SUPPORT and iOS-only bodies retain their feature guards.

No Document.* or DocumentInlines.h file changed. No header moved into dom/; the G1 decision checker reports 0 problems.

### Commits and handoff

P0b commits: 89019c81 (observer/marker and namespace services), 625bf720 (additive, alphabetically placed wiring; all new TUs are @no-unify), and d1fd42a3 (capture, storage and observer protocols).

Mechanical caller handoff: c96e43d8.

| Files | Owner |
|---|---|
| animation/WebAnimationUtilities.cpp | AN / G2 |
| dom/IntersectionObserver.h | D2 API declaration |
| rendering/RenderLayerCompositor.cpp | G5 render |
| rendering/updating/RenderTreeUpdaterViewTransition.cpp, style/StyleTreeResolver.cpp | G4 compose |
| style/ElementRuleCollector.cpp | G4 style |
| style/selectors/SelectorChecker.cpp | D3 |
| Source/Margen/g1_plumbing.cpp | lead / P0 plumbing |

The two render consumers include the defining capture-state header. Other consumers use DOM capture facts. Plumbing additions check actual migrated callers against native resize and marker geometry, observe intersection records, and exercise capture, transferred-state ownership, activation and frame completion. Existing plumbing assertions were not removed or weakened.

### D2: transitional paths left (D15)

No duplicate active D2 animation, geometry, capture or constant-property implementation remains in DOM. Render-only accessors on ViewTransition remain declared for existing render consumers, with bodies in the render TU. D1 owns moving the document's active-transition and content-visibility slots; D2 does not edit document storage. The existing N2 renderer-accessor transition and ED rendered-text helpers remain their owners' work.

Per-TU include dependencies that remain in D2 come through shared headers (Document, N2 node inlines, ED text/selection helpers, and earlier-gate value/resource headers). They are reported without an allowlist or gate change. Disabled-feature code is unchanged in behavior.

- `dom/ViewTransition.cpp:649` (the AN transitional list): `protect(document())->timeline()` is gone from dom. The frame step lives in `rendering/RenderViewTransition.cpp` and reads the timeline through `DOMLayerRegistry::animation().timeline(document)`, so it follows D1's extension slot and never a second copy.

### D2: evidence

Merged tree (base + G4 P3/P4 + g3-d1 + D2), `scripts/g3-gate.sh --report-only` (D2 baseline on `ba3a0508` in brackets): domtree 439 seams [636], markdom 439 [638], svgdom 163 [163]. Seams whose source symbol is in D2 files: 0 [7 / 7 / 0]; the reduction beyond D2's own seams comes from D1. `g3-dom-includes.py --report-only` over the 17 D2 sources: 395 file/header violations, 104 distinct headers [1558, 303]. `g1-gate.sh`: 225 lower-layer objects, 0 violations [221, 0]. `g2-gate.sh`: includes 17995 violations / 361 headers [17259 / 355]; every header added since the baseline (`style/values/PseudoElementIdentifier.h`, `dom/StyleInvalidationClient.h`, `style/StyleRenderFactsProvider.h`, `style/StyleRenderInputs.h`, `style/StyleResolutionSession.h`, `style/StyleAnchorInputs.h`, `rendering/anchors/G4AnchorScrollSnapshots.h`) comes from G4 P3/P4 and D1, none from D2 files. `g1-include-entries.py --check-decisions`: 0 problems. Six-target build plus `margen_g1_plumbing`, `margen_g3_an_plumbing`, `margen_g4_p3_plumbing`, `margen_g4_p4_plumbing`: exit 0. `check-quick.sh`: all plumbing PASS (G1 including D2 DOM services and D1, SV, AN, G4 P3, G4 P4), ratchet `golden: 480 current: 484 lost: 0` GREEN, features 29 passing. `check-full.sh`: `18120 tests, golden: 14876 current: 14982 lost: 0 newly passing: 106` GREEN, `FULL TIER OK`.

## SV2 deviations

Recorded by G3 SV2 (branch `g3-sv2`; original implementation Claude Sonnet 5.5, resumed by GPT-6.1 Sol (Codex)). Renderer creation uses 28 render-layer factories (26 owned classes and the SV-owned SVGSVGElement/SVGUseElement handoff). SVG DOM renderer/style reads, notifications, geometry, CTM and paint preparation dispatch through DOMSVGLayers. The image supplier retains the original renderer/type/cache guards and lazy read. Clip/mask repaint algorithms and the text renderer-to-element adapter retain their public declarations for render consumers, with bodies in the owned render TU.

### SV2: transitional paths left

Fix-round lead decisions: preserve package ownership and give every remaining svgdom seam an owner whose brief covers its removal. SV-owned files remain unchanged in this round: their **19 seams belong to G3 Z**. The **four SVGElementRareData.h seams also belong to G3 Z**, separately from SV ownership; SVGPropertyAnimator reaches them through setUseOverrideComputedStyle/computedStyle. SVGLengthContext and the numeric-template instantiations of its valueForSizeType calls (**9 seams**) belong to **G2 Z**. *(Closed by G2 Z: rows 25 to 29 and their kin no longer appear; see `G2-design.md` "Z results".)*

The **three Path backend seams belong to G6 P3**, whose exact Verify line is “no seam from `Path::*`/`PathUtilities` to `PathSkia`” (`G6-packages.md`, P3). The **seven software-applier seams belong to G6 P9**: its Verify line is “no seam from `FE*`/`SourceGraphic`/`SourceAlpha`/`FilterImage` to any applier, Skia or `svg/`”; its implementation moves the applier factories out of the effect vtables (`G6-packages.md`, P9). G3 Z tracks both prerequisites before closing G3; these assignments do not waive O2.

The **five filter paint seams outside P9's scope (original rows 34, 35, 45–47) are cut by SV2**, through the supplied filter runtime and ImageBufferAllocator paint operations. They retain GraphicsContext's shadow-offset convention and ImageBuffer's exact clamping/drawing behavior without resolving a global backend in the filter graph.

The following inventory retains the original review row IDs and lists the **42 remaining seams**, one source-to-target edge per row. Template entries name the value header and their SVGLengthContext call site. No row is an allowlist or an unowned exception.

| # | Source file:symbol | Foreign symbol | Owner |
|---|---|---|---|
| 1 | `svg/SVGElement.cpp:WebCore::SVGElement::svgAttributeChanged(WebCore::QualifiedName const&)` | `WebCore::LegacyRenderSVGResourceContainer::idChanged()` | G3 Z |
| 2 | `svg/SVGElement.cpp:WebCore::SVGElement::svgAttributeChanged(WebCore::QualifiedName const&)` | `WebCore::RenderSVGResourceContainer::idChanged()` | G3 Z |
| 3 | `svg/SVGElement.cpp:WebCore::SVGElement::buildPendingResourcesIfNeeded()` | `WebCore::LegacyRenderSVGResourceContainer::markAllClientsForRepaint()` | G3 Z |
| 4 | `svg/SVGElementRareData.h:WebCore::SVGElementRareData::overrideComputedStyle(WebCore::Element&, WebCore::Style::ComputedStyle const*)` | `WebCore::Style::Resolver::~Resolver()` | G3 Z |
| 5 | `svg/SVGElementRareData.h:WebCore::SVGElementRareData::overrideComputedStyle(WebCore::Element&, WebCore::Style::ComputedStyle const*)` | `WTF::RefCounted<WebCore::Style::MatchResult>::deref() const` | G3 Z |
| 6 | `svg/SVGElementRareData.h:WebCore::SVGElementRareData::overrideComputedStyle(WebCore::Element&, WebCore::Style::ComputedStyle const*)` | `WebCore::Style::ComputedStyleBase::~ComputedStyleBase()` | G3 Z |
| 7 | `svg/SVGElementRareData.h:WebCore::SVGElementRareData::~SVGElementRareData()` | `WebCore::Style::ComputedStyleBase::~ComputedStyleBase()` | G3 Z |
| 8 | `platform/graphics/Path.cpp:WebCore::Path::transform(WebCore::AffineTransform const&)` | `WebCore::PathSkia::transform(WebCore::AffineTransform const&)` | G6 P3 |
| 9 | `svg/SVGUseElement.cpp:WebCore::SVGUseElement::getBBox(WebCore::StyleUpdateStrategy)` | `WebCore::RenderSVGTransformableContainer::additionalContainerTranslation() const` | G3 Z |
| 10 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::localCoordinateSpaceTransform(WebCore::CTMScope) const` | `WebCore::Style::Evaluation<WebCore::Style::LineWidth, WebCore::LayoutUnit>::operator()(WebCore::Style::LineWidth const&, WebCore::Style::ZoomFactor, float)` | G3 Z |
| 11 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::localCoordinateSpaceTransform(WebCore::CTMScope) const` | `WebCore::RenderView::pageZoomFactor() const` | G3 Z |
| 12 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::localCoordinateSpaceTransform(WebCore::CTMScope) const` | `WebCore::RenderObject::localToAbsolute(WebCore::FloatPoint const&, WTF::OptionSet<WebCore::MapCoordinatesMode, (WTF::ConcurrencyTag)0>, bool*) const` | G3 Z |
| 13 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::localCoordinateSpaceTransform(WebCore::CTMScope) const` | `WebCore::RenderBoxModelObject::computedCSSPaddingTop() const` | G3 Z |
| 14 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::localCoordinateSpaceTransform(WebCore::CTMScope) const` | `WebCore::RenderBoxModelObject::computedCSSPaddingLeft() const` | G3 Z |
| 15 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::svgAttributeChanged(WebCore::QualifiedName const&)` | `WebCore::RenderSVGRoot::viewportContainer() const` | G3 Z |
| 16 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::svgAttributeChanged(WebCore::QualifiedName const&)` | `WebCore::RenderLayerModelObject::updateHasSVGTransformFlags()` | G3 Z |
| 17 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::svgAttributeChanged(WebCore::QualifiedName const&)` | `WebCore::RenderReplaced::setNeedsLayoutIfNeededAfterIntrinsicSizeChange()` | G3 Z |
| 18 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::svgAttributeChanged(WebCore::QualifiedName const&)` | `WebCore::LegacyRenderSVGRoot::isEmbeddedThroughFrameContainingSVGDocument() const` | G3 Z |
| 19 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::svgAttributeChanged(WebCore::QualifiedName const&)` | `WebCore::RenderSVGRoot::isEmbeddedThroughFrameContainingSVGDocument() const` | G3 Z |
| 20 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::svgAttributeChanged(WebCore::QualifiedName const&)` | `WebCore::RenderObject::invalidateContentLogicalWidths(WebCore::MarkingBehavior, WebCore::RenderBlock const*)` | G3 Z |
| 21 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::svgAttributeChanged(WebCore::QualifiedName const&)` | `WebCore::RenderObject::setLayerNeedsFullRepaint()` | G3 Z |
| 22 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::svgAttributeChanged(WebCore::QualifiedName const&)` | `WebCore::RenderObject::scheduleLayout(WebCore::RenderElement*)` | G3 Z |
| 23 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::svgAttributeChanged(WebCore::QualifiedName const&)` | `WebCore::RenderObject::markContainingBlocksForLayout(WebCore::RenderElement*)` | G3 Z |
| 24 | `platform/graphics/Path.cpp:WebCore::Path::ensurePlatformPathImpl()` | `WebCore::PathSkia::create(std::span<WebCore::PathSegment const, 18446744073709551615ul>)` | G6 P3 |
| 25 | `platform/graphics/Path.cpp:WebCore::Path::applyElements(WTF::Function<void (WebCore::PathElement const&)> const&) const` | `WebCore::PathSkia::applyElements(WTF::Function<void (WebCore::PathElement const&)> const&) const` | G6 P3 |
| 26 | `svg/SVGSVGElement.cpp:WebCore::SVGSVGElement::computeCurrentViewportSizeExcludingZoom() const` | `WebCore::RenderBox::contentBoxRect() const` | G3 Z |
| 27 | `svg/SVGLengthContext.cpp:WebCore::SVGLengthContext::resolveValueToUserUnits(float, WebCore::CSS::LengthPercentageUnit const&, WebCore::SVGLengthMode) const` | `WebCore::Style::ComputedStyleBase::metricsOfPrimaryFont() const` | G2 Z |
| 28 | `style/values/primitives/StylePrimitiveNumeric.h:decltype(auto) WebCore::Style::PrimitiveNumeric<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> >::switchOn<WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCoordinateComponent>(WebCore::Style::SVGCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Length<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCoordinateComponent>(WebCore::Style::SVGCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Percentage<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCoordinateComponent>(WebCore::Style::SVGCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> > const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCoordinateComponent>(WebCore::Style::SVGCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(auto:1 const&)#1}>(WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCoordinateComponent>(WebCore::Style::SVGCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Length<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCoordinateComponent>(WebCore::Style::SVGCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Percentage<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCoordinateComponent>(WebCore::Style::SVGCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> > const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCoordinateComponent>(WebCore::Style::SVGCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(auto:1 const&)#1}&&) const` | `WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> >::range` | G2 Z |
| 29 | `style/values/primitives/StylePrimitiveNumeric.h:decltype(auto) WebCore::Style::PrimitiveNumeric<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> >::switchOn<WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadius>(WebCore::Style::SVGRadius const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Length<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadius>(WebCore::Style::SVGRadius const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Percentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadius>(WebCore::Style::SVGRadius const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> > const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadius>(WebCore::Style::SVGRadius const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(auto:1 const&)#1}>(WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadius>(WebCore::Style::SVGRadius const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Length<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadius>(WebCore::Style::SVGRadius const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Percentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadius>(WebCore::Style::SVGRadius const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> > const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadius>(WebCore::Style::SVGRadius const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(auto:1 const&)#1}&&) const` | `WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> >::range` | G2 Z |
| 30 | `style/values/primitives/StylePrimitiveNumericOrKeyword.h:decltype(auto) WebCore::Style::PrimitiveNumericOrKeyword<WebCore::Style::LengthPercentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float>, WebCore::Constant<(WebCore::CSSValueID)340> >::switchOn<WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadiusComponent>(WebCore::Style::SVGRadiusComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Length<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadiusComponent>(WebCore::Style::SVGRadiusComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Percentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadiusComponent>(WebCore::Style::SVGRadiusComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> > const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadiusComponent>(WebCore::Style::SVGRadiusComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(auto:1 const&)#1}>(WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadiusComponent>(WebCore::Style::SVGRadiusComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Length<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadiusComponent>(WebCore::Style::SVGRadiusComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Percentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadiusComponent>(WebCore::Style::SVGRadiusComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> > const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGRadiusComponent>(WebCore::Style::SVGRadiusComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(auto:1 const&)#1}&&) const` | `WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> >::range` | G2 Z |
| 31 | `style/values/primitives/StylePrimitiveNumeric.h:decltype(auto) WebCore::Style::PrimitiveNumeric<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> >::switchOn<WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCenterCoordinateComponent>(WebCore::Style::SVGCenterCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Length<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCenterCoordinateComponent>(WebCore::Style::SVGCenterCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Percentage<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCenterCoordinateComponent>(WebCore::Style::SVGCenterCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> > const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCenterCoordinateComponent>(WebCore::Style::SVGCenterCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(auto:1 const&)#1}>(WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCenterCoordinateComponent>(WebCore::Style::SVGCenterCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Length<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCenterCoordinateComponent>(WebCore::Style::SVGCenterCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Percentage<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCenterCoordinateComponent>(WebCore::Style::SVGCenterCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> > const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::SVGCenterCoordinateComponent>(WebCore::Style::SVGCenterCoordinateComponent const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(auto:1 const&)#1}&&) const` | `WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[fff0000000000000], (double)[7ff0000000000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeZoomOptions)1}, float> >::range` | G2 Z |
| 32 | `style/values/primitives/StylePrimitiveNumericOrKeyword.h:decltype(auto) WebCore::Style::PrimitiveNumericOrKeyword<WebCore::Style::LengthPercentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)2, (WebCore::CSS::RangeZoomOptions)1}, float>, WebCore::Constant<(WebCore::CSSValueID)340>, WebCore::Constant<(WebCore::CSSValueID)498>, WebCore::Constant<(WebCore::CSSValueID)500>, WebCore::Constant<(WebCore::CSSValueID)503>, WebCore::Constant<(WebCore::CSSValueID)448>, WebCore::Constant<(WebCore::CSSValueID)502>, WebCore::Constant<(WebCore::CSSValueID)496>, WebCore::Constant<(WebCore::CSSValueID)497> >::switchOn<WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::PreferredSize>(WebCore::Style::PreferredSize const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Length<WebCore::CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)2, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::PreferredSize>(WebCore::Style::PreferredSize const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Percentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)2, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::PreferredSize>(WebCore::Style::PreferredSize const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)2, (WebCore::CSS::RangeZoomOptions)1}, float> > const&)#1}, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::PreferredSize>(WebCore::Style::PreferredSize const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(auto:1 const&)#1}>(WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::PreferredSize>(WebCore::Style::PreferredSize const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Length<WebCore::CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)2, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::PreferredSize>(WebCore::Style::PreferredSize const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::Percentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)2, (WebCore::CSS::RangeZoomOptions)1}, float> const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::PreferredSize>(WebCore::Style::PreferredSize const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)2, (WebCore::CSS::RangeZoomOptions)1}, float> > const&)#1}&&, WebCore::SVGLengthContext::valueForSizeType<WebCore::Style::PreferredSize>(WebCore::Style::PreferredSize const&, WebCore::Style::ZoomFactor, WebCore::SVGLengthMode)::{lambda(auto:1 const&)#1}&&) const` | `WebCore::Style::UnevaluatedCalculation<WebCore::CSS::LengthPercentage<WebCore::CSS::Range{(double)[0000000000000000], (double)[417fffffd0000000], (WebCore::CSS::RangeParseTimeBehavior)0, (WebCore::CSS::RangeParseTimeBehavior)2, (WebCore::CSS::RangeZoomOptions)1}, float> >::range` | G2 Z |
| 33 | `svg/SVGLengthContext.cpp:WebCore::SVGLengthContext::computeNonCalcLength(float, WebCore::CSS::LengthUnit) const` | `WebCore::Style::computeNonCalcLengthDouble(double, WebCore::CSS::LengthUnit, WebCore::CSSToLengthConversionData const&)` | G2 Z |
| 36 | `svg/SVGLengthContext.cpp:WebCore::SVGLengthContext::cssConversionData() const` | `WebCore::Style::conversionDataForStyle(WebCore::Style::ComputedStyle const&, WebCore::Style::ComputedStyle const*, WebCore::Style::ComputedStyle const*, WebCore::RenderView const*, WebCore::Element const*, WebCore::CSS::RangeZoomOptions)` | G2 Z |
| 37 | `platform/graphics/filters/software/FEMergeSoftwareApplier.cpp:WebCore::FEMergeSoftwareApplier::apply(WebCore::Filter const&, std::span<WTF::Ref<WebCore::FilterImage, WTF::RawPtrTraits<WebCore::FilterImage>, WTF::DefaultRefDerefTraits<WebCore::FilterImage> > const, 18446744073709551615ul>, WebCore::FilterImage&) const` | `WebCore::GraphicsContext::drawImageBuffer(WebCore::ImageBuffer&, WebCore::FloatRect const&, WebCore::ImagePaintingOptions)` | G6 P9 |
| 38 | `svg/SVGLengthContext.cpp:WebCore::SVGLengthContext::resolveValueFromUserUnits(float, WebCore::CSS::LengthPercentageUnit const&, WebCore::SVGLengthMode) const` | `WebCore::Style::ComputedStyleBase::metricsOfPrimaryFont() const` | G2 Z |
| 39 | `platform/graphics/filters/software/FETileSoftwareApplier.cpp:WebCore::FETileSoftwareApplier::apply(WebCore::Filter const&, std::span<WTF::Ref<WebCore::FilterImage, WTF::RawPtrTraits<WebCore::FilterImage>, WTF::DefaultRefDerefTraits<WebCore::FilterImage> > const, 18446744073709551615ul>, WebCore::FilterImage&) const` | `WebCore::GraphicsContext::drawImageBuffer(WebCore::ImageBuffer&, WebCore::FloatPoint const&, WebCore::ImagePaintingOptions)` | G6 P9 |
| 40 | `platform/graphics/filters/software/FETileSoftwareApplier.cpp:WebCore::FETileSoftwareApplier::apply(WebCore::Filter const&, std::span<WTF::Ref<WebCore::FilterImage, WTF::RawPtrTraits<WebCore::FilterImage>, WTF::DefaultRefDerefTraits<WebCore::FilterImage> > const, 18446744073709551615ul>, WebCore::FilterImage&) const` | `WebCore::ImageBuffer::create(WebCore::FloatSize const&, WebCore::RenderingMode, WebCore::RenderingPurpose, float, WebCore::DestinationColorSpace const&, WebCore::ImageBufferFormat, WebCore::GraphicsClient*)` | G6 P9 |
| 41 | `platform/graphics/filters/software/FEBlendSoftwareApplier.cpp:WebCore::FEBlendSoftwareApplier::apply(WebCore::Filter const&, std::span<WTF::Ref<WebCore::FilterImage, WTF::RawPtrTraits<WebCore::FilterImage>, WTF::DefaultRefDerefTraits<WebCore::FilterImage> > const, 18446744073709551615ul>, WebCore::FilterImage&) const` | `WebCore::GraphicsContext::drawImageBuffer(WebCore::ImageBuffer&, WebCore::FloatRect const&, WebCore::ImagePaintingOptions)` | G6 P9 |
| 42 | `platform/graphics/filters/software/FEOffsetSoftwareApplier.cpp:WebCore::FEOffsetSoftwareApplier::apply(WebCore::Filter const&, std::span<WTF::Ref<WebCore::FilterImage, WTF::RawPtrTraits<WebCore::FilterImage>, WTF::DefaultRefDerefTraits<WebCore::FilterImage> > const, 18446744073709551615ul>, WebCore::FilterImage&) const` | `WebCore::GraphicsContext::drawImageBuffer(WebCore::ImageBuffer&, WebCore::FloatRect const&, WebCore::ImagePaintingOptions)` | G6 P9 |
| 43 | `platform/graphics/filters/software/FEDisplacementMapSoftwareApplier.cpp:WebCore::FEDisplacementMapSoftwareApplier::apply(WebCore::Filter const&, std::span<WTF::Ref<WebCore::FilterImage, WTF::RawPtrTraits<WebCore::FilterImage>, WTF::DefaultRefDerefTraits<WebCore::FilterImage> > const, 18446744073709551615ul>, WebCore::FilterImage&) const` | `WebCore::GraphicsContext::drawImageBuffer(WebCore::ImageBuffer&, WebCore::FloatRect const&, WebCore::ImagePaintingOptions)` | G6 P9 |
| 44 | `platform/graphics/filters/software/FECompositeSoftwareApplier.cpp:WebCore::FECompositeSoftwareApplier::apply(WebCore::Filter const&, std::span<WTF::Ref<WebCore::FilterImage, WTF::RawPtrTraits<WebCore::FilterImage>, WTF::DefaultRefDerefTraits<WebCore::FilterImage> > const, 18446744073709551615ul>, WebCore::FilterImage&) const` | `WebCore::GraphicsContext::drawImageBuffer(WebCore::ImageBuffer&, WebCore::FloatRect const&, WebCore::ImagePaintingOptions)` | G6 P9 |


The generic Element factory virtual and other packages' factory fallbacks remain for Z; no duplicate implementation remains for the 28 migrated SVG kinds.

Renderer-only SVG helper declarations remain available to upper callers; their bodies now live in rendering/svg/RenderSVGDOMUpdates.cpp. **G3 Z owns removal** of `SVGClipPathElement::shouldApplyPathClipping`, `SVGClipPathElement::calculateClipContentRepaintRect`, `SVGMaskElement::calculateMaskContentRepaintRect`, and `SVGTextPositioningElement::elementFromRenderer`: migrate their render callers to render free functions taking the element, then remove the svgdom member declarations. These are transitional exports, not an accepted undefined-member end state.

SV2 does not move a header into dom/. P0b commits: 3889fe1c (factory wiring), 66403133 (SVG service wiring), 39eb00b8 (interfaces/nulls/notifications), 18372b7b (lazy image supplier), 11f18024 (geometry and guards), 485bfdce (transform update routing), b82a4d4d (trim superseded setter). Mechanical SV caller handoff: 7c95caae. The inherited c2327d27 also switches G2 P5's SVGPropertyTraits.cpp colour callback; its owner is listed in the PR and history is preserved.

### SV2: measurement and verification

The saved pre-SV2 svgdom baseline is 163 seams (10.10 MB above the boundary; 4.10 MB after cuts). The final post-SV2 report is 47 seams (8.42 MB above the boundary; 4.09 MB after cuts); seams sourced in the migrated SV2 files fall from 103 to 0. Final merged-tree verification is recorded below.

The checked-in g3-dom-includes.py reads only domtree/markdom manifests and rejects SVG files. Supplementary SVG measurement uses its unchanged classification/dependency logic in memory with the svgdom manifest added; the before run scans pre-SV2 source copies against the same merged headers as the after run. The final comparison is 2410 -> 794 file/header dependencies, 251 -> 124 distinct forbidden headers, across 37 changed SVG sources. The checked-in gate was not modified.

Final verification after merging origin/rust-workspace at 1617d144 (fresh rerun on 2026-12-07): six targets margen_render, margen_reftest, margen_features, margen_snapshot, margen_drive and margen_smoke plus every check-quick plumbing target build successfully (exit 0). check-quick: G1, N2, D1, D2, SV legacy/LBSE, SV2 legacy/LBSE, AN, G4 P3 and G4 P4 pass; ratchet golden 480, current 484, lost 0, newly passing 4, GREEN; features 29/29 pass. check-full: 18,120 tests, golden 14,876, current 14,982, lost 0, newly passing 106, GREEN; features 29/29 pass. The 3,138 full-tier failures are outside the golden pass list; the ratchet loses no passing test. No golden, tolerance, harness or gate script changed; no existing assertion was removed or weakened, and the existing plumbing functions are intact. The 28 factory cases have explicit renderer-kind/type expectations, with direct display:contents dispatch and runtime LBSE off/on coverage.

Final g3 report-only counts (before SV2 -> merged result): domtree 636 -> 441 seams, markdom 638 -> 441, svgdom 163 -> 47. The domtree/markdom reduction also includes the merged D1/D2 work. SVG coupling counts: C2 2 -> 0; C3 78 -> 7; C4 47 -> 16; C12 14 -> 14; C15 4 -> 0; other 18 -> 10. O2 remains RED (47 seams and 8.42 MB above the boundary, bound 3 MB); the exhaustive owned inventory above is required closing work. G1 PAGE cuts remain 0/0/0/0; STOP decreases from 344/341/341/0 to 296/142/291/0; final include gate checks 228 objects with 0 violations. G2 resume-before/after: css 0 seams / 4.19 MB; resload 43 seams / 2.67 MB after cuts; includes unchanged at 17,995 violations / 361 headers. The G2 resload plain closure changes from 22.55 to 22.59 MB after the merge; no G2 seam count grows. g1-include-entries.py --check-decisions docs/cut/G1-data-headers.md: 158 decision rows, 0 problems. SV2 moves no header into dom/. Evidence logs and the SVG include-scan wrapper remain in build/sv2/.

## D3 deviations

Recorded by G3 D3 (branch `g3-d3`; original implementation by Claude Sonnet 5.5,
resumed and verified after merging D1/D2 by GPT-6.1 Sol (Codex)).

### What moved where

- Stylesheet owners use `TreeScopeStyleSheets` and `DocumentStyleSheets`, preserving
  document versus shadow-root registration, pending-sheet accounting, and candidate
  notifications. `InlineStyleSheetOwner` retains a refcounted weak handle because it
  can outlive its collection. The interface is data-free; concrete `Style::Scope`
  and the null collection own and clear their handle. Scope clears it alongside its
  pre-existing weak-pointer revocation.
- `StyleSheetContentsCache` moved from style to `dom/cssom/` and out of namespace
  `Style`: its keys and parsed contents are CSS model types, and both inline sheet
  owners and `CSSStyleSheet::replaceSync` use it.
- O4 places matching in `dom/selectors/`. The checker/filter, :has() bloom filter,
  scope ordinal and scrollbar state moved there. Matching reports
  `SelectorRelations`, shares DOM-only `SelectorMatchCaches`, and uses DOM relation
  algebra and slot/host lookups. The style matching state derives from those caches
  and adds container-query state. The style layer still commits the relations.
- `SelectorQuery` uses the DOM caches; the SVG namespace provider answers which
  attributes synchronize lazily, preserving the exact-match optimization guard.
- `StyledElement` uses DOM attribute invalidation, queries its tree scope for
  style-attribute selector features, and dispatches SVG instance invalidation through
  its existing virtual hierarchy. `HTMLLinkElement` and processing instructions
  ask the markup layer about parser state and pseudo-attribute parsing respectively.
- `ColorInputType` uses DOM invalidation, the renderer handle, the form-control
  theme, and layout queries for swatches, repaint, bounds and root-frame identity.
- Existing plumbing assertions remain intact. Added checks cover scope selection,
  collection lifetime, style-attribute invalidation, extension sheets, markup
  forwarding, color updates and geometry, selector query/style parity, and :has()
  invalidation after DOM mutations. The merge retains D1 and D2 plumbing as well.

### D3: interface and wiring commits

Original P0b commits: `237d748d` (weak collection handle), `3f89501e` (markup
pseudo-attributes), `b2f912be` (style-attribute selector facts), `f760b51d`
(instance invalidation hook), `52e5e907` (lazy namespace attributes), and
`d6f17a81` (root frame ID). Resume P0b commits: `f5349940` keeps weak-handle state
in implementations, and `c59b67f8` adds the DOM selector include directory to
native dependency-scan flags. Seven moved-header decision rows are recorded in
`G1-data-headers.md`. Original source/manifest relocations are in `3732432c`,
`17dcaa7d`, and `53b54672`; they retain unified-source positions.

### D3: mechanical caller handoff

The resumed branch preserves the already-pushed handoff commits `c550d1e7`,
`f8fa4eb4`, and `a8c3a656`; `585fcc15` finishes caller spellings and removes
their temporary aliases. History is preserved without rebase.

| Files | Owner |
|---|---|
| `style/RuleFeature.{h,cpp}`, `SelectorMatchingState.h`, `StyleRelations.h`, `StyleScope.{h,cpp}`, `ElementRuleCollector.h` | G4 style / G3 IS |
| `dom/cssom/CSSStyleSheet.cpp` | G2 CSSOM |
| `page/MemoryRelease.cpp`, `page/InteractionRegion.cpp` | G7 page runtime |
| `accessibility/AccessibilityNodeObject.cpp` | G7 accessibility |
| `Source/Margen/g1_plumbing.cpp` | lead / P0 plumbing |

### D3: transitional paths left (D15)

The style layer retains aliases for `Relation(s)`, `MatchElement::Relation`,
`MatchElement::HasRelation` and `ScopeOrdinal`, so its internal callers keep their
existing names for DOM-owned data. These are downward aliases, with one implementation
of matching and relation algebra. No legacy stylesheet-owner, selector-query or color
input implementation is kept in parallel. Shared N2 renderer-accessor transitions
and other packages' factory/custom-style transitions remain with their owners.


### D3: evidence

Final implementation head `5e2856b9`, verified after merging D1/D2 in
`f3abd84e`. A fresh fetch and merge of `origin/rust-workspace` (`1617d144`)
on 2026-12-07 reports already up to date. H1 PR #42 is still open; its
"H1: transitional paths left" table was checked read-only on `origin/g3-h1`:
all eight ColorInputType seams (original lines 165, 222, 255, 315, 332,
350, 353 and 358) are switched here. H1 leaves that file unchanged.

`scripts/g3-gate.sh --report-only`, original D3 baseline -> merged D3:
domtree 636 -> 409, markdom 638 -> 413, svgdom 163 -> 163 G3-F seams.
This includes the intervening D1/D2 reductions (their merged result records
439/439/163); the whole reduction is not attributed to D3. Seams sourced in
D3 files, including SelectorDataList and the moved selector matcher:
33 -> 0 / 30 -> 0 / 0 -> 0. Overall G3 remains RED pending the other packages.

| Coupling | domtree before -> after | markdom before -> after | svgdom before -> after |
|---|---:|---:|---:|
| C1 invalidation | 129 -> 118 | 127 -> 118 | 0 -> 0 |
| C2 scopes/sheets | 35 -> 3 | 42 -> 5 | 2 -> 2 |
| C3 style/storage | 134 -> 101 | 136 -> 103 | 78 -> 78 |
| C4 renderers | 172 -> 145 | 172 -> 145 | 47 -> 47 |
| C6 view/layout | 19 -> 0 | 19 -> 0 | 0 -> 0 |
| C7 theme | 17 -> 15 | 17 -> 15 | 0 -> 0 |
| C8 SVG | 85 -> 1 | 84 -> 1 | 0 -> 0 |
| C9 animation | 6 -> 0 | 9 -> 0 | 0 -> 0 |
| C12 paint | 17 -> 17 | 17 -> 17 | 14 -> 14 |
| C15 fonts | 6 -> 0 | 6 -> 0 | 4 -> 4 |
| C18 parsers | 2 -> 0 | 0 -> 0 | 0 -> 0 |
| other | 14 -> 9 | 9 -> 9 | 18 -> 18 |

Per-TU includes on the same nine original D3 implementation files:
342 violations / 102 distinct headers -> 126 / 21. Including the five
new or moved implementation files: 175 / 21 across fourteen files.
The baseline uses the unmodified scanner on an archive of the merged base
(`build/d3-baseline-src`), since the first original scan used an incorrect
source prefix and failed; that failed run is not evidence. Residual includes
come through shared N2 node inlines, parser idioms and CompositeOperation.
No allowlist or gate predicate changed.

`scripts/g2-gate.sh --report-only`: CSS 0 seams / 4.19 MB after cuts and
resload 43 seams / 2.67 MB after cuts, unchanged. Includes improve from
17995 violations / 361 headers to 17557 / 358. G2 remains RED for its
existing resload seams. `scripts/g1-gate.sh --report-only`: 0 PAGE cuts
for dom/style/render/css, STOP 298/144/293/0; includes 226 lower-layer
objects, 0 violations. `g1-include-entries.py --check-decisions
 docs/cut/G1-data-headers.md`: 165 decision rows, 0 problems.

Six-target build plus all four check-quick plumbing targets exits 0
(`build/d3-final-build.log`, 46s; final step links margen_g1_plumbing).
`check-quick.sh`: all G1/IS/IR/N2/D1/D2/D3/SV/AN/G4 P3/P4 plumbing passes;
585 quick reftests, golden 480, current 484, lost 0, GREEN; 29/29 features,
QUICK TIER OK. `check-full.sh`: 18120 reftests, golden 14876, current 14982,
lost 0, newly passing 106, GREEN; 29/29 features, FULL TIER OK.
All six verification stage exit files contain 0. Golden lists, tolerances,
harnesses and check scripts are unchanged. Existing assertions remain intact.

### D3: PR #44 review fixes (L2, L3, L4)

L2 now runs actual shadow-root link insertion and an XHTML xml-stylesheet
processing instruction through the resource provider. Assertions observe collection
registration, PI pending state during loading and after completion/removal, and
media and disabled behavior. Style-attribute invalidation asserts the exact
InlineStyleInvalid versus ElementInvalid level. Color input activation runs with
a user gesture; host callbacks observe picker creation, its root-view rectangle,
and repaint on cancellation without a value change, plus rejection without a renderer.
These are caller checks in addition to the pre-existing direct-operation assertions.

Seven local, uncommitted mutations each built and failed an assertion: wrong link
scope (shadow sheet count), omitted PI pending add (pending state during resolve),
omitted PI pending remove (attached sheet list), forced SubjectPositionOnly (exact
validity), inverted color renderer guard (activation), omitted handle repaint
(host invalidation), and empty color caller rectangle (picker geometry). All source
mutations were restored. Logs: build/pr44-mutations.log and build/pr44-mut-*-*.log.

L3 removes the stale private SelectorMatchSupport.h include from StyleScope.h.
L4 places the no-unify SelectorMatchSupport.cpp beside the other dom/selectors
selector entries without shifting unified bundles, and removes the duplicate
Document forward declaration. Existing wiring/history stays intact per the lead's
binding PR #44 decisions; no assertion, golden list, check or gate script changed.

The L2-L4 tree builds all ten executable targets (including all five plumbing
targets) successfully. check-quick.sh is GREEN with 0 lost and 29/29 features;
all quick-tier plumbing and the additional G5 plumbing pass. Evidence:
build/pr44-low-build.log, build/pr44-low-quick.log, build/pr44-low-g5.log;
all corresponding exit files contain 0.
## H1 deviations

Recorded by G3 H1 (branch g3-h1, PR #42; implemented and fix-round by Claude Sonnet 5.5, cross-reviewed by Claude Opus 5.5). H1 moved the input elements, input types, text controls and their shadow parts onto the layer interfaces; its P0b operations are listed in the PR description.

### H1: deviations from the brief

- **Windows-only block of `html/SearchInputType.cpp`** (`#if PLATFORM(WIN)`: `clientPaddingLeft`, `clientPaddingRight`, `hostWindow`). It still downcasts `element()->renderer()` to `RenderSearchField`, a disabled-flag seam: Margen builds with `PLATFORM(WIN)` off, so no gate counts it. The block keeps its own `RenderObjectInlines.h` and `RenderSearchField.h` includes inside the same `#if`, so that configuration still compiles and the default configuration sees no render header. A Windows port moves the three bodies behind the renderer handle (`RenderSearchField::clientPaddingLeft/Right`, `hostWindow`).
- **Search field results button.** `SearchInputResultsAttributeEnabled` is off in WebKit's defaults and forced off in `Margen/WebKitDefaults.cpp`, so `SearchFieldResultsButtonElement` is never created. Its `CustomStyleKind` is still registered; the plumbing check compares `Style::customStyleResolver(kind)` with the expected body for all nine H1 kinds instead of looking for the element.
- **`SearchPopupToggle` show branch.** Margen's chrome client is the empty one, whose search popup is disabled (`EmptySearchPopupMenu::enabled()`), so `RenderSearchField::showPopup()` returns before the popup becomes visible. The plumbing check takes the branch (`maxResults() > 0`, with `searchInputResultsAttributeEnabled` on only while the attribute is set) and checks that nothing else changes; the branch has no further observable effect in Margen.
- **`ComputedStyleFacts::defaultStyle()`** (shared default style, used by `SearchInputType::menuStyle`) stays. H2's `defaultFontCascade()` users switch to `fontCascade(defaultStyle())` when the lead merges H2 (lead decision on PR #42).

### H1: transitional paths left (D15)

Owner D3 (decision O7, `html/ColorInputType.cpp`, unchanged by H1). The eight seams, by line on the branch:

| Line | Seam | Coupling | Replacement already in the tree |
|---|---|---|---|
| 165 | `Style::PseudoClassChangeInvalidation` | C1 | dom RAII invalidation scope (as in the other H1 input types) |
| 222 | `RenderTheme::singleton().createColorWellSwatchSubtree` | C7 | D3: swatch subtree through `FormControlTheme` |
| 255 | `element()->renderer()` (`isDisabledFormControl() \|\| !renderer()`) | render | `rendererHandle()` |
| 315 | `element()->renderer()` | render | `rendererHandle()` |
| 332 | `RenderTheme::singleton().setColorWellSwatchBackground` | C7 | D3: swatch background through `FormControlTheme` |
| 350 | `element->renderer()` in `elementRectRelativeToRootView` | render | `Element::boundingBoxInRootViewCoordinates` |
| 353 | `renderer->absoluteBoundingBoxRect()` and `frameView()->contentsToRootView` | render | same (`DocumentLayoutQueries::absoluteBoundingBoxRect` plus the view conversion) |
| 358 | unguarded `frameView()->rootFrameID()` | render | `DocumentLayoutQueries::rootFrameID` (nullopt without a view; used by TextFieldInputType and BaseDateAndTimeInputType) |

The PR's `g3-gate.sh --report-only` run finds exactly these eight seams in the H1 area, all in `ColorInputType.cpp`.

The Windows-only block above is the other path left.
## H2 deviations

Recorded by G3 H2 (branch `g3-h2`, PR #41, 2026-12-07, base: `origin/rust-workspace` with G3 D1 and D2 merged; fix round after the cross-model review).

### What moved where

- **C1.** 25 invalidation-scope sites of `HTMLSelectElement`, `HTMLOptionElement`, `HTMLOptGroupElement`, `HTMLFormControlElement`, `HTMLFormElement` and the validated form-listed elements use the dom RAII classes of `dom/StyleChangeInvalidation.h` (type-only renames; `Vector<PseudoClassChangeInvalidation>` relies on the token-0 moved-from state, P0 deviation 1).
- **Renderer creation (D4).** The five `createElementRenderer` overrides (select, button, fieldset, progress, meter) are `ElementRendererKind` cases defined in `rendering/updating/ElementRendererFactory+FormControls.cpp`; the transitional dispatch bodies are removed.
- **Notifications.** `RenderListBox`, `RenderMenuList` and `RenderProgress` override `elementStateDidChange()` in `rendering/RenderFormControlDOMUpdates.cpp` for `SelectionChanged`, `OptionsChanged` and `ProgressValue`. `UpdateFromElement` is not handled per class: `RenderObject::elementStateDidChange()` maps it to the `updateFromElement()` virtual for every renderer class (P0b below), because `HTMLFormControlElement::didAttachRenderers` and `didRecalcStyle` also serve the input elements, whose renderers (`RenderSearchField`, `RenderFileUploadControl`) answer `updateFromElement()` too. `RenderMeter` and `RenderButton` need no override.
- **Custom style.** `SelectFallbackButtonElement::resolveCustomStyle` is the `CustomStyleKind::SelectFallbackButtonElement` entry of `style/StyleCustomStyleResolvers+FormControls.cpp`; the virtual is gone from the class; `StyleTreeResolver` resolves through the kind table (the same handoff as H1).
- **Theme.** The `RenderTheme` calls of the select and its popup read `FormControlTheme`.
- **Update driver.** `HTMLFormControlElement::didRecalcStyle` queues its post-resolution callback through `DocumentUpdateDriver::deprecatedQueuePostResolutionCallback`, which forwards to the same global queue (same drain point).
- **Dead declaration.** `HTMLButtonElement.h` no longer declares the never-defined `RenderButton* renderer()` (it hid `Node::renderer()`).

### Deviations from the brief

1. **`FormControlRendererOperations` is a separate interface on `DOMRenderLayer`, not `RendererHandle` plus `DocumentLayoutQueries` (C4b).** The select code calls `RenderListBox` and `RenderMenuList` members that take arguments or return values (`listIndexAtOffset`, `scrollToRevealElementAtListIndex`, `getItemBackgroundColor`, `clientPaddingLeft/Right`, `size()`, `canBeScrolledAndHasScrollableArea`), which exist on two renderer classes only. Putting them on `RendererHandle` would add class-specific virtuals to the handle every renderer implements, and `DocumentLayoutQueries` is keyed by the document, not by the node's own renderer. The operations object is keyed by `Node`, acts on the node's own renderer with the same `dynamicDowncast` guard as the code it replaces, and the null implementation answers "no such renderer". `hasRendererOfClass(Node, FormControlRendererClass)` replaces the `is<RenderListBox>`, `is<RenderMenuList>`, `is<RenderProgress>` and `is<RenderMeter>` tests.
2. **`ElementRendererUpdate::OptionsChanged`** (for `setOptionsChanged(true)` on a menu list or a list box) is a new notification beside `SelectionChanged`, `ProgressValue` and `UpdateFromElement`.
3. **`ComputedStyleFacts::defaultFontCascade`** returns the font cascade of a freshly created style for `HTMLSelectElement::menuStyle()`'s no-renderer branch; the null implementation is `RELEASE_ASSERT_NOT_REACHED` (P0 deviation 16: no style layer, no document with a style to ask).
4. **`RenderMeter`'s `UpdateFromElement` case was dropped** (`HTMLMeterElement` is not a form control and never sent it).

### H2: P0b operations (declared once; null implementation in `DOMLayerRegistry.cpp`)

`cb4f6ce2` `FormControlRendererOperations` (`hasRendererOfClass`, the list-box, menu-list, geometry and autoscroll operations); `111ff0b8` `ElementRendererUpdate::OptionsChanged`; `fa1be925` `ComputedStyleFacts::defaultFontCascade`; `8ef09b59` `FormControlRendererOperations::applyTextTransform` and `hostWindow`; `07d3391a` wiring (three `@no-unify` TUs, one dom header, `Headers.cmake`, `G3-domtree-sources.txt`); `378240b2` the `RenderObject::elementStateDidChange(UpdateFromElement)` base mapping, byte-identical to the `RenderObject.h` hunk of H1's `77c105eb`, so the later H1 merge is a no-op there.

### H2: transitional paths left (D15)

None for custom style. The `Element::resolveCustomStyle` virtual and the fallback in `Style::resolveCustomStyle` remain for H1 and SV until Z.

### H2: evidence

`g3-gate.sh --report-only` (domtree): seams whose source symbol is in H2 files 49+ -> 0 (HTMLSelectElement 49, ValidatedFormListedElement 12, SelectFallbackButtonElement 10, Option 8, FieldSet 8, Progress 7, FormControl 6, Form 6, OptGroup 4, ...). `g3-dom-includes.py --report-only` over the 16 H2 files: 1141 -> 309 file/header violations (231 -> 43 distinct headers). `g1-gate.sh` and `g2-gate.sh` counts unchanged. `checkFormControlLayer` (`margen_g1_plumbing`) observes: the factory cases and renderer classes, every operation against the direct renderer call, the progress position after `ProgressValue`, the menu-list and list-box width after `OptionsChanged`, the list-box scroll position after `SelectionChanged`, and the search field's cancel-button visibility on attach and after a style recalculation (the base `UpdateFromElement` mapping; it fails without it).

### D3: PR #44 upstream merge and M1/L5

Merged origin/rust-workspace at 44c5fd3f (H1 and H2, including the lead's
plumbing merge fix). Both sides of the design notes and all plumbing functions
and main calls are retained. A source comparison against both merge parents
confirms each check function is whole; the only assertion edits are M1's
redundant D3 rootFrameID comparison removed in favor of H1's identical comparison,
now called through a const interface with an additional no-frame-view assertion.

M1 keeps one const DocumentLayoutQueries::rootFrameID operation, one null
implementation, and one render implementation. H1's null-safe body remains in
RenderTextControlDOMUpdates.cpp, made const; D3's unsafe duplicate body is removed
from RenderDOMServices.cpp. Every text/date/color caller uses that single operation.
No golden list, check/gate script or assertion strength was changed.
## H3 deviations

Recorded by G3 H3 (branch `g3-h3`, PR #43, 2026-12-07, base: `origin/rust-workspace` with G3 D1, D2, H1 and H2 merged; fix round after the cross-model review).

### H3: deviations from the brief

1. **Commit order.** `62a1370d` ("P0b: H3 render-layer operations") also moves `HTMLFrameOwnerElement::renderWidget()` into `rendering/RenderHTMLDOMUpdates.cpp`, and `7f93a52f` ("P0b: H3 wiring") lists `rendering/updating/ElementRendererFactory+HTML.cpp`, which only `532cd42d` creates. `62a1370d` and `7f93a52f` therefore do not build alone (`renderWidget()` is defined twice from `7f93a52f` until `532cd42d`, and configuring fails at `7f93a52f`). The tree from `532cd42d` on is consistent, so a squash merge is unaffected; history is not rewritten (lead decision), and the PR records it.
2. **`SpatialImageControls.cpp`** is entirely under `ENABLE(SPATIAL_IMAGE_CONTROLS)` (`PLATFORM(VISION)` only) and is not compiled in Margen. Its two edits (`ImageShadowControlsAdded/Removed` through `elementStateDidChange`) are unbuilt and untested here. They were checked by reading only; the matching `RenderImage::elementStateDidChange` cases do compile.
3. **Operations duplicated with H1 (#42).** H1 adds `RendererHandle::attachImageInputResource(CachedImage*)` and `imageInputAltTextDidChange()`; H3 adds `RendererHandle::attachImageResource(CachedImage*)` (returns `bool`) and routes the alt text through `ElementRendererUpdate::AltTextChanged`. The two attach bodies differ only by H3's "the resource already has an image: stop" early return, which belongs to `HTMLImageElement::didAttachRenderers`; both alt-text routes end in `RenderImage::updateAltText()`. The merge keeps both sides (every caller uses its own operation). Owner G3 Z: one attach operation (the caller does the early return) and one alt-text route (`AltTextChanged`, which `RenderImage::elementStateDidChange` already handles for every `RenderImage`, including the one of `<input type=image>`).

### H3: transitional paths left (D15)

- **`HTMLFrameOwnerElement::renderWidget()`** is declared on the dom class (`RenderWidget* renderWidget() const`, `html/HTMLFrameOwnerElement.h`) and defined in the render layer (`rendering/RenderHTMLDOMUpdates.cpp`): domtree declares a symbol it cannot define. Its callers are in `page/` and `rendering/` only. Owner G3 Z: turn it into a render-layer free function (`renderWidgetOf(HTMLFrameOwnerElement&)`) and drop the declaration.
- **`RendererHandle::attachImageResource` / `attachImageInputResource` and the two alt-text routes** (deviation 3). Owner G3 Z.
- `Element::createElementRenderer` and the factory's calls of it for the elements other packages own stay until Z (N1 transitional paths).

H3 follow-up merge: origin/rust-workspace at c58f8b7a is also retained. Its
HTML factory bodies live only in ElementRendererFactory+HTML.cpp; all H3 plumbing
functions and main calls are preserved. The null layer retains H3 operations and
the single const rootFrameID implementation, dropping the incoming non-const duplicate.

Final H1/H2/H3 verification (2026-12-08): the detached build completes all 295
steps (2750s), and all five plumbing executables pass, including D3/H1/H2/H3.
Quick tier: 484 current / 480 golden, 0 lost, 4 newly passing; full tier:
14982 current / 14876 golden, 0 lost, 106 newly passing. Both tiers are GREEN
with 29/29 features. The decision audit reports 165 rows and 0 problems.

Report-only gates retain their existing RED status. G3 domtree/markdom/svgdom
seams improve from 105/109/163 after H1/H2 to 74/78/163 after H3, with
4.49/5.25/4.10 MB after cuts. Domtree include violations improve 4271 -> 3660
(276 -> 258 headers); markdom stays 190/30. G2 stays CSS 0 seams / 4.19 MB
after cuts, resload 43 / 2.67 MB, and 17557 include violations / 358 headers.
Its resload plain closure is 22.58 MB (22.57 before H3; H3's own recorded
build/closure/g2-counts.json reports 22.59 MB). No gate predicate changed.

Evidence: build/pr44-h3-{build,plumbing,quick,full,g3-gate,g2-gate,decisions}.log
and matching exit files, all 0. Source comparison against both merge parents
retains every check function and main call, allowing only M1's stronger const
and no-view checks; factory definitions are unique across all translation units.

### SV2: PR #45 review fixes

The two reserved SVG notification values now have dispatch bodies matching SVGElement: the resource ID update retains the legacy/LBSE type guards, and the repaint update walks the client's legacy resource ancestors (also a handled no-op when that walk is empty under LBSE). SVGElement itself remains SV-owned and unchanged. Plumbing checks every SVG enum value in both engines, verifies legacy ID cache restoration, observes LBSE marker/filter/pattern/ID-change client callbacks through RendererHandle forwarding, and checks that a non-element filter-primitive parent schedules no new style/render work. All 28 deliberate uncommitted dispatcher/no-op/fallback breaks were caught by assertions; original sources were restored before final verification.

RendererHandle supports checked pointers using the existing RenderObject counter, including subclass adapters. Its inline CheckedPtr protocol delegates to separately named pure virtual hooks. This avoids turning the concrete counter methods into virtual calls: the destroying-delete path reads the counter after destruction, and RenderListBox/RenderMenuList already implement separate checked client interfaces. The protocol adds no data and no out-of-line non-virtual member (G1 D11). The migrated SVG callers retain CheckedPtr handles; style-reading implementations retain CheckedRef style guards. DOMSVGStyleLayer documents that these reads must not run callbacks or mutate/destroy the element, renderer or style. DOMSVGLayers uses forward declarations for CSS enums and geometric/color return types. Own-header-first ordering is restored in SV2-owned files. The existing include-order defect in **SV-owned SVGUseElement.cpp remains assigned to SV/G3 Z** under the explicit no-edit ownership rule for this fix round.

Historical shared-file edits are recorded without rewriting history: 96da779f and 7c95caae removed transitional functions in ElementRendererFactory.cpp outside P0b commits; 39eb00b8 included large upper-layer implementations and ElementRendererFactory+Element.cpp. The lead accepted these historical edits. c2327d27's SVGPropertyTraits.cpp edit followed the merge of its former G2 P5 owner. No golden list, check/gate script, test tolerance or harness is changed in this round.


### SV2: review-round verification after H1/H2/H3 merge

Merged origin/rust-workspace c58f8b7a in 199d63e7, preserving every plumbing function body and main call from both parents. New P0b commits: 1032ac71 (checked renderer handle protocol and supplied filter/allocator paint operations), 78dcde9c (forward declarations and retirement of the superseded global PaintBackend filter operations). 810884c1 fixes notifications, protected lifetimes, caller includes and filter paint dispatch; fabbf514 adds the mask settings definition exposed by standalone compilation. Historical c45a791d/dae98df9 are superseded by the supplied adapters; published history is preserved.

check-quick: run 1/1: 585 tests in 8s: FAIL=101, PASS=484; golden: 480   current: 484   lost: 0   newly passing: 4; --- full: 29 passing, 0 failing; golden: 29   current: 29   lost: 0   newly passing: 0; QUICK TIER OK

check-full: run 1/1: 18120 tests in 184s: FAIL=3138, PASS=14982; golden: 14876   current: 14982   lost: 0   newly passing: 106; --- full: 29 passing, 0 failing; golden: 29   current: 29   lost: 0   newly passing: 0; FULL TIER OK

g1-after:
G1 dom: 0 PAGE cuts (8 exempt AccessibilityRegionContext edges not counted); 298 STOP cuts {'CachedResourceHandleBase': 177, 'CachedImage': 57, 'CachedResource': 47, 'CachedCSSStyleSheet': 4, 'MemoryCache': 3, None: 8, 'PlatformStrategies': 1, 'CachedFont': 1}
G1 style: 0 PAGE cuts (2 exempt AccessibilityRegionContext edges not counted); 154 STOP cuts {'CachedResourceHandleBase': 83, 'CachedImage': 44, None: 8, 'CachedResource': 17, 'MemoryCache': 1, 'CachedFont': 1}
G1 render: 0 PAGE cuts (9 exempt AccessibilityRegionContext edges not counted); 293 STOP cuts {'CachedResourceHandleBase': 167, 'CachedImage': 67, 'CachedResource': 43, 'MemoryCache': 3, None: 8, 'CachedFont': 1, 'CachedCSSStyleSheet': 3, 'PlatformStrategies': 1}
G1 css: 0 PAGE cuts (0 exempt AccessibilityRegionContext edges not counted); 0 STOP cuts {}
G1 axregion: 0 PAGE cuts in the class closure; not counted by dom 0, style 0, render 0 (exception holds)
G1 link gate: GREEN
G1 includes self-test: 10 fail-closed fixtures OK
G2 boundary: Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-dom-13.cpp.o: loader/cache/MemoryCache.h (sources: dom/FragmentDirectiveRangeFinder.cpp, dom/FragmentDirectiveUtilities.cpp, dom/HashChangeEvent.cpp, dom/IdTargetObserver.cpp, dom/IdTargetObserverRegistry.cpp, dom/ImageLoader.cpp, dom/ImageOverlay.cpp, dom/InlineStyleSheetOwner.cpp)
G2 boundary: Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-dom-14.cpp.o: loader/cache/CachedRawResource.h (sources: dom/InputEvent.cpp, dom/IntegrityPolicy.cpp, dom/IntersectionObserver.cpp, dom/IntersectionObserverEntry.cpp, dom/KeyboardEvent.cpp, dom/LinkHeader.cpp, dom/LinkLoader.cpp, dom/LiveNodeList.cpp)
G2 boundary: Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-dom-14.cpp.o: loader/cache/CachedRawResourceClient.h (sources: dom/InputEvent.cpp, dom/IntegrityPolicy.cpp, dom/IntersectionObserver.cpp, dom/IntersectionObserverEntry.cpp, dom/KeyboardEvent.cpp, dom/LinkHeader.cpp, dom/LinkLoader.cpp, dom/LiveNodeList.cpp)
G2 boundary: Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-dom-14.cpp.o: loader/cache/CachedScript.h (sources: dom/InputEvent.cpp, dom/IntegrityPolicy.cpp, dom/IntersectionObserver.cpp, dom/IntersectionObserverEntry.cpp, dom/KeyboardEvent.cpp, dom/LinkHeader.cpp, dom/LinkLoader.cpp, dom/LiveNodeList.cpp)
G2 boundary: Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-dom-14.cpp.o: loader/cache/CachedTextTrack.h (sources: dom/InputEvent.cpp, dom/IntegrityPolicy.cpp, dom/IntersectionObserver.cpp, dom/IntersectionObserverEntry.cpp, dom/KeyboardEvent.cpp, dom/LinkHeader.cpp, dom/LinkLoader.cpp, dom/LiveNodeList.cpp)
G2 boundary: Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-dom-14.cpp.o: loader/cache/LinkPreloadResourceClients.h (sources: dom/InputEvent.cpp, dom/IntegrityPolicy.cpp, dom/IntersectionObserver.cpp, dom/IntersectionObserverEntry.cpp, dom/KeyboardEvent.cpp, dom/LinkHeader.cpp, dom/LinkLoader.cpp, dom/LiveNodeList.cpp)
G2 boundary: Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-dom-31.cpp.o: loader/cache/CachedResourceSlot.h (sources: dom/cssom/CSSScopeRule.cpp, dom/cssom/CSSStartingStyleRule.cpp, dom/cssom/CSSStyleDeclaration.cpp, dom/cssom/CSSStyleProperties.cpp, dom/cssom/CSSStyleRule.cpp, dom/cssom/CSSStyleSheet.cpp, dom/cssom/CSSStyleSheetObservableArray.cpp, dom/cssom/CSSSupportsRule.cpp)
G2 boundary: Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-style-13.cpp.o: loader/cache/CachedResourceSlot.h (sources: style/computed/data/StyleSVGShadowData.cpp, style/computed/data/StyleSVGStopData.cpp, style/computed/data/StyleSVGStrokeData.cpp, style/computed/data/StyleSurroundData.cpp, style/computed/data/StyleTransformData.cpp, style/computed/data/StyleVisitedLinkColorData.cpp, style/fonts/CSSCounterStyleRegistry.cpp, style/fonts/CSSFontFace.cpp)
G2 boundary: Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-style-29.cpp.o: loader/cache/CachedResourceSlot.h (sources: style/values/grid/StyleGridTrackSizes.cpp, style/values/images/StyleGradient.cpp, style/values/images/StyleImageOrNone.cpp, style/values/images/StyleImageOrientation.cpp, style/values/images/StyleImageWrapper.cpp, style/values/images/StyleObjectViewBox.cpp, style/values/images/kinds/StyleCachedImage.cpp, style/values/images/kinds/StyleColorImage.cpp)
G2 boundary: Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-style-6.cpp.o: loader/cache/CachedResourceSlot.h (sources: style/StyleImageCreation.cpp, style/StyleInterpolation.cpp, style/StyleInvalidator.cpp, style/StyleLocalPropertyRegistry.cpp, style/StyleNameScope.cpp, style/StylePendingResources.cpp, style/StyleRelations.cpp, style/StyleResolutionContexts.cpp)
G1 includes: 236 lower-layer objects, 0 violations; G2 boundary: 10 pairs into 7 headers (reported for G2, not counted)

g2-after:
G2 css: 0 seams; 4.19 MB plain closure; 4.19 MB after cuts
G2 resload: 43 seams; 22.60 MB plain closure; 2.67 MB after cuts
G2 link gate: RED
G2 includes: 206/426 files; 17995 file/header violations; 361 distinct forbidden headers

G3: G3 domtree: 107 G3-F seams; 1377 boundary cuts; 11.95 MB above the boundary (bound 6.0); 4.5 MB after cuts; 15.35 MB plain closure
G3 markdom: 107 G3-F seams; 2904 boundary cuts; 12.27 MB above the boundary (bound 6.0); 5.26 MB after cuts; 15.6 MB plain closure
G3 svgdom: 42 G3-F seams; 13393 boundary cuts; 8.43 MB above the boundary (bound 3.0); 4.09 MB after cuts; 17.16 MB plain closure
G3 link gate: RED
G3 includes domtree: 259/443 files; 3985 file/header violations; 284 distinct forbidden headers; by layer {'rendering': 2123, 'style': 1092, 'animation': 340, 'layout': 208, 'html': 123, 'svg': 98, 'xml': 1}
G3 includes markdom: 13/17 files; 206 file/header violations; 31 distinct forbidden headers; by layer {'rendering': 123, 'style': 64, 'animation': 19}

SVG supplemental includes: 795 pairs, 125 distinct headers, 37 sources; unchanged from fix-round baseline. The checked-in gate was not edited.

33 changed WebCore sources pass standalone syntax checks, with the explicit SVGMaskElement Settings.h fix. All five plumbing executables pass; SVG legacy/LBSE pass. All 28 deliberate dispatch/no-op/fallback mutations fail assertions, then the original sources are restored and rebuilt.

Cross-gate baseline comparison on the merged tree: G1 PAGE stays 0/0/0/0 and includes stay 0; reported STOP cuts are 298/154/293/0 versus 296/142/291/0 before merging H1/H2/H3. G2 seam counts stay css 0 / resload 43; resload plain closure is 22.60 MB versus 22.59 MB (after cuts stays 2.67 MB). These reported size/boundary changes are retained in the evidence, not described as decreases.

The fix-round svgdom link baseline is 47 seams / 8.42 MB above the boundary; final is 42 seams / 8.43 MB (4.09 MB after cuts). Couplings: C4 16, C3 7, C12 9, other 10. The five out-of-scope filter rows are removed; the 42-row inventory above is exhaustive. The overall pre-SV2 baseline remains 163 seams. O2 remains RED, with the listed owners responsible for the closing cuts. DOM/markdom reductions in this round also include the merged H1/H2/H3 packages. No SV-owned file, SVGLengthContext.cpp, golden, tolerance, check/gate script or existing assertion changed in this fix round. Evidence is retained in build/pr45-fix/.

## ED deviations

Recorded by G3 ED (branch `g3-ed`, 2026-12-08, base: `origin/rust-workspace` with G1 Z-D and G3 P0, IS, IR, N1, N2, D1, D2, D3, H1, H2, H3 merged). Decision O3 (b), which revises G1 decision D5.

### ED: what moved

- **Interface.** `dom/EditingLayoutQueries.h` (P0b `b2f6b2c3`, `3c274ff5`, `1e140f11`; reached through `DOMRenderLayer::editingLayout()`, accessor in `dom/EditingLayoutInlines.h`): renderer kinds of a node (`EditingRendererKind`, a bit set), the caret offset steps of `RenderObject`, `upstream`, `downstream`, `isCandidate`, `canonicalPosition`, `nextVisuallyDistinctCandidate`, `adjustedSelectionStartForStyleComputation`, `validateSelection`, `expandedRangeEndpoints` (`Range::expand`), and TextIterator's rendered text (`plainText`, `findPlainText`, `characterCount`, `characterRange`, `resolveCharacterLocation`, `textRuns`, `containsPlainText`). The null implementation (`dom/DOMLayerRegistry.cpp`, reachable as `nullEditingLayoutQueries()` for the plumbing contract) answers as a document without renderers did before the split, the domtree-standalone contract: nothing is a rendered candidate, so `canonicalPosition` is null and `Range::expand` of a known unit finds no container (the `TypeError` it threw without renderers; an unknown unit leaves the range alone), `upstream` and `downstream` leave a position where it is, a selection is validated in tree order without canonicalisation (`EditingLayoutQueries::validateSelectionWithoutLayout`, defined in `VisibleSelection.cpp`), and a range's text is its character data: `plainText`, `characterCount`, `characterRange` and `resolveCharacterLocation` agree on it (a reversed range counts like its ordered one, an empty one is 0). The render implementation is `rendering/editing/RenderEditingServices.cpp` and forwards to today's functions.
- **Whole files, by `git mv`** (100% renames): `TextIterator.cpp`, `VisiblePosition.cpp`, `VisibleUnits.cpp`, and `dom/FragmentDirectiveGenerator.cpp` (callers in `page/`) into `rendering/editing/`.
- **Line-box functions, moved unchanged** into new TUs: `PositionLayout.cpp` (`Position::upstream/downstream/isCandidate`, `rendersInDifferentPosition`, the inline-box and renderer queries), `PositionIteratorLayout.cpp`, `VisibleSelectionLayout.cpp` (the canonicalising body of `validate`, now `validateInLayout`, granularity and editing-boundary adjustments, `appendTrailingWhitespace`, `isAll`), `EditingLayout.cpp` (candidates, caret geometry, bidi range contiguity, `isNodeVisiblyContainedWithin`, `canMergeLists`, `firstEditablePositionAfterPositionInRoot`, `lastEditablePositionBeforePositionInRoot`), `MarkupVisualAppearance.cpp` (the paste-and-copy serialisation of `markup.cpp`: `StyledMarkupAccumulator`, `serializePreservingVisualAppearance`, `sanitizedMarkupForFragmentInDocument` and their helpers), `TextControlEditing.cpp` (`indexForVisiblePosition`, `visiblePositionForIndex`).
- **DOM half that stays in `dom/`** (and joins the domtree manifest: `Editing.*`, `EditingBoundary.h`, `EditingInlines.h`, `EditingStyle.*`, `TextIteratorBehavior.h`, `VisiblePosition.h`, `VisibleSelection.*`, `markup.*`): `Position`, `PositionIterator`, `Range`, `Editing.cpp`, `VisibleSelection` (a shell around `validate`), `markup.cpp` without the visual-appearance block, `EditingStyle.cpp`. `VisiblePosition.h` no longer includes `RenderObject.h`.
- **Result.** No translation unit of the DOM half references a symbol of the line-box half. `scripts/g3-gate.sh --report-only`: no seam has a source in `dom/Position*.cpp`, `dom/editing/*` (before ED: `Position.cpp` 13, `TextIterator.cpp` 11, `PositionIterator.cpp` 2 and the `InlineIterator`, `RenderedPosition`, `SimplifiedBackwardsTextIterator`, `endPositionForLine` targets).

### ED: deviations from the brief

1. **Caller handoff in files of other packages** (two mechanical commits, `88c19d68` and `303aeee5`; each call is a one-line switch to the interface, order of calls preserved): `dom/Element.cpp` (N1, `updateFocusAppearance`), `dom/Document.cpp` (D1, highlight range endpoints, `containsPlainText`), `dom/Range.cpp` (N2, `expand`), `dom/DocumentMarkerController.cpp` (D2, `textRuns`), `dom/FragmentDirectiveRangeFinder.cpp` and `dom/ImageOverlay.cpp` (D3), `html/HTMLTextAreaElement.cpp` and `html/HTMLTextFormControlElement.{h,cpp}` (H1; `indexForVisiblePosition` and `visiblePositionForIndex`, whose callers are accessibility and the editing commands, move up and `positionForIndex` becomes a free function), `dom/editing/markup.cpp` and `dom/editing/EditingStyle.cpp` (no G3 package owns them; they belong to the editing model, O3 keeps markup in domtree).
2. **`markup.cpp` is split along its visual-appearance block**, not wholly kept: O3 lists `markup` as DOM-level, but the serialisation that preserves visual appearance reads layout. The block was contiguous and shared no static with the rest of the file.
3. **`DocumentLayoutQueries::innerTextOfContents`** (P0 deviation: "ED moves its body above render") already had its body in the render layer (`RenderDOMServices.cpp`, a `plainText` call), so no further move was needed: `Element::innerText` reaches `plainText` through `DocumentLayoutQueries` and the render layer runs the moved `TextIterator`; the null implementation answers `textContent(true)`.
4. **Not wired into decision rows:** no header moved into `dom/` (the two new headers are interfaces, not relocated models); `scripts/g1-include-entries.py --check-decisions docs/cut/G1-data-headers.md` reports 0 problems.

### ED: transitional paths left (D15)

- `VisiblePosition` and `VisibleSelection` befriend `RenderEditingServices` (private `canonicalPosition`, `validate`); the DOM headers keep these declarations. Owner G3 Z: nothing to remove, recorded for the crate split (the friend names a class in the render layer; it is a forward declaration only).
- **DOM headers that declare symbols defined above render** (PR review of #46, finding 1; the same pattern as H3's `HTMLFrameOwnerElement::renderWidget()`: domtree declares a symbol it cannot define). Every definition below is in `rendering/editing/`; a DOM-half translation unit never calls one (the seam gate and the linker check it), but the headers stay in the domtree manifest until Z, so at the crate split domtree would export declarations it cannot define. Owner **G3 Z** for all of them: move each declaration into a `rendering/editing/` header (or a free function there, as H3 planned) and drop it from the dom header (the headers stay in the domtree manifest until then).
  - `dom/editing/VisiblePosition.h`: the whole class (every member, including the private `canonicalPosition` that `RenderEditingServices` befriends), defined in `rendering/editing/VisiblePosition.cpp`. `VisibleUnits.h` and `TextIterator.h` (the rendered-text iterators and `plainText`, `findPlainText`, `characterCount`, `characterRange`, `resolveCharacterLocation`, their `VisibleUnits.cpp` and `TextIterator.cpp` bodies) are in the same state; they are not in the domtree manifest.
  - `dom/Position.h`: `Position::upstream`, `downstream`, `isCandidate`, `previousCharacterPosition`, `hasRenderedNonAnonymousDescendantsWithHeight`, `isRenderedCharacter`, `rendersInDifferentPosition`, `leadingWhitespacePosition`, `trailingWhitespacePosition`, both `inlineBoxAndOffset`, `rendererAndOffset`, `resolvedTextRendererAndOffset`, `primaryDirection` (`rendering/editing/PositionLayout.cpp`).
  - `dom/PositionIterator.h`: `PositionIterator::isCandidate` (`rendering/editing/PositionIteratorLayout.cpp`).
  - `dom/editing/VisibleSelection.h`: `isAll`, `appendTrailingWhitespace`, `setBaseAndExtentToDeepEquivalents`, `adjustSelectionRespectingGranularity`, `updateSelectionType`, `validateInLayout`, `adjustSelectionToAvoidCrossingEditingBoundaries` (`rendering/editing/VisibleSelectionLayout.cpp`).
  - `dom/editing/Editing.h`: `nextCandidate`, `previousCandidate`, `nextVisuallyDistinctCandidate`, `previousVisuallyDistinctCandidate`, `directionOfEnclosingBlock`, `isFirstPositionAfterTable`, `isLastPositionBeforeTable`, `visiblePositionBeforeNode`, `visiblePositionAfterNode`, `closestEditablePositionInElementForAbsolutePoint`, `enclosingEmptyListItem`, `isEmptyTableCell`, `caretMinOffset`, `caretMaxOffset`, `convertOffsetInTextFragmentToNodeOffset`, `convertNodeOffsetToOffsetInTextFragment`, `lineBreakExistsAtVisiblePosition`, `lineBreakExistsAtPosition`, `selectionForParagraphIteration`, both `indexForVisiblePosition`, `visiblePositionForPositionWithOffset`, `visiblePositionForIndex`, `visiblePositionForIndexUsingCharacterIterator`, `adjustedSelectionStartForStyleComputation`, `rendererForCaretPainting`, `localCaretRectInRendererForCaretPainting`, `localCaretRectInRendererForRect`, `absoluteBoundsForLocalCaretRect`, `visibleImageElementsInRangeWithNonLoadedImages`, `positionsForRange`, `primaryDirectionForSingleLineRange`, `adjustToVisuallyContiguousRange`, `computeEnclosingLayer`, `adjustVisibleExtentPreservingVisualContiguity`, `crossesBidiTextBoundaryInSameLine`, `isNodeVisiblyContainedWithin`, `canMergeLists`, `firstEditablePositionAfterPositionInRoot`, `lastEditablePositionBeforePositionInRoot` (`rendering/editing/EditingLayout.cpp`).
  - `html/HTMLTextFormControlElement.h`: `indexForVisiblePosition`, `visiblePositionForIndex` (`rendering/editing/TextControlEditing.cpp`).
  - `dom/editing/markup.h`: both `serializePreservingVisualAppearance`, `sanitizedMarkupForFragmentInDocument`, `createFragmentFromText` (`rendering/editing/MarkupVisualAppearance.cpp`). `markup.h` and `markup.cpp` are in the domtree manifest, as the design text says.
- `dom/editing/EditingStyle.cpp` still includes style and render headers for its style-merging bodies (`RenderElement`, `Style::Resolver`, ...). These are include-level couplings that the per-TU include report counts; no seam. Owner G3 Z with G4 (the style half of `EditingStyle`). Listing `markup.cpp` and `EditingStyle.cpp` in the domtree manifest (as the design text says) makes the include report count them: `scripts/g3-gate.sh --report-only` domtree seams stay 54, the include report rises from 260/444 files and 3453 violations to 262/446 and 3676 (`markup.cpp` 109, `EditingStyle.cpp` 114, no seam).

## Z: closing checklist

Recorded by G3 Z (branch `g3-z`, 2026-12-08, base `4654c52e`, every other G3 package merged). Baseline on that tree (`BUILD_DIR=build/g1 scripts/g3-gate.sh --report-only`): domtree 17 G3-F seams, markdom 21, svgdom 42; includes domtree 3330 file/header violations in 265 of 451 files (252 distinct headers), markdom 190 in 13 of 17. Every item below is completed in this package or recorded with an owner in that owner's gate documents (never dropped). Status is updated in the final "Z: results" section.

### A. Transitional paths (D15) deleted

| ID | From | file:symbol | Action |
|---|---|---|---|
| Z01 | IR, N1, H1-H3, SV2 | `dom/Element.h` `Element::createElementRenderer` (virtual); `rendering/updating/ElementRendererFactory+Element.cpp` its definition; `rendering/updating/ElementRendererFactory.cpp` `createRendererForGenericElement` | Delete the virtual; the Generic case calls `RenderElement::createFor`; drop the transitional comments of `ElementRendererFactory.h` and `ElementRendererKind.h` |
| Z02 | IS, N1, H1, H2, SV | `dom/Element.h` `Element::resolveCustomStyle` (virtual); `style/ElementStyleMembers.cpp` its default; `svg/SVGElement.h` `SVGElement::resolveCustomStyle` override and `style/StyleCustomStyleResolvers+SVG.cpp`; `style/StyleCustomStyleResolvers.cpp` `Style::resolveCustomStyle` fallback | `CustomStyleKind::SVGElement` becomes a table entry (free function, same body); delete the virtual, the override and the fallback; `StyleTreeResolver` already resolves through the table |
| Z03 | N2, D1, D2, H1-H3, ED | `dom/Node.h` `Node::renderer()`; `dom/NodeInlines.h` `Node::renderBox()`, `renderBoxModelObject()` (include `RenderBox.h`); `dom/ContainerNodeInlines.h` `ContainerNode::renderer()` (include `RenderElement.h`); `dom/Document.h` `Document::renderView()` | Definitions move to `rendering/NodeRendererInlines.h` (`toRenderer`); the two includes leave dom; dom/html callers that dereference a renderer (`dom/ImageOverlay.cpp`, `dom/Quirks.cpp`, ...) use `rendererHandle()` or a layer operation; upper TUs include `NodeRendererInlines.h` (mechanical handoff) |
| Z04 | N1, N2 | `DOMRenderLayer::rendererHandle(const Node&)` (`dom/DOMRenderLayer.h`, `rendering/RenderDOMServices.cpp`, `dom/DOMLayerRegistry.cpp`); `DOMStyleLayer::styleSheetsForNode` (`dom/DOMStyleLayer.h`, `style/StyleDOMServices.cpp`, `dom/DOMLayerRegistry.cpp`); caller `dom/Element.cpp` (`needsStyleInvalidation`) | Callers use `Node::rendererHandle()` and `treeScope().styleSheets()`; delete both operations |
| Z05 | IR, N1 | `dom/Element.h` `friend class RenderDOMServices`, `friend class StyleDOMServices`; `dom/IntersectionObserver.h` `friend class RenderDOMServices` | Names of upper classes in friend declarations are forward declarations only; recorded for the crate split (nothing to link), removed where a public accessor is cheaper |
| Z06 | IS, N2, D1, D3 | `dom/cssom/CSSStyleSheet.cpp` `Style::Scope::forNode`; `dom/cssom/StyleSheetList.cpp` `Style::Scope::styleSheetsForStyleSheetList`; `dom/DOMStyleLayer.h` comments of the forNode operation | Callers use `node.treeScope().styleSheets()` / the `TreeScopeStyleSheets` interface |
| Z07 | IS, N1, N2, H1-H3, D1 | `Style::*ChangeInvalidation` uses in domtree files: `dom/DocumentImmersive.cpp`, `dom/DocumentFullscreen.cpp` (and any other found by `grep Style::.*ChangeInvalidation dom html xml`) | Switch to the dom RAII classes of `dom/StyleChangeInvalidation.h`; `editing/FrameSelection.cpp` is the editing runtime (not in domtree), recorded |
| Z08 | IS | `StyleDOMServices::setUpdateDriverProvider` | Plumbing check that a driver is installed after registration and that `updateDriver()` has no recursion path (D1 installed it) |
| Z09 | AN, D1, N1 | `animation/DocumentAnimationExtension.cpp` resolver-uninstalled legacy fallbacks and `ElementAnimationExtension::setResolver` (production resolver not installed by `registerAnimationLayer()`); `style/StyleTreeResolver.cpp`, `style/Styleable.cpp` caller switches (six expressions, G4 files: verify, handoff) | Install the element resolver in `registerAnimationLayer()`, delete the fallbacks (existing callbacks stay non-creating, ensuring callbacks return a stored slot) |
| Z10 | MD | `dom/Document.cpp` `Document::createParser`, `Document::setXMLVersion`; `html/HTMLLinkElement.cpp` `processInternalResourceLink` | Verify they use `DOMMarkupLayer` (D1, D3); the seam gate proves it |
| Z11 | SV | `SVGElement::synchronizeAttribute`/`synchronizeAllAttributes` forwarders; dom downcasts to `SVGElement` (`dom/Element.cpp:4408`, `EventPath.h`, `ResizeObservation.cpp`); `TreeScope` SVG copies (N2 deleted); `registerSVGNamespace()` provider use by `Document::createElement` | Switch the remaining downcasts to the Element virtuals, delete forwarders that have no caller |
| Z12 | N2, D1 | `dom/ContainerNode.cpp:928` `Document::svgExtensionsIfExists()` guard; `dom/EventDispatcher.cpp` `LocalFrameViewBase.h` | Slot-typed guard (`Document::extension(SVG)`); view-retaining operation through the driver / `DocumentHost` |
| Z13 | N2 | `margen_g1_plumbing` N2 follow-up (lead, PR #37 finding 3) | Add checks that fail on a broken switch: ChildChangeInvalidation on `ContainerNode`/`CharacterData`, `<use>` retargeting through `eventRetargetingHost()`, `rebuildElements`, the shadow-root side of `TreeScope::styleSheets()`, the widget scope |
| Z14 | IR | the dom bodies behind each `DocumentLayoutQueries` operation | Verify none remain next to the render-layer copy (grep of `Element.cpp`, `TreeScope.cpp`, `Range.cpp`, `Node.cpp`) |
| Z15 | H3 | `html/HTMLFrameOwnerElement.h` `renderWidget()` (defined in `rendering/RenderHTMLDOMUpdates.cpp`) | Render-layer free function `renderWidgetOf(HTMLFrameOwnerElement&)`; callers in `page/`, `rendering/` switch (handoff); drop the declaration |
| Z16 | H1, H3 | `RendererHandle::attachImageResource` / `attachImageInputResource`; `imageInputAltTextDidChange()` and `ElementRendererUpdate::AltTextChanged` | One attach operation (the caller keeps its early return), one alt-text route (`AltTextChanged`); plumbing check on both callers |
| Z17 | H1 | `html/SearchInputType.cpp` `PLATFORM(WIN)` block | Disabled-flag code, no seam (Margen has `PLATFORM(WIN)` off): recorded, a Windows port moves it behind the handle |
| Z18 | D3 | style-layer aliases `Relation(s)`, `MatchElement::Relation`, `HasRelation`, `ScopeOrdinal` | Downward aliases, one implementation: recorded, nothing to remove |
| Z19 | D1 | `Document::styleScope()` and `renderView()` compatibility accessors defined in upper TUs; `DocumentInlines.h` `TextResourceDecoder.h`; `Document.h` transitive `CompositeOperation.h`; `dom/ImageLoader.cpp` `HTMLSrcsetParser.h`, `CachedImage.h` -> `SVGImageCache.h` | Resolved by the include-gate work (section C) |
| Z20 | O6 | `page/PageRuntimeServicesProvider.cpp` `registerOnce()` second `registerEngineDOMLayers()` call | Add it (Z-C has merged) so documents created before any `Page` see the real layers |
| Z21 | AN | G7: `registerAnimationLayer()` bootstrap caller | Recorded in `docs/cut/G7-packages.md` (composition root, G7 P0) |

### B. SVG (svgdom, O2) and the editing headers

| ID | From | file:symbol | Action |
|---|---|---|---|
| Z30 | SV2 rows 1-3 | `svg/SVGElement.cpp` `svgAttributeChanged` (`LegacyRenderSVGResourceContainer::idChanged`, `RenderSVGResourceContainer::idChanged`), `buildPendingResourcesIfNeeded` (`markAllClientsForRepaint`) | Through `RendererHandle` notifications (`ElementRendererUpdate`) |
| Z31 | SV2 rows 4-7 | `svg/SVGElementRareData.h` `overrideComputedStyle`, `~SVGElementRareData` (`Style::Resolver`, `MatchResult`, `ComputedStyleBase`) | `ComputedStyleHandle` plus a style-layer resolver handle: bodies out of the header |
| Z32 | SV2 rows 9-23, 26 | `svg/SVGUseElement.cpp` `getBBox`, `svg/SVGSVGElement.cpp` `localCoordinateSpaceTransform`, `svgAttributeChanged`, `computeCurrentViewportSizeExcludingZoom` | `DOMSVGLayers`/`DocumentLayoutQueries`/`RendererHandle` operations with the same bodies in the render layer |
| Z33 | SV2 | `SVGClipPathElement::shouldApplyPathClipping`, `calculateClipContentRepaintRect`, `SVGMaskElement::calculateMaskContentRepaintRect`, `SVGTextPositioningElement::elementFromRenderer` | Render callers use render free functions taking the element; delete the four svgdom member declarations |
| Z34 | SV2 | `svg/SVGUseElement.cpp` include order | Own header first |
| Z35 | SV2 | rows 8, 24, 25 (G6 P3, `Path`/`PathSkia`), rows 37, 39-44 (G6 P9, filter appliers), rows 27-33, 36, 38 (G2 Z, `SVGLengthContext`) | Tracked, recorded with owners in `G6-packages.md`, `G2-packages.md` (not G3 Z's rows) |
| Z36 | ED | DOM headers that declare symbols defined in `rendering/editing/`: `dom/Position.h`, `dom/PositionIterator.h`, `dom/editing/VisiblePosition.h`, `VisibleSelection.h`, `Editing.h`, `markup.h`, `html/HTMLTextFormControlElement.h` (lists in the ED section) | Declarations move into `rendering/editing/` headers (or free functions there); callers include them; the dom headers keep only what the DOM half defines |
| Z37 | ED | `dom/editing/EditingStyle.cpp` upper includes; `friend class RenderEditingServices` | Include-level couplings removed with G4's style half where it can be; the friend is a forward declaration (recorded) |

### C. Gate: seams (domtree/markdom) and includes

| ID | Item | Action |
|---|---|---|
| Z40 | domtree/markdom seams: `StyleSheetList::detach` -> `Style::Scope::styleSheetsForStyleSheetList`; `CSSStyleSheet` constructor -> `Style::Scope::forNode`; `XMLDocumentParser::end` -> `Style::DocumentScope::didChangeStyleSheetEnvironment`; `Highlight::repaintRange` -> `RenderObject::repaint`; `NullDocumentUpdateDriver::updateSVGRenderer`; `NullDocumentEditing::setWritingSuggestionRenderer`, `renderLayerDidScroll`; `Element::createElementRenderer` (Z01) | Interface operations on the dom layers, no upper type in a dom signature |
| Z41 | `SizesAttributeParser`, `MQ::MediaQueryEvaluator::evaluate`, `parseMargin` (`Style::canonicalizeLength`), `parseColorValue` (`Style::colorFromKeyword`) reached from html | Through `DOMStyleLayer` operations; style bodies unchanged |
| Z42 | `TextMeasurementCache`/`DisplayList`, `AdwaitaScrollbarPainter`/`ScrollbarThemeComposite` -> `GraphicsContextState::setFillColor` | Find the dom path (`symbol-closure --why`); G6 owns the platform leaves (`G5-couplings.tsv` S2/S7): cut the dom-side path if there is one, else record with owner G6 |
| Z43 | Include gate gateways (`g3-dom-includes.py`): `AffineTransform.h`/`TransformationMatrix.h` -> `animation/CompositeOperation.h` (271 TUs), `NodeInlines.h` -> `RenderBox.h` (160), `SettingsBase.h` -> `html/parser/HTMLParserScriptingFlagPolicy.h` (69), `CachedImage.h` -> `svg/graphics/SVGImageCache.h` (17), `DocumentInlines.h`/`CachedSVGDocument.h` -> `html/parser/TextResourceDecoder.h`, `CSSComputedStyleDeclaration.h` -> `style/StyleExtractor.h`, `style/values/**` headers -> animation/style, about 30 html files -> `html/parser/HTMLParserIdioms.h`, and the single-TU direct includes | Data headers move down with decision rows (`G1-data-headers.md`, checker 0 problems); declarations replace includes; dead includes are deleted; no allowlist |
| Z44 | `scripts/g3-gate.sh` strict | Passes for every G3 requirement, wired into `check-quick.sh` only when it really passes; otherwise the blocking rows are recorded with owners and the wiring is not added |

### D. Closing steps (packages brief Z)

| ID | Item |
|---|---|
| Z50 | (G3 Z2, open) `crates/domtree`, `crates/markdom`, `crates/svgdom`: vendored from the manifests (`extract-native.py`), shims, tests, `check-isolation.sh` for each (design 5.3) |
| Z51 | isolation for `cssparse` and `htmlparse` (done in part 1) |
| Z52 | full, viewer and Phase 1 tiers (`check-full.sh`, `check-viewer.sh`, `check-phase1.sh`) |
| Z53 | before/after numbers in `docs/CUT-PLAN.md` and `docs/cut/G3-design.md` |

## Z: results

**Status (lead decision 2026-12-09, PR #56 review): G3 Z part 1 is an intermediate step. G3 is NOT closed.** Open, owned by G3 (package Z2, `G3-packages.md`): (a) the crates `domtree`, `markdom`, `svgdom` with their isolation checks (Z50); (b) svgdom at 0 seams and at most 3 MB, verified by G3 (the implementation parts may come from G2 Z, G6 P3, G6 P9, or Z2 does them); (c) the strict `g3-gate.sh` passing and wired into `check-quick.sh`; (d) Z36, the declaration split. The numbers below are intermediate measurements.

Recorded by G3 Z (branch `g3-z`, 2026-12-08). Base: `origin/rust-workspace` at `7482cdb7` (G4 P2, P9 and P11 merged), merged into the branch (`9f743faa`; earlier merges `c113b5e3`, `f83e4dfa`; check-phase1 was run on the tree of `94087d41`, the merge before G4 P11, because P11 arrived during the run); the commits of the branch (including the merges) are listed in the PR. Measurements are on the final tree, `BUILD_DIR=build/g1`.

### Numbers (Z baseline `4654c52e` → final)

| Measure | Before | After |
|---|---|---|
| domtree G3-F seams | 17 | **0** |
| domtree above the boundary / after cuts (bound 6.0 MB) | 11.76 / 4.35 MB | 4.26 / 4.26 MB (plain closure 15.17 → 8.13 MB) |
| markdom G3-F seams | 21 | **0** |
| markdom above the boundary / after cuts (bound 6.0 MB) | 12.10 / 5.12 MB | 5.03 / 5.03 MB (plain closure 15.43 → 8.68 MB) |
| svgdom G3-F seams | 42 | 18 (all owned elsewhere, below) |
| svgdom above the boundary / after cuts (bound 3.0 MB) | 8.41 / 4.09 MB | 4.66 / 4.08 MB (plain closure 16.98 → 9.99 MB) |
| include gate, domtree (`g3-dom-includes.py`) | 3330 file/header violations in 265 of 451 files (252 distinct headers) | **0 in 0 of 450 files** |
| include gate, markdom | 190 in 13 of 17 files | **0 in 0 of 15 files** |
| G1 gate (`g1-gate.sh --report-only`) | PAGE cuts 0 in dom, style, render, css | PAGE cuts 0 / 0 / 0 / 0, link gate GREEN, includes 245 lower-layer objects, 0 violations |
| G2 gate (`g2-gate.sh --report-only`) | css 0 seams, resload 43 seams, includes 17995 violations in 206 of 426 files | css 0 seams, resload 41 seams, includes 16890 violations in 202 of 426 files (not regressed; the resload plain closure is 22.61 MB against 22.60 MB: reported, not a decrease) |
| `check-quick.sh` | GREEN | GREEN: golden 480, current 484, lost 0, newly passing 4; features 29/29; every plumbing target passes |
| `check-full.sh` | GREEN | GREEN: golden 14876, current 14982, lost 0, newly passing 106; features 29/29 |

`scripts/g3-gate.sh` (strict) exits 1 and is **not** wired into `check-quick.sh`: domtree and markdom pass every G3 requirement (0 seams, closure below 6.0 MB, 0 include violations), but the svgdom run (decision O2, bound 0 seams and 3.0 MB) still has the 18 seams below (one fewer than at the first run of this package: G4 P2 removed the `conversionDataForStyle` row of `SVGLengthContext`), none of them in a G3-owned file, and its closure stays above 3.0 MB while they reach `Path`/Skia, the filter appliers and the length-resolution types. Wiring a gate that reports RED would break the ratchet; changing the gate to ignore svgdom would weaken decision O2, so neither is done. The gate and its rows are unchanged.

| svgdom seams (18) | Rows | Owner and where recorded |
|---|---|---|
| `SVGLengthContext` (`resolveValueToUserUnits`, `resolveValueFromUserUnits`, `computeNonCalcLength`, `cssConversionData`, the `valueForSizeType<...>` instantiations of `Style::PrimitiveNumeric` and `UnevaluatedCalculation`): `ComputedStyleBase` 2, `UnevaluatedCalculation` 5, `computeNonCalcLengthDouble` 1: 8 seams | SV2 inventory rows 27-33, 36, 38 | **G2 Z** (`G2-packages.md`, Z item 7) |
| `Path::transform`, `Path::ensurePlatformPathImpl`, `Path::applyElements` -> `PathSkia` | rows 8, 24, 25: 3 seams | **G6 P3** (`G6-packages.md`, P3 Verify) |
| `FE{Merge,Tile,Blend,Offset,DisplacementMap,Composite}SoftwareApplier` -> `GraphicsContext::drawImageBuffer`, `ImageBuffer::create` | rows 37, 39-44: 7 seams (`GraphicsContext` 6, `ImageBuffer` 1) | **G6 P9** (`G6-packages.md`, P9 Verify) |

### Items

A. Transitional paths (D15). Z01, Z02: the `Element::createElementRenderer` and `Element::resolveCustomStyle` virtuals are gone (`bd72d847`); the Generic factory case calls `RenderElement::createFor`; `CustomStyleKind::SVGElement` is a table entry. Z03: `Node::renderBox`, `renderBoxModelObject`, `setRenderer` and `ContainerNode::renderer` leave dom (`4c6c32e6`; definitions in `rendering/NodeRendererInlines.h`; `NodeInlines.h` and `ContainerNodeInlines.h` no longer include `RenderBox.h` and `RenderElement.h`); `Document::renderView()` and `styleScope()` stay declared in `Document.h` and defined in upper TUs (below). Z04, Z06: `DOMRenderLayer::rendererHandle`, `DOMStyleLayer::styleSheetsForNode` and the `Style::Scope` forNode and styleSheetsForStyleSheetList calls are deleted (`2145f65b`, `831e6736`). Z05: the three friend declarations (`Element`: `RenderDOMServices`, `StyleDOMServices`; `IntersectionObserver`: `RenderDOMServices`) name upper classes in forward-declared friend declarations only: nothing to link, kept for the crate split. Z07 (`15de9604`): `DocumentImmersive.cpp` and `DocumentFullscreen.cpp` use the dom RAII classes of `dom/StyleChangeInvalidation.h` (they used `Style::PseudoClassChangeInvalidation` through the unified build); `editing/FrameSelection.cpp` is the editing runtime and is not in domtree. Z08: `StyleDOMServices::setUpdateDriverProvider` is installed by `DocumentUpdateDriver.cpp` at registration; the D1 plumbing check "stable update driver" covers it. Z09 (`07e14194`): `registerAnimationLayer()` installs the element resolver; no resolver-uninstalled fallback remains. Z10: `Document::createParser`, `setXMLVersion` and `HTMLLinkElement::processInternalResourceLink` use `DOMMarkupLayer` (grep and the seam gate). Z11: `Element::isAnimatedPropertyAttribute` is a virtual, the `SVGElement::synchronizeAttribute` and `synchronizeAllAttributes` forwarders are deleted, the debug-only downcast of `Element::fastAttributeLookupAllowed` is gone. Z12: the SVG rebuild guard of `ContainerNode` is a slot-typed read; the view-retaining operations of `EventDispatcher`, `DataTransfer`, `FallbackPopupMenu`, `HTMLFormElement` and `HTMLSelectElement` go through `DocumentHost::retainFrameView`/`hostWindow` and `DocumentLayoutQueries::frameViewNeedsLayout`/`viewScrollGeometry`. Z13: `checkClosingLayer` in `margen_g1_plumbing` ("G3 Z plumbing PASS"): ChildChangeInvalidation of `ContainerNode` and `CharacterData`, `<use>` retargeting, `rebuildElements` through `removeChild`, both sides of `TreeScope::styleSheets()`, the widget scope, the animation resolver, the media query, sizes and transform operations, the image attach. Z14: no dom body of a `DocumentLayoutQueries` operation remains (grep of `Element.cpp`, `TreeScope.cpp`, `Range.cpp`, `Node.cpp`). Z15, Z16: `HTMLFrameOwnerElement::renderWidget` is deleted (no caller); one `RendererHandle::attachImageResource`, one `AltTextChanged` route (`32f8f978`). Z17, Z18: recorded, nothing to remove (`SearchInputType.cpp` `PLATFORM(WIN)` block; the D3 downward aliases). Z19: the include gate cleared the transitive includes (`DocumentInlines.h`, `CompositeOperation.h` moved down); `Document::styleScope()` and `renderView()` stay as accessors defined in upper TUs (below). Z20: `PageRuntimeServicesProvider::registerOnce()` registers the DOM layers, but only a lazy initializer inside the null provider reached it, so a document created before the first Page still had null layers (PR #56 review M2); the real pre-Page entry is the G3 slot of the composition root (`Margen::composeEngine()` calls `registerEngineDOMLayers()` at the start of `Engine::create`; `Page::Page` keeps its idempotent call). The standalone (null) style layer answers the renderer-independent operations as the integrated engine does for a document without a frame view (`nullDOMStyleLayer()`): IntersectionObserver margins are validated and keep their values (absolute lengths, percentages, unitless zero; no `calc()`), the transform `none` is the identity, media queries are answered by media type (a condition is unknown, hence false). The plumbing check `checkLayersBeforeAnyPage` runs before the first Page, against both the registered and the standalone layer. Z21: recorded in `G7-packages.md` (composition root). Found by check-phase1 D8 (the ASan build of the first full run): `StyleDocumentExtension` held `Style::DocumentScope` by value, and `Style::Scope` is a `CanMakeCheckedPtr` class, so destroying the document asserted in assertion-enabled builds (`m_didBeginDeletion`, the first execution of `margen_fuzz_html` and the reftest canary); G3 D1 had replaced Document's `UniqueRef<Style::DocumentScope>` by the by-value member. The extension heap-allocates it again (`UniqueRef`, commit `73eeea1a`); a release build was not affected, which is why the ratchets never saw it.

B. SVG and editing headers. Z30-Z33 (`ca1b4b76`, `53fb9ad3`, `dbaf3151`): `SVGElement`, `SVGSVGElement`, `SVGUseElement` and `SVGElementRareData` reach renderers and style through the layers; the four renderer-only helpers are render free functions. Z34: own header first. Z35: the 18 remaining svgdom rows are recorded with owners above. Z36 is **partly done**: the 40 layout-dependent declarations of `dom/editing/Editing.h`, the three of `dom/editing/markup.h` and the two `HTMLTextFormControlElement` members moved out of the domtree headers (to `rendering/editing/EditingLayout.h`, `MarkupVisualAppearance.h` and `TextControlEditing.h`; mechanical include handoff to 33 files in `editing/`, `accessibility/`, `page/`, `rendering/`). The class-level members stay declared in dom and defined above, exactly as the ED section lists them: `Position` (`upstream`, `downstream`, `isCandidate`, `inlineBoxAndOffset`, `rendererAndOffset`, `resolvedTextRendererAndOffset`, `primaryDirection`, `leadingWhitespacePosition`, `trailingWhitespacePosition`, `rendersInDifferentPosition`, `previousCharacterPosition`, `isRenderedCharacter`, `hasRenderedNonAnonymousDescendantsWithHeight`), `PositionIterator::isCandidate`, the whole `VisiblePosition` class (it is a member type of `VisibleSelection`, which stays in domtree), the upper members of `VisibleSelection`, and `Document::renderView()`/`styleScope()`. No domtree TU calls one of them (0 seams), so no gate depends on it; the crate split does, because domtree would export declarations it cannot define. Why it is not done here: converting the members that return upper types (`InlineBoxAndOffset`, `RenderObject*`, `RenderText*`) to free functions touches about 70 call sites in `editing/`, `accessibility/` and `page/`, and the members with dom-only signatures need either the same conversion (about 250 sites) or a forwarding layer over `EditingLayoutQueries` for the 35 `VisiblePosition` members; both are call-site rewrites of the same size as ED itself and each needs its own full tier. Owner: **G3 package Z2**, inside the still-open G3 (no other gate can do it: `VisibleSelection` and `VisiblePosition` are G3 O3 types); it must be finished and verified before G3 closes, and the declarations stay explicitly open until then (D15 is not complete: the duplicate bodies are gone, the declared-above list is not). Recorded in the ED section's "DOM headers that declare symbols defined above render" list, which remains the exact inventory. Z37: `dom/editing/EditingStyle.{h,cpp}` moved to `rendering/editing/` (no domtree file includes it after the dead include of `markup.cpp`; its Z-B decision row in `G1-data-headers.md` is superseded: `not-data`, checker 0 problems); its style half is recorded in `G4-packages.md` (records from G3 Z).

C. Gate. Z40 (`831e6736`, `762bba1e`, `d857538c`, `af965da5`, `99d1ee94`, `bd21fec9`, `943cd379`): the seams are interface operations: `CSSStyleSheet`, `StyleSheetList` and the XML parser use `TreeScopeStyleSheets`; `Highlight::repaintRange` and the editing no-ops go through `DocumentLayoutQueries` and the render layer; the render layer's two calls into the Editor (`renderLayerDidScroll`, `setWritingSuggestionRenderer`) go through `rendering/RenderEditingNotifications.h`, registered by `registerEngineDOMLayers()`; `MediaQueryList` and `DOMCSSRegisterCustomProperty` have no dom caller and moved into `style/`. Z41: `DOMStyleLayer::parseIntersectionObserverMargin`, `systemColorFromKeyword`, `evaluateMediaQueryList`, `parseSizesAttribute`, `parseTransformListToMatrix` and the `computed*` family (`CSSComputedStyleDeclaration`, `ComputedStylePropertyMapReadOnly`), bodies unchanged in `style/StyleDOMServices*.cpp`. Z42: the dom paths into `ScrollbarThemeAdwaita` (`SpinButtonElement::startRepeatingTimer`) and into `FontCascadeFonts`/`TextMeasurementCache` (`HTMLSelectElement::menuStyle` destroyed a `FontCascade` copy) are cut (`FormControlTheme::spinButton*Delay`, `ComputedStyleFacts::defaultFontCascade` by reference); the platform leaves themselves stay with G6. Z43: the include gate is 0 for both manifests without an allowlist. The gateways were `animation/CompositeOperation.h` (272 TUs: moved to `platform/graphics/`, G6 S11, decision row in `G1-data-headers.md`, checker 0 problems; `toCompositeOperation` stays in `animation/CompositeOperationParsing.h`), `NodeInlines.h` -> `RenderBox.h` (Z03), `LocalFrameViewBase.h` (Z12), `css/ShorthandSerializer.h` -> `StyleSingleAnimationRange.h` (forward declaration), `StyleKeyword+Logging.h` (the `IntersectionObserver` log prints through `rootMargin()`), `Style::Extractor` (CSSOM) and `MediaQueryList`/`EditingStyle` (moved above). The `style/values/**` headers that still include upper headers are recorded for G4 in `G4-packages.md`. Z44: not wired (above).

D. Closing steps. Z50, Z51 (crates): **`crates/domtree`, `crates/markdom` and `crates/svgdom` are not created in part 1: this is open G3 work, not a handed-over deliverable.** The isolation check of a domtree crate links the plain closure (8.25 MB, 450 translation units plus the platform leaves they use) and its dependencies are the crates `webnames`, `cssmodel`/`resload` (G2 Z) and the geometry, text and paint-vocabulary crates `gfxtypes`, `textshape` (G6 Z3, Z4); none of them exists (`crates/` holds `cssparse`, `htmlparse`, `margen-wtf` and the G7 crates), and vendoring their sources into domtree would duplicate translation units that `g7-partition.py` forbids. A missing prerequisite blocks closing; it does not move the acceptance to another gate. Owner: **G3 Z2** (`G3-packages.md`; the former G7 row X-DT is removed), which also verifies svgdom at 0 seams and at most 3 MB (the 18 seams are implemented by G2 Z, G6 P3 and G6 P9, or by Z2 itself), wires the strict `g3-gate.sh` into `check-quick.sh`, and finishes Z36. G7 X-SC and X-AX wait for "G3 Z2". The manifests (`G3-domtree-sources.txt`, `G3-markdom-sources.txt`, `G3-svgdom-sources.txt`) are final: `dom/editing/EditingStyle.*` and `dom/cssom/MediaQueryList.*`, `DOMCSSRegisterCustomProperty.*` left them, `dom/FrameViewRetention.h` joined. `scripts/check-isolation.sh` for `cssparse` and `htmlparse` (Z51): `ISOLATION OK` for both, with 0 forbidden symbols: `cssparse` (5 and 1 tests) and `htmlparse` (7 and 1 tests), dependencies `margen-wtf` and `margen-build` only. They were run with a private target directory: the script's fixed `/tmp/margen-isolation-target` is shared by every worktree on the build container and held another worktree's `parse` test binary (906 WebCore classes, from the growing `cssparse` of G2 Z), which the script then counted as ours; the script itself is unchanged. Z52: tiers: `check-quick.sh` GREEN (golden 480, current 484, lost 0, newly passing 4, features 29/29, G1 include gate 0 violations); `check-full.sh` GREEN (golden 14876, current 14982, lost 0, newly passing 106, features 29/29); `check-phase1.sh` with `BUILD_DIR` unset: D1-D8 and D10-D13 PASS (D8: full tier and features under ASan+UBSan, zero reports; D10 is `check-viewer.sh`: byte-identical headless screenshots and scripted sessions; D13: profiles build and pass). **D9 (fuzz smoke) FAILS, by pre-existing slow layouts, not by G3**: three 20-minute runs on this branch gave a libFuzzer timeout in `margen_fuzz_html` (first run, tree before the second merge), a clean pass (html 29805 and css 88698 executions, 0 artifacts) and a `slow-unit` artifact (final tree: html 30153 executions, css 81947, 0 css artifacts), and the criterion counts every `crash-*` artifact. Both inputs are kept in `docs/cut/evidence/` (`g3z-fuzz-slow-layout.html`, 7.9 KB, sha256 `3acc3879...b7562`: 15.5 s in a release build, more than 41 s under ASan; `g3z-fuzz-slow-unit-2.html`, 4.9 KB: 4.1 s release, 34 s under ASan) and each renders to the identical image (`fnv1a=f702d1db6e00e983` and `45c37cdb1db33559`) in the same time with the `9c0377ca` build of 2026-12-02 (16.1 s and 3.7 s), which is older than every G3 package: the slowness exists independently of G3 (`columns`, `grid-template: repeat(auto-fill, fit-content())`, floats and `details` in the first page). Nothing else in D1-D13 fails. The slow layout is recorded for G5 (`G5-packages.md`, collision risks, with the input). Z53: numbers above and in `docs/CUT-PLAN.md`.

E. Review fixes (PR #56, lead decisions 2026-12-09). M2 (`a37d85a0`): documents created before the first Page see the real DOM layers through the composition root (Z20 above); the null style layer keeps margins, `none` and media types; `checkLayersBeforeAnyPage` fails on the old tree (shown: registry serves the null layer without the composition-root call; `rootMargin` "10px" is not kept with the old null answers; absolute transforms fail without the real layer). M3 (`1caf521c`): `LayoutDisallowedScope::s_currentAssertion` is an inline static member of `dom/LayoutDisallowedScopeValues.h`; `rendering/LayoutDisallowedScope.cpp` defines nothing; `scripts/check-assertion-state.sh` (in `check-quick.sh`) links and runs an ASan+UBSan consumer of the lower header alone, which failed to link with the previous header. H1 and M4 are the status block at the top of this section and package Z2 in `G3-packages.md`.

### P0b commits (interface changes; each touches the interface header, its null implementation and its upper implementation)

`762bba1e` (media query, sizes, transform list operations; `TreeScopeStyleSheets::clearLastSuccessfulPositionOptions`), `2145f65b` (drops `DOMRenderLayer::rendererHandle`, `DOMStyleLayer::styleSheetsForNode`; adds the three `TreeScopeStyleSheets` reads), `af965da5` (`DocumentEditing` drops `setWritingSuggestionRenderer` and `renderLayerDidScroll`), `99d1ee94` (`DocumentUpdateDriver::updateSVGRenderer` takes an `Element` and a dom `SVGRendererUpdateType`), `32f8f978` (one `RendererHandle::attachImageResource`, `AltTextChanged`), `dbaf3151` (svgdom render and style operations), `242e334e` (`DocumentHost::retainFrameView`/`hostWindow`, `FrameViewRetention`; `DocumentLayoutQueries::frameViewNeedsLayout`, `viewScrollGeometry`), `57f8b95f` (`Element::isAnimatedPropertyAttribute`), `bd21fec9` (`DOMStyleLayer`: `parseIntersectionObserverMargin`, `systemColorFromKeyword`, `computedPropertyValue` and the `computed*` family), `68aacadb` (`FormControlTheme::spinButtonInitialRepeatDelay`/`spinButtonRepeatDelay`; `ComputedStyleFacts::defaultFontCascade` by reference). Wiring commits: `05634412`, `ee783026`, `2a96cf31`, `91b0f669` (`rendering/editing` include directory).

### Mechanical caller handoffs (owner of each file in parentheses)

`rendering/NodeRendererInlines.h` includes in the render, style, layout and page TUs that dereference a renderer (G5 files, `4c6c32e6`); `RenderSVGResource{Radial,Linear}Gradient`, `RenderSVGResourcePattern`, `LegacyRenderSVGResource{Pattern,Gradient}` call `synchronizeAllLazyAttributes` (G5, `57f8b95f`); `EditingLayout.h`, `MarkupVisualAppearance.h` and `TextControlEditing.h` includes in `editing/` and `accessibility/` (G7 pagerun and axtree files), `page/DragController.cpp`, `page/PageRuntimeServicesProvider.cpp`, `rendering/RenderObject.cpp` and the AX text-control callers (`d769da51`); `RenderTreeBuilder.cpp`, `RenderTreeBuilderFirstLetter.cpp` (G5, `2a96cf31`); `RenderLayerScrollableArea.cpp`, `RenderTreeUpdaterGeneratedContent.cpp` (G5: the `RenderEditingNotifications` calls); `RenderTheme.{h,cpp}` (G5: two `FormControlTheme` overrides); `style/StyleResolver.cpp`, `animation/KeyframeEffect.cpp` (`CompositeOperationParsing.h`); `Editor.cpp` (G7 pagerun: the registered interface); `css/ShorthandSerializer.h` (G2).

### Transitional paths left (D15)

None in the sense of a duplicated implementation: the old and the new path never coexist. What remains is the declared-above list of Z36 (owner G3 Z2), the three friend declarations (Z05), `Document::renderView()` and `styleScope()` (defined in upper TUs, declared in `Document.h`; Z36 list), and the svgdom seams above.

## Z2: results (G3 closing, part 2; branch `g3-z2`, 2026-12-09)

**Status: G3 is NOT closed.** Done and verified here: (b) svgdom at 0 seams and 2.98 MB, (c) the strict `scripts/g3-gate.sh` passes and runs in `check-quick.sh`, (d) the Z36 declaration split, (e) the HitTestRequest seams. Created and compiling, link blocked: (a) the crates `domtree`, `markdom`, `svgdom`; their isolation runs (`scripts/g3-isolation.sh`) fail at the link of the test binary, for the reasons recorded below. G3 stays open on exactly that item.

### Numbers (Z part 1 final → Z2 final; `BUILD_DIR=build/g1 scripts/g3-gate.sh`)

| Measure | Before Z2 | After Z2 |
|---|---|---|
| domtree seams / above the boundary (bound 6.0 MB) | 0 / 4.26 MB | **0 / 4.14 MB** |
| markdom seams / above the boundary (bound 6.0 MB) | 0 / 5.03 MB | **0 / 4.87 MB** |
| svgdom seams / above the boundary (bound 3.0 MB) | 18 / 4.08 MB (3.96 MB once G2 Z, G2 L and the merged seams were in) | **0 / 2.98 MB** |
| include gate domtree (`g3-dom-includes.py`) / markdom | 0 of 450 files / 0 of 15 | **0 of 517 / 0 of 15** (the 107 files G1 Z-D moved into dom/ are now scanned; two of them violated and were fixed) |
| `check-quick.sh` | GREEN | **GREEN**: golden 480, current 484, lost 0, newly passing 4; features 29/29; every plumbing target (new: `G3 Z2 plumbing`) passes; G3 gate wired in |
| `check-full.sh` | GREEN | **GREEN**: golden 14876, current 14982, lost 0, newly passing 106; features 29/29 |
| G2 gate (strict) | GREEN | **GREEN**: css 0 seams 4.19 MB, resload 0 seams 2.68 MB, model includes 0, `ISOLATION OK (cssparse)` |

**svgdom 0 seams and at most 3 MB (b).** The 18 seams of part 1 are gone: G2 Z and G2 L (merged) took the `SVGLengthContext` rows; Z2 implemented the G6 rows itself because G6 had not (commits `8fc7d73d`, `bc25c685`, `444f2bc9`: `Path` takes its implementation from the paint backend, `Path::transform`, `ensurePlatformPathImpl`, `applyElements` no longer reach `PathSkia`; `a09a7f4a`: the 18 filter effects create their appliers through the paint backend, so the six software appliers are not reached from the filter model; the paint backend has no concrete fallback and `installNullPaintBackend()` serves consumers without a rasteriser). The size went from 3.96 to 2.98 MB, of which **about 0.72 MB is code that left the closure** and **about 0.27 MB is the boundary named in full**:
- Code (`7726def5`): `SVGPropertyOwnerRegistry` instantiated its recursive walks once per owner type, per caller and per base type (852 instantiations of `enumerateRecursively`, 775 KB with the per-owner overrides). The walks are now operations chosen by value (`SVGAccessorEnumeration`, `SVGAccessorLookup`) run by one non-template function per owner; each owner registry keeps four owner-specific virtuals (`enumerate`, `lookup`, `fastAnimatedProperty`, `ownsAnimatedLengthAttribute`) and the nine public operations of `SVGPropertyRegistry` are written once (`SVGAnimatedPropertyBase.cpp`); the attribute-to-accessor map is type-erased (one `HashMap`, one add, one find); the animated-style attribute table is one table. Behaviour is unchanged (G3 SV plumbing, reftests).
- Boundary (`g3-gate.sh`, same rule as the existing STOP set: code the lower crates define): the webnames classes (`NodeName`, `TagName`, `Namespace`, `QualifiedName`, `QualifiedNameCache`: their translation units are in `crates/cssparse/native/sources.txt`), the file-local gperf tables (`lookup`, `wordlist`) of the generated css model units, and for svgdom only (measured above domtree) the generated `EventNames` of the domtree crate. Without this completion svgdom measures about 3.25 MB. The margin to the bound is 0.02 MB: a later addition to the SVG DOM breaks the gate, by design.

**Z36 (d).** `5eee5476`: `Position` (its 13 layout-dependent members), `PositionIterator::isCandidate`, the whole of `VisiblePosition` (35 members), `VisibleUnits.h`, `TextIterator.h`, the upper half of `VisibleSelection`, and the `Document::renderView()`/`styleScope()` accessors are out of the domtree headers (free functions in `rendering/editing/PositionLayout.h`, `VisibleSelectionLayout.h`, `rendering/RenderViewOf.h`, `style/StyleDocumentScope.h`; `Document::hasRenderView()` for dom). `margen_g1_plumbing` (`checkZ2Layer`) asserts the observable behaviour: geometry and directions of the Position functions against the editing layer, candidates of rendered and unrendered positions, VisibleSelection construction and validation, `HitTestRequest` visibility, `Path` geometry through the backend, which effect has which applier, and (new, `dedc1561`, a P0b interface) `SVGTextContentElement::selectSubString` through `DocumentEditing::selectVisibleSteps`, so that svg/ no longer includes the editing layer's `VisiblePosition`. Two further dom files were found by the crate build and the extended include scan: `HTMLInterchange.cpp` read a render style (it takes the answer now; its one caller, `rendering/editing/MarkupVisualAppearance.cpp`, asks), and `dom/LinkLoader.cpp` (the preload runtime, 37 upper-layer includes) moved to `loader/` (owner G7 pagerun manifest).

**HitTestRequest seams (e).** `e3e64757`: `HitTestRequest::isVisibleForStyle` is a render-layer free function; the two domtree and two markdom seams through `NullDocumentUpdateDriver::hitTest` are 0.

**The crates (a), what exists.** `scripts/vendor-crates.sh domtree markdom svgdom` vendors them (`--skip-vendored` leaves to a crate only what the crates below it do not hold; forwarding headers resolve across native roots). domtree: 519 translation units, 1414 files; markdom: 15 units on domtree and htmlparse; svgdom: 128 units on domtree. Each has a C shim, a Rust API and tests (`crates/*/tests`). Every translation unit compiles one at a time in the isolated copy; that found what the engine's unified bundles hide (five dom and html files missing includes, `SVGElementRareData.h`, `HTMLInterchange.cpp`, `LinkLoader.cpp`, two svg units including upper headers). `check-isolation.sh` gained `ISOLATION_PROFILE=debug` (the assertion-enabled run of the text-control path), shows the compiler and linker diagnostics of a failed build, and scans only the crate's own test binaries (the shared target directory held other crates' binaries).

**The crates (a), what blocks the link.** `scripts/g3-isolation.sh` links the test binary and fails with 217 undefined symbols for domtree (markdom 219, svgdom 217 are the same set through domtree). They are not inside the three crates; they are the crates below them that do not exist yet, and members of dom classes that the engine defines above dom:
1. **Resource loading model (G2 resload, not a crate):** `loader/cache/{CachedImage,CachedImageClient,CachedResource,CachedResourceClient,CachedResourceHandle,CachedResourceRequest,CachedResourceRequestInitiatorTypes,MemoryCache,ResourceRequester}.cpp`, `loader/{DefaultResourceLoadPriority,LinkPreloadResourceClients,LinkLoader}.cpp`, `platform/network/{ResourceRequestBase,ResourceResponseBase,ResourceErrorBase,HTTPHeaderMap,FormData,NetworkLoadMetrics,ParsedContentType,PrivateClickMeasurement,margen/ResourceErrorMargen}.cpp`, `platform/{LegacySchemeRegistry,MIMETypeRegistry,PublicSuffixStore,Site}.cpp`, `fileapi/{Blob,BlobURL,File,FileList,ThreadableBlobRegistry,URLKeepingBlobAlive}.cpp`, generated `HTTPHeaderNames.cpp`: 33 units.
2. **Graphics, text and platform leaves (G6 gfxtypes, textshape, webdata, not crates):** `platform/{DateComponents,Decimal,FileChooser,PlatformKeyboardEvent,ProcessIdentifier,ScrollAlignment,SleepDisabler,LocalizedStrings,ReferrerPolicy}.cpp`, `platform/graphics/{Color,ColorInterpolation,DoublePoint,LayoutRect,Region,FontCascade}.cpp`, `platform/graphics/transforms/TransformationMatrix.cpp`, `platform/graphics/glib/IconGLib.cpp`, `platform/glib/DragDataGLib.cpp`, `platform/text/{DateTimeFormat,LocaleICU,PlatformLocale,TextResourceDecoder}.cpp`, `PAL/pal/text/{TextEncoding,TextEncodingRegistry}.cpp`, the generated `Settings.cpp` and `UserAgentStyleSheetsData.cpp`: about 25 units. `FontCascade` is the HTML select element's item style (`HTMLSelectElement::itemStyle`): the whole font stack follows it, which is why this belongs to G6's `textshape`.
3. **Members of dom classes the engine defines above dom (declared in dom, defined above: the Z36 pattern, not listed in the ED section):** `Document::cssFontSelector` (`style/StyleDOMServices.cpp`), `Document::activeViewTransition`, `isObservingContentVisibilityTargets`, `updateContentRelevancyForScrollIfNeeded` (`stylecompose/DocumentUpdateDriver.cpp`), `Document::window` (`page/DocumentPageRuntime.cpp`), `Document::keyframesRuleDidChange` (`animation/DocumentAnimationExtension.cpp`), `FormSubmissionAttributes::{parseAction,updateEncodingType,updateMethodType}` (`loader/FormSubmission.cpp`), `HighlightRegistry::clear` (`Modules/highlight`). The gate does not see them: it assigns a symbol to a directory by its class's header, so `Document::window` counts as dom while its definition is in `page/` and calls the page runtime. The full inventory (208 members of dom, html and xml classes defined in 24 translation units above them; 65 `Document` members in `page/DocumentPageRuntime.cpp`, 27 `SettingsBase` members in `page/SettingsBasePageRuntime.cpp`, 25 `Element` accessors in `animation/ElementAnimationAccessors.cpp`, 14 and 13 `Document` members in `stylecompose/DocumentUpdateDriver.cpp` and `animation/DocumentAnimationExtension.cpp`, the invalidation classes in `style/`) comes from a scan of the engine tree (one `Class::member(` definition per line in a translation unit outside dom, html and xml). The next step is the Z36 split of those members into free functions or null-layer operations, plus the lower crates above; a crate-local seam stub per member (as `htmlparse`'s shim does for `HTMLParserOptions`) is the minimum if the lower crates stay absent, and every stub must then be a row of this table.
The debug-profile (assertion-enabled) text-control run is blocked by the same link. Nothing was relaxed: `g3-isolation.sh` is not run by the tiers, `check-quick.sh` runs the link and include gate only, and the plumbing check `G3 Z2` covers the editing and text-control layers in the integrated build.

### Verification record

- `check-phase1.sh` (BUILD_DIR unset, fresh Release and ASan trees) on `04443894`: **ALL PASS** (D1 to D13: build, no JSC, no network, dropped subsystems absent, 29 features, golden 14876 / current 14982 / lost 0 / newly passing 106, three identical full runs, ASan+UBSan zero reports, html and css fuzz 61732 and 65515 executions with 0 artifacts, screenshots, profiles, report, clean tree)..
- Second merge of `origin/rust-workspace` (G4 P11b, G5 B1; 39 commits, `6a3655a9`, `970a1eb8`): the conflicts were the Z36 call-site conversions against the P11b session rework, resolved by keeping the upstream side whole and converting its calls again (plumbing check functions whole); `scripts/check-isolation.sh` keeps the per-worktree paths and takes the new cross-worktree lock. Re-verified on `970a1eb8` in a fresh tree: all plumbing targets, `check-quick.sh` GREEN (golden 480, current 484, lost 0, newly passing 4, features 29/29, G2 gate and `ISOLATION OK (cssparse)`, G3 gate: domtree 4.14 MB, markdom 4.87 MB, svgdom 2.98 MB, all 0 seams, includes 0 / 0), `check-full.sh` GREEN (golden 14876, current 14982, lost 0, newly passing 106), `g1-gate.sh` strict GREEN. `check-phase1.sh` was not repeated after that merge.

### P0b commits (interface changes)

`bc25c685`, `444f2bc9` (paint backend: no concrete fallback, `installNullPaintBackend()`), `dedc1561` (`DocumentEditing::selectVisibleSteps`).

### Mechanical caller handoffs (owner in parentheses)

Z36 call sites: `editing/` and `page/EventHandler` (G7 pagerun), `accessibility/` (G7 axtree), `rendering/`, `layout/`, `paint/` (G5), `style/`, `stylecompose/` (G4), `svg/SVGTextContentElement` (G3 SV), Margen plumbing; the seven `isVisibleForStyle` call sites in `rendering/svg` (G5); the five `Path::platformPath()` callers (G6); `rendering/editing/MarkupVisualAppearance.cpp` (G3 ED); `loader/LinkLoader.cpp` moves to the pagerun manifest (G7).

### Transitional paths left (D15)

Recorded above as items 1 to 3 of the link blockers, with owners: G2 (resload crate), G6 (gfxtypes, textshape, webdata crates), G3 (Z36 for the members above dom). svg/ translation units still include upper-layer headers for bodies that the DOM roots do not reach (the JS-binding-only methods of `SVGTextContentElement`, `SVGSVGElement` and others: 94 `rendering/` and 21 `layout/` headers are vendored into svgdom); the include gate does not scan svgdom (O2 gates its closure, not its includes).
