// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>
#include <wtf/Forward.h>

namespace WebCore {

class ComputedStyleFacts;
class Document;
class DocumentExtension;
class DocumentStyleSheets;
class DocumentUpdateDriver;
class FontSelector;
class ShadowRoot;
class StyleInvalidationClient;
class TreeScopeStyleSheets;

namespace Style {
class ComputedStyle;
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

    // D6: style invalidation behind the dom RAII scopes.
    virtual StyleInvalidationClient& invalidation() = 0;

    // D5: computed-style facts and ComputedStyleHandle's deleter.
    virtual const ComputedStyleFacts& facts() const = 0;
    virtual void destroyComputedStyle(Style::ComputedStyle*) = 0;

    // C15: today Document creates CSSFontSelector::create(document).
    virtual RefPtr<FontSelector> createFontSelector(Document&) = 0;

    // D8: implemented by the compose component through the layer registrations (O5).
    virtual DocumentUpdateDriver& updateDriver(Document&) = 0;
};

} // namespace WebCore
