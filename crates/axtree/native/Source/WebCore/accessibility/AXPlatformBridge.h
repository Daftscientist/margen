// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// How a platform's accessibility API plugs in to the tree. The tree itself knows no platform: a host that wants to show
// it to assistive technology (AT-SPI on Linux, for example) installs one bridge for the process. The bridge gives every
// object a companion of its own (an AXPlatformWrapper, which stands for the object on the platform's side) and is told
// what changed. Without a bridge the tree is built, read and kept up to date in the same way, and nobody is told.

#include <WebCore/PlatformExportMacros.h>
#include <wtf/Forward.h>
#include <wtf/RefCounted.h>

namespace WebCore {

class AXObjectCache;
class AccessibilityObject;
class VisiblePosition;
class VisibleSelection;

enum class AXLoadingEvent : uint8_t;
enum class AXNotification : uint8_t;
enum class AXTextEditType : uint8_t;

// The platform's companion of one accessibility object. The object holds it; the platform may hold it for longer, so it is
// told when its object goes away.
class AXPlatformWrapper : public RefCounted<AXPlatformWrapper> {
public:
    virtual ~AXPlatformWrapper() = default;

    virtual void elementDestroyed() = 0;
    virtual void cacheDestroyed() = 0;
};

class AXPlatformBridge {
public:
    virtual ~AXPlatformBridge() = default;

    // The companion of a new object, or null if the platform does not show the object's document.
    virtual RefPtr<AXPlatformWrapper> createWrapper(AXObjectCache&, AccessibilityObject&) = 0;
    // The object, new since the last cache update, has its place in the tree now.
    virtual void didUpdateParent(AXObjectCache&, AccessibilityObject&) = 0;

    virtual void postNotification(AXObjectCache&, AccessibilityObject&, AXNotification) = 0;
    virtual void focusChanged(AXObjectCache&, AccessibilityObject* oldFocus, AccessibilityObject* newFocus) = 0;
    virtual void loadingEvent(AXObjectCache&, AccessibilityObject& webArea, AXLoadingEvent) = 0;

    virtual void textSelectionChanged(AXObjectCache&, AccessibilityObject&, const VisibleSelection&) = 0;
    virtual void textChanged(AXObjectCache&, AccessibilityObject&, AXTextEditType, const String&, const VisiblePosition&) = 0;
    virtual void textReplaced(AXObjectCache&, AccessibilityObject&, const String& deletedText, const VisiblePosition& deletedAt, const String& insertedText, const VisiblePosition& insertedAt) = 0;
};

// The bridge lives as long as the process. Install it before the first tree is built: objects that exist already get no
// companion. Installing the same bridge again does nothing.
WEBCORE_EXPORT void installAXPlatformBridge(AXPlatformBridge&);
AXPlatformBridge* axPlatformBridge(); // Null when no host has installed one.

} // namespace WebCore
