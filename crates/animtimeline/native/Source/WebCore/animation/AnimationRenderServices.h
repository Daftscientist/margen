// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <optional>
#include <wtf/FastMalloc.h>
#include <wtf/Forward.h>
#include <wtf/RefPtr.h>
#include <WebCore/FloatPoint.h>
#include <WebCore/FloatRect.h>
#include <WebCore/FloatSize.h>
#include <WebCore/LayoutSize.h>
#include <WebCore/TransformOperationData.h>

namespace WebCore {

class BlendingKeyframes;
class Element;
class KeyframeEffect;
struct Styleable;

namespace Style {
class ComputedStyle;
}

// The sticky positioning of a box between a view timeline's subject and its scroll container: the parts of the render
// tree's sticky position constraints (StickyPositionViewportConstraints) that view timelines read.
struct AnimationStickyConstraints {
    bool anchorsTop { false };
    bool anchorsBottom { false };
    bool anchorsLeft { false };
    bool anchorsRight { false };
    FloatRect containingBlockRect;
    FloatRect stickyBoxRect;
    float topOffset { 0 };
    float bottomOffset { 0 };
    float leftOffset { 0 };
    float rightOffset { 0 };
};

// The scroll position of a scroll timeline's source, in the pixels of the layout: CSS pixels times the zoom.
struct AnimationScrollOffsets {
    FloatPoint scrollOffset;
    FloatPoint maximumScrollOffset;
};

// The scroll container a program that draws a document itself says an element is, as the element's CSSOM View members would: the
// scroll position (scrollLeft and scrollTop, so zero or less along an axis that scrolls backwards), the size of the padding box
// that scrolls (clientWidth and clientHeight) and the size of the content (scrollWidth and scrollHeight), in CSS pixels.
struct HostScrollContainer {
    FloatPoint scrollPosition;
    FloatSize clientSize;
    FloatSize scrollSize;

    bool operator==(const HostScrollContainer&) const = default;
};

// What a view timeline measures along its axis: the scroll position and visible size of the subject's scroll
// container, and the subject's offset from the container's padding box (positioning included, transforms and sticky
// offsets left out) and size, in the pixels of the layout. (This class cannot leave the sticky offset out of a box it takes
// from a layout.)
struct ViewTimelineSubjectGeometry {
    float scrollOffset { 0 };
    float maximumScrollOffset { 0 };
    float scrollContainerSize { 0 };
    float subjectOffset { 0 };
    float subjectSize { 0 };
    // The style of the scroll container's box, for its scroll padding and zoom. Valid until the render tree changes.
    const Style::ComputedStyle* scrollContainerStyle { nullptr };
    // The sticky positioned box between the subject and the scroll container, if there is one.
    std::optional<AnimationStickyConstraints> stickyConstraints;
};

// What the animation runtime asks of the render tree: whether an animation target (an element or pseudo-element) has a
// box and how big it is, scroll positions for scroll and view timelines, forcing layout, and the compositor operations
// of accelerated animations. The render tree sits above the runtime, so it answers through this interface: the integrated
// engine installs its implementation (RenderAnimationServices, in rendering/) with setAnimationRenderServices().
//
// Without an installed implementation this class itself answers. Nothing is composited (no animation runs accelerated), and
// animations run on style alone: their values are applied when style is resolved
// (DocumentAnimationLayer::animateRendererFreeStyle). Geometry comes from the first of these that knows it:
//  - the program, which may say where an element's box is and how far a scroll container is scrolled (setHostBox(),
//    setHostScrollContainer()). A program that lays out or scrolls a document itself does.
//  - the layout of the document, when it has a render tree: through the DOM's own questions about geometry
//    (DocumentLayoutQueries), as of the last layout.
// With neither, an element has no size, and scroll and view timelines are inactive.
class AnimationRenderServices {
public:
    virtual ~AnimationRenderServices() = default;

    // The installed services, or the box-less defaults of this class.
    static AnimationRenderServices& singleton();

    // Boxes.

    // Whether the target has a box (a renderer). Without installed services the answer comes from the styles that exist: an element
    // whose style is not resolved yet may have one.
    virtual bool hasBox(const Styleable&) const;
    // Whether the target is being rendered (HTML's definition: it has a box). Without installed services the answer comes
    // from style: a connected element that is not display: none or display: contents, in no display: none subtree.
    virtual bool isBeingRendered(const Styleable&) const;
    // The style the target's box has (renderer style: the animated style of the last style update), or null.
    virtual const Style::ComputedStyle* boxStyle(const Styleable&) const { return nullptr; }
    // The size of the border box of the target's box when it is a block-level or replaced box (a RenderBox), which
    // transform blending uses as the reference box.
    virtual std::optional<LayoutSize> borderBoxSize(const Styleable&) const;
    // The reference box data that transforms of the target resolve against, when the target has such a box.
    virtual std::optional<TransformOperationData> transformOperationData(const Styleable&) const;
    // Whether the element's box is skipped content (content-visibility).
    virtual bool isSkippedContent(const Element&) const { return false; }
    // Whether the element has a ::backdrop box (only an element in the top layer does).
    virtual bool hasBackdropBox(const Element&) const { return false; }
    // Whether the target's box contains the box of an anchor of anchor positioning.
    virtual bool isAncestorContainerOfAnchors(const Styleable&) const { return false; }

    // Layout.

    // Lays the document out now if the target has a box in a render tree that has a view. Returns whether it did.
    virtual bool forceLayout(const Styleable&) { return false; }
    // An animation of a transform-related property of the target finished: a scrolled scroll container around it
    // re-clamps its scroll offset to the scrollable overflow without the transform.
    virtual void transformAnimationDidFinish(const Styleable&) { }

    // Compositing (accelerated animations).

    // Whether the target's box has its own compositing layer.
    virtual bool isComposited(const Styleable&) const { return false; }
    // Starts running `effect` on the target's compositing layer, `timeOffset` seconds into its active interval, with
    // `keyframes` (the effect's own, or with its implicit keyframes filled in). Returns whether it started.
    virtual bool startAcceleratedAnimation(const Styleable&, double /* timeOffset */, KeyframeEffect&, const BlendingKeyframes&) { return false; }
    virtual void pauseAcceleratedAnimation(const Styleable&, double /* timeOffset */, const BlendingKeyframes&) { }
    virtual void endAcceleratedAnimation(const Styleable&, const BlendingKeyframes&) { }
    virtual void transformRelatedPropertyDidChange(const Styleable&) { }

    // Scrolling (scroll and view timelines).

    // The element of the nearest ancestor box of the target that is a scroll container (the document element for the
    // viewport), or null.
    virtual RefPtr<Element> nearestScrollContainer(const Styleable&) const;
    // The scroll position of `source` when its box is a scroll container (or it is the document's scrolling element).
    virtual std::optional<AnimationScrollOffsets> scrollOffsets(const Element& /* source */) const;
    // The geometry a view timeline of `subject` measures along the vertical axis (`isVertical`) or the horizontal one.
    virtual std::optional<ViewTimelineSubjectGeometry> viewTimelineSubjectGeometry(const Styleable& /* subject */, bool /* isVertical */) const;
};

// The geometry the program gives for an element of a document it lays out or scrolls itself; std::nullopt takes it back. The box is
// the border box, placed in the padding box of its scroll container as if nothing were scrolled, transformed or stuck. Both are used
// from the next update of the document's animations on.
void setHostScrollContainer(Element&, std::optional<HostScrollContainer>&&);
void setHostBox(Element&, std::optional<FloatRect>&&);

// Installs the render tree's implementation, once, before the first document animates. The object lives as long as
// the process.
WEBCORE_EXPORT void setAnimationRenderServices(AnimationRenderServices&);

} // namespace WebCore
