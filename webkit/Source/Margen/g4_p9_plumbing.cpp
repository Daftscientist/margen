// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
// Internal G4 P9 check: pure interpolation (box-dependent transform blending through plain reference-box inputs),
// stable Styleable identity, the compose renderer mapping (StyleableRenderAdapter) and the animation coordinator
// (transitions, CSS animations, pseudo-element animations, scroll/view timelines, view-transition capture,
// viewport/container notifications through the DOM animation layer). Every integrated assertion fails if the
// corresponding switch (KeyframeEffect::referenceBoxSize, a coordinator operation, the renderer mapping or the
// layer notification) is broken. Build and run margen_g4_p9_plumbing.

#include "config.h"
#include "margen/margen.h"
#include "AnimationTimeline.h"
#include "CSSAnimation.h"
#include "CSSTransition.h"
#include "ContainerNodeInlines.h"
#include "DOMAnimationLayer.h"
#include "DOMLayerRegistry.h"
#include "Document.h"
#include "DocumentAnimationExtension.h"
#include "DocumentInlines.h"
#include "ElementInlines.h"
#include "HTMLElement.h"
#include "HTMLNames.h"
#include "KeyframeEffect.h"
#include "KeyframeEffectStack.h"
#include "LayoutRect.h"
#include "LayoutSize.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "Page.h"
#include "PseudoElement.h"
#include "PseudoElementIdentifier.h"
#include "RenderBox.h"
#include "RenderElement.h"
#include "ScrollTimeline.h"
#include "StyleAnimationCoordinator.h"
#include "StyleAnimationInputs.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleInterpolation.h"
#include "StyleInterpolationInputsClient.h"
#include "StyleTransform.h"
#include "Styleable.h"
#include "StyleableInlines.h"
#include "StyleableRenderAdapter.h"
#include "TransformationMatrix.h"
#include "ViewTimeline.h"
#include "WebAnimation.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <unordered_set>
#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); std::exit(1); } } while (false)

using namespace WebCore;
using AnimationIntegration::StyleAnimationCoordinator;
using RenderingIntegration::StyleableRenderAdapter;

static Document* documentForURL(const char* url)
{
    Document* result = nullptr;
    Page::forEachPage([&](Page& corePage) {
        auto* frame = corePage.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8(url)) {
            CHECK(!result);
            result = frame->document();
        }
    });
    return result;
}

static bool near(double a, double b, double epsilon = 1e-4) { return std::fabs(a - b) <= epsilon; }

static size_t relevantAnimationCount(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier = { })
{
    size_t count = 0;
    if (auto* animations = element.animations(pseudoElementIdentifier)) {
        for (auto& animation : *animations)
            count += animation->isRelevant();
    }
    return count;
}

static TransformationMatrix applied(const Style::ComputedStyle& style, const FloatSize& box)
{
    TransformationMatrix matrix;
    style.transform().apply(matrix, box, Style::ZoomFactor::none());
    return matrix;
}

static bool sameMatrix(const TransformationMatrix& a, const TransformationMatrix& b)
{
    return near(a.m11(), b.m11()) && near(a.m12(), b.m12()) && near(a.m21(), b.m21()) && near(a.m22(), b.m22())
        && near(a.m41(), b.m41()) && near(a.m42(), b.m42()) && near(a.m33(), b.m33()) && near(a.m44(), b.m44());
}

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    auto page = engine->createPage("g4-p9-plumbing", 800, 600);
    CHECK(page);
    CHECK(page->loadHTML("<!doctype html><style>"
        "@keyframes shift { from { transform: translateX(50%) } to { transform: rotate(90deg) } }"
        "@keyframes pulse { from { opacity: .2 } to { opacity: .8 } }"
        "@keyframes vwk { from { width: 10vw } to { width: 50vw } }"
        "@keyframes cqk { from { width: 10cqw } to { width: 50cqw } }"
        "#box { width: 200px; height: 100px; animation: shift 10s linear -5s paused }"
        "#from, #to, #zero, #zeroscale { width: 200px; height: 100px }"
        "#from { transform: translateX(50%) }"
        "#to { transform: rotate(90deg) }"
        "#zeroscale { transform: matrix(0, 0, 0, 0, 0, 0) }"
        "#scale { width: 200px; height: 100px; transform: scale(2) }"
        "#o1 { opacity: .25 } #o2 { opacity: .5 }"
        "#zero { opacity: 0 }"
        "#pulse { animation: pulse 2s infinite }"
        "#zeroanim { opacity: 0; animation: pulse 2s infinite }"
        "#pb::before { content: ''; display: block; height: 5px; animation: pulse 1s infinite }"
        "#vw { animation: vwk 1s infinite }"
        "#cq { container-type: inline-size; width: 300px }"
        "#cqchild { animation: cqk 1s infinite }"
        "#trans, #trans2 { opacity: 1; transition: opacity 1s linear }"
        "#trans.go, #trans2.go { opacity: 0 }"
        "#scroller { scroll-timeline: --st block; overflow: scroll; width: 100px; height: 50px }"
        "#scrolled { height: 500px; animation: pulse 1s linear; animation-timeline: --st }"
        "#subject { view-timeline: --vt block; height: 20px }"
        "#viewed { height: 10px; animation: pulse 1s linear; animation-timeline: --vt }"
        "</style>"
        "<div id=box></div><div id=from></div><div id=to></div><div id=zero></div><div id=zeroscale></div><div id=scale></div>"
        "<div id=o1></div><div id=o2></div>"
        "<div id=pulse></div><div id=zeroanim></div><div id=pb></div><div id=vw></div>"
        "<div id=cq><div id=cqchild></div></div>"
        "<div id=trans></div><div id=trans2></div>"
        "<div id=scroller><div id=scrolled></div></div>"
        "<div id=subject><div id=viewed></div></div>", "http://app.test/g4-p9"));
    page->layout();
    RefPtr document = documentForURL("http://app.test/g4-p9");
    CHECK(document);

    auto element = [&](const char* id) -> Ref<Element> {
        RefPtr result = document->getElementById(AtomString::fromUTF8(id));
        CHECK(result);
        return result.releaseNonNull();
    };
    auto box = element("box");
    auto fromElement = element("from");
    auto toElement = element("to");
    CHECK(box->renderer() && fromElement->renderer() && toElement->renderer());

    // ---- 1. Pure interpolation: no renderer, no animation runtime. -------------------------------------------
    const auto& fromStyle = fromElement->renderer()->style();
    const auto& toStyle = toElement->renderer()->style();
    {
        // translateX(50%) blended with rotate(90deg): the function lists have no common prefix, so the matrices are
        // blended with percentages resolved against the reference box. The box is a plain input.
        auto blendTransform = [&](std::optional<LayoutSize> boxSize, double progress, CompositeOperation composite = CompositeOperation::Replace, const Style::ComputedStyle* from = nullptr, const Style::ComputedStyle* to = nullptr) {
            Style::StyleAnimationInputs inputs;
            inputs.referenceBoxSize = boxSize;
            inputs.currentStyle = from ? from : &fromStyle;
            Style::Interpolation::InputsClient client(document.get(), inputs);
            auto destination = Style::ComputedStyle::clone(from ? *from : fromStyle);
            Style::Interpolation::interpolate(CSSPropertyTransform, destination, from ? *from : fromStyle, to ? *to : toStyle, progress, composite, client);
            return destination;
        };

        auto blended200 = blendTransform(LayoutSize(200, 100), 0.5);
        TransformationMatrix expected;
        {
            TransformationMatrix fromMatrix = applied(fromStyle, FloatSize(200, 100));
            TransformationMatrix toMatrix = applied(toStyle, FloatSize(200, 100));
            toMatrix.blend(fromMatrix, 0.5, CompositeOperation::Replace);
            expected = toMatrix;
        }
        CHECK(sameMatrix(applied(blended200, FloatSize(200, 100)), expected));
        // The translation comes from the 50% of the 200px reference box: a different box gives a different result,
        // and the absent box (no renderer) is the empty size, so 50% resolves to zero.
        auto blended400 = blendTransform(LayoutSize(400, 100), 0.5);
        auto blendedNoBox = blendTransform(std::nullopt, 0.5);
        CHECK(!sameMatrix(applied(blended400, FloatSize(400, 100)), applied(blended200, FloatSize(200, 100))));
        CHECK(!sameMatrix(applied(blendedNoBox, FloatSize(0, 0)), applied(blended200, FloatSize(200, 100))));
        CHECK(sameMatrix(applied(blendedNoBox, FloatSize(0, 0)), applied(blendTransform(LayoutSize(0, 0), 0.5), FloatSize(0, 0))));
        CHECK(std::fabs(applied(blended200, FloatSize(200, 100)).m41()) > 10);
        CHECK(std::fabs(applied(blendedNoBox, FloatSize(0, 0)).m41()) < 1e-6);

        // Noninvertible matrix: discrete fallback (the pair is not matrix-blended).
        auto zeroScale = element("zeroscale");
        auto scale = element("scale");
        const auto& zeroStyle = zeroScale->renderer()->style();
        const auto& scaleStyle = scale->renderer()->style();
        auto low = blendTransform(LayoutSize(200, 100), 0.25, CompositeOperation::Replace, &zeroStyle, &scaleStyle);
        auto high = blendTransform(LayoutSize(200, 100), 0.75, CompositeOperation::Replace, &zeroStyle, &scaleStyle);
        CHECK(near(applied(low, FloatSize(200, 100)).m11(), 0));
        CHECK(near(applied(high, FloatSize(200, 100)).m11(), 2));

        // Additive composite: the lists concatenate.
        auto added = blendTransform(LayoutSize(200, 100), 1, CompositeOperation::Add);
        TransformationMatrix addedExpected = applied(fromStyle, FloatSize(200, 100));
        addedExpected.multiply(applied(toStyle, FloatSize(200, 100)));
        CHECK(sameMatrix(applied(added, FloatSize(200, 100)), addedExpected));

        // Accumulative iteration on a scalar property: accumulates the iteration value.
        auto o1 = element("o1");
        auto o2 = element("o2");
        Style::StyleAnimationInputs scalarInputs;
        scalarInputs.currentStyle = &o1->renderer()->style();
        Style::Interpolation::InputsClient scalarClient(document.get(), scalarInputs);
        auto opacityDestination = Style::ComputedStyle::clone(o1->renderer()->style());
        Style::Interpolation::interpolate(CSSPropertyOpacity, opacityDestination, o1->renderer()->style(), o2->renderer()->style(), 0.5, CompositeOperation::Replace, scalarClient);
        CHECK(opacityDestination.opacity() == Style::Opacity(0.375f));
        Style::Interpolation::interpolate(CSSPropertyOpacity, opacityDestination, o1->renderer()->style(), o2->renderer()->style(), 1, CompositeOperation::Add, scalarClient);
        CHECK(opacityDestination.opacity() == Style::Opacity(0.75f));
    }

    // ---- 2. The integrated animation reads the live box (KeyframeEffect::referenceBoxSize). ------------------
    {
        CHECK(relevantAnimationCount(box) == 1);
        auto boxRenderer = dynamicDowncast<RenderBox>(box->renderer());
        CHECK(boxRenderer);
        CHECK(boxRenderer->borderBoxSize() == LayoutSize(200, 100));
        // The first style resolution runs before the renderer has a box: the animation blends against the empty
        // size (the no-box branch of the reference-box input), so 50% resolves to no translation.
        CHECK(near(applied(box->renderer()->style(), FloatSize(200, 100)).m41(), 0));
        // A later style update sees the laid-out box. Paused at 50% (negative delay), the animated style is then
        // the same blend as the pure computation with the border-box size of that box, not the empty-box blend.
        box->setAttributeWithoutSynchronization(HTMLNames::styleAttr, AtomString("margin-left: 1px"_s));
        page->layout();
        CHECK(boxRenderer == dynamicDowncast<RenderBox>(box->renderer()));
        CHECK(boxRenderer->borderBoxSize() == LayoutSize(200, 100));
        Style::StyleAnimationInputs inputs;
        inputs.referenceBoxSize = boxRenderer->borderBoxSize();
        inputs.currentStyle = &fromStyle;
        Style::Interpolation::InputsClient client(document.get(), inputs);
        auto expectedStyle = Style::ComputedStyle::clone(fromStyle);
        Style::Interpolation::interpolate(CSSPropertyTransform, expectedStyle, fromStyle, toStyle, 0.5, CompositeOperation::Replace, client);
        auto animatedMatrix = applied(box->renderer()->style(), FloatSize(200, 100));
        CHECK(sameMatrix(animatedMatrix, applied(expectedStyle, FloatSize(200, 100))));
        CHECK(std::fabs(animatedMatrix.m41()) > 10);

        auto boxStyleable = Styleable::fromElement(box);
        auto animatedStyle = AnimationIntegration::StyleAnimationCoordinator::computeAnimatedStyle(boxStyleable);
        CHECK(animatedStyle);
        CHECK(sameMatrix(applied(*animatedStyle, FloatSize(200, 100)), animatedMatrix));
        CHECK(!AnimationIntegration::StyleAnimationCoordinator::computeAnimatedStyle(Styleable::fromElement(fromElement)));
    }

    // ---- 3. Styleable identity without render, and the renderer mapping above it. -----------------------------
    {
        auto boxStyleable = Styleable::fromElement(box);
        CHECK(&boxStyleable.element == box.ptr());
        CHECK(!boxStyleable.pseudoElementIdentifier);
        CHECK(RenderingIntegration::StyleableRenderAdapter::renderer(boxStyleable) == box->renderer());
        auto mapped = RenderingIntegration::StyleableRenderAdapter::fromRenderer(*box->renderer());
        CHECK(mapped && *mapped == boxStyleable);

        WeakStyleable weak = boxStyleable;
        CHECK(weak);
        CHECK(weak.styleable() && *weak.styleable() == boxStyleable);
        CHECK(weak == WeakStyleable(boxStyleable));

        // ::before is an identity of its host; its renderer is the pseudo-element's.
        auto pb = element("pb");
        CHECK(pb->beforePseudoElement() && pb->beforePseudoElement()->renderer());
        Styleable beforeStyleable(pb, Style::PseudoElementIdentifier { PseudoElementType::Before });
        CHECK(RenderingIntegration::StyleableRenderAdapter::renderer(beforeStyleable) == pb->beforePseudoElement()->renderer());
        auto fromBefore = RenderingIntegration::StyleableRenderAdapter::fromRenderer(*pb->beforePseudoElement()->renderer());
        CHECK(fromBefore && *fromBefore == beforeStyleable);
        CHECK(!(beforeStyleable == Styleable::fromElement(pb)));
        // Pseudo-element animations belong to the pseudo styleable, not to the host.
        CHECK(relevantAnimationCount(pb, Style::PseudoElementIdentifier { PseudoElementType::Before }) == 1);
        CHECK(relevantAnimationCount(pb) == 0);
        CHECK(beforeStyleable.animations() && beforeStyleable.animations()->size() == 1);

        // A detached element has identity and nothing else.
        Ref detached = document->createElement(HTMLNames::divTag, false);
        auto detachedStyleable = Styleable::fromElement(detached);
        CHECK(!RenderingIntegration::StyleableRenderAdapter::renderer(detachedStyleable));
        CHECK(!detachedStyleable.capturedInViewTransition());
        CHECK(!detachedStyleable.animations());
        CHECK(!AnimationIntegration::StyleAnimationCoordinator::computeAnimatedStyle(detachedStyleable));
        CHECK(!AnimationIntegration::StyleAnimationCoordinator::hasRunningAcceleratedAnimations(detachedStyleable));
        LayoutRect bounds(0, 0, 10, 10);
        CHECK(!AnimationIntegration::StyleAnimationCoordinator::computeAnimationExtent(detachedStyleable, bounds));

        // View-transition capture: the element records the name and the renderer is told.
        CHECK(!boxStyleable.capturedInViewTransition());
        CHECK(!box->renderer()->capturedInViewTransition());
        RenderingIntegration::StyleableRenderAdapter::setCapturedInViewTransition(boxStyleable, AtomString("captured"_s));
        CHECK(boxStyleable.capturedInViewTransition());
        CHECK(box->viewTransitionCapturedName(std::nullopt) == "captured"_s);
        CHECK(box->renderer()->capturedInViewTransition());
        RenderingIntegration::StyleableRenderAdapter::setCapturedInViewTransition(boxStyleable, nullAtom());
        CHECK(!boxStyleable.capturedInViewTransition());
        CHECK(!box->renderer()->capturedInViewTransition());
    }

    // ---- 4. Opacity and compositor decisions. -------------------------------------------------------------------
    {
        auto zero = Styleable::fromElement(element("zero"));
        auto pulse = Styleable::fromElement(element("pulse"));
        auto zeroanim = Styleable::fromElement(element("zeroanim"));
        CHECK(!RenderingIntegration::StyleableRenderAdapter::mayHaveNonZeroOpacity(zero));
        CHECK(RenderingIntegration::StyleableRenderAdapter::mayHaveNonZeroOpacity(pulse));
        // An opacity:0 element with an opacity animation may become visible.
        CHECK(RenderingIntegration::StyleableRenderAdapter::mayHaveNonZeroOpacity(zeroanim));
        // Margen composites on the CPU: no animation is accelerated, through every query.
        for (auto* styleable : { &pulse, &zeroanim }) {
            CHECK(!AnimationIntegration::StyleAnimationCoordinator::hasRunningAcceleratedAnimations(*styleable));
            CHECK(!AnimationIntegration::StyleAnimationCoordinator::isRunningAcceleratedAnimationOfProperty(*styleable, CSSPropertyOpacity));
            CHECK(!AnimationIntegration::StyleAnimationCoordinator::isRunningAcceleratedTransformRelatedAnimation(*styleable));
        }
        // The extent of a non-transform animation does not change the bounds.
        LayoutRect bounds(0, 0, 10, 10);
        CHECK(AnimationIntegration::StyleAnimationCoordinator::computeAnimationExtent(pulse, bounds));
        CHECK(bounds == LayoutRect(0, 0, 10, 10));
    }

    // ---- 5. CSS animation lists and cancellation. -----------------------------------------------------------------
    {
        auto pulseElement = element("pulse");
        auto pulse = Styleable::fromElement(pulseElement);
        CHECK(pulse.hasKeyframeEffects());
        CHECK(pulse.animationsCreatedByMarkup().size() == 1);
        CHECK(pulse.keyframeEffectStack() && pulse.keyframeEffectStack()->cssAnimationList());
        CHECK(relevantAnimationCount(pulseElement) == 1);
        // Style update with no animation: the coordinator cancels the list.
        pulseElement->setAttributeWithoutSynchronization(HTMLNames::styleAttr, AtomString("animation: none"_s));
        page->layout();
        CHECK(relevantAnimationCount(pulseElement) == 0);
        CHECK(pulse.animationsCreatedByMarkup().isEmpty());
        pulseElement->removeAttribute(HTMLNames::styleAttr);
        page->layout();
        CHECK(relevantAnimationCount(pulseElement) == 1);
        CHECK(pulse.animationsCreatedByMarkup().size() == 1);
        // Explicit cancellation.
        AnimationIntegration::StyleAnimationCoordinator::cancelStyleOriginatedAnimations(pulse);
        CHECK(relevantAnimationCount(pulseElement) == 0);
        CHECK(pulse.animationsCreatedByMarkup().isEmpty());
        CHECK(!pulse.keyframeEffectStack() || !pulse.keyframeEffectStack()->cssAnimationList());
    }

    // ---- 6. Transitions: start, before/after/starting style, finish and cancel. ---------------------------------
    {
        auto trans = element("trans");
        auto transStyleable = Styleable::fromElement(trans);
        CHECK(!transStyleable.hasRunningTransitions());
        CHECK(trans->renderer()->style().opacity().isOpaque());
        trans->setAttributeWithoutSynchronization(HTMLNames::classAttr, AtomString("go"_s));
        page->layout();
        CHECK(transStyleable.hasRunningTransitionForProperty(CSSPropertyOpacity));
        CHECK(transStyleable.hasRunningTransitions());
        CHECK(transStyleable.animations() && transStyleable.animations()->size() == 1);
        RefPtr transition = dynamicDowncast<CSSTransition>(transStyleable.animations()->first().ptr());
        CHECK(transition);
        CHECK(std::holds_alternative<CSSPropertyID>(transition->property()) && std::get<CSSPropertyID>(transition->property()) == CSSPropertyOpacity);
        // The after-change style is the target; the starting style (progress 0) is the before-change style.
        CHECK(transition->targetStyle().opacity().isZero());
        CHECK(!trans->renderer()->style().opacity().isZero());
        CHECK(transStyleable.lastStyleChangeEventStyle() && transStyleable.lastStyleChangeEventStyle()->opacity().isZero());
        // Cancel: the running transition is removed and not completed.
        AnimationIntegration::StyleAnimationCoordinator::cancelStyleOriginatedAnimations(transStyleable);
        CHECK(!transStyleable.hasRunningTransitionForProperty(CSSPropertyOpacity));
        CHECK(!transStyleable.hasCompletedTransitionForProperty(CSSPropertyOpacity));
        CHECK(relevantAnimationCount(trans) == 0);

        // Finish: the running transition moves to the completed set.
        auto trans2 = element("trans2");
        auto trans2Styleable = Styleable::fromElement(trans2);
        trans2->setAttributeWithoutSynchronization(HTMLNames::classAttr, AtomString("go"_s));
        page->layout();
        CHECK(trans2Styleable.hasRunningTransitionForProperty(CSSPropertyOpacity));
        RefPtr running = trans2Styleable.runningTransitionsByProperty()->get(CSSPropertyOpacity);
        CHECK(running);
        // Seek this transition past its one-second duration; the next update completes it.
        CHECK(!running->setCurrentTime(WebAnimationTime(Seconds(1.5))).hasException());
        page->layout();
        // Finished: the running transition is gone, no animation remains and the element shows the end value.
        CHECK(!trans2Styleable.hasRunningTransitionForProperty(CSSPropertyOpacity));
        CHECK(relevantAnimationCount(trans2) == 0);
        CHECK(trans2->renderer()->style().opacity().isZero());
        // A later style change on the same element starts a new transition again (the finished one left no
        // running entry behind that could block it).
        trans2->removeAttribute(HTMLNames::classAttr);
        page->layout();
        CHECK(trans2Styleable.hasRunningTransitionForProperty(CSSPropertyOpacity));
        CHECK(relevantAnimationCount(trans2) == 1);
    }

    // ---- 7. Scroll and view timelines. ---------------------------------------------------------------------------
    {
        auto scroller = element("scroller");
        auto scrolled = element("scrolled");
        CHECK(relevantAnimationCount(scrolled) == 1);
        RefPtr scrolledAnimation = scrolled->animations({ })->first().ptr();
        RefPtr scrollTimeline = dynamicDowncast<ScrollTimeline>(scrolledAnimation->timeline());
        CHECK(scrollTimeline);
        CHECK(scrollTimeline->name() == "--st"_s);
        CHECK(scrollTimeline->source() == scroller.ptr());
        CHECK(!scrollTimeline->isInactiveStyleOriginatedTimeline());
        CHECK(DocumentAnimationExtension::styleOriginatedTimelinesController(*document));

        auto subject = element("subject");
        auto viewed = element("viewed");
        CHECK(relevantAnimationCount(viewed) == 1);
        RefPtr viewedAnimation = viewed->animations({ })->first().ptr();
        RefPtr viewTimeline = dynamicDowncast<ViewTimeline>(viewedAnimation->timeline());
        CHECK(viewTimeline);
        CHECK(viewTimeline->name() == "--vt"_s);
        CHECK(viewTimeline->subject() == subject.ptr());

        // Removing the source element cancels the animations of the removed subtree through elementWasRemoved.
        CHECK(!scroller->remove().hasException());
        page->layout();
        CHECK(relevantAnimationCount(scrolled) == 0);
        CHECK(!subject->remove().hasException());
        page->layout();
        CHECK(relevantAnimationCount(viewed) == 0);
    }

    // ---- 8. Viewport and container notifications go through the DOM animation layer. -----------------------
    {
        CHECK(&DOMLayerRegistry::animation() == static_cast<DOMAnimationLayer*>(&DocumentAnimationLayer::singleton()));
        auto vw = element("vw");
        auto pulse = element("pulse");
        auto cqchild = element("cqchild");
        vw->cssAnimationsDidUpdate({ });
        pulse->cssAnimationsDidUpdate({ });
        cqchild->cssAnimationsDidUpdate({ });
        CHECK(!vw->hasPendingKeyframesUpdate({ }));
        CHECK(!Styleable::fromElement(pulse).viewportSizeDidChange());
        CHECK(!pulse->hasPendingKeyframesUpdate({ }));
        CHECK(Styleable::fromElement(vw).viewportSizeDidChange());
        CHECK(vw->hasPendingKeyframesUpdate({ }));
        vw->cssAnimationsDidUpdate({ });

        Styleable::fromElement(pulse).queryContainerDidChange();
        CHECK(!pulse->hasPendingKeyframesUpdate({ }));
        Styleable::fromElement(vw).queryContainerDidChange();
        CHECK(!vw->hasPendingKeyframesUpdate({ }));
        CHECK(!cqchild->hasPendingKeyframesUpdate({ }));
        Styleable::fromElement(cqchild).queryContainerDidChange();
        CHECK(cqchild->hasPendingKeyframesUpdate({ }));
    }

    std::printf("g4 p9 plumbing ok\n");
    return 0;
}
