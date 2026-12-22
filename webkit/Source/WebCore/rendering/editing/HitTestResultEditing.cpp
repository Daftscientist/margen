// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// The questions about a hit test result, and about a point in a renderer, whose answers need the editing model (selections,
// visible positions, text iteration). The render tree itself does not ask them.

#include "config.h"
#include "HitTestResult.h"

#include "Document.h"
#include "Editing.h"
#include "ElementInlines.h"
#include "FrameSelection.h"
#include "FrameViewHost.h"
#include "LocalFrameViewBase.h"
#include "NodeInlines.h"
#include "RenderObject.h"
#include "SimpleRange.h"
#include "TextIterator.h"
#include "VisiblePosition.h"
#include "VisibleUnits.h"

namespace WebCore {

String HitTestResult::selectedText() const
{
    if (!m_innerNonSharedNode)
        return emptyString();

    RefPtr host = m_innerNonSharedNode->document().boundHost();
    if (!host)
        return emptyString();

    auto range = protect(host->document())->editing().selection().toNormalizedRange();
    if (!range)
        return emptyString();

    // Look for a character that's not just a separator.
    for (TextIterator it(*range); !it.atEnd(); it.advance()) {
        int length = it.text().length();
        for (int i = 0; i < length; ++i) {
            if (!(U_GET_GC_MASK(it.text()[i]) & U_GC_Z_MASK)) {
                Ref currentDocument = *host->document();
                return currentDocument->displayStringModifiedByEncoding(currentDocument->editing().selectedText());
            }
        }
    }
    return emptyString();
}

bool HitTestResult::isOverTextInsideFormControlElement() const
{
    RefPtr element = dynamicDowncast<Element>(innerNode());
    if (!element || !element->isTextField())
        return false;

    RefPtr host = element->document().boundHost();
    if (!host)
        return false;

    RefPtr view = element->document().frameView();
    if (!view)
        return false;

    auto framePoint = roundedPointInInnerNodeFrame();
    if (!view->host().rangeForPoint(framePoint))
        return false;

    VisiblePosition position;
    view->host().visiblePositionForPoint(framePoint, position);
    if (position.isNull())
        return false;

    auto wordRange = enclosingTextUnitOfGranularity(position, TextGranularity::WordGranularity, SelectionDirection::Forward);
    return wordRange && hasAnyPlainText(*wordRange);
}

VisiblePosition RenderObject::visiblePositionForPoint(const LayoutPoint& point, HitTestSource source, AllowUserSelectNone allowUserSelectNone)
{
    auto positionWithAffinity = positionForPoint(point, source, nullptr);
    return VisiblePosition(positionWithAffinity.position(), positionWithAffinity.affinity(), allowUserSelectNone);
}

} // namespace WebCore
