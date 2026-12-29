/*
 * Copyright (C) 2023-2025 Apple Inc. All rights reserved.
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

#include "config.h"
#include "ViewTimeline.h"

#include "AnimationRenderServices.h"
#include "AnimationTimelinesController.h"
#include "CSSKeywordValueInlines.h"
#include "CSSNumericFactory.h"
#include "CSSPropertyParserConsumer+Timeline.h"
#include "CSSValuePair.h"
#include "Document.h"
#include "DocumentAnimationExtension.h"
#include "Element.h"
#include "StyleableInlines.h"
#include "StyleBuilderState.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleKeyword+Logging.h"
#include "StylePrimitiveNumericOrKeyword+CSSValueConversion.h"
#include "StylePrimitiveNumericOrKeyword+DeprecatedCSSValueConversion.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StylePrimitiveNumericTypes+Logging.h"
#include "StyleResolutionContexts.h"
#include "StyleScrollPadding.h"
#include "StyleSingleAnimationRange.h"
#include "WebAnimation.h"

namespace WebCore {

static bool isValidInset(const RefPtr<CSSValue>& inset)
{
    if (!inset)
        return true;

    if (RefPtr keywordValue = dynamicDowncast<CSSKeywordValue>(*inset))
        return keywordValue->valueID() == CSSValueAuto;
    if (RefPtr primitiveValue = dynamicDowncast<CSSPrimitiveValue>(*inset))
        return primitiveValue->isLength() || primitiveValue->isPercentage();

    return false;
}

ExceptionOr<Ref<ViewTimeline>> ViewTimeline::create(Document& document, ViewTimelineOptions&& options)
{
    auto viewTimeline = adoptRef(*new ViewTimeline(options.axis));

    auto specifiedInsetsOrException = viewTimeline->validateSpecifiedInsets(options.inset, document);
    if (specifiedInsetsOrException.hasException())
        return specifiedInsetsOrException.releaseException();

    auto specifiedInsets = specifiedInsetsOrException.releaseReturnValue();
    if (!isValidInset(specifiedInsets.start) || !isValidInset(specifiedInsets.end))
        return Exception { ExceptionCode::TypeError };

    viewTimeline->m_specifiedInsets = WTF::move(specifiedInsets);
    viewTimeline->setSubject(options.subject.get());
    if (auto subject = options.subject) {
        Ref subjectDocument = subject->document();
        DocumentAnimationExtension::updateStyle(subjectDocument);
        subjectDocument->updateLayoutIgnorePendingStylesheets();
    }
    viewTimeline->cacheCurrentTime();

    return viewTimeline;
}

Ref<ViewTimeline> ViewTimeline::create(const AtomString& name, ScrollAxis axis, const Style::ViewTimelineInsetItem& insetItem)
{
    return adoptRef(*new ViewTimeline(name, axis, insetItem));
}

ViewTimeline::ViewTimeline(ScrollAxis axis)
    : ScrollTimeline(nullAtom(), axis)
    , m_insets(CSS::Keyword::Auto { })
{
}

ViewTimeline::ViewTimeline(const AtomString& name, ScrollAxis axis, const Style::ViewTimelineInsetItem& insetItem)
    : ScrollTimeline(name, axis)
    , m_insets(insetItem)
{
}

ExceptionOr<ViewTimeline::SpecifiedViewTimelineInsets> ViewTimeline::validateSpecifiedInsets(const ViewTimelineInsetValue inset, const Document& document)
{
    // https://drafts.csswg.org/scroll-animations-1/#dom-viewtimeline-viewtimeline

    // FIXME: note that we use CSSOMKeywordish instead of CSSOMKeywordValue to match Chrome,
    // issue being tracked at https://github.com/w3c/csswg-drafts/issues/11477.

    // If a DOMString value is provided as an inset, parse it as a <'view-timeline-inset'> value;
    if (auto* insetString = std::get_if<String>(&inset)) {
        if (insetString->isEmpty())
            return Exception { ExceptionCode::TypeError };
        auto consumedInset = CSSPropertyParserHelpers::parseSingleViewTimelineInsetItem(*insetString, Ref { document }->cssParserContext());
        if (!consumedInset)
            return Exception { ExceptionCode::TypeError };

        if (RefPtr insetPair = dynamicDowncast<CSSValuePair>(consumedInset))
            return { { insetPair->first(), insetPair->second() } };
        return { { consumedInset, nullptr } };
    }

    auto cssValueForCSSNumericValue = [&](Ref<CSSNumericValue> numericValue) -> ExceptionOr<RefPtr<CSSValue>> {
        if (RefPtr insetValue = dynamicDowncast<CSSUnitValue>(numericValue))
            return upcast<CSSValue>(dynamicDowncast<CSSPrimitiveValue>(insetValue->toCSSValue()));
        return nullptr;
    };

    auto cssValueForCSSKeywordValue = [&](Ref<CSSOMKeywordValue> keywordValue) -> ExceptionOr<RefPtr<CSSValue>> {
        if (keywordValue->value() != "auto"_s)
            return Exception { ExceptionCode::TypeError };
        return nullptr;
    };

    auto cssValueForIndividualInset = [&](ViewTimelineIndividualInset individualInset) -> ExceptionOr<RefPtr<CSSValue>> {
        if (auto* numericInset = std::get_if<Ref<CSSNumericValue>>(&individualInset))
            return cssValueForCSSNumericValue(*numericInset);
        if (auto* stringInset = std::get_if<String>(&individualInset))
            return cssValueForCSSKeywordValue(CSSOMKeywordValue::rectifyKeywordish(*stringInset));
        ASSERT(std::holds_alternative<Ref<CSSOMKeywordValue>>(individualInset));
        return cssValueForCSSKeywordValue(CSSOMKeywordValue::rectifyKeywordish(std::get<Ref<CSSOMKeywordValue>>(individualInset)));
    };

    // if a sequence is provided, the first value represents the start inset and the second value represents the end inset.
    // If the sequence has only one value, it is duplicated. If it has zero values or more than two values, or if it contains
    // a CSSOMKeywordValue whose value is not "auto", throw a TypeError.
    auto insetList = std::get<Vector<ViewTimelineIndividualInset>>(inset);
    auto numberOfInsets = insetList.size();

    if (!numberOfInsets || numberOfInsets > 2)
        return Exception { ExceptionCode::TypeError };

    auto startInsetOrException = cssValueForIndividualInset(insetList.at(0));
    if (startInsetOrException.hasException())
        return startInsetOrException.releaseException();
    auto startInset = startInsetOrException.releaseReturnValue();

    if (numberOfInsets == 1)
        return { { startInset, startInset } };

    auto endInsetOrException = cssValueForIndividualInset(insetList.at(1));
    if (endInsetOrException.hasException())
        return endInsetOrException.releaseException();
    auto endInset = endInsetOrException.releaseReturnValue();
    return { { startInset, endInset } };
}

const Element* ViewTimeline::subject() const
{
    if (auto subject = m_subject.styleable())
        return &subject->element;
    return nullptr;
}

void ViewTimeline::setSubject(Element* subject)
{
    if (subject)
        setSubject(Styleable::fromElement(*subject));
    else {
        removeTimelineFromDocument(protect(m_subject.element().get()));
        m_subject = WeakStyleable();
    }
}

void ViewTimeline::setSubject(const Styleable& styleable)
{
    if (m_subject == styleable)
        return;

    auto previousSubject = m_subject.element();
    m_subject = styleable;

    if (previousSubject && &previousSubject->document() == &styleable.element.document())
        return;

    removeTimelineFromDocument(protect(previousSubject.get()));

    DocumentAnimationExtension::ensureTimelinesController(protect(styleable.element.document())).addTimeline(*this);
}

AnimationTimelinesController* ViewTimeline::controller() const
{
    if (auto subject = m_subject.styleable())
        return &DocumentAnimationExtension::ensureTimelinesController(protect(subject->element.document()));
    return nullptr;
}

StickinessAdjustmentData StickinessAdjustmentData::computeStickinessAdjustmentData(const AnimationStickyConstraints& constraints, ScrollTimeline::ResolvedScrollDirection scrollDirection, float scrollContainerSize, float subjectSize, float subjectOffset)
{
    // For a sticky container, determine the amount of adjustment that is possible, which is the distance from the edge of the sticky container
    // to the edge of its containing block. We also need to determine where the subject element is relative to the scroller when the stickiness
    // occurs, so that we can properly adjust the start and end of the range, as well as for a specific animation-range.

    StickinessAdjustmentData data;

    auto computeSubjectStickinessLocation = [] (float stickyBoxStuckPosition, float stickyBoxStaticPosition, float scrollContainerSize, float subjectSize, float subjectOffset) {
        float subjectPositionInScroller = stickyBoxStuckPosition + subjectOffset - stickyBoxStaticPosition;
        if (subjectPositionInScroller > scrollContainerSize)
            return StickinessLocation::BeforeEntry;
        if (subjectPositionInScroller < 0 && subjectPositionInScroller + subjectSize > scrollContainerSize)
            return StickinessLocation::WhileCovering;
        if (subjectPositionInScroller + subjectSize > scrollContainerSize)
            return StickinessLocation::DuringEntry;
        if (subjectPositionInScroller + subjectSize < 0)
            return StickinessLocation::AfterExit;
        if (subjectPositionInScroller < 0)
            return StickinessLocation::DuringExit;
        return StickinessLocation::WhileContained;
    };

    if (scrollDirection.isVertical) {
        if (constraints.anchorsTop) {
            data.stickyTopOrLeftAdjustment = constraints.containingBlockRect.maxY() - constraints.stickyBoxRect.maxY();
            data.topOrLeftAdjustmentLocation = computeSubjectStickinessLocation(constraints.topOffset, constraints.stickyBoxRect.y(), scrollContainerSize, subjectSize, subjectOffset);
        }
        if (constraints.anchorsBottom) {
            data.stickyBottomOrRightAdjustment = constraints.containingBlockRect.y() - constraints.stickyBoxRect.y();
            data.bottomOrRightAdjustmentLocation = computeSubjectStickinessLocation(scrollContainerSize - constraints.bottomOffset - constraints.stickyBoxRect.height(), constraints.stickyBoxRect.y(), scrollContainerSize, subjectSize, subjectOffset);
        }
    } else {
        if (constraints.anchorsLeft) {
            data.stickyTopOrLeftAdjustment = constraints.containingBlockRect.maxX() - constraints.stickyBoxRect.maxX();
            data.topOrLeftAdjustmentLocation = computeSubjectStickinessLocation(constraints.leftOffset, constraints.stickyBoxRect.x(), scrollContainerSize, subjectSize, subjectOffset);
        }
        if (constraints.anchorsRight) {
            data.stickyBottomOrRightAdjustment = constraints.containingBlockRect.x() - constraints.stickyBoxRect.x();
            data.bottomOrRightAdjustmentLocation = computeSubjectStickinessLocation(scrollContainerSize - constraints.rightOffset - constraints.stickyBoxRect.width(), constraints.stickyBoxRect.x(), scrollContainerSize, subjectSize, subjectOffset);
        }
    }
    return data;
}

float StickinessAdjustmentData::entryDistanceAdjustment() const
{
    float entryDistanceAdjustment = 0;
    if (topOrLeftAdjustmentLocation == StickinessLocation::DuringEntry || topOrLeftAdjustmentLocation == StickinessLocation::WhileCovering)
        entryDistanceAdjustment += stickyTopOrLeftAdjustment;
    if (bottomOrRightAdjustmentLocation == StickinessLocation::DuringEntry || bottomOrRightAdjustmentLocation == StickinessLocation::WhileCovering)
        entryDistanceAdjustment -= stickyBottomOrRightAdjustment;
    return entryDistanceAdjustment;
}

float StickinessAdjustmentData::exitDistanceAdjustment() const
{
    float exitDistanceAdjustment = 0;
    if (topOrLeftAdjustmentLocation == StickinessLocation::DuringExit || topOrLeftAdjustmentLocation == StickinessLocation::WhileCovering)
        exitDistanceAdjustment += stickyTopOrLeftAdjustment;
    if (bottomOrRightAdjustmentLocation == StickinessLocation::DuringExit || bottomOrRightAdjustmentLocation == StickinessLocation::WhileCovering)
        exitDistanceAdjustment -= stickyBottomOrRightAdjustment;
    return exitDistanceAdjustment;
}

float StickinessAdjustmentData::rangeStartAdjustment() const
{
    auto rangeStartAdjustment = 0;
    if (topOrLeftAdjustmentLocation == StickinessLocation::BeforeEntry)
        rangeStartAdjustment += stickyTopOrLeftAdjustment;
    if (bottomOrRightAdjustmentLocation != StickinessLocation::BeforeEntry)
        rangeStartAdjustment += stickyBottomOrRightAdjustment;
    return rangeStartAdjustment;
}

float StickinessAdjustmentData::rangeEndAdjustment() const
{
    auto rangeEndAdjustment = 0;
    if (topOrLeftAdjustmentLocation != StickinessLocation::AfterExit)
        rangeEndAdjustment += stickyTopOrLeftAdjustment;
    if (bottomOrRightAdjustmentLocation == StickinessLocation::AfterExit)
        rangeEndAdjustment += stickyBottomOrRightAdjustment;
    return rangeEndAdjustment;
}

bool ViewTimeline::cacheCurrentTime()
{
    auto previousCurrentTimeData = m_cachedCurrentTimeData;

    m_cachedCurrentTimeData = [&] -> CurrentTimeData {
        auto subject = m_subject.styleable();
        if (!subject)
            return { };

        // The timeline is inactive while nothing knows where the subject is and how far its scroll container is scrolled.
        auto scrollDirection = resolvedScrollDirection();
        auto geometry = AnimationRenderServices::singleton().viewTimelineSubjectGeometry(*subject, scrollDirection.isVertical);
        if (!geometry || !geometry->scrollContainerStyle)
            return { };

        float scrollOffset = geometry->scrollOffset;
        float maxScrollOffset = geometry->maximumScrollOffset;
        float scrollContainerSize = geometry->scrollContainerSize;
        float subjectOffset = geometry->subjectOffset;
        float subjectSize = geometry->subjectSize;

        if (m_specifiedInsets) {
            auto conversionData = Style::tryCreateConversionDataForNonStyleBuildingResolution(subject->element);

            auto computedInset = [&](const CSSValue& specifiedInset) {
                if (!conversionData)
                    return Style::deprecatedToStyleFromCSSValue<Style::ViewTimelineInsetItem::Offset>(specifiedInset).value_or(Style::ViewTimelineInsetItem::Offset { CSS::Keyword::Auto { } });
                return Style::toStyleFromCSSValue<Style::ViewTimelineInsetItem::Offset>(*conversionData, specifiedInset);
            };

            if (m_specifiedInsets->start && m_specifiedInsets->end) {
                m_insets = {
                    computedInset(protect(*m_specifiedInsets->start)),
                    computedInset(protect(*m_specifiedInsets->end)),
                };
            } else if (m_specifiedInsets->start) {
                m_insets = {
                    computedInset(protect(*m_specifiedInsets->start)),
                };
            } else if (m_specifiedInsets->end) {
                m_insets = {
                    Style::ViewTimelineInsetItem::Offset { CSS::Keyword::Auto { } },
                    computedInset(protect(*m_specifiedInsets->end)),
                };
            } else {
                m_insets = {
                    Style::ViewTimelineInsetItem::Offset { CSS::Keyword::Auto { } },
                    Style::ViewTimelineInsetItem::Offset { CSS::Keyword::Auto { } },
                };
            }
        }

        enum class PaddingEdge : bool { Start, End };
        auto scrollPadding = [&](PaddingEdge edge) {
            auto& style = *geometry->scrollContainerStyle;
            if (edge == PaddingEdge::Start)
                return scrollDirection.isVertical ? style.scrollPaddingTop() : style.scrollPaddingLeft();
            return scrollDirection.isVertical ? style.scrollPaddingBottom() : style.scrollPaddingRight();
        };
        auto zoom = geometry->scrollContainerStyle->usedZoomForLength();

        float insetStart = 0;
        float insetEnd = 0;

        if (m_insets.start().isAuto())
            insetStart = Style::evaluate<float>(scrollPadding(PaddingEdge::Start), scrollContainerSize, zoom);
        else
            insetStart = Style::evaluate<float>(m_insets.start(), scrollContainerSize, Style::ZoomNeeded { });

        if (m_insets.end().isAuto())
            insetEnd = Style::evaluate<float>(scrollPadding(PaddingEdge::End), scrollContainerSize, zoom);
        else
            insetEnd = Style::evaluate<float>(m_insets.end(), scrollContainerSize, Style::ZoomNeeded { });

        StickinessAdjustmentData stickyData;
        if (geometry->stickyConstraints)
            stickyData = StickinessAdjustmentData::computeStickinessAdjustmentData(*geometry->stickyConstraints, scrollDirection, scrollContainerSize, subjectSize, subjectOffset);

        return {
            scrollOffset,
            maxScrollOffset,
            scrollContainerSize,
            subjectOffset,
            subjectSize,
            insetStart,
            insetEnd,
            stickyData
        };
    }();

    auto metricsChanged = previousCurrentTimeData.scrollContainerSize != m_cachedCurrentTimeData.scrollContainerSize
        || previousCurrentTimeData.subjectOffset != m_cachedCurrentTimeData.subjectOffset
        || previousCurrentTimeData.subjectSize != m_cachedCurrentTimeData.subjectSize
        || previousCurrentTimeData.insetStart != m_cachedCurrentTimeData.insetStart
        || previousCurrentTimeData.insetEnd != m_cachedCurrentTimeData.insetEnd
        || previousCurrentTimeData.stickinessData != m_cachedCurrentTimeData.stickinessData;

    if (metricsChanged)
        sourceMetricsDidChange();
    return metricsChanged;
}

WebAnimationTime ViewTimeline::epsilon() const
{
    if (!m_cachedCurrentTimeData.subjectSize)
        return WebAnimationTime::fromPercentage(0);
    // The metrics reported for the subject and scroll container can be the subject of multiple conversions
    // along the way, so we compute a percentage value that can be used in WebAnimation::currentTime() to round
    // values around the 0% and 100% thresholds. To that end, we'll allow for a 0.1pt tolerance.
    float pointTolerance = 0.1;
    return WebAnimationTime::fromPercentage(pointTolerance / m_cachedCurrentTimeData.subjectSize * 100);
}

AnimationTimeline::ShouldUpdateAnimationsAndSendEvents ViewTimeline::documentWillUpdateAnimationsAndSendEvents()
{
    cacheCurrentTime();
    if (m_subject.element() && m_subject.element()->isConnected())
        return AnimationTimeline::ShouldUpdateAnimationsAndSendEvents::Yes;
    return AnimationTimeline::ShouldUpdateAnimationsAndSendEvents::No;
}

Style::SingleAnimationRange ViewTimeline::defaultRange() const
{
    return Style::SingleAnimationRange::defaultForViewTimeline();
}

RefPtr<Element> ViewTimeline::bindingsSource() const
{
    if (auto subject = m_subject.styleable())
        DocumentAnimationExtension::updateStyle(protect(subject->element.document()));
    return ScrollTimeline::bindingsSource();
}

RefPtr<Element> ViewTimeline::source() const
{
    // https://drafts.csswg.org/scroll-animations-1/#dom-scrolltimeline-source
    // The source is the nearest ancestor that establishes a scroll container.
    if (auto subject = m_subject.styleable())
        return AnimationRenderServices::singleton().nearestScrollContainer(*subject);
    return nullptr;
}

ScrollTimeline::Data ViewTimeline::computeTimelineData(UseCachedCurrentTime) const
{
    // FIXME: account for UseCachedCurrentTime parameter.
    if (!m_cachedCurrentTimeData.scrollOffset && !m_cachedCurrentTimeData.scrollContainerSize)
        return { };

    auto rangeStart = m_cachedCurrentTimeData.subjectOffset - m_cachedCurrentTimeData.scrollContainerSize;
    auto range = m_cachedCurrentTimeData.subjectSize + m_cachedCurrentTimeData.scrollContainerSize;
    auto rangeEnd = rangeStart + range;

    return {
        m_cachedCurrentTimeData.scrollOffset,
        rangeStart + m_cachedCurrentTimeData.insetEnd + m_cachedCurrentTimeData.stickinessData.rangeStartAdjustment(),
        rangeEnd - m_cachedCurrentTimeData.insetStart + m_cachedCurrentTimeData.stickinessData.rangeEndAdjustment()
    };
}

std::pair<double, double> ViewTimeline::intervalForTimelineRangeName(const ScrollTimeline::Data& data, const Style::SingleAnimationRangeName name) const
{
    auto subjectRangeStart = [&]() -> double {
        switch (name) {
        case Style::SingleAnimationRangeName::Normal:
        case Style::SingleAnimationRangeName::Omitted:
        case Style::SingleAnimationRangeName::Cover:
        case Style::SingleAnimationRangeName::EntryCrossing:
            return data.rangeStart;
        case Style::SingleAnimationRangeName::Scroll:
            return 0.0;
        case Style::SingleAnimationRangeName::Entry:
            // https://drafts.csswg.org/scroll-animations-1/#valdef-animation-timeline-range-entry
            // 0% is equivalent to 0% of the cover range.
            return intervalForTimelineRangeName(data, Style::SingleAnimationRangeName::Cover).first;
        case Style::SingleAnimationRangeName::Contain:
            return data.rangeStart + m_cachedCurrentTimeData.subjectSize + m_cachedCurrentTimeData.stickinessData.entryDistanceAdjustment();
        case Style::SingleAnimationRangeName::Exit:
            // https://drafts.csswg.org/scroll-animations-1/#valdef-animation-timeline-range-exit
            // 0% is equivalent to 100% of the contain range.
            return intervalForTimelineRangeName(data, Style::SingleAnimationRangeName::Contain).second;
        case Style::SingleAnimationRangeName::ExitCrossing:
            return data.rangeEnd - m_cachedCurrentTimeData.subjectSize - m_cachedCurrentTimeData.stickinessData.exitDistanceAdjustment();
        default:
            break;
        }
        ASSERT_NOT_REACHED();
        return 0.0;
    }();

    auto subjectRangeEnd = [&]() -> double {
        switch (name) {
        case Style::SingleAnimationRangeName::Normal:
        case Style::SingleAnimationRangeName::Omitted:
        case Style::SingleAnimationRangeName::Cover:
        case Style::SingleAnimationRangeName::ExitCrossing:
            return data.rangeEnd;
        case Style::SingleAnimationRangeName::Scroll:
            return m_cachedCurrentTimeData.maxScrollOffset;
        case Style::SingleAnimationRangeName::Exit:
            // https://drafts.csswg.org/scroll-animations-1/#valdef-animation-timeline-range-exit
            // 100% is equivalent to 100% of the cover range.
            return intervalForTimelineRangeName(data, Style::SingleAnimationRangeName::Cover).second;
        case Style::SingleAnimationRangeName::Contain:
            return data.rangeEnd - m_cachedCurrentTimeData.subjectSize - m_cachedCurrentTimeData.stickinessData.exitDistanceAdjustment();
        case Style::SingleAnimationRangeName::Entry:
            // https://drafts.csswg.org/scroll-animations-1/#valdef-animation-timeline-range-entry
            // 100% is equivalent to 0% of the contain range.
            return intervalForTimelineRangeName(data, Style::SingleAnimationRangeName::Contain).first;
        case Style::SingleAnimationRangeName::EntryCrossing:
            return data.rangeStart + m_cachedCurrentTimeData.subjectSize + m_cachedCurrentTimeData.stickinessData.entryDistanceAdjustment();
        default:
            break;
        }
        ASSERT_NOT_REACHED();
        return 0.0;
    }();

    if (subjectRangeEnd < subjectRangeStart)
        std::swap(subjectRangeStart, subjectRangeEnd);

    return { subjectRangeStart, subjectRangeEnd };
}

template<typename F> double ViewTimeline::mapOffsetToTimelineRange(const ScrollTimeline::Data& data, const Style::SingleAnimationRangeName name, F&& valueWithinSubjectRange) const
{
    auto timelineRange = data.rangeEnd - data.rangeStart;
    ASSERT(timelineRange);
    auto [subjectRangeStart, subjectRangeEnd] = intervalForTimelineRangeName(data, name);
    auto subjectRange = subjectRangeEnd - subjectRangeStart;
    auto positionWithinContainer = subjectRangeStart + valueWithinSubjectRange(subjectRange);
    auto positionWithinTimelineRange = positionWithinContainer - data.rangeStart;
    return positionWithinTimelineRange / timelineRange;
}

std::pair<double, double> ViewTimeline::offsetIntervalForTimelineRangeName(const Style::SingleAnimationRangeName name) const
{
    auto data = computeTimelineData();
    auto computeOffset = [&](double offset) {
        return mapOffsetToTimelineRange(data, name, [&](const float& subjectRange) {
            return offset * subjectRange;
        });
    };
    return { computeOffset(0), computeOffset(1) };
}

std::pair<double, double> ViewTimeline::offsetIntervalForAttachmentRange(const ResolvableTimelineRange& resolvableTimelineRange) const
{
    auto data = computeTimelineData();
    auto timelineRange = data.rangeEnd - data.rangeStart;
    ASSERT(timelineRange);

    auto offsetForSingleTimelineRange = [&](const auto& edge, auto zoom) {
        auto [conversionRangeStart, conversionRangeEnd] = intervalForTimelineRangeName(data, edge.name());
        auto conversionRange = conversionRangeEnd - conversionRangeStart;
        auto convertedValue = Style::evaluate<float>(edge.offset(), conversionRange, zoom);
        auto position = conversionRangeStart + convertedValue;
        return (position - data.rangeStart) / timelineRange;
    };

    return {
        offsetForSingleTimelineRange(resolvableTimelineRange.start, resolvableTimelineRange.startZoom),
        offsetForSingleTimelineRange(resolvableTimelineRange.end, resolvableTimelineRange.endZoom)
    };
}

std::pair<WebAnimationTime, WebAnimationTime> ViewTimeline::intervalForAttachmentRange(const ResolvableTimelineRange& resolvableTimelineRange) const
{
    // https://drafts.csswg.org/scroll-animations-1/#view-timelines-ranges
    auto data = computeTimelineData();
    auto timelineRange = data.rangeEnd - data.rangeStart;
    if (!timelineRange)
        return { WebAnimationTime::fromPercentage(0), WebAnimationTime::fromPercentage(100) };

    auto computeTime = [&](const auto& edge, auto zoom) {
        auto mappedOffset = mapOffsetToTimelineRange(data, edge.name(), [&](const float& subjectRange) {
            return Style::evaluate<float>(edge.offset(), subjectRange, zoom);
        });
        return WebAnimationTime::fromPercentage(mappedOffset * 100);
    };

    if (resolvableTimelineRange.isDefault()) {
        auto range = defaultRange();
        return {
            computeTime(range.start, Style::ZoomFactor::none()),
            computeTime(range.end, Style::ZoomFactor::none()),
        };
    }

    return {
        computeTime(resolvableTimelineRange.start, resolvableTimelineRange.startZoom),
        computeTime(resolvableTimelineRange.end, resolvableTimelineRange.endZoom),
    };
}

Ref<CSSNumericValue> ViewTimeline::startOffset() const
{
    return CSSNumericFactory::px(computeTimelineData().rangeStart);
}

Ref<CSSNumericValue> ViewTimeline::endOffset() const
{
    return CSSNumericFactory::px(computeTimelineData().rangeEnd);
}

bool ViewTimeline::matchesAnonymousViewFunctionForSubject(const Style::ViewFunction& viewFunction, const Styleable& subject) const
{
    return isStyleOriginated() && name().isEmpty() && m_insets == viewFunction->insets && axis() == viewFunction->axis && m_subject.styleable() == subject;
}

WTF::TextStream& operator<<(WTF::TextStream& ts, const StickinessAdjustmentData& stickiness)
{
    ts << "[ TopOrLeftAdjustment: "_s << stickiness.stickyTopOrLeftAdjustment << ", TopOrLeftLocation: "_s << stickiness.topOrLeftAdjustmentLocation << ", BottomOrRightAdjustment: "_s << stickiness.stickyBottomOrRightAdjustment << ", BottomOrRightLocation: "_s << stickiness.bottomOrRightAdjustmentLocation << " ]"_s;
    return ts;
}

WTF::TextStream& operator<<(WTF::TextStream& ts, const StickinessAdjustmentData::StickinessLocation& stickiness)
{
    switch (stickiness) {
    case StickinessAdjustmentData::StickinessLocation::BeforeEntry: ts << "BeforeEntry"_s; break;
    case StickinessAdjustmentData::StickinessLocation::DuringEntry: ts << "DuringEntry"_s; break;
    case StickinessAdjustmentData::StickinessLocation::WhileContained: ts << "WhileContained"_s; break;
    case StickinessAdjustmentData::StickinessLocation::WhileCovering: ts << "WhileCovering"_s; break;
    case StickinessAdjustmentData::StickinessLocation::DuringExit: ts << "DuringExit"_s; break;
    case StickinessAdjustmentData::StickinessLocation::AfterExit: ts << "AfterExit"_s; break;
    }
    return ts;
}

TextStream& operator<<(TextStream& ts, const ViewTimeline& timeline)
{
    return ts << timeline.name() << ' ' << timeline.axis() << ' ' << timeline.insets();
}

} // namespace WebCore
