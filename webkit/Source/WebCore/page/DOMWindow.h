/*
 * Copyright (C) 2018 Apple Inc. All rights reserved.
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

#pragma once

#include <WebCore/DocumentEnums.h>
#include <WebCore/EventTarget.h>
#include <WebCore/WindowServices.h>
#include <WebCore/EventTargetInterfaces.h>
#include <WebCore/GlobalWindowIdentifier.h>
#include <wtf/RefCounted.h>

namespace WebCore {

class Document;
class Frame;
class LocalDOMWindow;

class DOMWindow : public RefCounted<DOMWindow>, public EventTarget, public EventView {
    WTF_MAKE_TZONE_ALLOCATED(DOMWindow);
public:
    virtual ~DOMWindow();

    const GlobalWindowIdentifier& identifier() const LIFETIME_BOUND { return m_identifier; }
    virtual Frame* NODELETE frame() const = 0;

    enum class DOMWindowType : bool { Local, Remote };
    bool isLocalDOMWindow() const { return m_type == DOMWindowType::Local; }
    bool isRemoteDOMWindow() const { return m_type == DOMWindowType::Remote; }

    void ref() const override { RefCounted::ref(); }
    void deref() const override { RefCounted::deref(); }

    DOMWindow* domWindow() final { return this; }
    Document* eventDocument() const final;
    LocalFrameViewBase* eventFrameView() const final;
    bool hasEventFrameView() const final;
    DoublePoint windowToDocumentPoint(const DoublePoint& windowLocation) const final;
    DoublePoint documentToClientPoint(const DoublePoint& pagePoint) const final;
    DoubleSize documentToClientOffset() const final;
    float documentToAbsoluteScaleFactor() const final;
    DoublePoint contentsToRootView(const DoublePoint& contentsPoint) const final;

    bool NODELETE closed() const;
    WEBCORE_EXPORT void close();
    void close(Document&);
    virtual void closePage() = 0;

    // FIXME: When this LocalDOMWindow is no longer the active LocalDOMWindow (i.e.,
    // when its document is no longer the document that is displayed in its
    // frame), we would like to zero out m_frame to avoid being confused
    // by the document that is currently active in m_frame.
    bool isCurrentlyDisplayedInFrame() const;
    void printErrorMessage(const String&) const;

protected:
    explicit DOMWindow(GlobalWindowIdentifier&&, DOMWindowType);

    enum EventTargetInterfaceType eventTargetInterface() const final { return EventTargetInterfaceType::DOMWindow; }
    void refEventTarget() final { ref(); }
    void derefEventTarget() final { deref(); }

private:
    GlobalWindowIdentifier m_identifier;
    const DOMWindowType m_type;
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_EVENTTARGET(DOMWindow)
