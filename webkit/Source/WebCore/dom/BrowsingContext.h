// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/FrameIdentifier.h>
#include <WebCore/SandboxFlags.h>
#include <memory>
#include <optional>
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
#include <wtf/AbstractThreadSafeRefCountedAndCanMakeWeakPtr.h>
#include <wtf/CheckedPtr.h>
#include <wtf/Forward.h>
#include <wtf/Function.h>
#include <wtf/MonotonicTime.h>
#include <wtf/OptionSet.h>
#include <wtf/ReducedResolutionSeconds.h>
#include <wtf/Seconds.h>
#include <wtf/text/StringView.h>

namespace WebCore {


class SecurityOrigin; class RenderWidget;
class Document; class HTMLFrameOwnerElement; class LocalFrameViewBase; class Widget;
class BrowsingContext : public AbstractRefCountedAndCanMakeWeakPtr<BrowsingContext> {
public:
    virtual ~BrowsingContext() = default;
    virtual HTMLFrameOwnerElement* ownerElementForContext() const = 0;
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

inline ASCIILiteral blankTargetFrameName()
{
    return "_blank"_s;
}

// FIXME: Is it important to have this? Can't we just use the empty string everywhere this is used, instead?
inline ASCIILiteral selfTargetFrameName()
{
    return "_self"_s;
}

inline bool isBlankTargetFrameName(StringView name)
{
    return equalIgnoringASCIICase(name, "_blank"_s);
}

inline bool isParentTargetFrameName(StringView name)
{
    return equalIgnoringASCIICase(name, "_parent"_s);
}

inline bool isSelfTargetFrameName(StringView name)
{
    // FIXME: Some day we should remove _current, which is not part of the HTML specification.
    return name.isEmpty() || equalIgnoringASCIICase(name, "_self"_s) || name == "_current"_s;
}

inline bool isTopTargetFrameName(StringView name)
{
    return equalIgnoringASCIICase(name, "_top"_s);
}

} // namespace WebCore
