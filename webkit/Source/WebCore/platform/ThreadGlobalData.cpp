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

#include "config.h"
#include "ThreadGlobalData.h"

#include "SharedTimer.h"
#include "ThreadTimers.h"
#include <wtf/MainThread.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/Threading.h>
#include <wtf/text/StringImpl.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(ThreadGlobalData);

ThreadGlobalData::ThreadGlobalData()
    : PAL::ThreadGlobalData(Type::WebCoreThreadGlobalData)
    , m_threadTimers(makeUniqueRef<ThreadTimers>())
#ifndef NDEBUG
    , m_isMainThread(isMainThread())
#endif
{
}

ThreadGlobalData::~ThreadGlobalData()
{
    // The members used to be destroyed in this order: the font cache, the MIME registry data, the
    // qualified name cache, the timers, the event names, the initiator types. The first three go here;
    // the timers and then the remaining slots (event names, initiator types) follow as members.
    m_slots[static_cast<size_t>(ThreadGlobalSlotKind::FontCache)] = nullptr;
    m_slots[static_cast<size_t>(ThreadGlobalSlotKind::MIMETypeRegistry)] = nullptr;
    m_slots[static_cast<size_t>(ThreadGlobalSlotKind::QualifiedNameCache)] = nullptr;
}

void ThreadGlobalData::destroy()
{
    auto& fontCacheSlot = m_slots[static_cast<size_t>(ThreadGlobalSlotKind::FontCache)];
    if (fontCacheSlot)
        fontCacheSlot->threadWillExit();
    fontCacheSlot = nullptr;
    m_destroyed = true;
}

ThreadGlobalSlot& ThreadGlobalData::installSlot(ThreadGlobalSlotKind kind, std::unique_ptr<ThreadGlobalSlot>&& slot)
{
    auto& location = m_slots[static_cast<size_t>(kind)];
    ASSERT(!location);
    ASSERT(slot);
    location = WTF::move(slot);
    return *location;
}

#if USE(WEB_THREAD)
static ThreadGlobalData* sharedMainThreadStaticData { nullptr };

void ThreadGlobalData::setWebCoreThreadData()
{
    ASSERT(isWebThread());
    ASSERT(&threadGlobalDataSingleton() != sharedMainThreadStaticData);

    // Set WebThread's ThreadGlobalData object to be the same as the main UI thread.
    Thread::currentSingleton().m_clientData = adoptRef(sharedMainThreadStaticData);

    ASSERT(&threadGlobalDataSingleton() == sharedMainThreadStaticData);
}

ThreadGlobalData& threadGlobalDataSlow()
{
    auto& thread = Thread::currentSingleton();

    // No need to ref the clientData as we're simply returning it right away.
    SUPPRESS_UNCOUNTED_LOCAL if (auto* clientData = thread.m_clientData.get()) [[unlikely]]
        return *static_cast<ThreadGlobalData*>(clientData);

    Ref data = adoptRef(*new ThreadGlobalData);
    if (pthread_main_np()) {
        sharedMainThreadStaticData = data.ptr();
        data->ref();
    }


    // No need to ref clientData here as we've just constructed it.
    SUPPRESS_UNCOUNTED_LOCAL auto* clientData = data.ptr();
    thread.m_clientData = WTF::move(data);
    return *clientData;
}

#else

ThreadGlobalData& threadGlobalDataSlow()
{
    auto& thread = Thread::currentSingleton();
    // No need to ref the clientData as we're simply returning it right away.
    SUPPRESS_UNCOUNTED_LOCAL if (auto* clientData = thread.m_clientData.get()) [[unlikely]]
        return downcast<ThreadGlobalData>(*clientData);

    Ref data = adoptRef(*new ThreadGlobalData);
    // No need to ref clientData here as we've just constructed it.
    SUPPRESS_UNCOUNTED_LOCAL auto* clientData = data.ptr();
    thread.m_clientData = WTF::move(data);
    return *clientData;
}

#endif

} // namespace WebCore

namespace PAL {

ThreadGlobalData& threadGlobalDataSingleton()
{
    return WebCore::threadGlobalDataSingleton();
}

} // namespace PAL
