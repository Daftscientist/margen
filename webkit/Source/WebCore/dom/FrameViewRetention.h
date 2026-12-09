// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/DocumentHost.h>

namespace WebCore {

// G3 Z (P0b): a document's frame view kept alive for a scope, without dom code including the view's header
// (RefPtr<LocalFrameViewBase> needs the complete type). get() hands the view on by pointer or reference (a reference to an
// incomplete type is fine), for example to PopupMenu::show().
class FrameViewRetention {
public:
    explicit FrameViewRetention(DocumentHost* host)
        : m_retained(host ? host->retainFrameView() : DocumentHost::RetainedFrameView { })
    {
    }
    ~FrameViewRetention()
    {
        if (m_retained.view)
            m_retained.release(m_retained.view);
    }
    FrameViewRetention(const FrameViewRetention&) = delete;
    FrameViewRetention& operator=(const FrameViewRetention&) = delete;

    LocalFrameViewBase* get() const { return m_retained.view; }
    explicit operator bool() const { return !!m_retained.view; }

private:
    DocumentHost::RetainedFrameView m_retained;
};

} // namespace WebCore
