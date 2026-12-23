/*
 * Copyright (C) 2021 Igalia S.L.
 * Copyright (C) 2026 Margen contributors
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "config.h"
#include "AXPlatformBridge.h"

#include "AXNotifications.h"
#include "AXObjectCache.h"
#include "AccessibilityNodeObjectInlines.h"
#include "AccessibilityRenderObject.h"
#include "RenderView.h"
#include "VisiblePosition.h"

namespace WebCore {

static AXPlatformBridge* s_bridge;

void installAXPlatformBridge(AXPlatformBridge& bridge)
{
    RELEASE_ASSERT(!s_bridge || s_bridge == &bridge);
    s_bridge = &bridge;
}

AXPlatformBridge* axPlatformBridge()
{
    return s_bridge;
}

// The cache's half: each notification goes to the bridge, if there is one, and only for objects it gave a wrapper.

void AXObjectCache::attachWrapper(AccessibilityObject& object)
{
    RefPtr wrapper = s_bridge ? s_bridge->createWrapper(*this, object) : nullptr;
    object.attachWrapper(wrapper.get());
    if (!wrapper)
        return;

    m_deferredParentChangedList.add(&object);
    m_performCacheUpdateTimer.startOneShot(0_s);
}

void AXObjectCache::platformPerformDeferredCacheUpdate()
{
    for (const auto& object : m_deferredParentChangedList) {
        if (s_bridge && object->wrapper())
            s_bridge->didUpdateParent(*this, *object);
    }
    m_deferredParentChangedList.clear();
}

void AXObjectCache::postPlatformNotification(AccessibilityObject& object, AXNotification notification)
{
    if (s_bridge && object.wrapper())
        s_bridge->postNotification(*this, object, notification);
}

void AXObjectCache::platformHandleFocusedUIElementChanged(AccessibilityObject* oldFocus, AccessibilityObject* newFocus)
{
    if (s_bridge)
        s_bridge->focusChanged(*this, oldFocus, newFocus);
}

void AXObjectCache::frameLoadingEventPlatformNotification(RenderView* renderView, AXLoadingEvent loadingEvent)
{
    if (!renderView)
        return;

    RefPtr object = getOrCreate(*renderView);
    if (!object || object->role() != AccessibilityRole::WebArea)
        return;

    if (s_bridge && object->wrapper())
        s_bridge->loadingEvent(*this, *object, loadingEvent);
}

void AXObjectCache::postTextSelectionChangePlatformNotification(AccessibilityObject* object, const AXTextStateChangeIntent&, const VisibleSelection& selection)
{
    if (!object)
        object = rootWebArea();
    if (s_bridge && object && object->wrapper())
        s_bridge->textSelectionChanged(*this, *object, selection);
}

void AXObjectCache::postTextStateChangePlatformNotification(AccessibilityObject* object, AXTextEditType editType, const String& text, const VisiblePosition& position)
{
    if (!text.isEmpty() && s_bridge && object->wrapper())
        s_bridge->textChanged(*this, *object, editType, text, position);
}

void AXObjectCache::postTextReplacementPlatformNotificationForTextControl(AccessibilityObject* object, const String& deletedText, const String& insertedText)
{
    if (!object)
        object = rootWebArea();
    if (!object || (deletedText.isEmpty() && insertedText.isEmpty()))
        return;

    if (s_bridge && object->wrapper()) {
        auto deletedAt = deletedText.isEmpty() ? VisiblePosition() : object->visiblePositionForIndex(0);
        auto insertedAt = insertedText.isEmpty() ? VisiblePosition() : object->visiblePositionForIndex(insertedText.length());
        s_bridge->textReplaced(*this, *object, deletedText, deletedAt, insertedText, insertedAt);
    }
}

void AXObjectCache::postTextReplacementPlatformNotification(AccessibilityObject* object, AXTextEditType, const String& deletedText, AXTextEditType, const String& insertedText, const VisiblePosition& position)
{
    if (!object)
        object = rootWebArea();
    if (!object || (deletedText.isEmpty() && insertedText.isEmpty()))
        return;

    if (s_bridge && object->wrapper())
        s_bridge->textReplaced(*this, *object, deletedText, position, insertedText, position);
}

void AXObjectCache::handleScrolledToAnchor(const Node&)
{
}

void AccessibilityObject::detachPlatformWrapper(AccessibilityDetachmentType detachmentType)
{
    RefPtr wrapper = this->wrapper();
    if (!wrapper)
        return;
    switch (detachmentType) {
    case AccessibilityDetachmentType::CacheDestroyed:
        wrapper->cacheDestroyed();
        break;
    case AccessibilityDetachmentType::ElementDestroyed:
        wrapper->elementDestroyed();
        break;
    case AccessibilityDetachmentType::ElementChanged:
        RELEASE_ASSERT_NOT_REACHED();
        break;
    }
}

} // namespace WebCore
