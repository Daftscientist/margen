/*
 * Copyright (C) 2020 Apple Inc. All rights reserved.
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
 */

#pragma once

#include <WebCore/FrameRateAligner.h>
#include <WebCore/Timer.h>
#include <WebCore/WebAnimationTypes.h>
#include <wtf/CancellableTask.h>
#include <wtf/CheckedRef.h>
#include <wtf/Markable.h>
#include <wtf/ReducedResolutionSeconds.h>
#include <wtf/Seconds.h>
#include <wtf/WeakHashSet.h>

namespace WebCore {

class AnimationTimeline;
class Document;
class ScrollTimeline;
class WeakPtrImplWithEventTargetData;
class WebAnimation;

struct Styleable;

#if ENABLE(THREADED_ANIMATIONS)
class AcceleratedEffectStackUpdater;
#endif

DECLARE_ALLOCATOR_WITH_HEAP_IDENTIFIER(AnimationTimelinesController);
class AnimationTimelinesController final : public CanMakeCheckedPtr<AnimationTimelinesController> {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED_WITH_HEAP_IDENTIFIER(AnimationTimelinesController, AnimationTimelinesController);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(AnimationTimelinesController);
public:
    explicit AnimationTimelinesController(Document&);
    ~AnimationTimelinesController();

    void addTimeline(AnimationTimeline&);
    void removeTimeline(AnimationTimeline&);
    void detachFromDocument();
    void updateAnimationsAndSendEvents(ReducedResolutionSeconds);
    // The host's "update animations and send events" step for a document without a window (every document the crates
    // create): `timestamp` becomes the current time of the document's timelines (seconds since the time origin), the
    // animations made ready since the last step get their start time, every timeline that has animations is updated,
    // and the pending animation events are dispatched. Time never advances by itself: it is the last timestamp the host
    // gave, and no timer runs for such a document.
    void updateAnimationsAndSendEventsFromHost(ReducedResolutionSeconds timestamp);
    // The end of the host's rendering update, after its style change event: the animations that event created or changed
    // get the update's time as their pending start time, and become ready at the next update.
    void runPendingAnimationsTaskFromHost();
    // Whether the animations of a document without a window need another update from the host (they are running, or
    // have events to send).
    bool needsUpdateFromHost() const;
    // How long from the last update until an animation of such a document needs the next one: zero for one that changes all the
    // time, or when something waits to be done; nothing when only a change of the document or its geometry can make one necessary.
    std::optional<Seconds> timeToNextUpdateFromHost() const;
    // The geometry the host gave for an element changed, and with it perhaps the time of a scroll or view timeline.
    void geometryDidChange() { m_geometryDidChange = true; }
    bool hasProgressBasedTimeline() const;
    // Every scroll and view timeline reads its geometry again, the ones made since the last update too.
    void updateAllScrollTimelines();
    // Whether the host drives the time of this document (it has given it a time with updateAnimationsAndSendEventsFromHost).
    // Such a host renders the document's frames itself, so it stands in for the browsing context the animations need.
    bool isDrivenByHost() const { return !!m_hostCurrentTime; }
    void updateStaleScrollTimelines();
    bool hasProgressBasedScrollDrivenAnimation() const;
    void addPendingAnimation(WebAnimation&);

    std::optional<ReducedResolutionSeconds> currentTime(UseCachedCurrentTime = UseCachedCurrentTime::Yes);
    std::optional<FramesPerSecond> maximumAnimationFrameRate() const { return m_frameRateAligner.maximumFrameRate(); }
    std::optional<Seconds> timeUntilNextTickForAnimationsWithFrameRate(FramesPerSecond) const;

    WEBCORE_EXPORT void suspendAnimations();
    WEBCORE_EXPORT void resumeAnimations();
    bool animationsAreSuspended() const { return m_isSuspended; }

#if ENABLE(THREADED_ANIMATIONS)
    AcceleratedEffectStackUpdater* existingAcceleratedEffectStackUpdater() const LIFETIME_BOUND { return m_acceleratedEffectStackUpdater.get(); }
    void scheduleAcceleratedEffectStackUpdateForTarget(const Styleable&);
    void runPostRenderingUpdateTasks();
#endif

private:

    // The time now: the window's clock when the document has a window, otherwise the last time the host supplied
    // (none before the first update, which leaves the timelines inactive).
    std::optional<ReducedResolutionSeconds> liveCurrentTime() const;
    void cacheCurrentTime(ReducedResolutionSeconds);
    void NODELETE clearCachedCurrentTime();
    void processPendingAnimations();
    bool isPendingTimelineAttachment(const WebAnimation&) const;

    Document& document() const { return m_document; }

#if ENABLE(THREADED_ANIMATIONS)
    std::unique_ptr<AcceleratedEffectStackUpdater> m_acceleratedEffectStackUpdater;
#endif

    Timer m_cachedCurrentTimeClearanceTimer;
    Vector<Ref<ScrollTimeline>> m_updatedScrollTimelines;
    WeakHashSet<AnimationTimeline> m_timelines;
    WeakHashSet<WebAnimation, WeakPtrImplWithEventTargetData> m_pendingAnimations;
    TaskCancellationGroup m_pendingAnimationsProcessingTaskCancellationGroup;
    WeakRef<Document, WeakPtrImplWithEventTargetData> m_document;
    FrameRateAligner m_frameRateAligner;
    Markable<ReducedResolutionSeconds> m_cachedCurrentTime;
    Markable<ReducedResolutionSeconds> m_hostCurrentTime;
    bool m_isSuspended { false };
    bool m_geometryDidChange { false };
};

} // namespace WebCore
