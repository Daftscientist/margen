// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>
#include <optional>
#include <wtf/Forward.h>

namespace WebCore {

class Document;
class DocumentExtension;
class DocumentTimeline;
class Element;
class ElementExtension;
class WebAnimation;
struct GetAnimationsOptions;

// G3 D12: animation as a document extension (AN implements it in animation/DocumentAnimationExtension.cpp).
// The operations are what Document and Element call today on DocumentTimeline,
// AnimationTimelinesController, StyleOriginatedTimelinesController, Styleable and ElementAnimationRareData.
class DOMAnimationLayer {
public:
    virtual ~DOMAnimationLayer() = default;

    // Owns DocumentTimeline, AnimationTimelinesController, StyleOriginatedTimelinesController.
    virtual std::unique_ptr<DocumentExtension> createDocumentExtension(Document&) = 0;
    // Wraps ElementAnimationRareData in ElementRareData's extension slot.
    virtual std::unique_ptr<ElementExtension> createElementExtension(Element&) = 0;

    // document.timeline; null without an animation layer.
    virtual DocumentTimeline* timeline(Document&) = 0;
    virtual Vector<Ref<WebAnimation>> getAnimations(Document&) = 0;
    virtual Vector<Ref<WebAnimation>> getAnimations(Element&, const std::optional<GetAnimationsOptions>&) = 0;

    // Styleable::fromElement(element).elementWasRemoved() (Element, PseudoElement).
    virtual void elementWasRemoved(Element&) = 0;
    // AnimationTimelinesController::detachFromDocument() when the document is torn down.
    virtual void detachFromDocument(Document&) = 0;
    // StyleOriginatedTimelinesController::documentDidResolveStyle().
    virtual void documentDidResolveStyle(Document&) = 0;
    // The animation half of ContentVisibilityDocumentState::updateAnimations: `root` stopped being skipped
    // content, so for every style-originated animation whose owning element is a shadow-including descendant of
    // `root` (WebAnimation::instances() order), its timeline's animationTimingDidChange(animation) runs. The
    // skipped-state guard (was skipped and no longer is) stays in the caller (D2). Different from
    // elementWasRemoved (cancels) and documentDidResolveStyle (whole document, after resolution). Null: no
    // animations, nothing to do. AN implements it.
    virtual void contentVisibilityDidRevealSubtree(const Element& root) = 0;
};

} // namespace WebCore
