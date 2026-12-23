/*
 * Copyright (C) 2021 Igalia S.L.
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

#if USE(ATSPI)
#include "AXNotifications.h"
#include "AXObjectCache.h"
#include "AXPlatformBridge.h"
#include "AccessibilityNodeObjectInlines.h"
#include "AccessibilityObject.h"
#include "AccessibilityObjectAtspi.h"
#include "AccessibilityRenderObject.h"
#include "DocumentPage.h"
#include "DocumentView.h"
#include "Element.h"
#include "HTMLSelectElement.h"
#include "Range.h"
#include "RenderView.h"
#include "TextIterator.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

// Shows the accessibility tree of a page's documents on the AT-SPI bus. A document without a page has no place there
// (the page holds the root object of its application), so its objects get no companion and it is told nothing.
class AXPlatformBridgeAtspi final : public AXPlatformBridge {
    RefPtr<AXPlatformWrapper> createWrapper(AXObjectCache&, AccessibilityObject&) final;
    void didUpdateParent(AXObjectCache&, AccessibilityObject&) final;
    void postNotification(AXObjectCache&, AccessibilityObject&, AXNotification) final;
    void focusChanged(AXObjectCache&, AccessibilityObject* oldFocus, AccessibilityObject* newFocus) final;
    void loadingEvent(AXObjectCache&, AccessibilityObject& webArea, AXLoadingEvent) final;
    void textSelectionChanged(AXObjectCache&, AccessibilityObject&, const VisibleSelection&) final;
    void textChanged(AXObjectCache&, AccessibilityObject&, AXTextEditType, const String&, const VisiblePosition&) final;
    void textReplaced(AXObjectCache&, AccessibilityObject&, const String& deletedText, const VisiblePosition& deletedAt, const String& insertedText, const VisiblePosition& insertedAt) final;
};

AXPlatformBridge& atspiAccessibilityBridge()
{
    static NeverDestroyed<AXPlatformBridgeAtspi> bridge;
    return bridge.get();
}

RefPtr<AXPlatformWrapper> AXPlatformBridgeAtspi::createWrapper(AXObjectCache& cache, AccessibilityObject& axObject)
{
    RefPtr document = cache.document();
    RefPtr page = document ? document->page() : nullptr;
    if (!page)
        return nullptr;
    return AccessibilityObjectAtspi::create(&axObject, page->accessibilityRootObject());
}

void AXPlatformBridgeAtspi::didUpdateParent(AXObjectCache& cache, AccessibilityObject& axObject)
{
    auto* wrapper = atspiWrapper(axObject);
    auto* axParent = axObject.parentObjectUnignored();
    if (!axParent) {
        if (axObject.isScrollArea() && cache.document() && axObject.scrollView() == cache.document()->view())
            wrapper->setParent(nullptr); // nullptr means root.
        return;
    }

    if (auto* axParentWrapper = atspiWrapper(axParent))
        wrapper->setParent(axParentWrapper);
}

void AXPlatformBridgeAtspi::postNotification(AXObjectCache&, AccessibilityObject& coreObject, AXNotification notification)
{
    auto* wrapper = atspiWrapper(coreObject);
    switch (notification) {
    case AXNotification::CheckedStateChanged:
        if (coreObject.isCheckboxOrRadio() || coreObject.isSwitch())
            wrapper->stateChanged("checked", coreObject.isChecked());
        break;
    case AXNotification::SelectedStateChanged:
        wrapper->stateChanged("selected", coreObject.isSelected());
        break;
    case AXNotification::MenuListItemSelected: {
        // Menu list popup items are handled by AXSelectedStateChanged.
        auto* parent = coreObject.parentObjectUnignored();
        if (parent && !parent->isMenuListPopup())
            wrapper->stateChanged("selected", coreObject.isSelected());
        break;
    }
    case AXNotification::SelectedCellsChanged:
    case AXNotification::SelectedChildrenChanged:
        wrapper->selectionChanged();
        break;
    case AXNotification::MenuListValueChanged: {
        const auto& children = coreObject.children();
        if (children.size() == 1) {
            if (auto* childWrapper = atspiWrapper(children[0]))
                childWrapper->selectionChanged();
        }
        break;
    }
    case AXNotification::ValueChanged:
        if (wrapper->interfaces().contains(AccessibilityObjectAtspi::Interface::Value))
            wrapper->valueChanged(coreObject.valueForRange());
        break;
    case AXNotification::InvalidStatusChanged:
        wrapper->stateChanged("invalid-entry", coreObject.invalidStatus() != "false"_s);
        break;
    case AXNotification::ElementBusyChanged:
        wrapper->stateChanged("busy", coreObject.isBusy());
        break;
    case AXNotification::CurrentStateChanged:
        wrapper->stateChanged("active", coreObject.currentState() != AccessibilityCurrentState::False);
        break;
    case AXNotification::RowExpanded:
        wrapper->stateChanged("expanded", true);
        break;
    case AXNotification::RowCollapsed:
        wrapper->stateChanged("expanded", false);
        break;
    case AXNotification::ExpandedChanged:
        wrapper->stateChanged("expanded", coreObject.isExpanded());
        break;
    case AXNotification::DisabledStateChanged: {
        bool enabledState = coreObject.isEnabled();
        wrapper->stateChanged("enabled", enabledState);
        wrapper->stateChanged("sensitive", enabledState);
        break;
    }
    case AXNotification::PressedStateChanged:
        wrapper->stateChanged("pressed", coreObject.isPressed());
        break;
    case AXNotification::ReadOnlyStatusChanged:
        wrapper->stateChanged("read-only", !coreObject.canSetValueAttribute());
        break;
    case AXNotification::RequiredStatusChanged:
        wrapper->stateChanged("required", coreObject.isRequired());
        break;
    case AXNotification::ActiveDescendantChanged:
        wrapper->activeDescendantChanged();
        break;
    case AXNotification::ChildrenChanged:
        coreObject.updateChildrenIfNecessary();
        break;
    default:
        break;
    }
}

void AXPlatformBridgeAtspi::textSelectionChanged(AXObjectCache&, AccessibilityObject& coreObject, const VisibleSelection& selection)
{
    atspiWrapper(coreObject)->selectionChanged(selection);
}

void AXPlatformBridgeAtspi::textChanged(AXObjectCache&, AccessibilityObject& coreObject, AXTextEditType editType, const String& text, const VisiblePosition& position)
{
    auto* wrapper = atspiWrapper(coreObject);
    switch (editType) {
    case AXTextEditType::Delete:
    case AXTextEditType::Cut:
        wrapper->textDeleted(text, position);
        break;
    case AXTextEditType::Insert:
    case AXTextEditType::Typing:
    case AXTextEditType::Dictation:
    case AXTextEditType::Paste:
        wrapper->textInserted(text, position);
        break;
    case AXTextEditType::AttributesChange:
        wrapper->textAttributesChanged();
        break;
    case AXTextEditType::Replace:
        // Should call textReplaced instead.
        ASSERT_NOT_REACHED();
        break;
    case AXTextEditType::Unknown:
        break;
    }
}

void AXPlatformBridgeAtspi::textReplaced(AXObjectCache&, AccessibilityObject& coreObject, const String& deletedText, const VisiblePosition& deletedAt, const String& insertedText, const VisiblePosition& insertedAt)
{
    auto* wrapper = atspiWrapper(coreObject);
    if (!deletedText.isEmpty())
        wrapper->textDeleted(deletedText, deletedAt);
    if (!insertedText.isEmpty())
        wrapper->textInserted(insertedText, insertedAt);
}

void AXPlatformBridgeAtspi::loadingEvent(AXObjectCache&, AccessibilityObject& webArea, AXLoadingEvent loadingEvent)
{
    auto* wrapper = atspiWrapper(webArea);
    switch (loadingEvent) {
    case AXLoadingEvent::Started:
        wrapper->stateChanged("busy", true);
        break;
    case AXLoadingEvent::Reloaded:
        wrapper->stateChanged("busy", true);
        wrapper->loadEvent("Reload");
        break;
    case AXLoadingEvent::Failed:
        wrapper->stateChanged("busy", false);
        wrapper->loadEvent("LoadStopped");
        break;
    case AXLoadingEvent::Finished:
        wrapper->stateChanged("busy", false);
        wrapper->loadEvent("LoadComplete");
        break;
    }
}

void AXPlatformBridgeAtspi::focusChanged(AXObjectCache&, AccessibilityObject* oldFocus, AccessibilityObject* newFocus)
{
    if (oldFocus) {
        if (auto* wrapper = atspiWrapper(oldFocus))
            wrapper->stateChanged("focused", false);
    }
    if (newFocus) {
        if (auto* wrapper = atspiWrapper(newFocus))
            wrapper->stateChanged("focused", true);
    }
}

} // namespace WebCore

#endif // USE(ATSPI)
