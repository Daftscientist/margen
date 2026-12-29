/*
 * Copyright (C) 2016-2021 Apple Inc. All rights reserved.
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

namespace WebCore {

class ContainerNode;
class Element;
class RenderElement;
class RenderTreeBuilder;
class Text;
struct Styleable;

// Destroys the renderers of an element subtree or of a text node: the render tree side of removing nodes, inserting a
// shadow root, changing slot assignments and of style changes that need new renderers. The DOM reaches the entry points
// without a builder through its render layer (RenderDOMServices); the style composer's render tree updater uses the
// builder variants while it applies a style update. Before the renderers go, the style-originated animations of each
// torn-down element are cancelled (or, for a renderer update, told that the renderer changes).
class RenderTreeTeardown {
public:
    // Style-originated animations and transitions (from the animation and transition properties) are created by the
    // style composer, so the composer cancels them when their renderers go: it installs its canceller here when it
    // registers (StyleCompose::registerUpdateDriver()). Without a composer there are none, and nothing is cancelled.
    using StyleOriginatedAnimationCanceller = void (*)(const Styleable&);
    static void setStyleOriginatedAnimationCanceller(StyleOriginatedAnimationCanceller);

    static void tearDownRenderers(Element&);
    static void tearDownRenderersForShadowRootInsertion(Element&);
    static void tearDownRenderersAfterSlotChange(Element& host);
    static void tearDownRenderer(Text&);

    // FIXME: Use OptionSet.
    enum class TeardownType { Full, FullAfterShadowRootInsertion, RendererUpdate, RendererUpdateCancelingAnimations };
    static void tearDownRenderers(Element&, TeardownType, RenderTreeBuilder&);
    enum class NeedsRepaintAndLayout : bool { No, Yes };
    static void tearDownTextRenderer(Text&, const ContainerNode* root, RenderTreeBuilder&, NeedsRepaintAndLayout = NeedsRepaintAndLayout::Yes);

    // Tears down the ::before or ::after pseudo-element of the element and drops it.
    static void removeBeforePseudoElement(Element&, RenderTreeBuilder&);
    static void removeAfterPseudoElement(Element&, RenderTreeBuilder&);

    // Cancels the style-originated animations of the renderer and of its descendants, then destroys it.
    static void destroyAndCancelAnimationsForSubtree(RenderElement&, RenderTreeBuilder&);

private:
    static void tearDownRenderers(Element&, TeardownType);
    static void tearDownDescendantRenderers(Element&, TeardownType, RenderTreeBuilder&);
    enum class TeardownScope { IncludingRoot, DescendantsOnly };
    template<TeardownScope> static void tearDownRenderersInternal(Element&, TeardownType, RenderTreeBuilder&);
    // White space after ::before needs another look when only ::before goes, and none when the whole element does.
    enum class WhiteSpaceAfterIt : bool { Stays, IsTornDown };
    static void tearDownBeforePseudoElement(Element&, RenderTreeBuilder&, WhiteSpaceAfterIt);
    static void tearDownLeftoverChildrenOfComposedTree(Element&, RenderTreeBuilder&);
    static void tearDownLeftoverPaginationRenderersIfNeeded(Element&, RenderTreeBuilder&);
};

} // namespace WebCore
