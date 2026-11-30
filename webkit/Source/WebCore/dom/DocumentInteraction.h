// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
#include <wtf/AbstractThreadSafeRefCountedAndCanMakeWeakPtr.h>
#include <wtf/CheckedPtr.h>
#include <wtf/Function.h>
#include <wtf/MonotonicTime.h>
#include <wtf/ReducedResolutionSeconds.h>
#include <wtf/Seconds.h>
#include <WebCore/ExceptionOr.h>
#include <WebCore/DoublePoint.h>
#include <WebCore/LayoutRect.h>
#include <WebCore/PointerID.h>

namespace WebCore {


class PlatformMouseEvent; class Event; class MouseEvent; class PointerEvent;
class Document; class FloatQuad; enum class BroadcastFocusedElement : bool; enum class FocusDirection : uint8_t; enum class PlatformEventModifier : uint8_t;
class Element; class KeyboardEvent; class Node; class RenderBox; class RenderElement; class RenderObject;
class TextEvent; class WheelEvent; struct FocusEventData; struct FocusOptions; struct ScrollRectToVisibleOptions;

class DocumentInteraction {
public:
    virtual ~DocumentInteraction() = default;
    virtual bool tabsToAllFormControls(const FocusEventData&) const = 0;
    virtual bool dispatchPointerEventIfNeeded(Element&, const MouseEvent&, const PlatformMouseEvent&, bool& didNotSwallowEvent) = 0;
    virtual Element* focusedFrameOwnerElement() const = 0;
#if ENABLE(CONTEXT_MENUS)
    virtual void handleContextMenuEvent(Event&) = 0;
#endif
    // focus (FocusController)
    virtual bool isPageActive() const = 0;                          // focusController().isActive()
    virtual bool isPageFocused() const = 0;                         // focusController().isFocused()
    virtual bool isFocusedDocument(const Document&) const = 0;      // focusedFrame() == this frame
    virtual bool setFocusedElement(Element*, const FocusOptions&, BroadcastFocusedElement) = 0;
    virtual bool advanceFocus(FocusDirection, KeyboardEvent*, bool initialFocus) = 0;
    virtual bool tabsToLinks(KeyboardEvent*) const = 0;
    virtual bool tabsToLinks(const FocusEventData&) const = 0;
    virtual bool tabsToAllFormControls(KeyboardEvent*) const = 0;
    // pointer, mouse and hover state (EventHandler)
    virtual void setCapturingMouseEventsElement(RefPtr<Element>&&) = 0;
    virtual DoublePoint lastKnownMousePosition() const = 0;
    virtual DoublePoint lastKnownMouseGlobalPosition() const = 0;
    virtual bool mousePressed() const = 0;
    virtual bool isHandlingWheelEvent() const = 0;
    virtual void scheduleHoverStateUpdate() = 0;
    virtual void scheduleCursorUpdate() = 0;
    virtual void dispatchFakeMouseMoveEventSoonInQuad(const FloatQuad&) = 0;
    virtual void nodeWillBeRemoved(Node&) = 0;                      // EventHandler + PointerCaptureController
    // autoscroll
    virtual RenderBox* autoscrollRenderer() const = 0;
    virtual bool autoscrollInProgress() const = 0;
    virtual void updateAutoscrollRenderer() = 0;
    virtual void stopAutoscrollTimer(bool rendererIsBeingDestroyed) = 0;
    virtual void startPanScrolling(RenderElement&) = 0;
    virtual void setMouseDownMayStartAutoscroll() = 0;
    virtual void resizeLayerDestroyed() = 0;
    // default event actions (Node/Element::defaultEventHandler)
    virtual void defaultKeyboardEventHandler(KeyboardEvent&) = 0;
    virtual void defaultTextInputEventHandler(TextEvent&) = 0;
    virtual void defaultWheelEventHandler(Node*, WheelEvent&) = 0;
    virtual bool accessibilityPreventsEventPropagation(KeyboardEvent&) = 0;
    virtual bool needsKeyboardEventDisambiguationQuirks() const = 0;
    virtual OptionSet<PlatformEventModifier> accessKeyModifiers() const = 0; // EventHandler::accessKeyModifiers (static today)
    // pointer capture (PointerCaptureController)
    virtual ExceptionOr<void> setPointerCapture(Element&, PointerID) = 0;
    virtual ExceptionOr<void> releasePointerCapture(Element&, PointerID) = 0;
    virtual bool hasPointerCapture(Element&, PointerID) = 0;
    virtual void elementWasRemoved(Element&) = 0;
    // scrolling an element into view (static LocalFrameView::scrollRectToVisible today)
    virtual bool scrollRectToVisible(const LayoutRect& absoluteRect, const RenderObject&, bool insideFixed, const ScrollRectToVisibleOptions&) = 0;
};

} // namespace WebCore
