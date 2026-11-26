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
#include <WebCore/FrameIdentifier.h>
#include <WebCore/SandboxFlags.h>

namespace WebCore {


class SecurityOrigin; class RenderWidget;
class Document; class HTMLFrameOwnerElement; class LocalFrameViewBase; class Widget;
class BrowsingContext : public AbstractRefCountedAndCanMakeWeakPtr<BrowsingContext> {
public:
    virtual ~BrowsingContext() = default;
    virtual BrowsingContext* parentContext() const = 0;
    virtual SecurityOrigin* contextSecurityOrigin() const = 0;
    virtual RenderWidget* contextOwnerRenderer() const = 0;
    virtual bool isLocal() const = 0;
    virtual FrameIdentifier browsingContextID() const = 0;
    virtual Document* contentDocument() const = 0;                  // null for remote frames
    virtual LocalFrameViewBase* contentFrameView() const = 0;       // null for remote frames
    virtual Widget* contentWidget() const = 0;                      // Frame::virtualView()
    virtual void disconnectOwnerElement() = 0;
    virtual void ownerElementDidChangeSandboxFlags(SandboxFlags) = 0; // updateSandboxFlags(flags, NotifyUIProcess::Yes)
    virtual void frameDetached() = 0;
};

} // namespace WebCore
