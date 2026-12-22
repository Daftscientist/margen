// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <wtf/RefCounted.h>

namespace WebCore {

class ImageBuffer;

// The picture of an element that a view transition took before or after the document changed. The host draws it
// (DocumentHost::snapshotElementForViewTransition); the tree only keeps it, in the transition and in the renderer that
// shows it, and hands it back to painting and compositing.
class ViewTransitionSnapshot : public RefCounted<ViewTransitionSnapshot> {
public:
    virtual ~ViewTransitionSnapshot() = default;

    // For the paint and compositing stages.
    virtual ImageBuffer& imageBuffer() const = 0;
    // Starts the drawing that is still queued, so that the picture is ready when the transition shows it.
    virtual void flushDrawing() = 0;
};

} // namespace WebCore
