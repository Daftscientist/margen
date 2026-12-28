/*
 * Copyright (C) 2026 Apple Inc. All rights reserved.
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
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

#include "CSSPropertyNames.h"
#include "PseudoElementIdentifier.h"
#include <wtf/Forward.h>
#include <wtf/RefPtr.h>

namespace WebCore {

class Element;

namespace Style {

class ComputedStyle;

struct ResolvedComputedPseudoElement {
    RefPtr<Element> element;
    std::optional<PseudoElementIdentifier> identifier;
};

ResolvedComputedPseudoElement resolveComputedPseudoElement(Element&, const WTF::String& pseudoElement);

bool pseudoElementRendererIsNeeded(const Style::ComputedStyle&);
// Whether an element with this style can have ::first-line and ::first-letter styles (a block container).
bool supportsFirstLineAndLetterPseudoElement(const Style::ComputedStyle&);

// Whether a declaration of the property has an effect on ::first-line and ::first-letter, which take only some
// properties. True for every other pseudo-element: those with a list of their own have it as a PropertyAllowlist.
bool propertyAppliesToPseudoElement(PseudoElementType, CSSPropertyID);

// Highlight pseudo-elements (::selection, ::highlight() and others) take their own properties from the same
// pseudo-element of the parent in the flat tree, and every other property from the element that they belong to
// (css-pseudo-4, "Highlight Inheritance").

// The style that the highlight pseudo-element of an element inherits from. The parent's highlight style is null for the
// root. The result has the identifier of the pseudo-element, which is how the resolver tells it from an element's style.
// Not covered: fill and stroke, and a parent's `color` that names currentcolor, which is inherited as resolved there.
std::unique_ptr<ComputedStyle> parentStyleForHighlight(const ComputedStyle& elementStyle, const ComputedStyle* parentHighlightStyle, const PseudoElementIdentifier&);
// Copies the highlight properties that inheritFrom() leaves out because elements do not inherit them.
void inheritNonInheritedHighlightProperties(ComputedStyle&, const ComputedStyle& parentStyle);

} // namespace Style
} // namespace WebCore
