// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"

#include "HTMLTextFormControlElement.h"

#include "NodeInlines.h"
#include "Position.h"
#include "TextControlInnerElements.h"
#include "VisiblePosition.h"

namespace WebCore {

// G3 ED (decision O3 (b)): the two members of HTMLTextFormControlElement that convert between a text control's character
// index and a VisiblePosition. Their callers (accessibility, the editing commands) are above render, so the bodies moved
// out of html/HTMLTextFormControlElement.cpp unchanged; positionForIndex() stays there, declared in the header.

int HTMLTextFormControlElement::indexForVisiblePosition(const VisiblePosition& position) const
{
    auto innerText = innerTextElement();
    if (!innerText || !innerText->contains(position.deepEquivalent().anchorNode()))
        return 0;
    unsigned index = indexForPosition(position.deepEquivalent());
    ASSERT(VisiblePosition(WebCore::positionForIndex(innerTextElement().get(), index)) == position);
    return index;
}

VisiblePosition HTMLTextFormControlElement::visiblePositionForIndex(int index) const
{
    ASSERT(innerTextElement());
    VisiblePosition position = WebCore::positionForIndex(innerTextElement().get(), index);
    ASSERT(indexForVisiblePosition(position) == index);
    return position;
}

} // namespace WebCore
