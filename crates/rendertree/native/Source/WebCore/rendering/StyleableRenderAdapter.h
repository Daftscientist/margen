/*
 * Copyright (C) 2021 Apple Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <WebCore/Styleable.h>
#include <optional>

namespace WebCore {

class RenderElement;

// G4 P9: the renderer half of Styleable. Styleable (cssstyle) is the stable element/pseudo-element identity; this
// adapter maps it to and from the live render tree, notifies animations of renderer changes and records
// view-transition capture on the renderer. Bodies moved unchanged from Styleable.cpp. It is render-tree knowledge, so
// it lives in rendering/ (it was in the style composer, which made animation, rendering and paint code depend upward).
class StyleableRenderAdapter {
public:
    // The styleable a renderer belongs to (originating element, or the host of a pseudo-element renderer).
    static std::optional<const Styleable> fromRenderer(const RenderElement&);
    // The renderer of the styleable's element or pseudo-element, if it has one.
    static RenderElement* renderer(const Styleable&);
    static bool mayHaveNonZeroOpacity(const Styleable&);
    // Tells the styleable's animations that its renderer is about to change.
    static void willChangeRenderer(const Styleable&);
    // Records the view-transition capture name on the element and tells the renderer.
    static void setCapturedInViewTransition(const Styleable&, AtomString);
};

} // namespace WebCore
