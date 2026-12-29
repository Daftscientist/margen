/*
 * Copyright (C) 2022 Apple Inc. All rights reserved.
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
#include "MediaQueryFeatures.h"

#include "CSSPrimitiveNumericCategory.h"
#include "CommonAtomStrings.h"
#include "ComputedStyleDependencies.h"
#include "DocumentQuirks.h"
#include "MediaQueryEvaluator.h"
#include "ScreenProperties.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleEnvironment.h"
#include "StyleResolutionContexts.h"
#include "StyleScopeInvalidationServices.h"
#include "StyleStandaloneViewport.h"
#include "Theme.h"
#include "Widget.h"
#include <wtf/Function.h>

namespace WebCore::MQ {
namespace {

using MatchingIdentifiers = Vector<CSSValueID, 1>;

static float deviceScaleFactor(const FeatureEvaluationContext& context)
{
    auto* environment = Style::styleEnvironmentFor(context.document.get());
    if (!environment)
        return 0;

    auto mediaType = environment->mediaType();
    if (mediaType == screenAtom())
        return environment->deviceScaleFactor();

    if (mediaType == printAtom()) {
        // The resolution of images while printing should not depend on the dpi
        // of the screen. Until we support proper ways of querying this info
        // we use 300px which is considered minimum for current printers.
        return 3.125; // 300dpi / 96dpi;
    }
    return 0;
}

static EvaluationResult evaluateAnimation(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto&) { return true; };
    return evaluateBooleanFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateAnyHover(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        if (context.document->quirks().shouldSupportHoverMediaQueries())
            return MatchingIdentifiers { CSSValueHover };
        auto* environment = Style::styleEnvironmentFor(context.document.get());
        bool isSupported = environment && environment->hoverSupportedByAnyAvailablePointingDevice();
        return MatchingIdentifiers { isSupported ? CSSValueHover : CSSValueNone };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluateAnyPointer(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        auto* environment = Style::styleEnvironmentFor(context.document.get());
        auto pointerCharacteristics = environment ? environment->allPointingDevices() : OptionSet<PointerCharacteristics>();

        MatchingIdentifiers identifiers;
        if (pointerCharacteristics.contains(PointerCharacteristics::Fine))
            identifiers.append(CSSValueFine);
        if (pointerCharacteristics.contains(PointerCharacteristics::Coarse))
            identifiers.append(CSSValueCoarse);
        if (identifiers.isEmpty())
            identifiers.append(CSSValueNone);
        return identifiers;
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluateAspectRatio(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        return Style::styleEnvironmentFor(context.document.get())->layoutSizeForMediaQueries();
    };
    return evaluateRatioFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateColor(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        auto& environment = *Style::styleEnvironmentFor(context.document.get());
        return environment.screenDepthPerComponent(protect(environment.screenQueryWidget()).get());
    };
    return evaluateIntegerFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateColorGamut(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        // FIXME: At some point we should start detecting displays that support more colors.
        MatchingIdentifiers identifiers { CSSValueSRGB };
        auto& environment = *Style::styleEnvironmentFor(context.document.get());
        if (environment.screenSupportsExtendedColor(protect(environment.screenQueryWidget()).get()))
            identifiers.append(CSSValueP3);
        return identifiers;
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluateColorIndex(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto&) { return 0; };
    return evaluateIntegerFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateDeviceAspectRatio(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        if (auto* environment = Style::styleEnvironmentFor(context.document.get()))
            return environment->screenSize();
        return FloatSize { 0.0f, 0.0f };
    };
    return evaluateRatioFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateDeviceHeight(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        if (auto* environment = Style::styleEnvironmentFor(context.document.get()))
            return LayoutUnit { environment->screenSize().height() };
        return LayoutUnit { 0.0f };
    };
    return evaluateLengthFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateDevicePixelRatio(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        return deviceScaleFactor(context);
    };
    return evaluateNumberFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateDeviceWidth(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        if (auto* environment = Style::styleEnvironmentFor(context.document.get()))
            return LayoutUnit { environment->screenSize().width() };
        return LayoutUnit { 0.0f };
    };
    return evaluateLengthFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateDynamicRange(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        bool supportsHighDynamicRange = [&] {
            if (context.document->settings().forcedSupportsHighDynamicRangeValue() == ForcedAccessibilityValue::On)
                return true;
            if (context.document->settings().forcedSupportsHighDynamicRangeValue() == ForcedAccessibilityValue::Off)
                return false;
            return screenSupportsHighDynamicRange(protect(Style::styleEnvironmentFor(context.document.get())->screenQueryWidget()).get());
        }();

        MatchingIdentifiers identifiers { CSSValueStandard };
        if (supportsHighDynamicRange)
            identifiers.append(CSSValueHigh);
        return identifiers;
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluateForcedColors(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        auto* viewport = Style::standaloneViewportOf(context.document.get());
        return MatchingIdentifiers { viewport && viewport->forcedColors ? CSSValueActive : CSSValueNone };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluateGrid(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto&) { return false; };
    return evaluateBooleanFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateHeight(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        auto height = Style::styleEnvironmentFor(context.document.get())->layoutSizeForMediaQueries().height();
        auto viewport = Style::documentStyleServices(context.document.get()).viewportInputs(0);
        if (viewport.hasActiveRenderView && viewport.renderViewStyle)
            height = Style::adjustForAbsoluteZoomFactor(height, viewport.renderViewStyle->usedZoom());
        // A document without a host has no render view style to say its page zoom; its environment does.
        return LayoutUnit { static_cast<float>(height) / Style::standaloneMediaQueryZoom(context.document.get()) };
    };
    return evaluateLengthFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateHover(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        if (context.document->quirks().shouldSupportHoverMediaQueries())
            return MatchingIdentifiers { CSSValueHover };
        auto* environment = Style::styleEnvironmentFor(context.document.get());
        bool isSupported = environment && environment->hoverSupportedByPrimaryPointingDevice();
        return MatchingIdentifiers { isSupported ? CSSValueHover : CSSValueNone };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluateInvertedColors(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        bool isInverted = [&] {
            if (context.document->settings().forcedColorsAreInvertedAccessibilityValue() == ForcedAccessibilityValue::On)
                return true;
            if (context.document->settings().forcedColorsAreInvertedAccessibilityValue() == ForcedAccessibilityValue::Off)
                return false;
            return Style::styleEnvironmentFor(context.document.get())->screenHasInvertedColors();
        }();

        return MatchingIdentifiers { isInverted ? CSSValueInverted : CSSValueNone };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluateMonochrome(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        auto localMainFrameWidget = Style::styleEnvironmentFor(context.document.get())->localMainFrameScreenQueryWidget();
        RefPtr screenWidget = localMainFrameWidget.value_or(nullptr);
        bool isMonochrome = [&] {
            if (context.document->settings().forcedDisplayIsMonochromeAccessibilityValue() == ForcedAccessibilityValue::On)
                return true;
            if (context.document->settings().forcedDisplayIsMonochromeAccessibilityValue() == ForcedAccessibilityValue::Off)
                return false;
            if (localMainFrameWidget)
                return Style::styleEnvironmentFor(context.document.get())->screenIsMonochrome(screenWidget.get());
            return false;
        }();

        return isMonochrome && localMainFrameWidget ? Style::styleEnvironmentFor(context.document.get())->screenDepthPerComponent(screenWidget.get()) : 0;
    };
    return evaluateIntegerFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateOrientation(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        if (context.document->quirks().shouldPreventOrientationMediaQueryFromEvaluatingToLandscape())
            return MatchingIdentifiers { CSSValuePortrait };

        // Square viewport is portrait.
        auto layoutSize = Style::styleEnvironmentFor(context.document.get())->layoutSizeForMediaQueries();
        bool isPortrait = layoutSize.height() >= layoutSize.width();
        return MatchingIdentifiers { isPortrait ? CSSValuePortrait : CSSValueLandscape };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluatePointer(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        auto* environment = Style::styleEnvironmentFor(context.document.get());
        OptionSet<PointerCharacteristics> pointerCharacteristics;
        if (environment) {
            if (auto primaryPointer = environment->primaryPointingDevice())
                pointerCharacteristics.add(*primaryPointer);
        }
        MatchingIdentifiers identifiers;
        if (pointerCharacteristics.contains(PointerCharacteristics::Fine))
            identifiers.append(CSSValueFine);
        if (pointerCharacteristics.contains(PointerCharacteristics::Coarse) && !context.document->quirks().shouldHideCoarsePointerCharacteristics())
            identifiers.append(CSSValueCoarse);
        if (identifiers.isEmpty())
            identifiers.append(CSSValueNone);
        return identifiers;
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluatePrefersContrast(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        // A document without a host has its own answer. Forced colours without a wish for more or less contrast are
        // `custom` (Media Queries 5, `prefers-contrast`).
        if (auto* viewport = Style::standaloneViewportOf(context.document.get())) {
            switch (viewport->contrast) {
            case Style::StandaloneContrast::NoPreference:
                return MatchingIdentifiers { viewport->forcedColors ? CSSValueCustom : CSSValueNoPreference };
            case Style::StandaloneContrast::More:
                return MatchingIdentifiers { CSSValueMore };
            case Style::StandaloneContrast::Less:
                return MatchingIdentifiers { CSSValueLess };
            }
            RELEASE_ASSERT_NOT_REACHED();
        }

        InterfaceContrastPreference userPreferredContrast = [&] {
            switch (context.document->settings().forcedPrefersContrastAccessibilityValue()) {
            case ForcedAccessibilityValue::On:
                return InterfaceContrastPreference::MoreContrast;
            case ForcedAccessibilityValue::Off:
                return InterfaceContrastPreference::NoPreference;
            case ForcedAccessibilityValue::System:
                return Theme::singleton().userPreferredContrast();
            }
            return InterfaceContrastPreference::NoPreference;
        }();

        switch (userPreferredContrast) {
        case InterfaceContrastPreference::NoPreference:
            return MatchingIdentifiers { CSSValueNoPreference };
        case InterfaceContrastPreference::MoreContrast:
            return MatchingIdentifiers { CSSValueMore };
        case InterfaceContrastPreference::LessContrast:
            return MatchingIdentifiers { CSSValueLess };
        }
        RELEASE_ASSERT_NOT_REACHED();
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluatePrefersDarkInterface(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        bool prefersDarkInterface = context.document->settings().useSystemAppearance() && Style::styleEnvironmentFor(context.document.get())->useDarkAppearance();

        return MatchingIdentifiers { prefersDarkInterface ? CSSValuePrefers : CSSValueNoPreference };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluatePrefersReducedMotion(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        bool userPrefersReducedMotion = [&] {
            if (auto* viewport = Style::standaloneViewportOf(context.document.get()))
                return viewport->prefersReducedMotion;
            switch (context.document->settings().forcedPrefersReducedMotionAccessibilityValue()) {
            case ForcedAccessibilityValue::On:
                return true;
            case ForcedAccessibilityValue::Off:
                return false;
            case ForcedAccessibilityValue::System:
                return Theme::singleton().userPrefersReducedMotion();
            }
            return false;
        }();

        return MatchingIdentifiers { userPrefersReducedMotion ? CSSValueReduce : CSSValueNoPreference };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluateResolution(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        return deviceScaleFactor(context);
    };
    return evaluateResolutionFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateScan(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto&) {
        return MatchingIdentifiers { };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluateScripting(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto&) {
        // Scripting does not exist in this engine.
        return MatchingIdentifiers { CSSValueNone };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluateTransform2d(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto&) { return true; };
    return evaluateBooleanFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateTransform3d(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        return Style::documentStyleServices(context.document.get()).canRender3DTransforms();
    };
    return evaluateBooleanFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateTransition(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto&) { return true; };
    return evaluateBooleanFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateUpdate(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        auto* environment = Style::styleEnvironmentFor(context.document.get());
        if (environment && environment->mediaType() == printAtom())
            return MatchingIdentifiers { CSSValueNone };

        // FIXME: Potentially add a hook for ports to change this value.
        return MatchingIdentifiers { CSSValueFast };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluateVideoPlayableInline(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        return context.document->settings().allowsInlineMediaPlayback();
    };
    return evaluateBooleanFeature(feature, valueFunction(context), context.conversionData);
}

static EvaluationResult evaluateWidth(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        auto width = Style::styleEnvironmentFor(context.document.get())->layoutSizeForMediaQueries().width();
        auto viewport = Style::documentStyleServices(context.document.get()).viewportInputs(0);
        if (viewport.hasActiveRenderView && viewport.renderViewStyle)
            width = Style::adjustForAbsoluteZoomFactor(width, viewport.renderViewStyle->usedZoom());
        // A document without a host has no render view style to say its page zoom; its environment does.
        return LayoutUnit { static_cast<float>(width) / Style::standaloneMediaQueryZoom(context.document.get()) };
    };
    return evaluateLengthFeature(feature, valueFunction(context), context.conversionData);
}

#if ENABLE(APPLICATION_MANIFEST)
static EvaluationResult evaluateDisplayMode(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        auto identifier = [&] {
            Ref frame = *context.document->frame();
            auto manifest = frame->page() ? frame->page()->applicationManifest() : std::nullopt;
            if (!manifest)
                return CSSValueBrowser;

            switch (manifest->display) {
            case ApplicationManifest::Display::Fullscreen:
                return CSSValueFullscreen;
            case ApplicationManifest::Display::Standalone:
                return CSSValueStandalone;
            case ApplicationManifest::Display::MinimalUI:
                return CSSValueMinimalUi;
            case ApplicationManifest::Display::Browser:
                return CSSValueBrowser;
            }
            ASSERT_NOT_REACHED();
            return CSSValueBrowser;
        }();

        return MatchingIdentifiers { identifier };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}
#endif

static EvaluationResult evaluateOverflowBlock(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        // FIXME: Match none when scrollEnabled is set to false by UIKit.
        bool matchesPaged = [&] {
            auto* environment = Style::styleEnvironmentFor(context.document.get());
            if (!environment)
                return false;
            return environment->mediaType() == printAtom() || Style::documentStyleServices(context.document.get()).viewportInputs(0).paginated;
        }();
        return MatchingIdentifiers { matchesPaged ? CSSValuePaged : CSSValueScroll };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

static EvaluationResult evaluateOverflowInline(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto&) {
        // FIXME: Match none when scrollEnabled is set to false by UIKit.
        return MatchingIdentifiers { CSSValueScroll };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}

#if ENABLE(DARK_MODE_CSS)
static EvaluationResult evaluatePrefersColorScheme(const Feature& feature, const FeatureEvaluationContext& context)
{
    auto valueFunction = [](auto& context) {
        bool useDarkAppearance = Style::styleEnvironmentFor(context.document.get())->ownerElementAncestorsUseDarkAppearance();

        return MatchingIdentifiers { useDarkAppearance ? CSSValueDark : CSSValueLight };
    };
    auto valueIDs = valueFunction(context);
    for (auto valueID : valueIDs) {
        ASSERT(feature.schema->valueIdentifiers.contains(valueID));
        if (evaluateIdentifierFeature(feature, valueID, context.conversionData) == EvaluationResult::True)
            return EvaluationResult::True;
    }
    return EvaluationResult::False;
}
#endif

static const bool mediaFeatureEvaluatorsInstalled = [] {
    featureEvaluators[featureIndex(FeatureID::Animation)] = evaluateAnimation;
    featureEvaluators[featureIndex(FeatureID::AnyHover)] = evaluateAnyHover;
    featureEvaluators[featureIndex(FeatureID::AnyPointer)] = evaluateAnyPointer;
    featureEvaluators[featureIndex(FeatureID::AspectRatio)] = evaluateAspectRatio;
    featureEvaluators[featureIndex(FeatureID::Color)] = evaluateColor;
    featureEvaluators[featureIndex(FeatureID::ColorGamut)] = evaluateColorGamut;
    featureEvaluators[featureIndex(FeatureID::ColorIndex)] = evaluateColorIndex;
    featureEvaluators[featureIndex(FeatureID::DeviceAspectRatio)] = evaluateDeviceAspectRatio;
    featureEvaluators[featureIndex(FeatureID::DeviceHeight)] = evaluateDeviceHeight;
    featureEvaluators[featureIndex(FeatureID::DevicePixelRatio)] = evaluateDevicePixelRatio;
    featureEvaluators[featureIndex(FeatureID::DeviceWidth)] = evaluateDeviceWidth;
    featureEvaluators[featureIndex(FeatureID::DynamicRange)] = evaluateDynamicRange;
    featureEvaluators[featureIndex(FeatureID::ForcedColors)] = evaluateForcedColors;
    featureEvaluators[featureIndex(FeatureID::Grid)] = evaluateGrid;
    featureEvaluators[featureIndex(FeatureID::Height)] = evaluateHeight;
    featureEvaluators[featureIndex(FeatureID::Hover)] = evaluateHover;
    featureEvaluators[featureIndex(FeatureID::InvertedColors)] = evaluateInvertedColors;
    featureEvaluators[featureIndex(FeatureID::Monochrome)] = evaluateMonochrome;
    featureEvaluators[featureIndex(FeatureID::Orientation)] = evaluateOrientation;
    featureEvaluators[featureIndex(FeatureID::Pointer)] = evaluatePointer;
    featureEvaluators[featureIndex(FeatureID::PrefersContrast)] = evaluatePrefersContrast;
    featureEvaluators[featureIndex(FeatureID::PrefersDarkInterface)] = evaluatePrefersDarkInterface;
    featureEvaluators[featureIndex(FeatureID::PrefersReducedMotion)] = evaluatePrefersReducedMotion;
    featureEvaluators[featureIndex(FeatureID::Resolution)] = evaluateResolution;
    featureEvaluators[featureIndex(FeatureID::Scan)] = evaluateScan;
    featureEvaluators[featureIndex(FeatureID::Scripting)] = evaluateScripting;
    featureEvaluators[featureIndex(FeatureID::Transform2d)] = evaluateTransform2d;
    featureEvaluators[featureIndex(FeatureID::Transform3d)] = evaluateTransform3d;
    featureEvaluators[featureIndex(FeatureID::Transition)] = evaluateTransition;
    featureEvaluators[featureIndex(FeatureID::Update)] = evaluateUpdate;
    featureEvaluators[featureIndex(FeatureID::VideoPlayableInline)] = evaluateVideoPlayableInline;
    featureEvaluators[featureIndex(FeatureID::Width)] = evaluateWidth;
#if ENABLE(APPLICATION_MANIFEST)
    featureEvaluators[featureIndex(FeatureID::DisplayMode)] = evaluateDisplayMode;
#endif
    featureEvaluators[featureIndex(FeatureID::OverflowBlock)] = evaluateOverflowBlock;
    featureEvaluators[featureIndex(FeatureID::OverflowInline)] = evaluateOverflowInline;
#if ENABLE(DARK_MODE_CSS)
    featureEvaluators[featureIndex(FeatureID::PrefersColorScheme)] = evaluatePrefersColorScheme;
#endif
    return true;
}();

} // namespace

EvaluationResult evaluateFeatureWithStyle(const Feature& feature, const FeatureEvaluationContext& context)
{
    ASSERT(!feature.schema || featureEvaluators[featureIndex(feature.schema->id)]);
    if (feature.schema && feature.schema->id >= FeatureID::ContainerWidth)
        return CQ::evaluateFeatureWithStyle(feature, context);
    return evaluateFeature(feature, context);
}

} // namespace WebCore::MQ
