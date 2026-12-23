// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"

#include "TextControlEditing.h"

#include "HTMLTextFormControlElement.h"

#include "NodeInlines.h"
#include "Position.h"
#include "TextControlInnerElements.h"
#include "VisiblePosition.h"

namespace WebCore {

// G3 ED (decision O3 (b)): the two functions (members of HTMLTextFormControlElement until G3 Z36) that convert between a text control's character
// index and a VisiblePosition. Their callers (accessibility, the editing commands) are above render, so the bodies moved
// out of html/HTMLTextFormControlElement.cpp unchanged; positionForIndex() stays there, declared in the header.

int textControlIndexForVisiblePosition(const HTMLTextFormControlElement& element, const VisiblePosition& position)
{
    auto innerText = element.innerTextElement();
    if (!innerText || !innerText->contains(position.deepEquivalent().anchorNode()))
        return 0;
    unsigned index = element.indexForPosition(position.deepEquivalent());
    ASSERT(VisiblePosition(WebCore::positionForIndex(element.innerTextElement().get(), index)) == position);
    return index;
}

VisiblePosition textControlVisiblePositionForIndex(const HTMLTextFormControlElement& element, int index)
{
    ASSERT(element.innerTextElement());
    VisiblePosition position = WebCore::positionForIndex(element.innerTextElement().get(), index);
    ASSERT(textControlIndexForVisiblePosition(element, position) == index);
    return position;
}

} // namespace WebCore
