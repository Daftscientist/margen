/*
 * Copyright (C) 2016-2026 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include "RenderTreeBuilder.h"
#include "RenderTreePosition.h"
#include "RenderTreeTeardown.h"
#include "StyleChange.h"
#include "StyleTreeResolver.h"
#include "StyleUpdate.h"
#include <wtf/Vector.h>

namespace WebCore {

class ContainerNode;
class Document;
class Element;
class Node;
class Text;

namespace Style {
class ComputedStyle;
class StyleInvalidationClient;
}

class RenderTreeUpdater {
public:
    class GeneratedContent;

    // client: the action client the application's renderer-side effects go through (the resolution session's, or the
    // document's services when the update is applied outside a resolution).
    RenderTreeUpdater(Document&, Style::PostResolutionCallbackDisabler&, Style::StyleInvalidationClient&);
    ~RenderTreeUpdater();

    void commit(std::unique_ptr<Style::Update>);

    // Renderer teardown is render-tree work (rendering/updating/RenderTreeTeardown); these names stay for the composer's callers.
    static void tearDownRenderers(Element& root) { RenderTreeTeardown::tearDownRenderers(root); }
    static void tearDownRenderersForShadowRootInsertion(Element& host) { RenderTreeTeardown::tearDownRenderersForShadowRootInsertion(host); }
    static void tearDownRenderersAfterSlotChange(Element& host) { RenderTreeTeardown::tearDownRenderersAfterSlotChange(host); }
    static void tearDownRenderer(Text& text) { RenderTreeTeardown::tearDownRenderer(text); }

private:
    class ViewTransition;

    void updateRenderTree(ContainerNode& root);
    void updateTextRenderer(Text&, const Style::TextUpdate*, const ContainerNode* root = nullptr);
    void createTextRenderer(Text&, const Style::TextUpdate*);
    void updateElementRenderer(Element&, const Style::ElementUpdate&);
    void updateSVGRenderer(Element&);
    void updateRendererStyle(RenderElement&, Style::ComputedStyle&&, Style::DifferenceResult);
    void updateRenderViewStyle();
    void createRenderer(Element&, Style::ComputedStyle&&);
    void updateBeforeDescendants(Element&, const Style::ElementUpdate*);
    void updateAfterDescendants(Element&, const Style::ElementUpdate*);
    bool textRendererIsNeeded(const Text& textNode);
    void NODELETE storePreviousRenderer(Node&);

    void destroyAndCancelAnimationsForSubtree(RenderElement&);

    struct Parent {
        Element* element { nullptr };
        const Style::ElementUpdate* update { nullptr };
        std::optional<RenderTreePosition> renderTreePosition;

        RenderObject* previousChildRenderer { nullptr };
        bool didCreateOrDestroyChildRenderer { false };
        bool hasPrecedingInFlowChild { false };

        Parent(ContainerNode& root);
        Parent(Element&, const Style::ElementUpdate*);
    };
    Parent& parent() LIFETIME_BOUND { return m_parentStack.last(); }
    Parent& NODELETE renderingParent();
    RenderTreePosition& NODELETE renderTreePosition();

    GeneratedContent& generatedContent() LIFETIME_BOUND { return m_generatedContent; }
    ViewTransition& viewTransition() LIFETIME_BOUND { return m_viewTransition; }

    void pushParent(Element&, const Style::ElementUpdate*);
    void popParent();
    void popParentsToDepth(unsigned depth);

    using TeardownType = RenderTreeTeardown::TeardownType;
    static void tearDownRenderers(Element& root, TeardownType teardownType, RenderTreeBuilder& builder) { RenderTreeTeardown::tearDownRenderers(root, teardownType, builder); }
    static void tearDownTextRenderer(Text& text, const ContainerNode* root, RenderTreeBuilder& builder) { RenderTreeTeardown::tearDownTextRenderer(text, root, builder); }

    void updateRebuildRoots();

    RenderView& NODELETE renderView();

    const Ref<Document> m_document;
    Style::StyleInvalidationClient& m_client;
    std::unique_ptr<Style::Update> m_styleUpdate;

    Vector<Parent> m_parentStack;

    const UniqueRef<GeneratedContent> m_generatedContent;
    const UniqueRef<ViewTransition> m_viewTransition;

    RenderTreeBuilder m_builder;
};

} // namespace WebCore
