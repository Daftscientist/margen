// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "DocumentUpdateDriver.h"
#include <wtf/Noncopyable.h>

namespace WebCore {

// Holds back post-resolution callbacks (and pending resource requests) for as long as the scope lives, and
// runs the queued callbacks when the outermost scope ends. This is the DOM-level spelling of the style
// composer's Style::PostResolutionCallbackDisabler: code below the composer (editing, loading, history,
// renderers) uses it so it never has to include the tree resolver. It goes through the document's update
// driver, so it behaves exactly like the disabler when the composer is registered, and does nothing when
// no style composer is present (the null driver's suspend and resume are no-ops).
class PostResolutionCallbackScope {
    WTF_MAKE_NONCOPYABLE(PostResolutionCallbackScope);
public:
    enum class DrainCallbacks : bool { No, Yes };

    explicit PostResolutionCallbackScope(Document& document, DrainCallbacks drainCallbacks = DrainCallbacks::Yes)
        : m_driver(DOMLayerRegistry::style().updateDriver(document))
        , m_token(m_driver.suspendPostResolutionCallbacks(drainCallbacks == DrainCallbacks::Yes))
    {
    }

    ~PostResolutionCallbackScope()
    {
        m_driver.resumePostResolutionCallbacks(m_token);
    }

private:
    DocumentUpdateDriver& m_driver;
    DocumentUpdateDriver::PostResolutionToken m_token;
};

// True while any post-resolution callback scope (or the composer's own disabler) is active.
inline bool postResolutionCallbacksAreSuspended(Document& document)
{
    return DOMLayerRegistry::style().updateDriver(document).postResolutionCallbacksAreSuspended();
}

} // namespace WebCore
