/*
 * Copyright (C) 2016-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2020 Google Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "IntersectionObserver.h"
#include "NodeDocument.h"
#include "DOMLayerRegistry.h"
#include "DOMRenderLayer.h"

#include "ContextDestructionObserverInlines.h"
#include "CSSParserTokenRange.h"
#include "CSSPropertyParserConsumer+Background.h"
#include "CSSPropertyParserConsumer+LengthPercentageDefinitions.h"
#include "CSSPropertyParserConsumer+MetaConsumer.h"
#include "CSSTokenizer.h"
#include "DocumentQuirks.h"
#include "DocumentHost.h"
#include "BrowsingContext.h"
#include "WindowServices.h"
#include "DocumentSecurityOrigin.h"
#include "Element.h"
#include "IntersectionObserverCallback.h"
#include "IntersectionObserverEntry.h"
#include "Logging.h"
#include "StyleKeyword+Logging.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StylePrimitiveNumericTypes+Logging.h"
#include <ranges>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/Vector.h>

namespace WebCore {

static ExceptionOr<IntersectionObserverMarginBox> parseMargin(String& margin, const String& marginName)
{
    using namespace CSSPropertyParserHelpers;

    auto parserContext = CSSParserContext { HTMLStandardMode };
    auto parserState = CSS::PropertyParserState {
        .context = parserContext,
        .absoluteLengthUnitsOnly = true
    };

    CSSTokenizer tokenizer(margin);
    auto tokenRange = tokenizer.tokenRange();
    tokenRange.consumeWhitespace();

    if (tokenRange.atEnd())
        return IntersectionObserverMarginBox { IntersectionObserverMarginEdge::Dimension { 0 } };

    auto consumeEdge = [&] -> ExceptionOr<IntersectionObserverMarginEdge> {
        auto parsedValue = MetaConsumer<CSS::LengthPercentageRaw<CSS::AllUnzoomed>>::consume(tokenRange, parserState);

        if (!parsedValue)
            return Exception { ExceptionCode::SyntaxError, makeString("Failed to construct 'IntersectionObserver': "_s, marginName, " must be specified as an absolute length or a percentage."_s) };

        // Due to setting the parser state's `absoluteLengthUnitsOnly` to true, no units requiring conversion data should be present.
        ASSERT(!conversionToCanonicalUnitRequiresConversionData(parsedValue->unit));

        return Style::toStyle(*parsedValue, NoConversionDataRequiredToken { });
    };

    auto edge1 = consumeEdge();
    if (edge1.hasException())
        return edge1.releaseException();

    if (tokenRange.atEnd())
        return completeQuad<IntersectionObserverMarginBox>(edge1.releaseReturnValue());

    auto edge2 = consumeEdge();
    if (edge2.hasException())
        return edge2.releaseException();

    if (tokenRange.atEnd())
        return completeQuad<IntersectionObserverMarginBox>(edge1.releaseReturnValue(), edge2.releaseReturnValue());

    auto edge3 = consumeEdge();
    if (edge3.hasException())
        return edge3.releaseException();

    if (tokenRange.atEnd())
        return completeQuad<IntersectionObserverMarginBox>(edge1.releaseReturnValue(), edge2.releaseReturnValue(), edge3.releaseReturnValue());

    auto edge4 = consumeEdge();
    if (edge4.hasException())
        return edge4.releaseException();

    if (!tokenRange.atEnd())
        return Exception { ExceptionCode::SyntaxError, makeString("Failed to construct 'IntersectionObserver': Extra text found at the end of "_s, marginName, "."_s) };

    return IntersectionObserverMarginBox { edge1.releaseReturnValue(), edge2.releaseReturnValue(), edge3.releaseReturnValue(), edge4.releaseReturnValue() };
}

ExceptionOr<Ref<IntersectionObserver>> IntersectionObserver::create(Document& document, Ref<IntersectionObserverCallback>&& callback, IntersectionObserver::Init&& init, IncludeObscuredInsets includeObscuredInsets)
{
    RefPtr<ContainerNode> root;
    if (init.root) {
        root = WTF::switchOn(*init.root,
            [](auto elementOrDocument) -> RefPtr<ContainerNode> {
                return elementOrDocument.get();
            }
        );
    }

    auto rootMarginOrException = parseMargin(init.rootMargin, "rootMargin"_s);
    if (rootMarginOrException.hasException())
        return rootMarginOrException.releaseException();

    auto scrollMarginOrException = parseMargin(init.scrollMargin, "scrollMargin"_s);
    if (scrollMarginOrException.hasException())
        return scrollMarginOrException.releaseException();

    Vector<double> thresholds;
    WTF::switchOn(init.threshold,
        [&thresholds](double initThreshold) {
            thresholds.append(initThreshold);
        },
        [&thresholds](Vector<double>& initThresholds) {
            thresholds = WTF::move(initThresholds);
        }
    );

    if (thresholds.isEmpty())
        thresholds.append(0.f);

    for (auto threshold : thresholds) {
        if (!(threshold >= 0 && threshold <= 1))
            return Exception { ExceptionCode::RangeError, "Failed to construct 'IntersectionObserver': all thresholds must lie in the range [0.0, 1.0]."_s };
    }

    return adoptRef(*new IntersectionObserver(document, WTF::move(callback), root.get(), rootMarginOrException.releaseReturnValue(), scrollMarginOrException.releaseReturnValue(), WTF::move(thresholds), includeObscuredInsets));
}

WTF_MAKE_TZONE_ALLOCATED_IMPL(IntersectionObserver);

IntersectionObserver::IntersectionObserver(Document& document, Ref<IntersectionObserverCallback>&& callback, ContainerNode* root, IntersectionObserverMarginBox&& parsedRootMargin, IntersectionObserverMarginBox&& parsedScrollMargin, Vector<double>&& thresholds, IncludeObscuredInsets includeObscuredInsets)
    : m_root(root)
    , m_rootMargin(WTF::move(parsedRootMargin))
    , m_scrollMargin(WTF::move(parsedScrollMargin))
    , m_thresholds(WTF::move(thresholds))
    , m_callback(WTF::move(callback))
    , m_includeObscuredInsets(includeObscuredInsets)
{
    if (RefPtr rootDocument = dynamicDowncast<Document>(root)) {
        auto& observerData = rootDocument->ensureIntersectionObserverData();
        observerData.observers.append(*this);
    } else if (root) {
        auto& observerData = downcast<Element>(*root).ensureIntersectionObserverData();
        observerData.observers.append(*this);
    } else if (RefPtr host = document.boundHost()) {
        Ref mainFrame = host->mainFrameContext();
        if (mainFrame->isLocal()) {
            // A local main frame may not yet have a document.
            m_implicitRootDocument = mainFrame->contentDocument();
        } else {
            // Main frame's document is in different process, so the current document tracks it.
            m_type = Type::Remote;
            m_implicitRootDocument = document;
        }
    }

    std::ranges::sort(m_thresholds);

    LOG_WITH_STREAM(IntersectionObserver, stream << "Created IntersectionObserver " << this << " root " << root << " root margin " << m_rootMargin << " scroll margin " << m_scrollMargin << " thresholds " << m_thresholds);
}

IntersectionObserver::~IntersectionObserver()
{
    RefPtr root = m_root.get();
    if (RefPtr document = dynamicDowncast<Document>(root))
        document->intersectionObserverDataIfExists()->observers.removeFirst(this);
    else if (root)
        downcast<Element>(*root).intersectionObserverDataIfExists()->observers.removeFirst(this);
    disconnect();
}

Document* IntersectionObserver::trackingDocument() const
{
    return m_root ? &m_root->document() : m_implicitRootDocument.get();
}

static String marginBoxToString(const IntersectionObserverMarginBox& marginBox)
{
    StringBuilder stringBuilder;
    for (auto side : allBoxSides) {
        auto& edge = marginBox.at(side);
        if (auto percentage = edge.tryPercentage())
            stringBuilder.append(static_cast<int>(percentage->value), "%"_s, side != BoxSide::Left ? " "_s : ""_s);
        else
            stringBuilder.append(static_cast<int>(edge.tryDimension()->resolveZoom(Style::ZoomFactor::none())), "px"_s, side != BoxSide::Left ? " "_s : ""_s);
    }
    return stringBuilder.toString();
}

String IntersectionObserver::rootMargin() const
{
    return marginBoxToString(m_rootMargin);
}

String IntersectionObserver::scrollMargin() const
{
    return marginBoxToString(m_scrollMargin);
}

bool IntersectionObserver::isObserving(const Element& element) const
{
    Locker locker { m_observationTargetsLock };
    return m_observationTargets.contains(element);
}

Vector<Ref<Element>> IntersectionObserver::observationTargets() const
{
    Locker locker { m_observationTargetsLock };
    return copyToVectorOf<Ref<Element>>(m_observationTargets);
}

Vector<Ref<Element>> IntersectionObserver::takeAllTargets()
{
    Locker locker { m_observationTargetsLock };
    auto targets = copyToVectorOf<Ref<Element>>(m_observationTargets);
    m_observationTargets.clear();
    m_targetsWaitingForFirstObservation.clear();
    return targets;
}

Vector<GCReachableRef<Element>> IntersectionObserver::takeTargetsWaitingForFirstObservation()
{
    Locker locker { m_observationTargetsLock };
    return std::exchange(m_targetsWaitingForFirstObservation, { });
}

void IntersectionObserver::observe(Element& target)
{
    if (!trackingDocument() || isObserving(target))
        return;

    target.ensureIntersectionObserverData().registrations.append({ *this, std::nullopt });
    bool hadObservationTargets = hasObservationTargets();
    {
        Locker locker { m_observationTargetsLock };
        m_observationTargets.add(target);

        // Per the specification, we should dispatch at least one observation for the target. For this reason, we make sure to keep the
        // target alive until this first observation.
        m_targetsWaitingForFirstObservation.append(target);
    }

    RefPtr document = trackingDocument();
    if (!hadObservationTargets)
        document->addIntersectionObserver(*this);
    document->scheduleInitialIntersectionObservationUpdate();
}

void IntersectionObserver::unobserve(Element& target)
{
    if (!removeTargetRegistration(target))
        return;

    {
        Locker locker { m_observationTargetsLock };
        bool removed = m_observationTargets.remove(&target);
        ASSERT_UNUSED(removed, removed);
        m_targetsWaitingForFirstObservation.removeFirstMatching([&](auto& pendingTarget) { return pendingTarget.ptr() == &target; });
    }

    if (!hasObservationTargets()) {
        if (RefPtr document = trackingDocument())
            document->removeIntersectionObserver(*this);
    }
}

void IntersectionObserver::disconnect()
{
    if (!hasObservationTargets()) {
        ASSERT(!hasTargetsWaitingForFirstObservation());
        return;
    }

    removeAllTargets();
    if (RefPtr document = trackingDocument())
        document->removeIntersectionObserver(*this);
}

auto IntersectionObserver::takeRecords() -> TakenRecords
{
    Locker locker { m_observationTargetsLock };
    return { WTF::move(m_queuedEntries), WTF::move(m_pendingTargets) };
}

void IntersectionObserver::targetDestroyed(Element& target)
{
    {
        Locker locker { m_observationTargetsLock };
        m_observationTargets.remove(target);
        ASSERT(!m_targetsWaitingForFirstObservation.containsIf([&](auto& pendingTarget) { return pendingTarget.ptr() == &target; }));
    }

    if (!hasObservationTargets()) {
        if (RefPtr document = trackingDocument())
            document->removeIntersectionObserver(*this);
    }
}

bool IntersectionObserver::removeTargetRegistration(Element& target)
{
    auto* observerData = target.intersectionObserverDataIfExists();
    if (!observerData)
        return false;

    auto& registrations = observerData->registrations;
    return registrations.removeFirstMatching([this](auto& registration) {
        return registration.observer.get() == this;
    });
}

void IntersectionObserver::removeAllTargets()
{
    for (Ref target : takeAllTargets()) {
        bool removed = removeTargetRegistration(target);
        ASSERT_UNUSED(removed, removed);
    }
}

void IntersectionObserver::rootDestroyed()
{
    ASSERT(m_root);
    disconnect();
    m_root = nullptr;
}

auto IntersectionObserver::updateObservations(const BrowsingContext& hostFrame) -> NeedNotify
{
    return DOMLayerRegistry::render().updateIntersectionObservations(*this, hostFrame) ? NeedNotify::Yes : NeedNotify::No;
}

std::optional<ReducedResolutionSeconds> IntersectionObserver::nowTimestamp() const
{
    RefPtr<WindowServices> window;
    {
        auto* context = m_callback->scriptExecutionContext();
        if (!context)
            return std::nullopt;
        Ref document = downcast<Document>(*context);
        window = document->windowServices();
        if (!window)
            return std::nullopt;
    }
    return window->frozenNowTimestamp();
}

void IntersectionObserver::appendQueuedEntry(Ref<IntersectionObserverEntry>&& entry)
{
    {
        Locker locker { m_observationTargetsLock };
        m_pendingTargets.append(entry->target());
    }
    m_queuedEntries.append(WTF::move(entry));
}

void IntersectionObserver::notify()
{
    if (m_queuedEntries.isEmpty()) {
        ASSERT(!hasPendingTargets());
        return;
    }

    if (RefPtr context = m_callback->scriptExecutionContext()) {
        if (RefPtr document = dynamicDowncast<Document>(context.get())) {
            if (RefPtr host = document->pageHost()) {
                if (document->quirks().shouldDeferIntersectionObserversDuringResize() && host->isWithinResizeDebounceWindow())
                    return;
            }
        }
    }

    auto takenRecords = takeRecords();
    auto targetsWaitingForFirstObservation = takeTargetsWaitingForFirstObservation();

    ASSERT(m_callback->hasCallback());
    if (!m_callback->hasCallback())
        return;

    RefPtr context = m_callback->scriptExecutionContext();
    if (!context)
        return;

#if !LOG_DISABLED
    if (LogIntersectionObserver.state == WTFLogChannelState::On) {
        TextStream recordsStream(TextStream::LineMode::MultipleLine);
        recordsStream << takenRecords.records;
        LOG_WITH_STREAM(IntersectionObserver, stream << "IntersectionObserver " << this << " notify - records " << recordsStream.release());
    }
#endif

    m_callback->invoke(*this, WTF::move(takenRecords.records), *this);
}

} // namespace WebCore
