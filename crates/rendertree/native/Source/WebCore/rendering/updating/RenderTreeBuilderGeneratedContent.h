/*
 * Copyright (C) 2017-2026 Apple Inc. All rights reserved.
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

#include "RenderStyleConstants.h"

namespace WebCore {

class RenderElement;
class RenderTreeBuilder;
class RenderView;

namespace Style {
class ComputedStyle;
}

// The renderers of generated content (the `content` property of ::before, ::after and ::marker, and of the pseudo-elements
// of form controls): text fragments, images, counters and quotes. Used by the style composer when it updates a
// pseudo-element and by the tree builder for list markers and form controls.
class RenderTreeBuilderGeneratedContent {
public:
    // Creates and attaches to pseudoRenderer one renderer per item of style's `content` value.
    static void createContentRenderers(RenderTreeBuilder&, RenderElement& pseudoRenderer, const Style::ComputedStyle&, PseudoElementType);
    // Gives the existing image and quote content renderers of pseudoRenderer a style inheriting from the new pseudo style.
    static void updateStyleForContentRenderers(RenderElement& pseudoRenderer, const Style::ComputedStyle&);
    // Gives every quote its text again if a quote came, went or changed. The text depends on the quotes before it.
    static void updateQuotes(RenderView&, RenderTreeBuilder&);
};

} // namespace WebCore
