// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>
#include <wtf/Forward.h>

namespace WebCore {

class Document;
class DocumentExtension;
class Element;
class QualifiedName;
class TreeScope;
class TreeScopeExtension;

// G3 D11: element creation for a namespace that lives above dom (SVG; MathML is disabled). Registered per
// namespace URI (DOMLayerRegistry::registerNamespaceProvider); Document::createElement/createElementNS look it
// up. Signatures are SVGElementFactory's createElement/createKnownElement for a QualifiedName.
class ElementNamespaceProvider {
public:
    virtual Ref<Element> createElement(const QualifiedName&, Document&, bool createdByParser) = 0;
    virtual RefPtr<Element> createKnownElement(const QualifiedName&, Document&, bool createdByParser) = 0;

    // SVGDocumentExtensions as the SVG DocumentExtension; the SVG resources map as the tree-scope extension.
    virtual std::unique_ptr<DocumentExtension> createDocumentExtension(Document&) = 0;
    virtual std::unique_ptr<TreeScopeExtension> createTreeScopeExtension(TreeScope&) = 0;

protected:
    ~ElementNamespaceProvider() = default;
};

} // namespace WebCore
