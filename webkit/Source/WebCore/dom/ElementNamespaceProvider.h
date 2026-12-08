// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>
#include <optional>
#include <WebCore/SharedStringHash.h>
#include <wtf/Forward.h>

namespace WebCore {

class Document;
class DocumentExtension;
class Element;
class QualifiedName;
class Settings;
class ScriptElement;
class XMLDocument;
class TreeScope;
class Settings;
class XMLDocument;
class TreeScopeExtension;

// G3 D11: element creation for a namespace that lives above dom (SVG; MathML is disabled). Registered per
// namespace URI (DOMLayerRegistry::registerNamespaceProvider); Document::createElement/createElementNS look it
// up. Signatures are SVGElementFactory's createElement/createKnownElement for a QualifiedName.
class ElementNamespaceProvider {
public:
    virtual Ref<XMLDocument> createNamespaceDocument(const Settings&, const URL&) = 0;
    virtual Ref<Element> createElement(const QualifiedName&, Document&, bool createdByParser) = 0;
    virtual RefPtr<Element> createKnownElement(const QualifiedName&, Document&, bool createdByParser) = 0;

    // D2: namespace-specific link and script behavior (createNamespaceDocument above is shared with D1).
    virtual std::optional<SharedStringHash> visitedLinkHashFor(const Element&) = 0;
    virtual ScriptElement* scriptElementFor(Element&) = 0;

    // SVGDocumentExtensions as the SVG DocumentExtension; the SVG resources map as the tree-scope extension.
    virtual std::unique_ptr<DocumentExtension> createDocumentExtension(Document&) = 0;
    virtual std::unique_ptr<TreeScopeExtension> createTreeScopeExtension(TreeScope&) = 0;

    // P0b (N1): the SVG clause of Element::childShouldCreateRenderer. `child` is an element of this namespace whose
    // parent is not: only a valid <svg> root gets a renderer there (SVGSVGElement && isValid()).
    virtual bool childShouldCreateRendererUnderForeignParent(const Element& child) = 0;
    // P0b (N2): ContainerNode's mutation hooks (rebuildSVGExtensionsElementsIfNecessary): the elements that wait for a <use>
    // target are rebuilt through the document's extension of this namespace (SVGDocumentExtensions::rebuildElements). The
    // caller keeps the guards (the document has such an extension, the shadow host is not a <use>); a document without one
    // does nothing.
    virtual void rebuildElements(Document&) = 0;
    // P0b (D3): SelectorQuery's canOptimizeSingleAttributeExactMatch must not optimise an attribute that the namespace
    // synchronises lazily (SVGElement::animatableAttributeForName). The qualified name the namespace gives that local name,
    // or a null name; a document without such a namespace has none.
    virtual QualifiedName animatableAttributeForName(const AtomString& localName) = 0;

protected:
    ~ElementNamespaceProvider() = default;
};

} // namespace WebCore
