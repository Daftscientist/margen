# G3 implementation packages

G3 makes the DOM (`Document`, nodes, attributes, mutation, events, HTML elements) a standalone component below style: no style resolution or computed-style storage, no render tree or layout, no SVG, animation, accessibility, page runtime or parser in its closure. It produces `domtree` and `markdom` (and `svgdom`, decision O2) (`docs/cut/G3-design.md`). The integrated renderer stays the parity oracle. Each section below is a brief that can be handed to its package agent together with this introduction.

Read `CLAUDE.md`, `docs/CUT-PLAN.md` (including its Scope rule), `docs/cut/G3-design.md` sections 0–6 and its "P0 deviations", and `docs/cut/G1-design.md` D8–D11 (the interface rules G3 follows). Preserve call order, guards, default arguments, lazy evaluation and object lifetimes. Old paths coexist with the new interfaces only where G3-design D15 allows it (so packages can land in any order); closing step Z removes them, and every package lists what it leaves.

**Start column.** *now* = can start as soon as G3 P0 has merged, without touching any file changed by an open branch (`g1-zc`, `g2-p1` #18, `g2-p5` #19; lists in `~/briefs/g3-files/open/`) or moved by G1 Z-D or G2 R. *after X* = must wait for that merge.

| Package | Content | Start | Depends on | Size |
|---|---|---|---|---|
| P0 | interfaces, registry, null implementations, transitional dispatch, gate tooling, manifests | **now** | – | M–L (1 day) |
| IS | style-layer implementations of the dom interfaces | after G3 P0 | P0 | M |
| IR | render-layer implementations: renderer handle base, factory dispatch, layout queries, form-control theme | after G3 P0 | P0 | M |
| N1 | `Element` and its rare data | after G3 P0 | P0 (verify after IS, IR) | M |
| N2 | `Node`, `ContainerNode`, text, shadow roots, tree scopes, events | after G3 P0 | P0 (verify after IS, IR) | M |
| D2 | DOM services and observers (markers, observers, ranges, quirks, view transitions, content visibility) | after G3 P0 | P0 (verify after IR) | M |
| H1 | input elements, input types, text controls and their shadow parts | after G3 P0 | P0 (verify after IS, IR) | M–L |
| H2 | select, options, form controls, forms, progress/meter/details | after G3 P0 | P0 (verify after IS, IR) | M |
| H3 | other HTML elements and HTML documents | after G3 P0 | P0 (verify after IR) | M |
| SV | SVG as a namespace extension: factory, `SVGElement` hooks, document/tree-scope extensions, `<use>` retargeting | after G3 P0 | P0 | M |
| SV2 | SVG element renderer factories, SVG style and paint seams (svgdom bound, O2) | after G3 P0 | P0, SV (shares `SVGElement.h` only through SV's commits) | M |
| AN | animation as a document extension | after G3 P0 | P0 | S–M |
| MD | markup layer: parser creation and fragment parsing behind `DOMMarkupLayer` | after G3 P0 | P0 | S–M |
| D1 | `Document`: extensions, update driver, style/render ownership moved out | **after G2 P5** | P0, G2 P5 (verify after IS, IR, AN, SV) | L |
| D3 | stylesheet owners, selector queries, `ColorInputType` | **after G2 P5**; before G2 Z (O7) | P0, G2 P5 | M |
| ED | editing model split (decision O3) | **after G1 Z-D** | P0, G1 Z-D, O3 | M–L |
| Z (part 1) | transitional removal, include gate, records (lead, serial); an intermediate step: **G3 stays open** (PR #56) | after all above | everything | M |
| Z2 | the open closing requirements of G3: the crates `domtree`, `markdom`, `svgdom` with isolation checks, svgdom 0 seams and at most 3 MB, the strict `g3-gate.sh` in `check-quick.sh`, the Z36 editing declaration split (decision of 2026-12-09) | after Z part 1, G2 Z; the svgdom seam owners G2 Z, G6 P3, G6 P9 (or Z2 itself) | Z part 1 | L |

All packages after P0 own disjoint files (lists below; checked for duplicates). They depend on each other only through P0's interfaces. Files are relative to `webkit/Source/WebCore/`.

**Shared-file rule (as in G1 and G2).** Interface headers (`dom/DOMLayerRegistry.*`, `dom/DOMStyleLayer.h`, `dom/DOMRenderLayer.h`, `dom/DOMAnimationLayer.h`, `dom/DOMMarkupLayer.h`, `dom/DocumentExtension.*`, `dom/TreeScopeStyleSheets.h`, `dom/StyleInvalidationClient.h`, `dom/StyleChangeInvalidation.h`, `dom/RendererHandle.h`, `dom/ElementRendererKind.h`, `dom/ComputedStyleHandle.h`, `dom/ComputedStyleFacts.h`, `dom/DocumentUpdateDriver.h`, `dom/DocumentLayoutQueries.h`, `dom/ElementNamespaceProvider.h`, `html/FormControlTheme.h`), `rendering/updating/ElementRendererFactory.{h,cpp}` (the dispatch switch), `Sources.txt`, `Headers.cmake`, CMake files, gate scripts and `docs/layers.txt` belong to the lead/P0. A package that needs a missing operation adds it in a separate `P0b: <what>` commit touching only the interface header, its null implementation and its upper-layer implementation (declare exactly what you need; check sibling branches read-only first and declare identically). New TUs are requested from the lead with their `Sources.txt` block. A package that moves an element's renderer, style or custom-style body moves it into **its own** new upper-layer TU (named in its section), never into another package's file. Never downcast to `LocalFrameView`, never route through `DocumentHost::localFrame()`, never add an upper-layer include to a lower file.

**Measurement for every package:** `scripts/g3-gate.sh --report-only` (after P0) before and after, with the seam count by coupling and the seams whose source is in the package's files; `python3 scripts/g3-dom-includes.py --report-only <your files>`. Both must go down, never up. `scripts/g1-gate.sh --report-only` and `scripts/g2-gate.sh --report-only` must not grow. Build the changed TUs, then the six Margen targets, then `check-quick.sh` (ratchet GREEN, F01–F28). Golden lists unchanged. IS, IR, N1, D1, ED and Z also run the full tier.

## P0 — Interfaces, registry, null implementations and gate tooling

**Own:** new `dom/DOMLayerRegistry.{h,cpp}` (registry and every null implementation), `dom/DocumentExtension.{h,cpp}`, `dom/DOMStyleLayer.h`, `dom/DOMRenderLayer.h`, `dom/DOMAnimationLayer.h`, `dom/DOMMarkupLayer.h`, `dom/TreeScopeStyleSheets.h`, `dom/StyleInvalidationClient.h`, `dom/StyleChangeInvalidation.{h,cpp}`, `dom/RendererHandle.h`, `dom/ElementRendererKind.h`, `dom/ElementRendererUpdate.h`, `dom/ComputedStyleHandle.{h,cpp}`, `dom/ComputedStyleFacts.h`, `dom/DocumentUpdateDriver.h`, `dom/DocumentLayoutQueries.h`, `dom/ElementNamespaceProvider.h`, `html/FormControlTheme.h`; new `rendering/updating/ElementRendererFactory.{h,cpp}` (dispatch skeleton, see below); new `page/EngineDOMLayers.cpp` (`registerEngineDOMLayers()`, calls the five registration functions once, `std::once_flag`); `page/Page.cpp` (one call of `registerEngineDOMLayers()` right after `PageRuntimeServicesProvider::registerOnce()` in `Page::Page`); `page/PageRuntimeServicesProvider.cpp` (one call inside `registerOnce()`, so documents created before any `Page` through the existing lazy bootstrap are covered) **only if `g1-zc` has merged when you start**, otherwise leave this line to the lead after Z-C; `Headers.cmake`; `Sources.txt` (new entries in the dom, html and rendering/updating blocks only, never the end block); `scripts/symbol-closure.py` (additive `--stop`, `--stop-dirs`, `--allow`); new `scripts/g3-gate.sh`, `scripts/g3-dom-includes.py`, `scripts/g3-classify.py` (coupling classifier); new `docs/cut/G3-domtree-sources.txt`, `docs/cut/G3-markdom-sources.txt`, `docs/cut/G3-svgdom-sources.txt`; `docs/cut/G3-design.md` and `docs/cut/G3-packages.md` (from `~/briefs/g3-design.md` and `~/briefs/g3-packages.md`, plus "P0 deviations").

**Implement:**
- The interfaces of design section 4.1 and D2–D13. Derive every operation list from the code: an operation exists only if a dom/html/xml/svg file calls the corresponding upper-layer function today. Mine them with grep and with the seam list (`~/briefs/g3-files/f-domtree.txt`, section "seams:"). Copy signatures from the upper-layer function they replace (`Style::Scope`, `Style::PseudoClassChangeInvalidation` and siblings, `RenderObject`, `RenderTheme`, `Document::updateLayout*`, `SVGElement`, `SVGElementFactory`, `HTMLDocumentParser`). Record the final lists in "P0 deviations".
- Null implementations in `DOMLayerRegistry.cpp`: each returns today's no-renderer/no-style result (no invalidation, empty sheet lists, `nullptr` renderer, no layout, `createParser` returning a `DocumentParser` that ignores input only if no markup layer is registered).
- `ElementRendererKind`: one enumerator per element class that overrides `createElementRenderer` today (13 html, 28 svg; list in design 1.3), plus `Generic`. `ElementRendererUpdate`: the enumerators of design C4b.
- `ElementRendererFactory.cpp`: `createRendererForElement(Element&, Style::ComputedStyle&&, const RenderTreePosition&)` switches on `element.rendererKind()`. Every case except `Generic` calls a function declared in `ElementRendererFactory.h` (`createRendererFor<Kind>(...)`); P0 defines all of them in `ElementRendererFactory.cpp` as **transitional** calls of the old virtual `element.createElementRenderer(...)`. Packages delete a transitional body when they move the real one into their own TU (each package names its TU). `RenderTreeUpdater` keeps calling the virtual until IR switches it.
- Registration (D1, O6): `registerStyleLayer()`, `registerRenderLayer()`, `registerAnimationLayer()`, `registerMarkupLayer()`, `registerSVGNamespace()` are declared in `dom/DOMLayerRegistry.h` as functions the upper layers define. P0 defines each one in `DOMLayerRegistry.cpp` as a no-op **only until** its implementer package lands; the implementer package deletes the no-op in a `P0b:` commit together with its definition (one definition at any time, so the link never sees two). `registerEngineDOMLayers()` (page layer) calls all five; it is called from `Page::Page` and from `PageRuntimeServicesProvider::registerOnce()` (see Own). No static initialisers.
- Gate (design section 5): `--stop/--stop-dirs/--allow` ported from `~/briefs/g3-files/g3measure.py`, with `g1-gate.sh` and `g2-gate.sh` output unchanged; `g3-gate.sh [--report-only]` with the three components, the forbidden set (G3-F), the boundary (cssmodel from `docs/cut/G2-cssmodel-sources.txt` class names, resload from G1's STOP regex, webnames), the style value allowlist derived from `style/values/**` and `style/calc/**`, the accessibility class list from `accessibility/**`; per-coupling and per-file output via `g3-classify.py`. `g3-dom-includes.py` uses the per-TU scan of `extract-native.py` (as `g2-model-includes.py` does) over the manifests.
- Manifests: domtree = `dom/**`, `html/**` except `html/parser/**`, `xml/**` except `xml/parser/**`, plus the G1 Z-D models that land in `dom/`; markdom = `html/parser/**` (without the `htmlparse` tokenizer files), `xml/parser/**`, `xml/XMLErrors.*` (there is no `DOMParser` in this tree); svgdom = `svg/**`. Mixed files stay listed; their packages split them.

Old call sites stay as they are. P0 adds code only (and the registration calls).

**Verify:** syntax-check every new header on its own; build the six targets; quick tier. Record the `g3-gate.sh --report-only` baseline (expected about 800 G3-F seams for domtree after the `AX*` false positives disappear, 844 markdom, about 860 svgdom; plain closure 22.5 MB) and the per-TU include baseline in "P0 deviations". G1 and G2 gate counts unchanged.

**Do not touch:** `dom/Document.*`, `Element.*`, `Node.*`, any html/svg/style/rendering file other than the new ones listed, `dom/DocumentHost.h` (G1 Z-C), `Sources.txt` end block, golden lists.

## IS — Style-layer implementations

**Own:** `style/StyleScope.{h,cpp}` (base class `TreeScopeStyleSheets` and `override` markers only), `style/StyleDocumentScope.{h,cpp}` (same), new `style/StyleDOMServices.{h,cpp}` (`DOMStyleLayer` implementation, `ComputedStyleFacts` implementation, `destroyComputedStyle`, `createFontSelector`, `registerStyleLayer()`), new `style/StyleDOMInvalidationClient.{h,cpp}` (slot-pool client), new `style/StyleCustomStyleResolvers.{h,cpp}` (table keyed by `Element::customStyleKind()`; packages add their entries' bodies in their own TUs and register them here through one line each, see H1/H2/SV), the `P0b:` commit replacing P0's `registerStyleLayer()` no-op.

**Implement:** `Style::Scope` and `Style::DocumentScope` implement `TreeScopeStyleSheets` by adding the base class and marking the existing methods `override` (no body changes). The invalidation client constructs today's `Style::PseudoClassChangeInvalidation` (and siblings) inside a pooled slot at `begin*` and destroys it at `end(token)`; the existing style classes stay as they are and keep serving style-internal callers. `ComputedStyleFacts` returns each field through the existing `ComputedStyle` getter. `createFontSelector` returns `CSSFontSelector::create(document)` as `Document` does today.

**Verify:** a unit check in `margen_g1_plumbing` (or a new `margen_g3_plumbing` target requested from the lead) that a pseudo-class change through the dom RAII class invalidates the same elements as the old class; full tier.

**Do not touch:** resolver, tree resolver, builder (G4), dom/html files (the consumer packages switch them).

## IR — Render-layer implementations

**Own:** `rendering/RenderObject.h` (add `RendererHandle` as first base, implement its virtuals by forwarding to the existing members, add the `elementStateDidChange` default), `rendering/RenderTheme.h` (add `FormControlTheme` base and `override` markers), new `rendering/NodeRendererInlines.h` (inline `Node::renderer()`, `renderBox()`, `renderBoxModelObject()`, `Document::renderView()` definitions, D3/D10 technique), new `rendering/RenderDOMServices.{h,cpp}` (`DOMRenderLayer`, `DocumentLayoutQueries` implementation, `registerRenderLayer()`), `rendering/updating/RenderTreeUpdater.cpp` (only: call `createRendererForElement` instead of the element virtual), the `P0b:` commit replacing the no-op.

**Implement:** layout queries forward to today's code paths (`Element::boundingClientRect` body, `RenderObject::absoluteBoundingBoxRect`, hit testing through `RenderView::hitTest`, scrolling through `RenderLayerScrollableArea`); each operation is the body that a dom/html caller runs today, moved, not rewritten. The include of `NodeRendererInlines.h` is added to every render/style TU that calls `Node::renderer()` (compile errors find them; they are in rendering/, style/, layout/, page/ and editing runtime, all upper layers).

**Verify:** full tier; render tree dumps unchanged.

**Do not touch:** element files (they move their own bodies), `rendering/updating/ElementRendererFactory.*` (P0), G5's page-runtime cuts in rendering.

## N1 — Element

**Own:** `dom/Element.{h,cpp}`, `dom/ElementInlines.h`, `dom/ElementRareData.{h,cpp}`, `dom/PseudoElement.{h,cpp}`, `dom/Attr.cpp`, `dom/CustomStateSet.cpp`, `dom/ElementTextDirection.cpp`; new `rendering/updating/ElementRendererFactory+Element.cpp` (the `Element::createElementRenderer` and `PseudoElement` renderer bodies).

**Implement:** C1 call sites switch to the dom RAII classes; `ElementRareData::m_computedStyle` becomes `ComputedStyleHandle`; style-field reads go through `ComputedStyleFacts`; renderer calls through `RendererHandle` and `DocumentLayoutQueries` (CSSOM View members: `offset*`, `client*`, `scroll*`, `getBoundingClientRect`, `getClientRects`, `scrollIntoView`, keep their `updateLayout*` calls first); `createElementRenderer`, `rendererIsNeeded`, `isReplaced` bodies of `Element`/`PseudoElement` move to the render TU; `Element::resolveCustomStyle` default stays (it only returns `nullopt`); add `virtual ElementRendererKind rendererKind() const` and `virtual CustomStyleKind customStyleKind() const` (default `Generic`/`None`); SVG calls become the `Element` virtuals of D11 (`synchronizeLazyAttribute`, `svgLayoutBoundingBox(SVGLayoutBoxQuery)`) with today's bodies left in `SVGElement` by SV; `ElementAnimationRareData` moves behind the element extension slot through `DOMAnimationLayer` (AN provides the implementation; until AN lands, the slot holds today's object through the transitional null path).

```cpp
// Before (dom/Element.cpp)
Style::PseudoClassChangeInvalidation styleInvalidation(*this, CSSSelector::PseudoClass::Focus, value);
// After
PseudoClassChangeInvalidation styleInvalidation(*this, CSSSelector::PseudoClass::Focus, value);   // dom/StyleChangeInvalidation.h

// Before
if (CheckedPtr renderer = this->renderer()) renderer->repaint();
// After
if (auto* renderer = rendererHandle()) renderer->repaint();
```

**Verify:** seams with source `Element::*`/`PseudoElement::*` to style, render, svg, animation are 0 in `g3-gate.sh --report-only`; `Element.h` includes no upper header; full tier (focus, editing, CSSOM View reftests).

**Do not touch:** `Node.*`, `ContainerNode.*` (N2), `StyledElement.cpp` (D3), `Document.*` (D1), svg files (SV).

## N2 — Node, ContainerNode, text, shadow trees, tree scopes, events

**Z test follow-up (lead, PR #37 review finding 3):** before G3 closes, margen_g1_plumbing must exercise the N2 switches the N2 check does not reach: ChildChangeInvalidation on ContainerNode/CharacterData, `<use>` event retargeting through `eventRetargetingHost()`, `rebuildElements`, the shadow-root side of `TreeScope::styleSheets()`, and the widget scope. Each check must fail on a broken switch.

**Ordering (lead, from the PR #26 review):** moving the renderer accessor definitions (`renderBox()`, `renderBoxModelObject()`) out of dom into `NodeRendererInlines.h` (N2, and D1 for Document) happens only after N1, D2 and H1–H3 have switched their dom/html callers to `rendererHandle()`/`DocumentLayoutQueries`; otherwise `-Werror=undefined-inline` fails. If those land after N2, the move becomes a Z step; the upper TUs that still call the accessors add the `NodeRendererInlines.h` include at that point.

**Own:** `dom/Node.{h,cpp}`, `dom/NodeInlines.h`, `dom/NodeRenderStyle.h`, `dom/NodeRareData.{h,cpp}`, `dom/ContainerNode.{h,cpp}`, `dom/ContainerNodeInlines.h`, `dom/CharacterData.cpp`, `dom/Text.{h,cpp}`, `dom/ShadowRoot.{h,cpp}`, `dom/TreeScope.{h,cpp}`, `dom/SlotAssignment.cpp`, `dom/EventDispatcher.cpp`, `dom/EventPath.{h,cpp}`, `dom/MouseRelatedEvent.cpp`, `dom/Range.cpp`.

**Implement:** `Node::m_renderer` becomes `RendererHandle*` (D3); `renderer()`, `renderBox()`, `renderBoxModelObject()` keep their declarations and lose their dom definitions (IR provides them in `rendering/NodeRendererInlines.h`); `renderStyle()` returns through the handle (`NodeRenderStyle.h` keeps only what dom needs); `computeEditability` and `willRespondToMouseClickEvents` read facts; `ChildChangeInvalidation` sites switch to the dom class; `ShadowRoot` owns `std::unique_ptr<TreeScopeStyleSheets>` created by `DOMStyleLayer::createShadowRootStyleSheets`; `Style::Scope::forNode` becomes `node.treeScope().styleSheets()`; `TreeScope::elementFromPoint`/`elementsFromPoint`/`caretPositionFromPoint` and `Range::getClientRects`/`getBoundingClientRect` go through `DocumentLayoutQueries`; `EventPath`/`EventDispatcher` call `eventRetargetingHost()` instead of `SVGElement::correspondingUseElement`; `TreeScope`'s SVG resources map moves to its extension slot (SV implements); `RenderTreeUpdater::tearDownRenderers*` calls from `ContainerNode`/slot assignment go through `DOMRenderLayer` (`tearDownRenderers(Element&, TeardownType)`, `tearDownRenderersAfterSlotChange(...)`).

**Verify:** seams with source in these files are 0; `Node.h`, `ContainerNode.h` include no upper header; quick tier and the shadow DOM/slot and hit-testing reftests.

**Do not touch:** `Element.*` (N1), `Document.*` (D1), `editing/**` (ED).

## D2 — DOM services and observers

**Own:** `dom/DocumentMarkerController.cpp`, `dom/ContentVisibilityDocumentState.{h,cpp}`, `dom/ConstantPropertyMap.cpp`, `dom/VisitedLinkState.{h,cpp}`, `dom/ViewTransition.{h,cpp}`, `dom/ViewTransitionTypeSet.cpp`, `dom/DOMImplementation.cpp`, `dom/SerializedNode.cpp`, `dom/IntersectionObserver.cpp`, `dom/ResizeObservation.cpp`, `dom/Quirks.cpp`, `dom/FindRevealAlgorithms.cpp`, `dom/FragmentDirectiveRangeFinder.cpp`, `dom/FragmentDirectiveUtilities.cpp`, `dom/ImageOverlay.cpp`, `dom/DataTransfer.cpp`, `dom/ScriptElement.cpp`, `dom/DocumentServicesProvider.cpp` (only if a null implementation needs a fact; G1 file, not on `g1-zc`).

**Implement:** geometry reads (`IntersectionObserver`, `ResizeObservation`, markers, fragment directives, image overlay) through `DocumentLayoutQueries` and `RendererHandle`; `ContentVisibilityDocumentState` and `ViewTransition` are render-level state: their render-touching members move into the render extension behind `DOMRenderLayer` operations (`contentVisibilityDidChange(Element&)`, view-transition capture hooks), the dom files keep only the DOM API surface; `ConstantPropertyMap` creates its `Style::CustomProperty` values through `DOMStyleLayer`; `VisitedLinkState` style invalidation through the invalidation client; `DOMImplementation::createDocument` for the SVG namespace through the namespace provider.

**Verify:** seams with source in these files are 0; quick tier; intersection/resize observer and view-transition reftests, if any are in the golden.

**Do not touch:** `Document.*` (D1); disabled-flag files (`DocumentFullscreen.cpp`, `DocumentImmersive.cpp`, G1 D12).

## H1 — Input elements, input types and text controls

**Own:** `html/HTMLInputElement.{h,cpp}`, `html/InputType.{h,cpp}`, every `html/*InputType.cpp` except `ColorInputType.cpp` (D3), `html/HTMLTextFormControlElement.{h,cpp}`, `html/HTMLTextAreaElement.{h,cpp}`, `html/ValidationMessage.cpp`, `html/shadow/TextControlInnerElements.{h,cpp}`, `html/shadow/TextPlaceholderElement.cpp`, `html/shadow/SliderThumbElement.{h,cpp}`, `html/shadow/SpinButtonElement.cpp`, `html/shadow/DataListButtonElement.cpp`, `html/shadow/AutoFillButtonElement.cpp`, `html/shadow/DateTime*.cpp`; new `rendering/updating/ElementRendererFactory+TextControls.cpp`, `style/StyleCustomStyleResolvers+TextControls.cpp`, `rendering/RenderTextControlDOMUpdates.cpp` (the `elementStateDidChange` overrides of `RenderTextControl*`, `RenderSlider`, `RenderSearchField`).

**Implement:** C1 call sites; renderer creation bodies of `HTMLInputElement`, `HTMLTextAreaElement`, `TextControlInnerElements`, `SliderThumbElement` into the render TU; `rendererIsNeeded` of `InputType`/`HiddenInputType`/`HTMLInputElement` stays in dom over facts; `resolveCustomStyle` bodies of the text-control inner elements, `DataListButtonElement`, `DateTimeFieldElement`, `SliderThumbElement` into the style TU (one registration line each in `StyleCustomStyleResolvers.cpp`, added in a `P0b:` commit if IS has merged, else coordinated with IS); `RenderTheme` calls through `FormControlTheme`; renderer behaviour calls through `RendererHandle::elementStateDidChange`; geometry (`SliderThumbElement` drag, text-field scroll) through `DocumentLayoutQueries`.

**Verify:** seams with source in these files are 0; quick and full form-control reftests (text fields, sliders, number/date inputs, placeholder, autofill button).

**Do not touch:** `ColorInputType.cpp` (G2 P5, then D3), select/forms (H2), `Element.*` (N1).

## H2 — Select, options, form controls, forms, progress, meter, details

**Own:** `html/HTMLSelectElement.{h,cpp}`, `html/HTMLOptionElement.cpp`, `html/HTMLOptGroupElement.cpp`, `html/HTMLDataListElement.cpp`, `html/shadow/SelectFallbackButtonElement.cpp`, `html/shadow/SelectPopoverElement.cpp`, `html/FallbackPopupMenu.cpp`, `html/HTMLFormControlElement.{h,cpp}`, `html/ValidatedFormListedElement.cpp`, `html/HTMLFormElement.cpp`, `html/HTMLFieldSetElement.cpp`, `html/HTMLButtonElement.cpp`, `html/HTMLProgressElement.cpp`, `html/HTMLMeterElement.cpp`, `html/HTMLDetailsElement.cpp`, `html/HTMLSummaryElement.cpp`; new `rendering/updating/ElementRendererFactory+FormControls.cpp`, `style/StyleCustomStyleResolvers+FormControls.cpp`, `rendering/RenderFormControlDOMUpdates.cpp` (`elementStateDidChange` overrides of `RenderListBox`, `RenderMenuList`, `RenderProgress`, `RenderMeter`, `RenderButton`).

**Implement:** as H1 for these elements: C1 sites (88 seams from these files), renderer creation (`HTMLSelectElement`, `HTMLFieldSetElement`, `HTMLButtonElement`, `HTMLProgressElement`, `HTMLMeterElement`), `RenderListBox::selectionChanged`/`scrollToRevealSelection`, `RenderMenuList` popup updates and `listBoxElementBoundingBox` through `RendererHandle`/`DocumentLayoutQueries`; `SelectFallbackButtonElement::resolveCustomStyle` into the style TU; `RenderTheme` calls through `FormControlTheme`.

**Verify:** seams with source in these files are 0; select/list-box/progress/meter/details reftests; forms feature tests.

**Do not touch:** input elements (H1), `Element.*` (N1).

## H3 — Other HTML elements and HTML documents

**Own:** `html/HTMLElement.{h,cpp}`, `html/HTMLImageElement.{h,cpp}`, `html/HTMLAnchorElement.cpp`, `html/HTMLAreaElement.cpp`, `html/HTMLMapElement.cpp`, `html/HTMLBRElement.cpp`, `html/HTMLWBRElement.cpp`, `html/HTMLTableElement.cpp`, `html/HTMLTableCellElement.cpp`, `html/HTMLTableColElement.cpp`, `html/HTMLOListElement.cpp`, `html/HTMLLIElement.cpp`, `html/HTMLHeadingElement.cpp`, `html/HTMLTitleElement.cpp`, `html/HTMLMetaElement.cpp`, `html/HTMLFrameOwnerElement.cpp`, `html/ImageDocument.cpp` (except `createParser`, MD), `html/shadow/SpatialImageControls.cpp`; new `rendering/updating/ElementRendererFactory+HTML.cpp`, `rendering/RenderHTMLDOMUpdates.cpp`.

**Implement:** C1 sites in `HTMLElement` (direction, heading offsets); renderer creation of `HTMLImageElement`, `HTMLBRElement`, `HTMLWBRElement`; `HTMLImageElement::didAttachRenderers` → `RenderImage::setImageSizeForAltText` through `elementStateDidChange(AltTextChanged)`; table/list renderer updates (`HTMLTableColElement`, `HTMLOListElement` → `RenderListItem`) through the handle; area/map geometry through layout queries.

**Verify:** seams with source in these files are 0; images, tables, lists, alt-text reftests.

**Do not touch:** `HTMLLinkElement.cpp`, `HTMLStyleElement.cpp` (D3), `loader/ImageLoader.*` (G1 Z-D moves it; D1 or Z handles its 4 seams after the move), `HTMLDocument.cpp` (MD).

## SV — SVG as a namespace extension

**Own:** `svg/SVGElement.{h,cpp}`, `svg/SVGElementInlines.h`, `svg/SVGUseElement.{h,cpp}`, `svg/SVGSVGElement.{h,cpp}`, `svg/SVGDocumentExtensions.{h,cpp}`, `svg/SVGDocument.cpp`, new `svg/SVGDOMNamespace.{h,cpp}` (`ElementNamespaceProvider` for the SVG namespace, the SVG document and tree-scope extensions, `registerSVGNamespace()` with its `P0b:` commit), new `style/StyleCustomStyleResolvers+SVG.cpp` (`SVGElement::resolveCustomStyle` body).

**Implement:** D11: `SVGElement` overrides `synchronizeLazyAttribute`, `eventRetargetingHost`, `svgLayoutBoundingBox(SVGLayoutBoxQuery)` with today's bodies; `SVGDocumentExtensions` derives from `DocumentExtension` and is created by the provider; the resources map becomes the tree-scope extension; the generated `SVGElementFactory` (from `dom/make_names.pl` and `svg/svgtags.in`, both unchanged) is called only by the provider in `SVGDOMNamespace.cpp`; `Document.cpp` stops including `SVGElementFactory.h` in D1.

**Verify:** `domtree` seams into `svg` are 0 (115 today); SVG reftests (`svg/**`) in quick and full tiers; `<use>` event and shadow tests.

**Do not touch:** `svg/SVGFontFaceUriElement.cpp`, `svg/properties/SVGPropertyTraits.cpp` (G2 P5), `svg/SVGLengthContext.cpp` (G2 P1), element files owned by SV2.

## SV2 — SVG renderer factories, style and paint seams (svgdom bound)

**Own:** every `svg/*.cpp` that defines `createElementRenderer`, `rendererIsNeeded` or `childShouldCreateRenderer` except the files SV owns (list: `SVGGraphicsElement`, `SVGTSpanElement`, `SVGFilterPrimitiveStandardAttributes`, `SVGFilterElement`, `SVGRadialGradientElement`, `SVGStopElement`, `SVGAltGlyphElement`, `SVGTextElement`, `SVGEllipseElement`, `SVGLinearGradientElement`, `SVGMaskElement`, `SVGAElement`, `SVGRectElement`, `SVGMarkerElement`, `SVGCircleElement`, `SVGPathElement`, `SVGForeignObjectElement`, `SVGImageElement`, `SVGGElement`, `SVGPatternElement`, `SVGClipPathElement`, `SVGTextPathElement`, `SVGSwitchElement`, `SVGDefsElement`, `SVGSymbolElement`, `SVGTRefElement`, with their headers); new `rendering/updating/ElementRendererFactory+SVG.cpp`, `rendering/svg/RenderSVGDOMUpdates.cpp`.

**Implement:** renderer creation bodies into the render TU; SVG element → renderer calls (`LegacyRenderSVG*` updates, `RenderLayerModelObject`, resource invalidation) through `elementStateDidChange`; presentation-attribute style (`Style::Extractor`) and filter/pattern paint edges measured by `g3-gate.sh` for svgdom, each behind `DOMStyleLayer`/`DOMRenderLayer` operations (P0b).

**Verify:** svgdom seams 0 and closure ≤ 3 MB above the boundary (O2); SVG reftests full tier.

**Do not touch:** SV's files; G2-open svg files.

## AN — Animation as a document extension

**Own:** new `animation/DocumentAnimationExtension.{h,cpp}` (`DOMAnimationLayer`, the animation `DocumentExtension` owning `DocumentTimeline`, `AnimationTimelinesController`, `StyleOriginatedTimelinesController`; the element extension data wrapping `ElementAnimationRareData`; `registerAnimationLayer()` with its `P0b:`), `animation/ElementAnimationRareData.{h,cpp}`, `style/Styleable.{h,cpp}` (only the calls that dom made through it), `animation/AnimationTimelinesController.{h,cpp}`, `animation/StyleOriginatedTimelinesController.{h,cpp}`.

**Implement:** D12. Expose to dom only what `Document` and `Element` call today (timeline access for `document.timeline`, `getAnimations`, `cancelDeclarativeAnimations`, named-timeline unregistration, the content-visibility animation hook).

**Verify:** dom seams into animation 0 (17 today); animation and transition reftests; F-tests with animations.

**Do not touch:** `animation/WebAnimation.cpp`, `ViewTimeline.cpp` (G2 P1), `AnimationEffect.cpp`, `WebAnimationUtilities.cpp` (G2 P5), `Document.*` (D1), `Element.*` (N1).

## MD — Markup layer

**Own:** new `html/parser/MarkupLayer.{h,cpp}` (`DOMMarkupLayer` implementation, `registerMarkupLayer()` with its `P0b:`), `html/HTMLDocument.{h,cpp}`, `dom/XMLDocument.{h,cpp}` (`createParser` only), `html/TextDocument.cpp`, `html/ImageDocument.cpp` (`createParser` only, coordinated with H3 by line), `dom/DocumentFragment.cpp` (`parseHTML`/`parseXML`), `editing/markup.cpp` fragment-parsing entry points only if G1 Z-D has not moved it yet (else after Z-D; serialisation stays).

**Implement:** D13. `Document::createParser` overrides forward to `DOMLayerRegistry::markup().createParser(*this)`; fragment parsing and `isOnStackOfOpenElements` likewise.

**Verify:** domtree seams into parsers 0 (3 today); markdom closure reported; parser reftests, `innerHTML` feature tests.

## D1 — Document (after G2 P5)

**Own:** `dom/Document.{h,cpp}`, `dom/DocumentInlines.h`, `dom/DocumentFontLoader.cpp`, new `rendering/updating/DocumentUpdateDriver.{h,cpp}` (moves to G4's compose component, O5), new `rendering/RenderDocumentExtension.{h,cpp}` (owns `RenderView`, `Style::Update` pending tree update, layout-context hooks), `loader/ImageLoader.cpp` after G1 Z-D moved it (only its renderer calls).

**Implement:** D2 extension slots; the members listed in D2 move into the style, render, animation and SVG extensions; D8: `resolveStyle`, `updateRenderTree`, `createRenderTree`, `destroyRenderTree`, `updateLayout*`, `styleForElementIgnoringPendingStylesheets` bodies move unchanged into `DocumentUpdateDriver.cpp`; the `Document` methods keep their names and forward; `m_cachedInitialStyle`/`m_initialContainingBlockStyle` become handles; `fontSelector()` returns `FontSelector*`; style scope calls through `TreeScopeStyleSheets`; `LocalFrameViewBase`/`LocalFrameViewLayoutContext`/`RenderView` uses through the driver and the render extension; parser creation through MD's layer.

**Verify:** seams with source `Document::*` are 0 (105 today plus SVG/animation/font ones); `Document.h` includes no upper header; full tier, viewer tier.

**Do not touch:** element files, `dom/DocumentHost.h` (G1).

## D3 — Stylesheet owners, selector queries, `ColorInputType` (after G2 P5; before G2 Z, O7)

**Own:** `dom/ExtensionStyleSheets.cpp`, `dom/InlineStyleSheetOwner.{h,cpp}`, `dom/ProcessingInstruction.cpp`, `dom/StyledElement.cpp`, `dom/SelectorQuery.cpp`, `dom/ScriptableDocumentParser.cpp`, `html/HTMLLinkElement.cpp`, `html/HTMLStyleElement.cpp`, `html/ColorInputType.cpp`; with decision O4 (a): new `dom/selectors/` home for `SelectorChecker` (the move itself is G2 R's `git mv`; D3 inverts its style/render reads).

**Implement:** C2 call sites through `TreeScopeStyleSheets`; `HTMLLinkElement::processInternalResourceLink` asks the markup layer; `SelectorQuery` matching per O4; `ColorInputType` as H1.

**Verify:** seams with source in these files are 0; stylesheet loading, `@import`, alternate sheets, `querySelector` tests.

## ED — Editing model (after G1 Z-D; decision O3)

**Own:** (after Z-D's move) `dom/editing/Position.cpp`, `PositionIterator.cpp`, `VisiblePosition.*`, `VisibleSelection.*`, `VisibleUnits.*`, `TextIterator.*`, `RenderedPosition.*`, `Editing.cpp`; new `rendering/editing/` TUs for the render-dependent half (O3 (b)).

**Implement:** O3 (b): DOM-only position logic stays; line-box-reading functions move up; dom callers (`Element::updateFocusAppearance`, `innerText`, text-control selection) go through `DocumentEditing` (G1) and `DocumentLayoutQueries`.

**Verify:** the 55 editing-model seams are 0; editing feature tests, caret and selection reftests; full tier.

## Z — Closing, part 1 (lead, serial; intermediate step, G3 is NOT closed)

Part 1 does steps 1, 4 (tiers, cssparse and htmlparse isolation) and 5 and the include gate. Steps 2 and 3 are **not done**: they are the closing requirements of package Z2 below, which belong to G3. Nothing here is accepted as G3 closing.

1. Delete the transitional paths (D15): the factory's virtual fallback and `Element::createElementRenderer`; old `Style::*ChangeInvalidation` headers' lower uses; no-op registrations.
2. Create `crates/domtree`, `crates/markdom` (and `crates/svgdom`, O2): vendor the manifests, shims, tests; `check-isolation.sh` for each (design 5.3).
3. `scripts/g3-gate.sh` (not report-only) passes; wire it into `check-quick.sh`.
4. Full, viewer and Phase 1 tiers; isolation for cssparse, htmlparse.
5. Record before/after numbers in `docs/CUT-PLAN.md` and `docs/cut/G3-design.md`.

## Z2 — Closing, part 2 (G3, open; lead decision 2026-12-09)

G3 closes only when every item below is done and verified. They are G3 deliverables, not another gate's completion criteria: dependency owners implement the lower parts, G3 verifies the acceptance.

**Status (branch `g3-z2`, 2026-12-10, `docs/cut/G3-design.md` "Z2: results" and "PR #61 review round"):** items 2 (svgdom 0 seams, 2.74 MB), 3 (strict gate, in `check-quick.sh`, now deciding by the unit that defines a symbol) are done and verified; item 4 (Z36) is **reopened**: the members of dom classes that the domtree link needed are defined in dom (nine from the review, two more found by the new gate), the wider 208-member inventory and `Document::open` / `Document::implicitClose` (needed by markdom) are G3's, due 2026-12-17; item 1 is open: the crates exist, vendored, and every translation unit compiles in the release and the debug profile, and the isolation link is blocked by 203 (domtree, svgdom) and 205 (markdom) undefined symbols: resload (82), graphics, text and platform leaves (116), page-runtime `Settings` (5), and markdom's two `Document` members. G3 stays open on item 1.

**Own:** `crates/domtree`, `crates/markdom`, `crates/svgdom` (new); the declarations of Z36 (`dom/editing/Position.h`, `PositionIterator.h`, `VisiblePosition.h`, `VisibleSelection.h`, `Document.h` compatibility accessors); `scripts/check-quick.sh` (the gate line).

1. **Crates (a).** Create `crates/domtree`, `crates/markdom` and `crates/svgdom`: vendor the manifests, shims and tests; `scripts/check-isolation.sh` for each (design 5.3), 0 forbidden symbols, binary sizes recorded. Prerequisites that were missing at Z part 1 (the crates `webnames`, `cssmodel`/`resload` of G2 Z; `gfxtypes`, `textshape` of G6 Z3-Z5) are dependencies of this package, not a reason to defer its acceptance; if they have not landed, Z2 waits (and stays open). The assertion-enabled text-control path (`HTMLTextFormControlElement::setInnerTextValue`, `LayoutDisallowedScope`) is verified in the isolated crate, linked without any `rendering/` object.
2. **svgdom (b).** 0 seams and at most 3 MB above the boundary (O2), verified by G3. The 18 seams are implemented by G2 Z (`SVGLengthContext` length conversion, 8 seams), G6 P3 (`Path::transform`, `ensurePlatformPathImpl`, `applyElements` -> `PathSkia`, 3 seams) and G6 P9 (the six filter software appliers, 7 seams); Z2 does any of them itself if its owner has not. Do not exclude svgdom from the gate or relax the bound.
3. **Strict gate (c).** `scripts/g3-gate.sh` (not report-only) exits 0 and is wired into `scripts/check-quick.sh`.
4. **Z36 (d), reopened 2026-12-09 (PR #61).** The editing declaration split: move the class-level members that are declared in dom and defined above render out of the domtree headers: `Position` (`upstream`, `downstream`, `isCandidate`, `inlineBoxAndOffset`, `rendererAndOffset`, `resolvedTextRendererAndOffset`, `primaryDirection`, `leadingWhitespacePosition`, `trailingWhitespacePosition`, `rendersInDifferentPosition`, `previousCharacterPosition`, `isRenderedCharacter`, `hasRenderedNonAnonymousDescendantsWithHeight`), `PositionIterator::isCandidate`, `VisiblePosition` (35 members), the upper members of `VisibleSelection`, and the `Document::renderView()` and `styleScope()` compatibility accessors, to upper headers or free functions (about 70 and 250 call-site rewrites; the exact inventory is the ED section's "DOM headers that declare symbols defined above render" list in `G3-design.md`). Each batch needs a full tier.
5. **Verify.** The isolated crates link and pass their shims; the strict gate, the include gate (0 / 0), `check-quick.sh` and `check-full.sh` GREEN with 0 lost, an ASan or debug build of the text-control path, `check-phase1.sh` as recorded (D9 stays a disclosed failure until G5 fixes the slow layouts). Record the numbers in `docs/CUT-PLAN.md` and `docs/cut/G3-design.md`; only then mark G3 closed.

## Cross-gate collision risks

Files that G3 edits and that other gates are likely to edit. The lead should schedule each pair.

| File(s) | G3 package | Other gate | Risk and suggested order |
|---|---|---|---|
| `dom/Document.{h,cpp}` | D1 | G2 P5 (open, `Document.cpp`), G1 Z-D (moves neighbours, `Sources.txt`), G4 (style driving moves to compose), G5 (render/page cuts) | high: D1 after G2 P5; G4's TreeResolver/RenderTreeUpdater move should follow D1 (D1 isolates the bodies into `DocumentUpdateDriver.cpp`, G4 then moves that one TU) |
| `dom/Element.{h,cpp}`, `Node.*`, `ContainerNode.*` | N1, N2 | G4 (style invalidation, `resolveCustomStyle`), G5 (renderer accessors) | medium: G3 first; G4/G5 then use the dom interfaces |
| `style/StyleScope.*`, `StyleDocumentScope.*`, new `style/StyleDOM*`, `style/StyleCustomStyleResolvers*`, `style/Styleable.*` | IS, AN, H1, H2, SV | G4 (style crate, `Style::Resolver`/`Adjuster`, compose split), G2 P1/P5 (style/ value files) | medium: G3 edits are base-class additions and new files |
| `rendering/RenderObject.h`, `rendering/RenderTheme.h`, `rendering/updating/RenderTreeUpdater.cpp`, new `rendering/*DOM*`, `rendering/updating/ElementRendererFactory*` | IR, H1–H3, SV2, D1 | G4 (RenderTreeUpdater moves to compose), G5 (render without page runtime), G6 (paint split touches RenderObject/RenderTheme painting) | high for `RenderTreeUpdater.cpp` and `RenderObject.h`: IR's edits are one-line; land IR before G4 moves the updater |
| `svg/**` | SV, SV2 | G2 P1/P5 (three svg files, excluded), G5 (SVG renderers), G1 Z-C (`page/svgimage`, not svg/) | medium |
| `animation/**` | AN | G2 P1/P5 (four animation files, excluded), G4/G5 (style-originated animations) | low |
| `editing/**` → `dom/editing/` | ED | G1 Z-D (moves), G5 (render editing) | high: ED strictly after Z-D |
| `html/HTMLLinkElement.cpp`, `HTMLStyleElement.cpp`, `dom/StyledElement.cpp` | D3 | G2 P5 (open), G2 Z step 1 | O7: after G2 P5, before G2 Z |
| `dom/SelectorQuery.cpp`, `css/SelectorChecker*` | D3 | G2 P5 (open), G2 R step 4 (O4) | medium |
| `page/PageRuntimeServicesProvider.cpp` | P0 | G1 Z-C (open), G7 (pagerun) | low: P0 adds registration calls after Z-C merges, or the lead adds them |
| `loader/ImageLoader.cpp` | D1 | G1 Z-D (moves to dom/), G2 resload | after Z-D |
| `Sources.txt`, `Headers.cmake` | every package (lines) | all gates | lead-owned lines (O9) |
| `platform/graphics/Image.cpp` (`nullImage`) | – | G2 resload / G6 (O8) | assign one owner |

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

- Lead note: the compose directory and crate are named `stylecompose` (G4 decision).
- Lead decision (2026-12-09, PR #56 review): G3 Z part 1 is merged as an intermediate step and **G3 stays open**. The crates, svgdom's acceptance, the strict gate in `check-quick.sh` and Z36 are G3's own closing requirements (package Z2); the G7 "X-DT" deferral is removed.

**Shared build files** (lead standing rule, 2026-12-01): make the Sources.txt, Headers.cmake and CMake insertions your package needs yourself. Additions only, in alphabetical position inside the right blocks, never the Sources.txt end block, no edits to others' lines. Use one separate "P0b: <pkg> wiring" commit and list it in the PR. Never wait for the lead to apply them.
