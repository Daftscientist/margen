/*
 * Copyright (C) 2008-2024 Apple Inc. All rights reserved.
 * Copyright (C) 2012 Google Inc. All rights reserved.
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
 *
 */

#pragma once

#include <WebCore/ConsoleTypes.h>
#include <WebCore/ScriptExecutionContextIdentifier.h>
#include <WebCore/SecurityContext.h>
#include <WebCore/Timer.h>
#include <wtf/AbstractCanMakeCheckedPtr.h>
#include <wtf/CheckedPtr.h>
#include <wtf/Function.h>
#include <wtf/HashSet.h>
#include <wtf/WeakHashSet.h>
#include <wtf/WeakPtr.h>
#include <wtf/text/WTFString.h>

namespace WTF {
class URL;
} // namespace WTF

using WTF::URL;

namespace PAL {
class SessionID;
} // namespace PAL

namespace WebCore {

class ActiveDOMObject;
class CSSFontSelector;
class CSSValuePool;
class ContextDestructionObserver;
class Document;
class EventLoopTaskGroup;
class FontLoadRequest;
class GraphicsClient;
class PublicURLManager;
class SecurityOrigin;
enum class AdvancedPrivacyProtections : uint16_t;
enum class CrossOriginMode : bool;
enum class LoadedFromOpaqueSource : bool;
enum class NoiseInjectionPolicy : uint8_t;
enum class ReasonForSuspension : uint8_t;
enum class StorageBlockingPolicy : uint8_t;
struct SettingsValues;

enum class ScriptExecutionContextType : uint8_t {
    Document,
};

// The context of a Document: its event loop, URL, settings and active DOM objects. Margen has no
// workers or worklets, so a Document is the only kind of context.
class ScriptExecutionContext : public SecurityContext, public CanMakeWeakPtr<ScriptExecutionContext>, public AbstractCanMakeCheckedPtr, public CanMakeThreadSafeCheckedPtr<ScriptExecutionContext> {
    WTF_MAKE_TZONE_ALLOCATED(ScriptExecutionContext);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(ScriptExecutionContext);
public:
    using Type = ScriptExecutionContextType;

    explicit ScriptExecutionContext(Type, std::optional<ScriptExecutionContextIdentifier> = std::nullopt);
    virtual ~ScriptExecutionContext();

    bool isDocument() const { return m_type == Type::Document; }

    virtual bool isContextThread() const { return true; }

    virtual EventLoopTaskGroup& eventLoop() = 0;

    virtual const URL& url() const = 0;
    virtual URL parseURL(const String& url) const = 0;
    virtual URL encodingParseURL(const String& url) const;

    virtual const URL& cookieURL() const = 0;

    virtual String userAgent(const URL&) const = 0;

    virtual const SettingsValues& settingsValues() const = 0;

    virtual std::optional<PAL::SessionID> sessionID() const;

    virtual GraphicsClient* graphicsClient() { return nullptr; }

    virtual OptionSet<AdvancedPrivacyProtections> advancedPrivacyProtections() const = 0;
    virtual std::optional<uint64_t> noiseInjectionHashSalt() const = 0;
    virtual OptionSet<NoiseInjectionPolicy> noiseInjectionPolicies() const = 0;

    // Console message sinks: Margen has no console; messages are dropped (a host log hook can attach later).
    void addConsoleMessage(MessageSource, MessageLevel, const String& message, const String& sourceURL, unsigned lineNumber, unsigned columnNumber, unsigned long requestIdentifier = 0);
    virtual void addConsoleMessage(MessageSource, MessageLevel, const String& message, unsigned long requestIdentifier = 0) = 0;

    virtual SecurityOrigin& topOrigin() const = 0;

    PublicURLManager& publicURLManager();

    virtual void suspendActiveDOMObjects(ReasonForSuspension);
    virtual void resumeActiveDOMObjects(ReasonForSuspension);
    virtual void stopActiveDOMObjects();

    bool activeDOMObjectsAreSuspended() const { return m_activeDOMObjectsAreSuspended; }
    bool activeDOMObjectsAreStopped() const { return m_activeDOMObjectsAreStopped; }

    // Called from the constructor and destructors of ActiveDOMObject.
    void didCreateActiveDOMObject(ActiveDOMObject&);
    void willDestroyActiveDOMObject(ActiveDOMObject&);

    // Called after the construction of an ActiveDOMObject to synchronize suspend state.
    void suspendActiveDOMObjectIfNeeded(ActiveDOMObject&);

    void didCreateDestructionObserver(ContextDestructionObserver&);
    void willDestroyDestructionObserver(ContextDestructionObserver&);

    virtual void didLoadResourceSynchronously(const URL&);

    virtual CSSFontSelector* cssFontSelector() { return nullptr; }
    virtual CSSValuePool& cssValuePool();
    virtual RefPtr<FontLoadRequest> fontLoadRequest(const String& url, bool isSVG, bool isInitiatingElementInUserAgentShadowTree, LoadedFromOpaqueSource);
    virtual void beginLoadingFontSoon(FontLoadRequest&) { }

    WEBCORE_EXPORT static void NODELETE setCrossOriginMode(CrossOriginMode);
    static CrossOriginMode NODELETE crossOriginMode();

    virtual bool NODELETE crossOriginIsolated() const { return false; }
    virtual String agentClusterID() const = 0;

    WEBCORE_EXPORT void NODELETE ref();
    WEBCORE_EXPORT void deref();

    uint32_t checkedPtrCount() const final { return CanMakeThreadSafeCheckedPtr::checkedPtrCount(); }
    uint32_t checkedPtrCountWithoutThreadCheck() const final { return CanMakeThreadSafeCheckedPtr::checkedPtrCountWithoutThreadCheck(); }
    void incrementCheckedPtrCount() const final { CanMakeThreadSafeCheckedPtr::incrementCheckedPtrCount(); }
    void decrementCheckedPtrCount() const final { CanMakeThreadSafeCheckedPtr::decrementCheckedPtrCount(); }
    void setDidBeginCheckedPtrDeletion() override { CanMakeThreadSafeCheckedPtr::setDidBeginCheckedPtrDeletion(); }

    class Task {
        WTF_MAKE_TZONE_ALLOCATED(Task);
    public:
        template<typename T>
            requires (!std::derived_from<T, Task> && std::convertible_to<T, Function<void(ScriptExecutionContext&)>>)
        Task(T task)
            : m_task(WTF::move(task))
        {
        }

        Task(Function<void()>&& task)
            : m_task([task = WTF::move(task)](ScriptExecutionContext&) { task(); })
        {
        }

        void performTask(ScriptExecutionContext& context) { m_task(context); }

    protected:
        Function<void(ScriptExecutionContext&)> m_task;
    };

    virtual void postTask(Task&&) = 0; // Executes the task on context's thread asynchronously.

    // Posts the task to the context with this identifier; returns false if no such context exists.
    WEBCORE_EXPORT static bool postTaskTo(ScriptExecutionContextIdentifier, Task&&);

    // Gets the next id in a circular sequence from 1 to 2^31-1.
    int NODELETE circularSequentialID();

    WEBCORE_EXPORT String domainForCachePartition() const;

    ScriptExecutionContextIdentifier identifier() const { return m_identifier; }

    void setStorageBlockingPolicy(StorageBlockingPolicy policy) { m_storageBlockingPolicy = policy; }
    WEBCORE_EXPORT bool shouldBlockThirdPartyStorage() const;

    enum class ResourceType : uint8_t {
        Cookies,
        Geolocation,
        IndexedDB,
        LocalStorage,
        Plugin,
        SessionStorage,
        StorageManager,
        WebSQL
    };
    enum class HasResourceAccess : uint8_t { No, Yes, DefaultForThirdParty };
    WEBCORE_EXPORT HasResourceAccess canAccessResource(ResourceType) const;

    bool isAlwaysOnLoggingAllowed() const;

protected:
    class AddConsoleMessageTask : public Task {
    public:
        inline AddConsoleMessageTask(MessageSource, MessageLevel, const String&);
    };

    ReasonForSuspension reasonForSuspendingActiveDOMObjects() const { return m_reasonForSuspendingActiveDOMObjects; }

    WEBCORE_EXPORT void addToContextsMap();
    void removeFromContextsMap();
    void regenerateIdentifier();

private:
    std::unique_ptr<ContentSecurityPolicy> makeEmptyContentSecurityPolicy() final;

    enum class ShouldContinue : bool { No, Yes };
    void forEachActiveDOMObject(NOESCAPE const Function<ShouldContinue(ActiveDOMObject&)>&) const;

    void NODELETE checkConsistency() const;

    WeakHashSet<ContextDestructionObserver> m_destructionObservers;
    WeakHashSet<ActiveDOMObject> m_activeDOMObjects;

    RefPtr<PublicURLManager> m_publicURLManager;

    int m_circularSequentialID { 0 };

#if ASSERT_ENABLED
    bool m_inScriptExecutionContextDestructor { false };
#endif

    mutable ScriptExecutionContextIdentifier m_identifier;

    StorageBlockingPolicy m_storageBlockingPolicy;
    ReasonForSuspension m_reasonForSuspendingActiveDOMObjects { static_cast<ReasonForSuspension>(-1) };

    Type m_type;
    bool m_activeDOMObjectsAreSuspended { false };
    bool m_activeDOMObjectsAreStopped { false };
    mutable bool m_activeDOMObjectAdditionForbidden { false };
};

} // namespace WebCore
