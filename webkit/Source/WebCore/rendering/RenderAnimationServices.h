// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "AnimationRenderServices.h"

namespace WebCore {

// The render tree's answers to the animation runtime (AnimationRenderServices, in the animtimeline crate): boxes and
// their styles, layout, the compositing of accelerated animations and the scroll geometry of scroll and view timelines.
// The bodies are the render tree code the animation classes ran themselves before the runtime moved below rendering.
class RenderAnimationServices final : public AnimationRenderServices {
public:
    bool hasBox(const Styleable&) const final;
    bool isBeingRendered(const Styleable&) const final;
    const Style::ComputedStyle* boxStyle(const Styleable&) const final;
    std::optional<LayoutSize> borderBoxSize(const Styleable&) const final;
    std::optional<TransformOperationData> transformOperationData(const Styleable&) const final;
    bool isSkippedContent(const Element&) const final;
    bool hasBackdropBox(const Element&) const final;
    bool isAncestorContainerOfAnchors(const Styleable&) const final;

    bool forceLayout(const Styleable&) final;
    void transformAnimationDidFinish(const Styleable&) final;

    bool isComposited(const Styleable&) const final;
    bool startAcceleratedAnimation(const Styleable&, double timeOffset, KeyframeEffect&, const BlendingKeyframes&) final;
    void pauseAcceleratedAnimation(const Styleable&, double timeOffset, const BlendingKeyframes&) final;
    void endAcceleratedAnimation(const Styleable&, const BlendingKeyframes&) final;
    void transformRelatedPropertyDidChange(const Styleable&) final;

    RefPtr<Element> nearestScrollContainer(const Styleable&) const final;
    std::optional<AnimationScrollOffsets> scrollOffsets(const Element& source) const final;
    std::optional<ViewTimelineSubjectGeometry> viewTimelineSubjectGeometry(const Styleable& subject, bool isVertical) const final;
};

// Installs the render tree's answers (registerEngineDOMLayers(), after the animation layer).
void registerRenderAnimationServices();

} // namespace WebCore
