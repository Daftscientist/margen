/*
 * Copyright (C) 2006-2017 Apple Inc. All rights reserved.
 * Copyright (C) 2010 Nokia Corporation and/or its subsidiary(-ies)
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

#pragma once
#include <WebCore/WindowServices.h>

#include <WebCore/ContextDestructionObserver.h>
#include <WebCore/DOMHighResTimeStamp.h>
#include <WebCore/DOMWindow.h>
#include <WebCore/EventTargetInterfaces.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/ScrollTypes.h>
#include <WebCore/Supplementable.h>
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
#include <wtf/Function.h>
#include <wtf/HashSet.h>
#include <wtf/MonotonicTime.h>
#include <wtf/Platform.h>
#include <wtf/ReducedResolutionSeconds.h>
#include <wtf/WeakHashSet.h>

namespace WebCore {

class CSSRuleList;
class CSSStyleDeclaration;
class CloseWatcherManager;
class CustomElementRegistry;
class DOMSelection;
class Element;
class HTMLFrameOwnerElement;
class MediaQueryList;
class Navigator;
class Node;
class NodeList;
class Page;
class Performance;
class Screen;
class SecurityOrigin;
class StyleMedia;
class VisualViewport;
struct ScrollToOptions;

#if ENABLE(DEVICE_ORIENTATION)
class DeviceMotionController;
class DeviceOrientationController;
#endif

enum class PlatformEventModifier : uint8_t;

class LocalDOMWindowObserver : public AbstractRefCountedAndCanMakeWeakPtr<LocalDOMWindowObserver> {
public:
    virtual ~LocalDOMWindowObserver() { }

    virtual void suspendForBackForwardCache() { }
    virtual void resumeFromBackForwardCache() { }
    virtual void willDestroyGlobalObjectInCachedFrame() { }
    virtual void willDestroyGlobalObjectInFrame() { }
    virtual void willDetachGlobalObjectFromFrame() { }
};

class LocalDOMWindow final
    : public DOMWindow
    , public WindowServices
    , public ContextDestructionObserver
    , public Supplementable<LocalDOMWindow> {
    WTF_MAKE_TZONE_ALLOCATED(LocalDOMWindow);
public:

    static Ref<LocalDOMWindow> create(Document& document) { return adoptRef(*new LocalDOMWindow(document)); }
    WEBCORE_EXPORT virtual ~LocalDOMWindow();

    EventTarget& eventTarget() final { return *this; }
    void printErrorMessage(const String& message) const final { DOMWindow::printErrorMessage(message); }

    // ContextDestructionObserver.
    EventView& eventView() final { return *this; }
    LocalDOMWindow* localDOMWindow() final { return this; }
    double eventTimestamp(MonotonicTime) const final;
    void ref() const final { DOMWindow::ref(); }
    void deref() const final { DOMWindow::deref(); }
    USING_CAN_MAKE_WEAKPTR(DOMWindow);

    // In some rare cases, we'll reuse a LocalDOMWindow for a new Document (the initial empty document
    // and the document that replaces it share a window). See also SecurityContext::isSecureTransitionTo.
    void didSecureTransitionTo(Document&) final;

    WEBCORE_EXPORT void registerObserver(LocalDOMWindowObserver&);
    WEBCORE_EXPORT void unregisterObserver(LocalDOMWindowObserver&);

    void resetUnlessSuspendedForDocumentSuspension() final;
    void suspendForBackForwardCache();
    void resumeFromBackForwardCache();

    WEBCORE_EXPORT LocalFrame* NODELETE frame() const final;
    bool isLocalWindowEventTarget() const final { return true; }
    WindowServices* windowServicesForProperty() final { return this; }
    Document* documentForWindowProperty() const final;
    DocumentHost* hostForWindowProperty() const final;

    RefPtr<WebCore::MediaQueryList> matchMedia(const String&);

    WEBCORE_EXPORT unsigned pendingUnloadEventListeners() const;

    WEBCORE_EXPORT static bool dispatchAllPendingBeforeUnloadEvents();
    WEBCORE_EXPORT static void dispatchAllPendingUnloadEvents();

    static FloatRect adjustWindowRect(Page&, const FloatRect& pendingChanges);

    Screen& screen();
    WEBCORE_EXPORT Navigator& navigator();
    Navigator* optionalNavigator() const { return m_navigator.get(); }

    WEBCORE_EXPORT static void NODELETE overrideTransientActivationDurationForTesting(std::optional<Seconds>&&);
    void updateActivation(MonotonicTime activationTime)
    {
        m_lastActivationTimestamp = activationTime;
        m_hasStickyActivation = true;
        m_hasHistoryActionActivation = true;
    }
    WEBCORE_EXPORT void NODELETE consumeLastActivationIfNecessary();
    void consumeHistoryActionActivation() { m_hasHistoryActionActivation = false; }
    MonotonicTime lastActivationTimestamp() const final { return m_lastActivationTimestamp; }
    void notifyActivated(MonotonicTime) final;
    WEBCORE_EXPORT bool hasTransientActivation() const final;
    bool hasStickyActivation() const;
    WEBCORE_EXPORT bool consumeTransientActivation() final;
    WEBCORE_EXPORT bool NODELETE hasHistoryActionActivation() const final;
    WEBCORE_EXPORT bool NODELETE consumeHistoryActionUserActivation() final;
    WEBCORE_EXPORT static Seconds NODELETE transientActivationDuration();

    struct ClickEventData {
        MonotonicTime time;
        OptionSet<PlatformEventModifier> modifiers;
    };
    void updateLastUserClickEvent(OptionSet<PlatformEventModifier>);
    WEBCORE_EXPORT std::optional<ClickEventData> NODELETE consumeLastUserClickEvent();

    DOMSelection* getSelection() final;

    HTMLFrameOwnerElement* NODELETE frameElement() const;

    WEBCORE_EXPORT void focus(bool allowFocus = false);
    void focus(LocalDOMWindow& incumbentWindow);
    void blur();
    void print();
    void stop();
    bool isStopping() const { return m_isStopping; }

    int outerHeight() const;
    int outerWidth() const;
    int innerHeight() const;
    int innerWidth() const;
    int screenX() const;
    int screenY() const;
    int screenLeft() const { return screenX(); }
    int screenTop() const { return screenY(); }
    int scrollX() const;
    int scrollY() const;

    unsigned length() const;

    AtomString NODELETE name() const;
    void setName(const AtomString&);

    String status() const;
    void setStatus(const String&);

    void disownOpener();

    String origin() const;
    SecurityOrigin* securityOrigin() const;

    // DOM Level 2 AbstractView Interface

    WEBCORE_EXPORT Document* NODELETE document() const;

    // CSSOM View Module

    StyleMedia& styleMedia();

    // DOM Level 2 Style Interface

    WEBCORE_EXPORT Ref<CSSStyleDeclaration> getComputedStyle(Element&, const String& pseudoElt) const;

    // WebKit extensions


    double devicePixelRatio() const;

    void languagesChanged();

    void scrollBy(const ScrollToOptions&) const;
    void scrollBy(double x, double y) const;
    void scrollTo(const ScrollToOptions&, ScrollClamping = ScrollClamping::Clamped, ScrollSnapPointSelectionMethod = ScrollSnapPointSelectionMethod::Closest, std::optional<FloatSize> originalScrollDelta = std::nullopt) const final;
    void scrollTo(double x, double y, ScrollClamping = ScrollClamping::Clamped) const;

    void moveBy(int x, int y) const;
    void moveTo(int x, int y) const;

    void resizeBy(int x, int y) const;
    void resizeTo(int width, int height) const;

    VisualViewport& visualViewport() final;

    // Secure Contexts
    bool isSecureContext() const;

    bool NODELETE crossOriginIsolated() const;
    bool NODELETE originAgentCluster() const;

    // Events
    // EventTarget API
    WEBCORE_EXPORT bool addEventListener(const AtomString& eventType, Ref<EventListener>&&, const AddEventListenerOptions&) final;
    using EventTarget::addEventListener;
    WEBCORE_EXPORT bool removeEventListener(const AtomString& eventType, EventListener&, const EventListenerOptions&) final;
    void removeAllEventListeners() final;

    using EventTarget::dispatchEvent;
    void dispatchEvent(Event&, EventTarget*) final;

    void dispatchLoadEvent() final;

    void finishedLoading();

    CustomElementRegistry* customElementRegistry() { return m_customElementRegistry.get(); }
    CustomElementRegistry& ensureCustomElementRegistry() final;

#if ENABLE(ORIENTATION_EVENTS)
    // This is the interface orientation in degrees. Some examples are:
    //  0 is straight up; -90 is when the device is rotated 90 clockwise;
    //  90 is when rotated counter clockwise.
    IntDegrees orientation() const;
#endif

    Performance& performance() const final;

    WEBCORE_EXPORT ReducedResolutionSeconds nowTimestamp() const final;
    void freezeNowTimestamp();
    void NODELETE unfreezeNowTimestamp();
    ReducedResolutionSeconds frozenNowTimestamp() const final;

#if PLATFORM(IOS_FAMILY)
    void incrementScrollEventListenersCount() final;
    void decrementScrollEventListenersCount(unsigned count = 1) final;
    unsigned scrollEventListenerCount() const { return m_scrollEventListenerCount; }
#endif

#if ENABLE(DEVICE_ORIENTATION)
    void startListeningForDeviceOrientationIfNecessary();
    void stopListeningForDeviceOrientationIfNecessary();
    void startListeningForDeviceMotionIfNecessary();
    void stopListeningForDeviceMotionIfNecessary();

    bool isAllowedToUseDeviceOrientation(String& message) const;
    bool isAllowedToUseDeviceMotion(String& message) const;

    DeviceOrientationController* deviceOrientationController() const;
    DeviceMotionController* deviceMotionController() const;
#endif

    void resetAllGeolocationPermission();

#if ENABLE(IOS_TOUCH_EVENTS) || ENABLE(IOS_GESTURE_EVENTS)
    bool hasTouchOrGestureEventListeners() const { return m_touchAndGestureEventListenerCount > 0; }
#endif

    void willDetachDocumentFromFrame();
    void willDestroyCachedFrame();

    void enableSuddenTermination();
    void disableSuddenTermination();

    void willDestroyDocumentInFrame();
    void frameDestroyed() final;

    void setMayReuseForNavigation(bool mayReuseForNavigation) { m_mayReuseForNavigation = mayReuseForNavigation; }
    bool mayReuseForNavigation() const { return m_mayReuseForNavigation; }

    Page* NODELETE page() const;

    CloseWatcherManager& closeWatcherManager() final;

private:
    explicit LocalDOMWindow(Document&);

    ScriptExecutionContext* NODELETE scriptExecutionContext() const final;

    void closePage() final;

    bool NODELETE allowedToChangeWindowGeometry() const;

#if ENABLE(DEVICE_ORIENTATION)
    bool isAllowedToUseDeviceMotionOrOrientation(String& message) const;
    bool hasPermissionToReceiveDeviceMotionOrOrientationEvents(String& message) const;
    void failedToRegisterDeviceMotionEventListener();
#endif

    bool isSameSecurityOriginAsMainFrame() const;

#if ENABLE(GAMEPAD)
    void incrementGamepadEventListenerCount();
    void decrementGamepadEventListenerCount();
#endif

    bool m_shouldPrintWhenFinishedLoading { false };
    bool m_suspendedForDocumentSuspension { false };
    bool m_isSuspendingObservers { false };

    WeakHashSet<LocalDOMWindowObserver> m_observers;

    mutable RefPtr<StyleMedia> m_media;
    mutable RefPtr<Navigator> m_navigator;
    mutable RefPtr<Screen> m_screen;
    mutable RefPtr<DOMSelection> m_selection;
    mutable RefPtr<VisualViewport> m_visualViewport;
    mutable RefPtr<CloseWatcherManager> m_closeWatcherManager;

    String m_status;

#if PLATFORM(IOS_FAMILY)
    unsigned m_scrollEventListenerCount { 0 };
#endif

#if ENABLE(IOS_TOUCH_EVENTS) || ENABLE(IOS_GESTURE_EVENTS)
    unsigned m_touchAndGestureEventListenerCount { 0 };
#endif

#if ENABLE(GAMEPAD)
    uint64_t m_gamepadEventListenerCount { 0 };
#endif

    RefPtr<CustomElementRegistry> m_customElementRegistry;

    mutable RefPtr<Performance> m_performance;

    std::optional<ReducedResolutionSeconds> m_frozenNowTimestamp;

    // User activation data model. m_lastActivationTimestamp drives transient
    // activation only. m_hasStickyActivation and m_hasHistoryActionActivation
    // replace the published spec's timestamp-derived states per the proposed
    // whatwg/html#11454 (https://github.com/whatwg/html/pull/11454): sticky is
    // monotonic (set once, never cleared), history-action is consumable.
    MonotonicTime m_lastActivationTimestamp { MonotonicTime::infinity() };

    std::optional<ClickEventData> m_lastUserClickEvent;

    bool m_hasStickyActivation { false };
    bool m_hasHistoryActionActivation { false };
    bool m_mayReuseForNavigation { true };
    bool m_isStopping { false };
};

inline String LocalDOMWindow::status() const
{
    return m_status;
}

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_BEGIN(WebCore::LocalDOMWindow)
    static bool isType(const WebCore::DOMWindow& window) { return window.isLocalDOMWindow(); }
    static bool isType(const WebCore::EventTarget& target) { return is<WebCore::DOMWindow>(target) && is<WebCore::LocalDOMWindow>(downcast<WebCore::DOMWindow>(target)); }
SPECIALIZE_TYPE_TRAITS_END()
