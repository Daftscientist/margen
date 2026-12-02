// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>

namespace WebCore {

class Document;
class DocumentExtension;
class DocumentLayoutQueries;
class Element;
class FormControlTheme;
class Text;

// G3 D1: the render layer as the DOM sees it (IR implements it in rendering/RenderDOMServices.cpp).
class DOMRenderLayer {
public:
    virtual ~DOMRenderLayer() = default;

    // D2/C6: the render extension of a document (owns RenderView, the pending render tree update).
    virtual std::unique_ptr<DocumentExtension> createDocumentExtension(Document&) = 0;

    // D9 and D10.
    virtual DocumentLayoutQueries& layoutQueries(Document&) = 0;
    virtual FormControlTheme& formControlTheme() = 0;

    // RenderTreeUpdater's static teardown entry points that ContainerNode, Element, ShadowRoot and slot
    // assignment call today.
    virtual void tearDownRenderers(Element&) = 0;
    virtual void tearDownRenderersForShadowRootInsertion(Element&) = 0;
    virtual void tearDownRenderersAfterSlotChange(Element& host) = 0;
    virtual void tearDownRenderer(Text&) = 0;
};

} // namespace WebCore
