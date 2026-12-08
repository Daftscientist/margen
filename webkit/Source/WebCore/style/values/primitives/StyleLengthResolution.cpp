/*
 * Copyright (C) 2025-2026 Samuel Weinig <sam@webkit.org>
 * Copyright (C) 2026 Apple Inc. All rights reserved.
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
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "StyleLengthResolution.h"

#include "BoxSides.h"
#include "CSSPrimitiveNumericUnits.h"
#include "CSSToLengthConversionData.h"
#include "ContainerNodeInlines.h"
#include "ContainerQueryEvaluator.h"
#include "Document.h"
#include "Element.h"
#include "FontCascadeInlines.h"
#include "FontCascadeDescription.h"
#include "FontMetrics.h"
#include "NodeRenderStyle.h"
#include "RenderObjectDocument.h"
#include "RenderView.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleLineHeight.h"
#include "StyleResolutionContexts.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"

namespace WebCore {
namespace Style {

static const LengthResolutionContext* lengthResolutionContext(const CSSToLengthConversionData& conversionData)
{
    return static_cast<const LengthResolutionContext*>(conversionData.context());
}

static double NODELETE adjustValueForPageZoom(double dimension, const CSSToLengthConversionData& conversionData)
{
    auto* resolutionContext = lengthResolutionContext(conversionData);
    if (conversionData.rangeZoomOption() != CSS::RangeZoomOptions::Unzoomed)
        return dimension;

    auto* style = (resolutionContext ? resolutionContext->style() : nullptr);
    if (!resolutionContext || !style || !evaluationTimeZoomEnabled(*style))
        return dimension;

    auto viewport = resolutionContext->viewportInputs();
    if (!viewport.hasActiveRenderView)
        return dimension;

    return dimension / viewport.pageZoomFactor;
}

static double NODELETE lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis logicalAxis, const FloatSize& size, const Style::ComputedStyle* style)
{
    if (!style)
        return 0;

    switch (mapAxisLogicalToPhysical(style->writingMode(), logicalAxis)) {
    case BoxAxis::Horizontal:
        return size.width();
    case BoxAxis::Vertical:
        return size.height();
    }

    RELEASE_ASSERT_NOT_REACHED();
}

static double NODELETE lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis logicalAxis, const FloatSize& size, const Document& document)
{
    auto* rootElement = document.documentElement();
    if (!rootElement)
        return 0;

    return lengthOfViewportPhysicalAxisForLogicalAxis(logicalAxis, size, rootElement->renderStyle());
}

// Raw font metrics include the usedZoomFactor. In evaluation-time zoom mode with the Unzoomed
// range option, normalize by usedZoomFactor so that font-relative units (ex, cap, ch, ic) scale
// consistently with em.
static double unzoomFontMetricIfNeeded(double metric, const FontDescription& fontDescription, CSS::RangeZoomOptions rangeZoomOption)
{
    if (fontDescription.evaluationTimeZoomEnabled() && rangeZoomOption == CSS::RangeZoomOptions::Unzoomed) {
        if (auto usedZoomFactor = fontDescription.usedZoomFactor(); usedZoomFactor > 0)
            return metric / usedZoomFactor;
    }
    return metric;
}

double computeUnzoomedNonCalcLengthDouble(double value, CSS::LengthUnit lengthUnit, CSSPropertyID propertyToCompute, const FontCascade* fontCascadeForUnit, CSS::RangeZoomOptions rangeZoomOption, const RenderView* renderView)
{
    return computeUnzoomedNonCalcLengthDouble(value, lengthUnit, propertyToCompute, fontCascadeForUnit, rangeZoomOption, renderView ? &renderView->document() : nullptr);
}

double computeUnzoomedNonCalcLengthDouble(double value, CSS::LengthUnit lengthUnit, CSSPropertyID propertyToCompute, const FontCascade* fontCascadeForUnit, CSS::RangeZoomOptions rangeZoomOption, const Document* viewportDocument)
{
    // The view facts are read when a viewport-percentage unit asks, as the render view was.
    std::optional<StyleViewportInputs> viewportFacts;
    auto hasViewport = [&] {
        if (!viewportFacts)
            viewportFacts = viewportDocument ? queryFactsServices().viewportInputs(*viewportDocument) : StyleViewportInputs { };
        return viewportFacts->hasActiveRenderView;
    };
    auto viewportSize = [&](CSSViewportUnitKind kind) -> FloatSize {
        switch (kind) {
        case CSSViewportUnitKind::Default:
            return viewportFacts->defaultViewportSize.value_or(FloatSize { });
        case CSSViewportUnitKind::Small:
            return viewportFacts->smallViewportSize.value_or(FloatSize { });
        case CSSViewportUnitKind::Large:
            return viewportFacts->largeViewportSize.value_or(FloatSize { });
        case CSSViewportUnitKind::Dynamic:
            return viewportFacts->dynamicViewportSize.value_or(FloatSize { });
        }
        RELEASE_ASSERT_NOT_REACHED();
    };

    using enum CSS::LengthUnit;

    auto effectiveRangeZoomOption = (propertyToCompute == CSSPropertyFontSize)
        ? CSS::RangeZoomOptions::Unzoomed
        : rangeZoomOption;

    switch (lengthUnit) {
    case Px:
        return value;
    case Cm:
        return CSS::pixelsPerCm * value;
    case Mm:
        return CSS::pixelsPerMm * value;
    case Q:
        return CSS::pixelsPerQ * value;
    case In:
        return CSS::pixelsPerInch * value;
    case Pt:
        return CSS::pixelsPerPt * value;
    case Pc:
        return CSS::pixelsPerPc * value;

    // MARK: "font dependent" and "root font dependent" resolution

    case Em:
    case QuirkyEm:
    case Rem: {
        ASSERT(fontCascadeForUnit);
        auto& fontDescription = fontCascadeForUnit->fontDescription();
        return ((propertyToCompute == CSSPropertyFontSize) ? fontDescription.specifiedSize() :  fontDescription.computedSizeForRangeZoomOption(effectiveRangeZoomOption)) * value;
    }
    case Ex:
    case Rex: {
        ASSERT(fontCascadeForUnit);
        auto& fontDescription = fontCascadeForUnit->fontDescription();
        auto& fontMetrics = fontCascadeForUnit->metricsOfPrimaryFont();
        if (fontMetrics.xHeight())
            return unzoomFontMetricIfNeeded(fontMetrics.xHeight().value(), fontDescription, effectiveRangeZoomOption) * value;
        return ((propertyToCompute == CSSPropertyFontSize) ? fontDescription.specifiedSize() : fontDescription.computedSizeForRangeZoomOption(effectiveRangeZoomOption)) / 2.0 * value;
    }
    case Cap:
    case Rcap: {
        ASSERT(fontCascadeForUnit);
        auto& fontDescription = fontCascadeForUnit->fontDescription();
        auto& fontMetrics = fontCascadeForUnit->metricsOfPrimaryFont();
        if (fontMetrics.capHeight())
            return unzoomFontMetricIfNeeded(fontMetrics.capHeight().value(), fontDescription, effectiveRangeZoomOption) * value;
        return unzoomFontMetricIfNeeded(fontMetrics.intAscent(), fontDescription, effectiveRangeZoomOption) * value;
    }
    case Ch:
    case Rch: {
        ASSERT(fontCascadeForUnit);
        auto& fontDescription = fontCascadeForUnit->fontDescription();
        return unzoomFontMetricIfNeeded(fontCascadeForUnit->zeroWidth(), fontDescription, effectiveRangeZoomOption) * value;
    }
    case Ic:
    case Ric: {
        ASSERT(fontCascadeForUnit);
        auto& fontDescription = fontCascadeForUnit->fontDescription();
        auto ideogramWidth = fontCascadeForUnit->metricsOfPrimaryFont().ideogramWidth();
        if (!ideogramWidth)
            return fontDescription.computedSizeForRangeZoomOption(effectiveRangeZoomOption) * value;
        return unzoomFontMetricIfNeeded(ideogramWidth.value(), fontDescription, effectiveRangeZoomOption) * value;
    }

    // MARK: "viewport percentage" resolution

    case Vh:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Default).height() / 100.0 * value : 0;
    case Vw:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Default).width() / 100.0 * value : 0;
    case Vmax:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Default).maxDimension() / 100.0 * value : value;
    case Vmin:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Default).minDimension() / 100.0 * value : value;
    case Vb:
        return hasViewport() ? lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Block, viewportSize(CSSViewportUnitKind::Default), *viewportDocument) / 100.0 * value : 0;
    case Vi:
        return hasViewport() ? lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Inline, viewportSize(CSSViewportUnitKind::Default), *viewportDocument) / 100.0 * value : 0;
    case Svh:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Small).height() / 100.0 * value : 0;
    case Svw:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Small).width() / 100.0 * value : 0;
    case Svmax:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Small).maxDimension() / 100.0 * value : value;
    case Svmin:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Small).minDimension() / 100.0 * value : value;
    case Svb:
        return hasViewport() ? lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Block, viewportSize(CSSViewportUnitKind::Small), *viewportDocument) / 100.0 * value : 0;
    case Svi:
        return hasViewport() ? lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Inline, viewportSize(CSSViewportUnitKind::Small), *viewportDocument) / 100.0 * value : 0;
    case Lvh:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Large).height() / 100.0 * value : 0;
    case Lvw:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Large).width() / 100.0 * value : 0;
    case Lvmax:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Large).maxDimension() / 100.0 * value : value;
    case Lvmin:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Large).minDimension() / 100.0 * value : value;
    case Lvb:
        return hasViewport() ? lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Block, viewportSize(CSSViewportUnitKind::Large), *viewportDocument) / 100.0 * value : 0;
    case Lvi:
        return hasViewport() ? lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Inline, viewportSize(CSSViewportUnitKind::Large), *viewportDocument) / 100.0 * value : 0;
    case Dvh:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Dynamic).height() / 100.0 * value : 0;
    case Dvw:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Dynamic).width() / 100.0 * value : 0;
    case Dvmax:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Dynamic).maxDimension() / 100.0 * value : value;
    case Dvmin:
        return hasViewport() ? viewportSize(CSSViewportUnitKind::Dynamic).minDimension() / 100.0 * value : value;
    case Dvb:
        return hasViewport() ? lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Block, viewportSize(CSSViewportUnitKind::Dynamic), *viewportDocument) / 100.0 * value : 0;
    case Dvi:
        return hasViewport() ? lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Inline, viewportSize(CSSViewportUnitKind::Dynamic), *viewportDocument) / 100.0 * value : 0;

    case Lh:
    case Rlh:
    case Cqw:
    case Cqh:
    case Cqi:
    case Cqb:
    case Cqmin:
    case Cqmax:
        ASSERT_NOT_REACHED();
        return -1.0;
    }

    RELEASE_ASSERT_NOT_REACHED();
}

static double adjustZoomStateForFontRelativeUnitsIfNeeded(double value, const CSSToLengthConversionData& conversionData)
{
    auto* resolutionContext = lengthResolutionContext(conversionData);
    // Apply text zoom for font-relative units when evaluationTimeZoomEnabled with unzoomed range option.
    // computedSizeForRangeZoomOption returns unzoomed font size when rangeZoomOption is Unzoomed,
    // so we need to multiply by text zoom to get the correct final value.
    // We explicitly use zoomWithTextZoomFactor() here instead of conversionData.zoom() because
    // zoomWithTextZoomFactor() is guaranteed to return only the text zoom factor (not page zoom or other zoom types)
    // when evaluationTimeZoomEnabled is true. This ensures font-relative units scale correctly with text zoom
    // while remaining independent of other zoom mechanisms.
    if (conversionData.evaluationTimeZoomEnabled() && conversionData.rangeZoomOption() == CSS::RangeZoomOptions::Unzoomed) {
        if (CheckedPtr builderState = (resolutionContext ? resolutionContext->styleBuilderState() : nullptr)) {
            auto textZoom = builderState->zoomWithTextZoomFactor();
            return value * textZoom;
        }
    }
    return value;
}

double computeCanonicalNonCalcLengthDouble(double value, CSS::LengthUnit lengthUnit, const CSSToLengthConversionData& conversionData)
{
    auto* resolutionContext = lengthResolutionContext(conversionData);
    // We are only interested in canonicalizing to `px`, not adjusting for zoom, which will be handled later. When computing font-size, zoom is not applied in the same way, so must be special cased here.
    auto computedValue = computeNonCalcLengthDouble(value, lengthUnit, conversionData);
    if (conversionData.computingFontSize() || (conversionData.evaluationTimeZoomEnabled() && conversionData.rangeZoomOption() == CSS::RangeZoomOptions::Unzoomed))
        return computedValue;

    return computedValue / (resolutionContext ? resolutionContext->style() : nullptr)->usedZoom();
}

double computeNonCalcLengthDouble(double value, CSS::LengthUnit lengthUnit, const CSSToLengthConversionData& conversionData)
{
    if (auto* context = conversionData.context())
        return context->resolveNonCalcLength(value, lengthUnit, conversionData);

    // Preserve resolution with default conversion data without reaching style or render code.
    using enum CSS::LengthUnit;
    switch (lengthUnit) {
    case Px:
        break;
    case Cm:
        value = CSS::pixelsPerCm * value;
        break;
    case Mm:
        value = CSS::pixelsPerMm * value;
        break;
    case Q:
        value = CSS::pixelsPerQ * value;
        break;
    case In:
        value = CSS::pixelsPerInch * value;
        break;
    case Pt:
        value = CSS::pixelsPerPt * value;
        break;
    case Pc:
        value = CSS::pixelsPerPc * value;
        break;
    case Vh:
    case Vw:
    case Vmax:
    case Vmin:
    case Vb:
    case Vi:
    case Svh:
    case Svw:
    case Svmax:
    case Svmin:
    case Svb:
    case Svi:
    case Lvh:
    case Lvw:
    case Lvmax:
    case Lvmin:
    case Lvb:
    case Lvi:
    case Dvh:
    case Dvw:
    case Dvmax:
    case Dvmin:
    case Dvb:
    case Dvi:
    case Cqw:
    case Cqh:
        return value * 0.0;
    case Rlh:
        // Without a root style the original resolver left rlh unchanged and, as a
        // root-font-relative unit, did not apply zoom.
        return value;
    default:
        // Font, line-height and logical container units dereferenced the style in the
        // original resolver, so they still require a context.
        ASSERT_NOT_REACHED();
        return 0;
    }
    return conversionData.computingFontSize() ? value : value * conversionData.zoom();
}

double LengthResolutionContext::resolveNonCalcLength(double value, CSS::LengthUnit lengthUnit, const CSSToLengthConversionData& conversionData) const
{
    auto* resolutionContext = lengthResolutionContext(conversionData);
    using enum CSS::LengthUnit;

    auto resolveContainerUnit = [&](CQ::Axis physicalAxis) -> std::optional<double> {
        ASSERT(physicalAxis == CQ::Axis::Width || physicalAxis == CQ::Axis::Height);

        conversionData.setUsesContainerUnits();

        RefPtr element = (resolutionContext ? resolutionContext->elementForContainerUnitResolution() : nullptr);
        if (!element)
            return { };

        auto mode = !(resolutionContext ? resolutionContext->style() : nullptr)->pseudoElementType()
            ? Style::ContainerQueryEvaluator::SelectionMode::Element
            : Style::ContainerQueryEvaluator::SelectionMode::PseudoElement;

        // "The query container for each axis is the nearest ancestor container that accepts container size queries on that axis."
        while ((element = Style::ContainerQueryEvaluator::selectContainer(CQ::ContainerRequirements { physicalAxis }, nullString(), *element, mode))) {
            // contentBoxSize is present only for a box, and only a box that can answer size queries is a container here.
            auto container = queryFactsServices().containerFacts(*element);
            if (container.contentBoxSize && container.hasEligibleContainmentForSizeQuery) {
                auto widthOrHeight = physicalAxis == CQ::Axis::Width ? container.contentBoxSize->width() : container.contentBoxSize->height();
                auto adjustedWidthOrHeight = widthOrHeight.toDouble();

                if (!conversionData.computingFontSize())
                    adjustedWidthOrHeight = adjustValueForPageZoom(adjustedWidthOrHeight, conversionData);

                return adjustedWidthOrHeight * value / 100;
            }
            // For pseudo-elements the element itself can be the container. Avoid looping forever.
            mode = Style::ContainerQueryEvaluator::SelectionMode::Element;
        }
        return { };
    };

    switch (lengthUnit) {
    case Px:
        break;
    case Cm:
        value = CSS::pixelsPerCm * value;
        break;
    case Mm:
        value = CSS::pixelsPerMm * value;
        break;
    case Q:
        value = CSS::pixelsPerQ * value;
        break;
    case In:
        value = CSS::pixelsPerInch * value;
        break;
    case Pt:
        value = CSS::pixelsPerPt * value;
        break;
    case Pc:
        value = CSS::pixelsPerPc * value;
        break;

    // MARK: "font dependent" resolution

    case Em:
    case QuirkyEm:
    case Ex:
    case Cap:
    case Ch:
    case Ic:
        value = computeUnzoomedNonCalcLengthDouble(value, lengthUnit, conversionData.propertyToCompute(), &resolutionContext->fontCascadeForFontUnits(conversionData), conversionData.rangeZoomOption());
        value = adjustZoomStateForFontRelativeUnitsIfNeeded(value, conversionData);
        break;

    case Lh:
        if (conversionData.computingLineHeight() || conversionData.computingFontSize()) {
            // Try to get the parent's computed line-height, or fall back to the initial line-height of this element's font spacing.
            value *= (resolutionContext ? resolutionContext->parentStyle() : nullptr) ? (resolutionContext ? resolutionContext->parentStyle() : nullptr)->computedLineHeight() : resolutionContext->fontCascadeForFontUnits(conversionData).metricsOfPrimaryFont().intLineSpacing();
        } else {
            auto* style = (resolutionContext ? resolutionContext->style() : nullptr);
            auto computedFontSize = style->fontDescription().computedSizeForRangeZoomOption(conversionData.rangeZoomOption());
            Style::LineHeightEvaluationContext context { computedFontSize, style->metricsOfPrimaryFont().lineSpacing() };
            value *= Style::evaluate<float>(style->lineHeight(), context, Style::ZoomFactor { conversionData.zoom() });
        }
        break;

    // MARK: "root font dependent" resolution

    case Rcap:
    case Rch:
    case Rem:
    case Rex:
    case Ric:
        value = computeUnzoomedNonCalcLengthDouble(value, lengthUnit, conversionData.propertyToCompute(), (resolutionContext ? resolutionContext->rootStyle() : nullptr) ? &(resolutionContext ? resolutionContext->rootStyle() : nullptr)->fontCascade() : &resolutionContext->fontCascadeForFontUnits(conversionData), conversionData.rangeZoomOption());
        value = adjustZoomStateForFontRelativeUnitsIfNeeded(value, conversionData);
        break;

    case Rlh:
        if (auto* rootStyle = (resolutionContext ? resolutionContext->rootStyle() : nullptr)) {
            if (conversionData.computingLineHeight() || conversionData.computingFontSize())
                value *= Style::evaluate<float>(rootStyle->specifiedLineHeight(), Style::LineHeightEvaluationContext { rootStyle->computedFontSize(), rootStyle->metricsOfPrimaryFont().lineSpacing() }, rootStyle->usedZoomForLength());
            else {
                auto computedFontSize = rootStyle->fontDescription().computedSizeForRangeZoomOption(conversionData.rangeZoomOption());
                Style::LineHeightEvaluationContext context { computedFontSize, rootStyle->metricsOfPrimaryFont().lineSpacing() };
                value *= Style::evaluate<float>(rootStyle->lineHeight(), context, Style::ZoomFactor { conversionData.zoom() });
            }
        }
        break;

    // MARK: "viewport-percentage" resolution

    case Vh:
        return value * adjustValueForPageZoom(conversionData.defaultViewportFactor().height(), conversionData);

    case Vw:
        return value * adjustValueForPageZoom(conversionData.defaultViewportFactor().width(), conversionData);

    case Vmax:
        return value * adjustValueForPageZoom(conversionData.defaultViewportFactor().maxDimension(), conversionData);

    case Vmin:
        return value * adjustValueForPageZoom(conversionData.defaultViewportFactor().minDimension(), conversionData);

    case Vb:
        return value * adjustValueForPageZoom(lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Block, conversionData.defaultViewportFactor(), (resolutionContext ? resolutionContext->style() : nullptr)), conversionData);

    case Vi:
        return value * adjustValueForPageZoom(lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Inline, conversionData.defaultViewportFactor(), (resolutionContext ? resolutionContext->style() : nullptr)), conversionData);

    case Svh:
        return value * adjustValueForPageZoom(conversionData.smallViewportFactor().height(), conversionData);

    case Svw:
        return value * adjustValueForPageZoom(conversionData.smallViewportFactor().width(), conversionData);

    case Svmax:
        return value * adjustValueForPageZoom(conversionData.smallViewportFactor().maxDimension(), conversionData);

    case Svmin:
        return value * adjustValueForPageZoom(conversionData.smallViewportFactor().minDimension(), conversionData);

    case Svb:
        return value * adjustValueForPageZoom(lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Block, conversionData.smallViewportFactor(), (resolutionContext ? resolutionContext->style() : nullptr)), conversionData);

    case Svi:
        return value * adjustValueForPageZoom(lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Inline, conversionData.smallViewportFactor(), (resolutionContext ? resolutionContext->style() : nullptr)), conversionData);

    case Lvh:
        return value * adjustValueForPageZoom(conversionData.largeViewportFactor().height(), conversionData);

    case Lvw:
        return value * adjustValueForPageZoom(conversionData.largeViewportFactor().width(), conversionData);

    case Lvmax:
        return value * adjustValueForPageZoom(conversionData.largeViewportFactor().maxDimension(), conversionData);

    case Lvmin:
        return value * adjustValueForPageZoom(conversionData.largeViewportFactor().minDimension(), conversionData);

    case Lvb:
        return value * adjustValueForPageZoom(lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Block, conversionData.largeViewportFactor(), (resolutionContext ? resolutionContext->style() : nullptr)), conversionData);

    case Lvi:
        return value * adjustValueForPageZoom(lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Inline, conversionData.largeViewportFactor(), (resolutionContext ? resolutionContext->style() : nullptr)), conversionData);

    case Dvh:
        return value * adjustValueForPageZoom(conversionData.dynamicViewportFactor().height(), conversionData);

    case Dvw:
        return value * adjustValueForPageZoom(conversionData.dynamicViewportFactor().width(), conversionData);

    case Dvmax:
        return value * adjustValueForPageZoom(conversionData.dynamicViewportFactor().maxDimension(), conversionData);

    case Dvmin:
        return value * adjustValueForPageZoom(conversionData.dynamicViewportFactor().minDimension(), conversionData);

    case Dvb:
        return value * adjustValueForPageZoom(lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Block, conversionData.dynamicViewportFactor(), (resolutionContext ? resolutionContext->style() : nullptr)), conversionData);

    case Dvi:
        return value * adjustValueForPageZoom(lengthOfViewportPhysicalAxisForLogicalAxis(LogicalBoxAxis::Inline, conversionData.dynamicViewportFactor(), (resolutionContext ? resolutionContext->style() : nullptr)), conversionData);

    // MARK: "container-percentage" resolution

    case Cqw: {
        if (auto resolvedValue = resolveContainerUnit(CQ::Axis::Width))
            return *resolvedValue;
        return computeNonCalcLengthDouble(value, Svw, conversionData);
    }

    case Cqh: {
        if (auto resolvedValue = resolveContainerUnit(CQ::Axis::Height))
            return *resolvedValue;
        return computeNonCalcLengthDouble(value, Svh, conversionData);
    }

    case Cqi: {
        if (auto resolvedValue = resolveContainerUnit((resolutionContext ? resolutionContext->style() : nullptr)->writingMode().isHorizontal() ? CQ::Axis::Width : CQ::Axis::Height))
            return *resolvedValue;
        return computeNonCalcLengthDouble(value, Svi, conversionData);
    }

    case Cqb: {
        if (auto resolvedValue = resolveContainerUnit((resolutionContext ? resolutionContext->style() : nullptr)->writingMode().isHorizontal() ? CQ::Axis::Height : CQ::Axis::Width))
            return *resolvedValue;
        return computeNonCalcLengthDouble(value, Svb, conversionData);
    }

    case Cqmax:
        if (value < 0)
            return std::min(computeNonCalcLengthDouble(value, Cqb, conversionData), computeNonCalcLengthDouble(value, Cqi, conversionData));
        return std::max(computeNonCalcLengthDouble(value, Cqb, conversionData), computeNonCalcLengthDouble(value, Cqi, conversionData));

    case Cqmin:
        if (value < 0)
            return std::max(computeNonCalcLengthDouble(value, Cqb, conversionData), computeNonCalcLengthDouble(value, Cqi, conversionData));
        return std::min(computeNonCalcLengthDouble(value, Cqb, conversionData), computeNonCalcLengthDouble(value, Cqi, conversionData));
    }

    // We do not apply the zoom factor when we are computing the value of the font-size property. The zooming
    // for font sizes is much more complicated, since we have to worry about enforcing the minimum font size preference
    // as well as enforcing the implicit "smart minimum."
    if (conversionData.computingFontSize() || isFontOrRootFontRelativeLength(lengthUnit))
        return value;

    return value * conversionData.zoom();
}

bool equalForLengthResolution(const Style::ComputedStyle& styleA, const Style::ComputedStyle& styleB)
{
    // These properties affect results of `computeNonCalcLengthDouble` above.

    if (styleA.fontDescription().computedSize() != styleB.fontDescription().computedSize())
        return false;
    if (styleA.fontDescription().specifiedSize() != styleB.fontDescription().specifiedSize())
        return false;

    if (styleA.metricsOfPrimaryFont().xHeight() != styleB.metricsOfPrimaryFont().xHeight())
        return false;
    if (styleA.metricsOfPrimaryFont().zeroWidth() != styleB.metricsOfPrimaryFont().zeroWidth())
        return false;

    if (styleA.zoom() != styleB.zoom())
        return false;

    return true;
}

double emToPxDouble(double value, const CSSToLengthConversionData& conversionData)
{
    return computeNonCalcLengthDouble(value, CSS::LengthUnit::Em, conversionData);
}

double emToPxDouble(double value, const Style::ComputedStyle& style)
{
    return computeNonCalcLengthDouble(value, CSS::LengthUnit::Em, conversionDataForStyle(style, nullptr, nullptr, static_cast<const Document*>(nullptr)));
}

} // namespace Style
} // namespace WebCore
