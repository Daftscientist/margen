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

#include "config.h"
#include "Styleable.h"

#include "DOMAnimationLayer.h"
#include "DOMLayerRegistry.h"
#include "Element.h"
#include "StyleableInlines.h"

namespace WebCore {

// The animation runtime is reached through the DOM animation layer (G3 D12), not read here: Styleable is the
// stable element/pseudo-element identity (G4 D8), and the renderer mapping and animation operations live in
// stylecompose (StyleableRenderAdapter, StyleAnimationCoordinator).

void Styleable::queryContainerDidChange() const
{
    DOMLayerRegistry::animation().queryContainerDidChange(element, pseudoElementIdentifier);
}

bool Styleable::viewportSizeDidChange() const
{
    return DOMLayerRegistry::animation().viewportSizeDidChange(element, pseudoElementIdentifier);
}

bool Styleable::capturedInViewTransition() const
{
    return !element.viewTransitionCapturedName(pseudoElementIdentifier).isNull();
}

WTF::TextStream& operator<<(WTF::TextStream& ts, const Styleable& styleable)
{
    ts << protect(styleable.element) << ", "_s << styleable.pseudoElementIdentifier;
    return ts;
}

WTF::TextStream& operator<<(WTF::TextStream& ts, const WeakStyleable& styleable)
{
    ts << styleable.element() << ", "_s << styleable.pseudoElementIdentifier();
    return ts;
}

} // namespace WebCore
