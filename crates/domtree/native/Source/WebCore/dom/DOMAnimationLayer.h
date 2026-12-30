// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "ComputedStyleHandle.h"
#include <memory>
#include <optional>
#include <wtf/Forward.h>

namespace WebCore {

class CSSStyleSheet;
class Document;
class DocumentExtension;
class DocumentTimeline;
class Element;
class ElementExtension;
class ShadowRoot;
class StyledElement;
class WebAnimation;
struct GetAnimationsOptions;

namespace Style {
struct PseudoElementIdentifier;
struct ResolutionContext;
}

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

    // P0b (AN): Document::matchingAnimations and Element::getAnimations reach the animation list through the
    // three getAnimations operations above and below; these are the other operations dom code still performs on
    // animation types today.
    // ShadowRoot::getAnimations(): the document's animations whose target is contained in `shadowRoot` (the same
    // pending style and layout update as getAnimations(Document&)).
    virtual Vector<Ref<WebAnimation>> getAnimations(ShadowRoot&) = 0;
    // Document::keyframesRuleDidChange(name): every relevant CSS animation named `name` whose owning element is
    // connected to `document` is told its keyframes rule changed.
    virtual void keyframesRuleDidChange(Document&, const String& name) = 0;
    // Element::removeFromTopLayer(): the declarative (style-originated) animations of the ::backdrop of `element`,
    // if it has a backdrop renderer, are cancelled and the named timelines of that pseudo-element unregistered
    // (Styleable::fromRenderer(backdrop)->cancelStyleOriginatedAnimations()). Called while `element` is still in
    // the document's top layer list, which Styleable::fromRenderer relies on.
    virtual void cancelBackdropAnimations(Element&) = 0;

    // P0b (G4 P9): the two Styleable notifications whose bodies read animation types. Styleable (cssstyle) keeps
    // the member functions Scope calls, and reaches the animation runtime only through here.
    // Styleable::viewportSizeDidChange(): every animation of the styleable whose keyframes use viewport units is
    // told its keyframes changed (CSS animations through keyframesRuleDidChange, others recompute at the next
    // opportunity). Returns whether any animation was notified. Null layer: false.
    virtual bool viewportSizeDidChange(Element&, const std::optional<Style::PseudoElementIdentifier>&) = 0;
    // Styleable::queryContainerDidChange(): the same for keyframes that use container units; no result.
    virtual void queryContainerDidChange(Element&, const std::optional<Style::PseudoElementIdentifier>&) = 0;

    // P0b (G4 cssstyle): CustomPropertyRegistry::notifyAnimationsOfCustomPropertyRegistration(). Registering or
    // unregistering the custom property `name` (@property, CSS.registerProperty) tells every keyframe effect whose
    // target is in `document` that the registration changed (WebAnimation::instances() order), so that it re-reads
    // its keyframes with the new syntax. Without animations there is nothing to tell: the null layer and any layer
    // that has no animations keep this default, which does nothing.
    virtual void customPropertyRegistrationDidChange(Document&, const AtomString& /* name */) { }

    // Style resolution without a render tree (the style crate's renderer-free update driver) has no style tree resolver
    // to run the animation steps of a style change event. It hands every style it resolves for an element, or one of
    // its pseudo-elements, here with the context it resolved it in, and keeps the style returned: the layer updates the
    // CSS transitions and CSS animations of the element and applies its animations to the style. Without animations
    // (the null layer) the style is returned unchanged.
    virtual ComputedStyleHandle animateRendererFreeStyle(Element&, const std::optional<Style::PseudoElementIdentifier>&, ComputedStyleHandle&& style, const Style::ResolutionContext&)
    {
        return ComputedStyleHandle { style.release() };
    }

    // Where a style that has just come into a document, or changed in it, can name a transition, an animation or a timeline. A layer
    // that animates the styles of a document without a render tree asks once whether the document names one. After that these
    // notices say what is new, so that it does not search the whole document again after every change.
    // The inline style of a connected element was set or changed, or the element was inserted with one.
    virtual void inlineStyleDidChange(StyledElement&) { }
    // The active style sheets of the document or of one of its shadow trees are others now, or their rules changed.
    virtual void activeStyleSheetsDidChange(Document&, const Vector<Ref<CSSStyleSheet>>&) { }
    // A shadow tree came into the document, perhaps with style sheets that were active in it before.
    virtual void shadowRootWasInserted(ShadowRoot&) { }
};

} // namespace WebCore
