// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "DOMAnimationLayer.h"
#include "DocumentExtension.h"
#include "ElementAnimationRareData.h"
#include "PseudoElementIdentifier.h"
#include <memory>
#include <optional>
#include <wtf/HashMap.h>
#include <wtf/ReducedResolutionSeconds.h>
#include <wtf/RefPtr.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/WeakHashSet.h>
#include <wtf/WeakRef.h>

namespace WebCore {

class AnimationEffect;
class AnimationTimelinesController;
class CSSStyleSheet;
class ContainerNode;
class Document;
class DocumentTimeline;
class Element;
class KeyframeEffect;
class StyleOriginatedTimelinesController;
class StyleProperties;
class WeakPtrImplWithEventTargetData;

// G3 D12: document animation state owned by Document's Animation extension slot.
class DocumentAnimationExtension final : public DocumentExtension {
    WTF_MAKE_TZONE_ALLOCATED(DocumentAnimationExtension);
public:
    explicit DocumentAnimationExtension(Document&);
    ~DocumentAnimationExtension() override;

    // Document::timeline(): created on first use.
    DocumentTimeline& timeline();
    DocumentTimeline* existingTimeline() const { return m_timeline.get(); }

    AnimationTimelinesController* timelinesController() const { return m_timelinesController.get(); }
    AnimationTimelinesController& ensureTimelinesController();
    bool hasProgressBasedScrollDrivenAnimation() const;

    StyleOriginatedTimelinesController* styleOriginatedTimelinesController() const { return m_styleOriginatedTimelinesController.get(); }
    StyleOriginatedTimelinesController& ensureStyleOriginatedTimelinesController();

    // The document is being torn down: the controller detaches its timelines and cancels its pending task, then
    // the document timeline is released (the two statements Document runs in that order).
    void detachFromDocument();
    // StyleOriginatedTimelinesController::documentDidResolveStyle(), if the controller exists.
    void documentDidResolveStyle();

    // D1 installs both slot resolvers together. Existing returns null for an absent slot; ensure creates it
    // through createDocumentExtension and returns non-null (DocumentExtension's contract). Ensuring requires
    // registration; existing-state queries never create a slot or call Document's forwarding accessors.
    using Resolver = DocumentAnimationExtension* (*)(Document&);
    static void setResolvers(Resolver existing, Resolver ensure);
    static DocumentAnimationExtension* resolve(Document&);

    // Shared accessors used by Document, animation and style callers.
    static DocumentTimeline& timeline(Document&);
    static AnimationTimelinesController& ensureTimelinesController(Document&);
    static StyleOriginatedTimelinesController& ensureStyleOriginatedTimelinesController(Document&);
    static DocumentTimeline* existingTimeline(Document&);
    static AnimationTimelinesController* timelinesController(Document&);
    static StyleOriginatedTimelinesController* styleOriginatedTimelinesController(Document&);

    // Whether style that no style composer drives runs the document's animations. It does unless the program that made the
    // document turned it off (a window whose engines do not include Animations): then CSS animations and transitions are
    // computed values only, as they are without an animation layer.
    static bool runsAnimations(Document&);
    static void setRunsAnimations(Document&, bool);

    // Whether a layout is made from the document's styles and kept while they do not change. No by default: an animation
    // then only discards the styles that it changes, of its target and what is in it, and nothing hears of that.
    static bool keepsLayout(Document&);
    static void setKeepsLayout(Document&, bool);

    // A style change event for the whole document. Resolving a style is what starts and stops CSS animations and transitions.
    // The style composer does it in the document's style update. A document that no composer drives (isRendererFree()) has no
    // style update, whether a program built a render tree for it or not: there it is the computed style of every element that is
    // not in a display: none subtree, and of its pseudo-elements, resolved where it is missing or out of date.
    static void resolveStyle(Document&);

    // The style change event a member of an animation makes before it answers, so that the answer is that of the style as it
    // is now: the above, but in a document that no composer drives only when a host moves its time and a style can have changed
    // since the last one.
    static void updateStyle(Document&);
    // Whether a style can have changed since the last such event, in a document that gets them from here: the next style that is
    // read begins one. The style composer makes the events of the documents it drives.
    static bool styleChangeEventIsDue(Document&);
    // Whether a style of the document names a transition, an animation or a timeline. While none does, reading the style of an
    // element is no event for the others: there is nothing that could start, and a large document would be resolved for each
    // read. One order differs from a browser for it: a value changes, only another element is read, and the first transition of the
    // document arrives with a second value. It starts from the value of the last event (docs/DECISIONS.md, "animtimeline: what it
    // reads, and what it leaves to others").
    // The first question searches the whole document. After that the DOM and the style layer say which inline styles and style
    // sheets are new or changed (DOMAnimationLayer), and only those are searched. The answer yes is kept.
    static bool mayHaveStyleOriginatedAnimations(Document&);
    // How many rules and inline styles were searched for the answer so far.
    static uint64_t searchedStyleCount(Document&);
    // The event, and the style of the element whose style was read; null if the element is not in the document any more.
    static ComputedStyleHandle resolveStyleOfDocumentAndElement(Element&);
    // One rendering update of a document without a window, at the time its host gives: the timelines and animations move there and
    // their events are sent, then the style is resolved. The scroll and view timelines, and the animations that need the size of a
    // box, look at the geometry again after that, as the layout may only be known then.
    static void updateFromHost(Document&, ReducedResolutionSeconds);
    // The host gave an element other geometry (setHostBox(), setHostScrollContainer()).
    static void geometryDidChange(Document&);
    static void effectDependsOnReferenceBox(Document&, KeyframeEffect&);

    // An animation changed the style of its target, and with it what the next style change event finds.
    static void animatedStyleDidChange(Document&);

    // An element without animations keeps the after-change style it inherits (Element::lastStyleChangeEventStyle()) for the
    // starting styles of its descendants, until the style change event is over.
    static void didInheritAfterChangeStyle(Element&);

private:
    friend class DocumentAnimationLayer;

    // The answer of mayHaveStyleOriginatedAnimations(); Unknown until the document was searched.
    enum class StylesNameAnimation : uint8_t { Unknown, No, Yes };
    // The document's extension when it was searched and no style named an animation: then a new style may change the answer.
    static DocumentAnimationExtension* extensionToSearchNewStyles(Document&);
    // Each notes the answer when it is yes, and returns whether it is.
    bool searchStyle(const StyleProperties&);
    bool searchStyleSheets(const Vector<Ref<CSSStyleSheet>>&);
    bool searchInlineStyles(ContainerNode& root);

    void forgetInheritedAfterChangeStyles();
    bool invalidateEffectsWithChangedReferenceBox();
    static DocumentAnimationExtension& ensure(Document&);
    WeakRef<Document, WeakPtrImplWithEventTargetData> m_document;
    RefPtr<DocumentTimeline> m_timeline;
    const std::unique_ptr<AnimationTimelinesController> m_timelinesController;
    const std::unique_ptr<StyleOriginatedTimelinesController> m_styleOriginatedTimelinesController;
    bool m_runsAnimations { true };
    bool m_keepsLayout { false };
    bool m_isResolvingStyle { false };
    // How often the document's computed styles had been discarded at the last style change event made here.
    std::optional<uint64_t> m_resolvedStyleGeneration;
    StylesNameAnimation m_stylesNameAnimation { StylesNameAnimation::Unknown };
    uint64_t m_searchedStyleCount { 0 };
    Vector<WeakPtr<Element, WeakPtrImplWithEventTargetData>> m_elementsWithInheritedAfterChangeStyle;
    WeakHashSet<AnimationEffect> m_effectsThatDependOnReferenceBox;
};

// G3 D12: the animation data of an element, hung off ElementRareData's extension slot
// (ElementExtensionSlot::Animation). One ElementAnimationRareData per pseudo-element identifier, as
// ElementRareData::m_animationRareData holds them today; destroyed with the element's rare data.
class ElementAnimationExtension final : public ElementExtension {
    WTF_MAKE_TZONE_ALLOCATED(ElementAnimationExtension);
public:
    ElementAnimationExtension();
    ~ElementAnimationExtension() override;

    bool hasAnimationRareData() const { return !m_animationRareData.isEmpty(); }
    ElementAnimationRareData* animationRareData(const std::optional<Style::PseudoElementIdentifier>&) const LIFETIME_BOUND;
    ElementAnimationRareData& ensureAnimationRareData(const std::optional<Style::PseudoElementIdentifier>&) LIFETIME_BOUND;

    // registerAnimationLayer() installs the existing-slot resolver. A missing slot means no animation data.
    using Resolver = ElementAnimationExtension* (*)(const Element&);
    static void setResolver(Resolver);
    static ElementAnimationExtension* resolve(const Element&);

    // In a document without a style composer, the style the animation layer last produced for the element or one of its pseudo-elements
    // (animations applied): the before-change style of its next style change event, which a renderer holds otherwise.
    // Kept apart from the animation data so that an element without animations does not look as if it may have some.
    std::unique_ptr<const Style::ComputedStyle> takeRendererFreeStyle(const std::optional<Style::PseudoElementIdentifier>&);
    void setRendererFreeStyle(const std::optional<Style::PseudoElementIdentifier>&, std::unique_ptr<const Style::ComputedStyle>&&);
    // The element is not displayed any more: like one whose renderers are gone, it and its pseudo-elements have no
    // before-change style when they are displayed again.
    void clearRendererFreeStyles() { m_rendererFreeStyles.clear(); }

    // Copies, for loops that change what they look at. The element itself is the identifier that is not there.
    Vector<std::optional<Style::PseudoElementIdentifier>> animatedPseudoElements() const;
    Vector<Style::PseudoElementIdentifier> pseudoElementsWithRendererFreeStyle() const;

private:
    HashMap<std::optional<Style::PseudoElementIdentifier>, std::unique_ptr<ElementAnimationRareData>> m_animationRareData;
    HashMap<std::optional<Style::PseudoElementIdentifier>, std::unique_ptr<const Style::ComputedStyle>> m_rendererFreeStyles;
};

// G3 D12: the animation layer as dom sees it (DOMLayerRegistry::animation()). Every operation is the code
// Document, Element, ShadowRoot, PseudoElement and ContentVisibilityDocumentState run on animation types today,
// in the same order. Registered by registerAnimationLayer().
class DocumentAnimationLayer final : public DOMAnimationLayer {
public:
    static DocumentAnimationLayer& singleton();

    std::unique_ptr<DocumentExtension> createDocumentExtension(Document&) final;
    std::unique_ptr<ElementExtension> createElementExtension(Element&) final;
    DocumentTimeline* timeline(Document&) final;
    Vector<Ref<WebAnimation>> getAnimations(Document&) final;
    Vector<Ref<WebAnimation>> getAnimations(Element&, const std::optional<GetAnimationsOptions>&) final;
    void elementWasRemoved(Element&) final;
    void detachFromDocument(Document&) final;
    void documentDidResolveStyle(Document&) final;
    void contentVisibilityDidRevealSubtree(const Element& root) final;
    Vector<Ref<WebAnimation>> getAnimations(ShadowRoot&) final;
    void keyframesRuleDidChange(Document&, const String& name) final;
    void cancelBackdropAnimations(Element&) final;
    bool viewportSizeDidChange(Element&, const std::optional<Style::PseudoElementIdentifier>&) final;
    void queryContainerDidChange(Element&, const std::optional<Style::PseudoElementIdentifier>&) final;
    void customPropertyRegistrationDidChange(Document&, const AtomString& name) final;
    ComputedStyleHandle animateRendererFreeStyle(Element&, const std::optional<Style::PseudoElementIdentifier>&, ComputedStyleHandle&&, const Style::ResolutionContext&) final;
    void inlineStyleDidChange(StyledElement&) final;
    void activeStyleSheetsDidChange(Document&, const Vector<Ref<CSSStyleSheet>>&) final;
    void shadowRootWasInserted(ShadowRoot&) final;

    // Whether a style that no style composer drives is being animated (animateRendererFreeStyle): the animations it creates or
    // updates must not discard the computed styles being resolved.
    static bool isAnimatingRendererFreeStyle();
};

} // namespace WebCore
