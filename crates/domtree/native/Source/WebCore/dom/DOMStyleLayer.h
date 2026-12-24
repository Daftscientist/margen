// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "CSSPropertyNames.h"
#include "Color.h"
#include "CSSValueKeywords.h"
#include "ExceptionOr.h"
#include "IntersectionObserverMarginBox.h"
#include "MediaQuery.h"
#include "PseudoElementIdentifier.h"
#include "StyleColorOptions.h"
#include "TransformationMatrix.h"
#include <memory>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/Vector.h>
#include <wtf/text/AtomString.h>

namespace WebCore {

class CSSStyleDeclaration;
class CSSValue;
class ConstantPropertyStorage;
class DeprecatedCSSOMValue;
class MutableStyleProperties;
class ComputedStyleFacts;
class DOMSVGStyleLayer;
class Document;
class MediaQueryMatcher;
class DocumentExtension;
class DocumentStyleSheets;
class DocumentUpdateDriver;
class Element;
class CSSFontSelector;
class FontSelector;
class Node;
class ShadowRoot;
class StyleInvalidationClient;
class TreeScopeStyleSheets;

enum class ResolveComputedStyleMode : uint8_t; // dom/Element.h

namespace CSS {
struct SerializationContext;
}

namespace Style {
class ComputedStyle;
struct PseudoElementIdentifier;
}

// G3 D1: the style layer as the DOM sees it (IS implements it in style/StyleDOMServices.cpp).
class DOMStyleLayer {
public:
    virtual ~DOMStyleLayer() = default;

    // D2: the style extension of a document (owns Style::DocumentScope, font selector, constant property map...).
    virtual std::unique_ptr<DocumentExtension> createDocumentExtension(Document&) = 0;

    // D7: stylesheet collections. documentStyleSheets()/documentStyleSheetSet() are the document's
    // Style::DocumentScope seen through its two interfaces.
    virtual std::unique_ptr<TreeScopeStyleSheets> createShadowRootStyleSheets(ShadowRoot&) = 0;
    virtual TreeScopeStyleSheets& documentStyleSheets(Document&) = 0;
    virtual DocumentStyleSheets& documentStyleSheetSet(Document&) = 0;

    // P0b (N1): the bodies of Element::resolveComputedStyle and Element::resolvePseudoElementStyle (the style
    // resolution that fills ElementRareData's computed style and a style's pseudo-element styles). With no style
    // layer there is no style: the first returns null and the second is unreachable (it needs a parent style).
    virtual const Style::ComputedStyle* resolveComputedStyle(Element&, ResolveComputedStyleMode) = 0;
    virtual const Style::ComputedStyle& resolvePseudoElementStyle(Element&, const Style::PseudoElementIdentifier&) = 0;

    // D6: style invalidation behind the dom RAII scopes.
    virtual StyleInvalidationClient& invalidation() = 0;

    // D5: computed-style facts and ComputedStyleHandle's deleter.
    virtual const ComputedStyleFacts& facts() const = 0;
    virtual void destroyComputedStyle(Style::ComputedStyle*) = 0;

    virtual std::unique_ptr<ConstantPropertyStorage> createConstantPropertyStorage() = 0;

    // C15: today Document creates CSSFontSelector::create(document).
    virtual RefPtr<FontSelector> createFontSelector(Document&) = 0;

    // D1: the style extension owns the selector; existing queries never create it.
    virtual FontSelector* fontSelector(Document&, bool ensure) = 0;
    // Document::cssFontSelector(): the selector of fontSelector(document, true) as the style layer's CSSFontSelector (null without a style layer).
    virtual CSSFontSelector* cssFontSelector(Document&) = 0;
    virtual bool hasWebFontFaces(const Document&) const = 0;
    virtual void clearFonts(Document&) = 0;

    virtual const Style::ComputedStyle& initialStyle(const Document&) = 0;
    virtual void invalidateCachedInitialStyle(Document&) = 0;
    virtual void evaluateMediaQueries(Document&) = 0;
    // A number that changes whenever computed styles of a document without a render tree may have changed (its tree, an inline
    // style, a style sheet, the state of an element (:checked, :focus) or its environment changed), so that what was derived
    // from them (a layout) can tell that it is out of date. Applies pending style sheet changes first. 0 without a style layer.
    virtual uint64_t computedStyleGeneration(Document&) = 0;
    virtual MediaQueryMatcher& mediaQueryMatcher(Document&) = 0;

    // D8: implemented by the compose component through the layer registrations (O5).
    virtual DocumentUpdateDriver& updateDriver(Document&) = 0;

    // P0b (SV2): the style reads and services of svgdom (dom/DOMSVGLayers.h).
    virtual DOMSVGStyleLayer& svg() = 0;

    // P0b (Z): media queries and the sizes attribute are evaluated by the style layer (MQ::MediaQueryEvaluator and
    // SizesAttributeParser read the viewport, the media features and the length conversion data of the document). Each is the
    // construction and the call its dom and html callers made.
    virtual bool evaluateMediaQueryList(const Document&, const AtomString& mediaType, const MQ::MediaQueryList&) = 0;
    virtual OptionSet<MQ::MediaQueryDynamicDependency> mediaQueryDynamicDependencies(const Document&, const AtomString& mediaType, const MQ::MediaQueryList&) = 0;
    struct SizesAttributeResult {
        std::optional<float> effectiveSize;
        bool isAuto { false };
        Vector<MQ::MediaQueryResult> dynamicMediaQueryResults; // read, as the callers did, before effectiveSize()
    };
    virtual SizesAttributeResult parseSizesAttribute(const Document&, const String& sizes) = 0;

    // P0b (Z): DOMMatrixReadOnly::parseStringIntoAbstractMatrix: a transform list parsed against the document and applied to an
    // identity matrix. SyntaxError: it does not parse or depends on the size of a box; None: it is `none`.
    struct ParsedTransformList {
        enum class Status : uint8_t { SyntaxError, None, Matrix };
        Status status { Status::SyntaxError };
        TransformationMatrix matrix;
        bool is2D { true };
    };
    virtual ParsedTransformList parseTransformListToMatrix(Document&, const String&) = 0;

    // P0b (Z): IntersectionObserver's rootMargin and scrollMargin (the body of its static parseMargin: an empty string is zero,
    // one to four absolute lengths or percentages, SyntaxError otherwise) and the system colour of a keyword (ColorInputType's
    // parser resolves `Style::colorFromKeyword`). The null implementation answers without a style layer: no margin, black.
    virtual ExceptionOr<IntersectionObserverMarginBox> parseIntersectionObserverMargin(String& margin, const String& marginName) = 0;
    virtual Color systemColorFromKeyword(CSSValueID, OptionSet<StyleColorOptions>) = 0;

    // P0b (Z): the computed style reads of CSSComputedStyleDeclaration and ComputedStylePropertyMapReadOnly (getComputedStyle()
    // and Element::computedStyleMap()). Each is the Style::Extractor call the CSSOM class made, or the custom property walk it did
    // over the element's computed style, moved unchanged; the CSSOM classes keep their guards and their sorting. Style::Extractor
    // is constructed over the target element, the visited-style flag and the pseudo-element exactly as the callers did. The null
    // implementation answers as an element without computed style: null values, empty strings, no custom properties.
    struct ComputedStyleTarget {
        Element& element;
        bool allowVisitedStyle { false };
        const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier;
    };
    enum class ComputedStyleLayout : bool { No, Yes }; // Style::Extractor::UpdateLayout
    enum class ComputedStyleValueType : bool { Resolved, Computed }; // Style::ExtractorState::PropertyValueType
    virtual RefPtr<CSSValue> computedPropertyValue(const ComputedStyleTarget&, CSSPropertyID, ComputedStyleLayout, ComputedStyleValueType) = 0;
    virtual String computedPropertyValueSerialization(const ComputedStyleTarget&, CSSPropertyID, const CSS::SerializationContext&, ComputedStyleLayout, ComputedStyleValueType) = 0;
    virtual RefPtr<DeprecatedCSSOMValue> computedPropertyDeprecatedCSSOMValue(const ComputedStyleTarget&, CSSPropertyID, CSSStyleDeclaration&) = 0;
    virtual RefPtr<CSSValue> computedCustomPropertyValue(const ComputedStyleTarget&, const AtomString& name) = 0;
    virtual String computedCustomPropertyValueSerialization(const ComputedStyleTarget&, const AtomString& name, const CSS::SerializationContext&) = 0;
    virtual RefPtr<DeprecatedCSSOMValue> computedCustomPropertyDeprecatedCSSOMValue(const ComputedStyleTarget&, const AtomString& name, CSSStyleDeclaration&) = 0;
    virtual Ref<MutableStyleProperties> computedCopyProperties(const ComputedStyleTarget&) = 0;
    // The number of custom properties of the element's computed style (inherited and not): updates style first
    // (Style::Extractor::updateStyleIfNeededForProperty for CSSPropertyCustom); 0 without a computed style.
    virtual unsigned computedCustomPropertyCount(Element&, const std::optional<Style::PseudoElementIdentifier>&) = 0;
    // The key of the index-th custom property, inherited ones first; the null String without a computed style.
    virtual String computedCustomPropertyKeyAt(Element&, const std::optional<Style::PseudoElementIdentifier>&, unsigned index) = 0;
    // Every custom property of the element's computed style as (map key, variable name), the non-inherited ones first, after the
    // style update; nullopt without a computed style.
    struct ComputedCustomPropertyEntry {
        String key;
        AtomString name;
    };
    virtual std::optional<Vector<ComputedCustomPropertyEntry>> computedCustomPropertyEntries(Element&) = 0;
};

// The style layer of a document without a style layer (what DOMLayerRegistry::style() answers while none is registered):
// defined in DOMLayerRegistry.cpp. Its renderer-independent operations (margins, `none` transforms, media types) answer as the
// integrated engine does for a document without a frame view; the plumbing check runs them in an engine that has the real layer.
DOMStyleLayer& nullDOMStyleLayer();

} // namespace WebCore
