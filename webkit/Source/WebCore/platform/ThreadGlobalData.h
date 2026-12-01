/*
 * Copyright (C) 2008, 2014 Apple Inc. All rights reserved.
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

#include <array>
#include <memory>
#include <pal/ThreadGlobalData.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/ThreadSafeRefCounted.h>
#include <wtf/text/StringHash.h>

namespace WebCore {

class ThreadTimers;

// A per-thread cache owned by one subsystem. The subsystem defines the slot type in its own layer,
// names its slot in ThreadGlobalSlotKind, and defines the accessor that creates it lazily
// (through threadGlobalSlot<>()); ThreadGlobalData only stores and destroys the slots.
class ThreadGlobalSlot {
public:
    virtual ~ThreadGlobalSlot() = default;

    // Called by ThreadGlobalData::destroy() on the slot of a worker thread before it is released.
    virtual void threadWillExit() { }
};

// The declaration order is the creation-independent order of the original ThreadGlobalData members;
// ~ThreadGlobalData() destroys the slots in the reverse of it.
enum class ThreadGlobalSlotKind : uint8_t {
    CachedResourceRequestInitiatorTypes,
    EventNames,
    QualifiedNameCache,
    MIMETypeRegistry,
    FontCache,
};
constexpr size_t threadGlobalSlotCount = static_cast<size_t>(ThreadGlobalSlotKind::FontCache) + 1;

class ThreadGlobalData : public PAL::ThreadGlobalData {
    WTF_MAKE_TZONE_ALLOCATED_EXPORT(ThreadGlobalData, WEBCORE_EXPORT);
    WTF_MAKE_NONCOPYABLE(ThreadGlobalData);
public:
    WEBCORE_EXPORT ThreadGlobalData();
    WEBCORE_EXPORT ~ThreadGlobalData();
    void destroy(); // called on workers to clean up the ThreadGlobalData before the thread exits.

    // The slot of a kind, or null when it has not been created yet. Not valid after destroy().
    ThreadGlobalSlot* slot(ThreadGlobalSlotKind kind)
    {
        ASSERT(!m_destroyed);
        return slotIfExists(kind);
    }
    ThreadGlobalSlot* slotIfExists(ThreadGlobalSlotKind kind) { return m_slots[static_cast<size_t>(kind)].get(); }
    WEBCORE_EXPORT ThreadGlobalSlot& installSlot(ThreadGlobalSlotKind, std::unique_ptr<ThreadGlobalSlot>&&);

    bool isDestroyed() const { return m_destroyed; }

    ThreadTimers& threadTimers() LIFETIME_BOUND { return m_threadTimers; }

#if USE(WEB_THREAD)
    void setWebCoreThreadData();
#endif

    bool isInRemoveAllEventListeners() const { return m_isInRemoveAllEventListeners; }
    void setIsInRemoveAllEventListeners(bool value) { m_isInRemoveAllEventListeners = value; }

private:
    bool m_destroyed { false };

    // Declared before m_threadTimers so that, as before, the event names and the initiator types
    // outlive the timers; ~ThreadGlobalData() releases the other slots first.
    std::array<std::unique_ptr<ThreadGlobalSlot>, threadGlobalSlotCount> m_slots;
    const UniqueRef<ThreadTimers> m_threadTimers;

#ifndef NDEBUG
    bool m_isMainThread;
#endif

    bool m_isInRemoveAllEventListeners { false };

    friend ThreadGlobalData& threadGlobalDataSingleton();
};


#if USE(WEB_THREAD)
WEBCORE_EXPORT ThreadGlobalData& threadGlobalDataSlow();
#else
WEBCORE_EXPORT ThreadGlobalData& threadGlobalDataSlow() PURE_FUNCTION;
#endif

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_BEGIN(WebCore::ThreadGlobalData)
    static bool isType(const WTF::Thread::ClientData& data) { return data.type() == PAL::ThreadGlobalData::Type::WebCoreThreadGlobalData; }
SPECIALIZE_TYPE_TRAITS_END()

namespace WebCore {

#if USE(WEB_THREAD)
inline ThreadGlobalData& threadGlobalDataSingleton()
#else
inline PURE_FUNCTION ThreadGlobalData& threadGlobalDataSingleton()
#endif
{
#if HAVE(FAST_TLS)
    if (auto* thread = Thread::currentMayBeNull(); thread) [[likely]] {
        // No need to ref the clientData as we're simply returning it right away.
        SUPPRESS_UNCOUNTED_LOCAL if (auto* clientData = thread->m_clientData.get(); clientData) [[likely]]
            return downcast<ThreadGlobalData>(*clientData);
    }
#else
    // No need to ref the clientData as we're simply returning it right away.
    SUPPRESS_UNCOUNTED_LOCAL if (auto* clientData = Thread::currentSingleton().m_clientData.get()) [[likely]]
        return downcast<ThreadGlobalData>(*clientData);
#endif
    return threadGlobalDataSlow();
}

// The lazy accessor of a subsystem's slot. SlotType derives from ThreadGlobalSlot and provides
//   static constexpr ThreadGlobalSlotKind threadGlobalSlotKind
//   static std::unique_ptr<ThreadGlobalSlot> createThreadGlobalSlot()   (defined out of line, in the subsystem)
template<typename SlotType>
inline SlotType& threadGlobalSlot(ThreadGlobalData& data)
{
    if (auto* slot = data.slot(SlotType::threadGlobalSlotKind)) [[likely]]
        return static_cast<SlotType&>(*slot);
    return static_cast<SlotType&>(data.installSlot(SlotType::threadGlobalSlotKind, SlotType::createThreadGlobalSlot()));
}

} // namespace WebCore
