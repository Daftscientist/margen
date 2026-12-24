/*
 * Copyright (C) 2025 Igalia S.L. All rights reserved.
 * Copyright (C) 2025 Apple Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "CloseWatcher.h"

#include "ContextDestructionObserverInlines.h"
#include "CloseWatcherManager.h"
#include "Document.h"

#include "Event.h"
#include "EventNames.h"
#include "EventTargetInlines.h"
#include "KeyboardEvent.h"
#include "WindowServices.h"
#include "ScriptExecutionContext.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(CloseWatcher);

RefPtr<CloseWatcher> CloseWatcher::create(Document& document)
{
    // The window owns the manager; a document without a host is fully active but has no window.
    if (!document.isFullyActive() || !document.windowServices())
        return nullptr;

    return CloseWatcher::establish(document);
}

Ref<CloseWatcher> CloseWatcher::establish(Document& document)
{
    ASSERT(document.isFullyActive());

    Ref watcher = adoptRef(*new CloseWatcher(document));
    watcher->suspendIfNeeded();

    Ref manager = protect(document.windowServices())->closeWatcherManager();

    manager->add(watcher);
    return watcher;
}

CloseWatcher::CloseWatcher(Document& document)
    : ActiveDOMObject(document)
{
}

CloseWatcher::~CloseWatcher() = default;

ScriptExecutionContext* CloseWatcher::scriptExecutionContext() const
{
    return ActiveDOMObject::scriptExecutionContext();
}

bool CloseWatcher::requestToClose(RequireHistoryActionActivation requireHistoryActionActivation)
{
    RefPtr document = downcast<Document>(scriptExecutionContext());
    if (!isActive() || !enabled() || m_isRunningCancelAction || !document || !document->isFullyActive())
        return true;

    Ref manager = protect(document->windowServices())->closeWatcherManager();
    bool canPreventClose = requireHistoryActionActivation == RequireHistoryActionActivation::No || (manager->canPreventClose() && document->windowServices()->hasHistoryActionActivation());
    Ref cancelEvent = Event::create(eventNames().cancelEvent, Event::CanBubble::No, canPreventClose ? Event::IsCancelable::Yes : Event::IsCancelable::No);
    m_isRunningCancelAction = true;
    dispatchEvent(cancelEvent);
    m_isRunningCancelAction = false;
    if (cancelEvent->defaultPrevented()) {
        protect(document->windowServices())->consumeHistoryActionUserActivation();
        return false;
    }

    close();
    return true;
}

void CloseWatcher::close()
{
    RefPtr document = downcast<Document>(scriptExecutionContext());
    if (!isActive() || !enabled() || !document || !document->isFullyActive())
        return;

    destroy();

    Ref closeEvent = Event::create(eventNames().closeEvent, Event::CanBubble::No, Event::IsCancelable::No);

    dispatchEvent(closeEvent);
}

void CloseWatcher::destroy()
{
    if (!isActive())
        return;

    RefPtr document = downcast<Document>(scriptExecutionContext());
    if (document && document->windowServices()) {
        Ref manager = protect(document->windowServices())->closeWatcherManager();
        manager->remove(*this);
    }

    m_active = false;
}

void CloseWatcher::eventListenersDidChange()
{
    m_hasCancelEventListener = hasEventListeners(eventNames().cancelEvent);
    m_hasCloseEventListener = hasEventListeners(eventNames().closeEvent);
}

bool CloseWatcher::virtualHasPendingActivity() const
{
    return m_hasCancelEventListener || m_hasCloseEventListener;
}

} // namespace WebCore
