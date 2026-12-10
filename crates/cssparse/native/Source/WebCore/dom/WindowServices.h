// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/DoublePoint.h>
#include <WebCore/DoubleSize.h>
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

namespace WebCore {

class DocumentHost;
class Document; class Event; class FloatSize; struct ScrollToOptions;
enum class ScrollClamping : bool;
enum class ScrollSnapPointSelectionMethod : uint8_t;
class DOMWindow; class LocalDOMWindow;

// An event's view may be a local or remote window. Retain it through this
// interface while keeping the legacy DOMWindow projection opaque to DOM code.
class EventView : public WTF::AbstractRefCounted {
public:
    virtual ~EventView() = default;
    virtual DOMWindow* domWindow() = 0;
    virtual Document* eventDocument() const = 0;
    // P0b (N2): MouseRelatedEvent's conversions through the event window's frame view (which dom cannot name; it replaces
    // eventFrameView()). Only the first is valid without a frame view; the others are called after it answered true.
    virtual bool hasEventFrameView() const = 0;
    virtual DoublePoint windowToDocumentPoint(const DoublePoint& windowLocation) const = 0;   // host().absoluteToDocumentPoint(windowToContents(p))
    virtual DoublePoint documentToClientPoint(const DoublePoint& pagePoint) const = 0;        // host().documentToClientPoint(p)
    virtual DoubleSize documentToClientOffset() const = 0;
    virtual float documentToAbsoluteScaleFactor() const = 0;                                  // host().documentToAbsoluteScaleFactor()
    virtual DoublePoint contentsToRootView(const DoublePoint& contentsPoint) const = 0;
};

class CloseWatcherManager; class CustomElementRegistry; class DOMSelection; class EventTarget; class Performance; class VisualViewport;
class WindowServices : public WTF::AbstractRefCounted {
public:
    virtual ~WindowServices() = default;
    virtual EventView& eventView() = 0;
    // Match LocalDOMWindowProperty::window()->document()/frame() directly,
    // including cached windows and the frame/page detach interval.
    virtual Document* documentForWindowProperty() const = 0;
    virtual DocumentHost* hostForWindowProperty() const = 0;
    virtual LocalDOMWindow* localDOMWindow() = 0; // Opaque compatibility projection.
    virtual EventTarget& eventTarget() = 0;                         // the window as an event target (dispatch, listeners)
    virtual void dispatchLoadEvent() = 0;
    virtual void dispatchEvent(Event&, EventTarget* target) = 0; // Document::dispatchWindowEvent
    virtual void frameDestroyed() = 0;
    virtual void resetUnlessSuspendedForDocumentSuspension() = 0;
    virtual void didSecureTransitionTo(Document&) = 0;
    virtual ReducedResolutionSeconds nowTimestamp() const = 0;
    virtual ReducedResolutionSeconds frozenNowTimestamp() const = 0;
    virtual Performance& performance() const = 0;
    virtual double eventTimestamp(MonotonicTime) const = 0;
    virtual void scrollTo(const ScrollToOptions&, ScrollClamping, ScrollSnapPointSelectionMethod, std::optional<FloatSize>) const = 0;
    // user activation
    virtual bool hasTransientActivation() const = 0;
    virtual bool consumeTransientActivation() = 0;
    virtual void notifyActivated(MonotonicTime) = 0;
#if PLATFORM(IOS_FAMILY)
    virtual void incrementScrollEventListenersCount() = 0;
    virtual void decrementScrollEventListenersCount(unsigned count) = 0;
#endif
    virtual MonotonicTime lastActivationTimestamp() const = 0;
    virtual bool hasHistoryActionActivation() const = 0;
    virtual bool consumeHistoryActionUserActivation() = 0;
    // misc DOM APIs reached from dom/html
    virtual CloseWatcherManager& closeWatcherManager() = 0;
    virtual CustomElementRegistry& ensureCustomElementRegistry() = 0;
    virtual VisualViewport& visualViewport() = 0;
    virtual DOMSelection* getSelection() = 0;
    virtual void printErrorMessage(const String&) const = 0;
};

inline EventView* eventView(WindowServices* window)
{
    return window ? &window->eventView() : nullptr;
}

} // namespace WebCore
