/*
 * Copyright (C) 2018-2025 Apple Inc. All rights reserved.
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
#include "DOMWindow.h"

#include "Performance.h"

#include "BackForwardController.h"
#include "ConsoleTypes.h"
#include "Document.h"
#include "DocumentPage.h"
#include "Frame.h"
#include "FrameViewHost.h"
#include "FrameLoader.h"
#include "LocalDOMWindow.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "LocalFrameView.h"
#include "DocumentView.h"
#include "Logging.h"
#include "Page.h"
#include "ResourceLoadObserver.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(DOMWindow);

DOMWindow::DOMWindow(GlobalWindowIdentifier&& identifier, DOMWindowType type)
    : m_identifier(WTF::move(identifier))
    , m_type(type)
{
}

DOMWindow::~DOMWindow() = default;

double LocalDOMWindow::eventTimestamp(MonotonicTime time) const
{
    Ref performance = this->performance();
    return performance->relativeTimeFromTimeOriginInReducedResolution(time);
}

Document* DOMWindow::eventDocument() const
{
    auto* window = dynamicDowncast<LocalDOMWindow>(*this);
    return window ? window->document() : nullptr;
}

static LocalFrameViewBase* eventFrameViewOf(const DOMWindow& domWindow)
{
    auto* window = dynamicDowncast<LocalDOMWindow>(domWindow);
    auto* frame = window ? window->frame() : nullptr;
    return frame ? frame->view() : nullptr;
}

bool DOMWindow::hasEventFrameView() const
{
    return !!eventFrameViewOf(*this);
}

DoublePoint DOMWindow::windowToDocumentPoint(const DoublePoint& windowLocation) const
{
    RefPtr frameView = eventFrameViewOf(*this);
    RELEASE_ASSERT(frameView); // Callers check hasEventFrameView() first.
    DoublePoint absolutePoint = frameView->windowToContents(windowLocation);
    return frameView->host().absoluteToDocumentPoint(absolutePoint);
}

DoublePoint DOMWindow::documentToClientPoint(const DoublePoint& pagePoint) const
{
    RefPtr frameView = eventFrameViewOf(*this);
    RELEASE_ASSERT(frameView); // Callers check hasEventFrameView() first.
    return frameView->host().documentToClientPoint(pagePoint);
}

DoubleSize DOMWindow::documentToClientOffset() const
{
    RefPtr frameView = eventFrameViewOf(*this);
    RELEASE_ASSERT(frameView); // Callers check hasEventFrameView() first.
    return frameView->documentToClientOffset();
}

float DOMWindow::documentToAbsoluteScaleFactor() const
{
    RefPtr frameView = eventFrameViewOf(*this);
    RELEASE_ASSERT(frameView); // Callers check hasEventFrameView() first.
    return frameView->host().documentToAbsoluteScaleFactor();
}

DoublePoint DOMWindow::contentsToRootView(const DoublePoint& contentsPoint) const
{
    RefPtr frameView = eventFrameViewOf(*this);
    RELEASE_ASSERT(frameView); // Callers check hasEventFrameView() first.
    return frameView->contentsToRootView(contentsPoint);
}

bool DOMWindow::closed() const
{
    auto* frame = this->frame();
    if (!frame)
        return true;

    auto* page = frame->page();
    return !page || page->isClosing();
}

void DOMWindow::close(Document& document)
{
    bool canClose = document.canNavigate(protect(frame()).get()) == CanNavigateState::Able;
    RELEASE_LOG_DEBUG(DOMAPI, "DOMWindow::close canClose=%d frameID=%" PRIu64, canClose, frame() ? protect(frame())->frameID().toUInt64() : 0);

    if (!canClose)
        return;
    close();
}

void DOMWindow::close()
{
    RefPtr frame = this->frame();
    if (!frame)
        return;

    RefPtr page = frame->page();
    if (!page)
        return;

    if (!frame->isMainFrame())
        return;

    RefPtr localFrame = dynamicDowncast<LocalFrame>(frame);
    if (!(page->openedByDOM() || protect(page->backForward())->count() <= 1)) {
        if (RefPtr document = localFrame ? localFrame->document() : nullptr)
            document->addConsoleMessage(MessageSource::JS, MessageLevel::Warning, "Can't close the window since it was not opened by JavaScript"_s);
        return;
    }

    if (localFrame && !localFrame->loader().shouldClose())
        return;

    ResourceLoadObserver::singleton().updateCentralStatisticsStore([] { });

    page->setIsClosing();
    closePage();
}

bool DOMWindow::isCurrentlyDisplayedInFrame() const
{
    RefPtr frame = this->frame();
    return frame && frame->window() == this;
}

void DOMWindow::printErrorMessage(const String& message) const
{
    if (message.isEmpty())
        return;

    auto* localThis = dynamicDowncast<LocalDOMWindow>(*this);
    if (RefPtr document = localThis ? localThis->document() : nullptr)
        document->addConsoleMessage(MessageSource::JS, MessageLevel::Error, message);
}

} // namespace WebCore
