// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "MediaQuery.h"
#include "TransformationMatrix.h"
#include <memory>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/Vector.h>
#include <wtf/text/AtomString.h>

namespace WebCore {

class ConstantPropertyStorage;
class ComputedStyleFacts;
class DOMSVGStyleLayer;
class Document;
class MediaQueryMatcher;
class DocumentExtension;
class DocumentStyleSheets;
class DocumentUpdateDriver;
class Element;
class FontSelector;
class Node;
class ShadowRoot;
class StyleInvalidationClient;
class TreeScopeStyleSheets;

enum class ResolveComputedStyleMode : uint8_t; // dom/Element.h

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
    virtual bool hasWebFontFaces(const Document&) const = 0;
    virtual void clearFonts(Document&) = 0;

    virtual const Style::ComputedStyle& initialStyle(const Document&) = 0;
    virtual void invalidateCachedInitialStyle(Document&) = 0;
    virtual void evaluateMediaQueries(Document&) = 0;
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
};

} // namespace WebCore
