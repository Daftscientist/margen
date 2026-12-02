/*
 * Copyright (C) 2024-2025 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once
#include <WebCore/LayoutPoint.h>
#include <WebCore/LayoutSize.h>
#include <wtf/CheckedRef.h>
#include <wtf/WeakPtr.h>
#include <wtf/Vector.h>
namespace WebCore {
class RenderBox;
class RenderBoxModelObject;
class RenderView;
struct AnchorScrollSnapshot {
    SingleThreadWeakPtr<const RenderBox> m_scroller;
    LayoutPoint m_scrollSnapshot { };
    LayoutSize adjustmentForCurrentScrollPosition() const;
    AnchorScrollSnapshot(const RenderBox& scroller, LayoutPoint snapshot);
    AnchorScrollSnapshot(LayoutPoint snapshot);
    bool operator==(const AnchorScrollSnapshot&) const = default;
};

class AnchorStickySnapshot {
    SingleThreadWeakPtr<const RenderBoxModelObject> m_sticky;
    LayoutSize m_stickySnapshot { };
public:
    LayoutSize adjustmentForCurrentScrollPosition() const;
    AnchorStickySnapshot(const RenderBoxModelObject& sticky, LayoutSize snapshot);
    bool operator==(const AnchorStickySnapshot&) const = default;
};

class AnchorScrollAdjuster {
public:
    AnchorScrollAdjuster(RenderBox& anchored, const RenderBoxModelObject& defaultAnchor);
    RenderBox* NODELETE anchored() const;

    bool NODELETE isEmpty() const;
    bool mayNeedAdjustment() const { return m_needsXAdjustment | m_needsYAdjustment; }
    bool mayNeedXAdjustment() const { return m_needsXAdjustment; }
    bool mayNeedYAdjustment() const { return m_needsYAdjustment; }

    bool isHidden() const { return m_isHidden; }
    void setHidden(bool hide) { m_isHidden = hide; }

    void addScrollSnapshot(const RenderBox& scroller);
    enum Direction : int8_t { Normal = 1, Reverse = -1 };
    void addViewportSnapshot(const RenderView&, Direction = Reverse);
    bool hasViewportSnapshot() const { return m_adjustmentForViewport; }

    void addStickySnapshot(const RenderBoxModelObject& sticky);

    enum Diff : uint8_t { New, SnapshotsDiffer, SnapshotsMatch };
    bool NODELETE recaptureDiffers(const AnchorScrollAdjuster&) const; // Snapshot differences can require invalidation.
    void removeMatchingSnapshots(const AnchorScrollAdjuster&);

    void setFallbackLimits(const RenderBox& anchored);
    bool hasFallbackLimits() const { return m_hasFallback; }
    bool exceedsFallbackLimits(LayoutSize adjustment) { return !m_fallbackLimits.fits(adjustment); }

    LayoutSize accumulateAdjustments(const RenderView&, const RenderBox& anchored) const;

    bool invalidateForScroller(const RenderBox& scroller);
private:
    LayoutSize adjustmentForViewport(const RenderView&) const;

    CheckedRef<RenderBox> m_anchored;
    Vector<AnchorScrollSnapshot, 1> m_scrollSnapshots;
    Vector<AnchorStickySnapshot> m_stickySnapshots;
    int8_t m_adjustmentForViewport { 0 }; /* Boolean and directional multiplier. */
    bool m_needsXAdjustment : 1 { false };
    bool m_needsYAdjustment : 1 { false };
    bool m_hasChainedAnchor : 1 { false };
    bool m_isHidden : 1 { false };
    bool m_hasFallback : 1 { false };
    LayoutSizeLimits m_fallbackLimits;
};


class G4AnchorScrollSnapshots {
public:
    static void captureScrollSnapshots(RenderBox&, bool invalidateStyleForScrollPositionChanges = true);
    static void updateScrollAdjustments(RenderView&);
};
} // namespace WebCore
