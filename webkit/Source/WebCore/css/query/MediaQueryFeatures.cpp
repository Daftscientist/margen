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

#include <wtf/NeverDestroyed.h>

namespace WebCore::MQ {
namespace Features {

// MARK: - Singleton readonly instances of FeatureSchemas

static const FeatureSchema& animationFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Animation,
        "-webkit-animation"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Integer,
        OptionSet<MediaQueryDynamicDependency>()
    };
    return schema;
}

static const FeatureSchema& anyHoverFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::AnyHover,
        "any-hover"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        OptionSet<MediaQueryDynamicDependency>(),
        FixedVector { CSSValueNone, CSSValueHover }
    };
    return schema;
}

static const FeatureSchema& anyPointerFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::AnyPointer,
        "any-pointer"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        OptionSet<MediaQueryDynamicDependency>(),
        FixedVector { CSSValueNone, CSSValueFine, CSSValueCoarse }
    };
    return schema;
}

static const FeatureSchema& aspectRatioFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::AspectRatio,
        "aspect-ratio"_s,
        FeatureSchema::Type::Range, FeatureSchema::ValueType::Ratio,
        MediaQueryDynamicDependency::Viewport
    };
    return schema;
}

static const FeatureSchema& colorFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Color,
        "color"_s,
        FeatureSchema::Type::Range, FeatureSchema::ValueType::Integer,
        OptionSet<MediaQueryDynamicDependency>()
    };
    return schema;
}

static const FeatureSchema& colorGamutFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::ColorGamut,
        "color-gamut"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        OptionSet<MediaQueryDynamicDependency>(),
        FixedVector { CSSValueSRGB, CSSValueP3, CSSValueRec2020 }
    };
    return schema;
}

static const FeatureSchema& colorIndexFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::ColorIndex,
        "color-index"_s,
        FeatureSchema::Type::Range, FeatureSchema::ValueType::Integer,
        OptionSet<MediaQueryDynamicDependency>()
    };
    return schema;
}

static const FeatureSchema& deviceAspectRatioFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::DeviceAspectRatio,
        "device-aspect-ratio"_s,
        FeatureSchema::Type::Range, FeatureSchema::ValueType::Ratio,
        OptionSet<MediaQueryDynamicDependency>()
    };
    return schema;
}

static const FeatureSchema& deviceHeightFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::DeviceHeight,
        "device-height"_s,
        FeatureSchema::Type::Range, FeatureSchema::ValueType::Length,
        OptionSet<MediaQueryDynamicDependency>()
    };
    return schema;
}

static const FeatureSchema& devicePixelRatioFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::DevicePixelRatio,
        "-webkit-device-pixel-ratio"_s,
        FeatureSchema::Type::Range, FeatureSchema::ValueType::Number,
        OptionSet<MediaQueryDynamicDependency>()
    };
    return schema;
}

static const FeatureSchema& deviceWidthFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::DeviceWidth,
        "device-width"_s,
        FeatureSchema::Type::Range, FeatureSchema::ValueType::Length,
        OptionSet<MediaQueryDynamicDependency>()
    };
    return schema;
}

static const FeatureSchema& dynamicRangeFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::DynamicRange,
        "dynamic-range"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        OptionSet<MediaQueryDynamicDependency>(),
        FixedVector { CSSValueStandard, CSSValueHigh }
    };
    return schema;
}

static const FeatureSchema& forcedColorsFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::ForcedColors,
        "forced-colors"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        OptionSet<MediaQueryDynamicDependency>(),
        FixedVector { CSSValueNone, CSSValueActive }
    };
    return schema;
}

static const FeatureSchema& gridFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Grid,
        "grid"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Integer,
        OptionSet<MediaQueryDynamicDependency>()
    };
    return schema;
}

static const FeatureSchema& heightFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Height,
        "height"_s,
        FeatureSchema::Type::Range, FeatureSchema::ValueType::Length,
        MediaQueryDynamicDependency::Viewport
    };
    return schema;
}

static const FeatureSchema& hoverFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Hover,
        "hover"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        OptionSet<MediaQueryDynamicDependency>(),
        FixedVector { CSSValueNone, CSSValueHover }
    };
    return schema;
}

static const FeatureSchema& invertedColorsFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::InvertedColors,
        "inverted-colors"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        MediaQueryDynamicDependency::Accessibility,
        FixedVector { CSSValueNone, CSSValueInverted }
    };
    return schema;
}

static const FeatureSchema& monochromeFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Monochrome,
        "monochrome"_s,
        FeatureSchema::Type::Range, FeatureSchema::ValueType::Integer,
        MediaQueryDynamicDependency::Accessibility
    };
    return schema;
}

static const FeatureSchema& orientationFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Orientation,
        "orientation"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        MediaQueryDynamicDependency::Viewport,
        FixedVector { CSSValueLandscape, CSSValuePortrait }
    };
    return schema;
}

static const FeatureSchema& pointerFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Pointer,
        "pointer"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        OptionSet<MediaQueryDynamicDependency>(),
        FixedVector { CSSValueNone, CSSValueFine, CSSValueCoarse }
    };
    return schema;
}

static const FeatureSchema& prefersContrastFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::PrefersContrast,
        "prefers-contrast"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        MediaQueryDynamicDependency::Accessibility,
        FixedVector { CSSValueNoPreference, CSSValueMore, CSSValueLess, CSSValueCustom }
    };
    return schema;
}

static const FeatureSchema& prefersDarkInterfaceFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::PrefersDarkInterface,
        "prefers-dark-interface"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        MediaQueryDynamicDependency::Appearance,
        FixedVector { CSSValueNoPreference, CSSValuePrefers }
    };
    return schema;
}

static const FeatureSchema& prefersReducedMotionFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::PrefersReducedMotion,
        "prefers-reduced-motion"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        MediaQueryDynamicDependency::Accessibility,
        FixedVector { CSSValueNoPreference, CSSValueReduce }
    };
    return schema;
}

static const FeatureSchema& resolutionFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Resolution,
        "resolution"_s,
        FeatureSchema::Type::Range, FeatureSchema::ValueType::Resolution,
        OptionSet<MediaQueryDynamicDependency>()
    };
    return schema;
}

static const FeatureSchema& scanFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Scan,
        "scan"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        OptionSet<MediaQueryDynamicDependency>(),
        FixedVector { CSSValueInterlace, CSSValueProgressive }
    };
    return schema;
}

static const FeatureSchema& scriptingFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Scripting,
        "scripting"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        OptionSet<MediaQueryDynamicDependency>(),
        FixedVector { CSSValueNone, CSSValueInitialOnly, CSSValueEnabled }
    };
    return schema;
}

static const FeatureSchema& transform2dFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Transform2d,
        "-webkit-transform-2d"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Integer,
        OptionSet<MediaQueryDynamicDependency>()
    };
    return schema;
}

static const FeatureSchema& transform3dFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Transform3d,
        "-webkit-transform-3d"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Integer,
        OptionSet<MediaQueryDynamicDependency>()
    };
    return schema;
}

static const FeatureSchema& transitionFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Transition,
        "-webkit-transition"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Integer,
        OptionSet<MediaQueryDynamicDependency>()
    };
    return schema;
}

static const FeatureSchema& updateFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Update,
        "update"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        OptionSet<MediaQueryDynamicDependency>(),
        FixedVector { CSSValueNone, CSSValueSlow, CSSValueFast }
    };
    return schema;
}

static const FeatureSchema& videoPlayableInlineFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::VideoPlayableInline,
        "-webkit-video-playable-inline"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Integer,
        OptionSet<MediaQueryDynamicDependency>()
    };
    return schema;
}

static const FeatureSchema& widthFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::Width,
        "width"_s,
        FeatureSchema::Type::Range, FeatureSchema::ValueType::Length,
        MediaQueryDynamicDependency::Viewport
    };
    return schema;
}

#if ENABLE(APPLICATION_MANIFEST)
static const FeatureSchema& displayModeFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::DisplayMode,
        "display-mode"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        OptionSet<MediaQueryDynamicDependency>(),
        FixedVector { CSSValueFullscreen, CSSValueStandalone, CSSValueMinimalUi, CSSValueBrowser }
    };
    return schema;
}
#endif

static const FeatureSchema& overflowBlockFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::OverflowBlock,
        "overflow-block"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        OptionSet<MediaQueryDynamicDependency>(),
        FixedVector { CSSValueNone, CSSValueScroll, CSSValuePaged }
    };
    return schema;
}

static const FeatureSchema& overflowInlineFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::OverflowInline,
        "overflow-inline"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        OptionSet<MediaQueryDynamicDependency>(),
        FixedVector { CSSValueNone, CSSValueScroll }
    };
    return schema;
}

#if ENABLE(DARK_MODE_CSS)
static const FeatureSchema& prefersColorSchemeFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema {
        FeatureID::PrefersColorScheme,
        "prefers-color-scheme"_s,
        FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier,
        MediaQueryDynamicDependency::Appearance,
        FixedVector { CSSValueLight, CSSValueDark }
    };
    return schema;
}
#endif

// MARK: - Type erased exposed schemas

const FeatureSchema& animation()
{
    return animationFeatureSchema();
}

const FeatureSchema& anyHover()
{
    return anyHoverFeatureSchema();
}

const FeatureSchema& anyPointer()
{
    return anyPointerFeatureSchema();
}

const FeatureSchema& aspectRatio()
{
    return aspectRatioFeatureSchema();
}

const FeatureSchema& color()
{
    return colorFeatureSchema();
}

const FeatureSchema& colorGamut()
{
    return colorGamutFeatureSchema();
}

const FeatureSchema& colorIndex()
{
    return colorIndexFeatureSchema();
}

const FeatureSchema& deviceAspectRatio()
{
    return deviceAspectRatioFeatureSchema();
}

const FeatureSchema& deviceHeight()
{
    return deviceHeightFeatureSchema();
}

const FeatureSchema& devicePixelRatio()
{
    return devicePixelRatioFeatureSchema();
}

const FeatureSchema& deviceWidth()
{
    return deviceWidthFeatureSchema();
}

const FeatureSchema& dynamicRange()
{
    return dynamicRangeFeatureSchema();
}

const FeatureSchema& forcedColors()
{
    return forcedColorsFeatureSchema();
}

const FeatureSchema& grid()
{
    return gridFeatureSchema();
}

const FeatureSchema& height()
{
    return heightFeatureSchema();
}

const FeatureSchema& hover()
{
    return hoverFeatureSchema();
}

const FeatureSchema& invertedColors()
{
    return invertedColorsFeatureSchema();
}

const FeatureSchema& monochrome()
{
    return monochromeFeatureSchema();
}

const FeatureSchema& orientation()
{
    return orientationFeatureSchema();
}

const FeatureSchema& pointer()
{
    return pointerFeatureSchema();
}

const FeatureSchema& prefersContrast()
{
    return prefersContrastFeatureSchema();
}

const FeatureSchema& prefersDarkInterface()
{
    return prefersDarkInterfaceFeatureSchema();
}

const FeatureSchema& prefersReducedMotion()
{
    return prefersReducedMotionFeatureSchema();
}

const FeatureSchema& resolution()
{
    return resolutionFeatureSchema();
}

const FeatureSchema& scan()
{
    return scanFeatureSchema();
}

const FeatureSchema& scripting()
{
    return scriptingFeatureSchema();
}

const FeatureSchema& transform2d()
{
    return transform2dFeatureSchema();
}

const FeatureSchema& transform3d()
{
    return transform3dFeatureSchema();
}

const FeatureSchema& transition()
{
    return transitionFeatureSchema();
}

const FeatureSchema& update()
{
    return updateFeatureSchema();
}

const FeatureSchema& videoPlayableInline()
{
    return videoPlayableInlineFeatureSchema();
}

const FeatureSchema& width()
{
    return widthFeatureSchema();
}

#if ENABLE(APPLICATION_MANIFEST)
const FeatureSchema& displayMode()
{
    return displayModeFeatureSchema();
}
#endif

const FeatureSchema& overflowBlock()
{
    return overflowBlockFeatureSchema();
}

const FeatureSchema& overflowInline()
{
    return overflowInlineFeatureSchema();
}

#if ENABLE(DARK_MODE_CSS)
const FeatureSchema& prefersColorScheme()
{
    return prefersColorSchemeFeatureSchema();
}
#endif

Vector<const FeatureSchema*> allSchemas()
{
    return {
        &animation(),
        &anyHover(),
        &anyPointer(),
        &aspectRatio(),
        &color(),
        &colorGamut(),
        &colorIndex(),
        &deviceAspectRatio(),
        &deviceHeight(),
        &devicePixelRatio(),
        &deviceWidth(),
        &dynamicRange(),
        &forcedColors(),
        &grid(),
        &height(),
        &hover(),
        &invertedColors(),
        &monochrome(),
        &overflowBlock(),
        &overflowInline(),
        &orientation(),
        &pointer(),
        &prefersContrast(),
        &prefersDarkInterface(),
        &prefersReducedMotion(),
        &resolution(),
        &scan(),
        &scripting(),
        &transform2d(),
        &transform3d(),
        &transition(),
        &update(),
        &videoPlayableInline(),
        &width(),
#if ENABLE(APPLICATION_MANIFEST)
        &displayMode(),
#endif
#if ENABLE(DARK_MODE_CSS)
        &prefersColorScheme(),
#endif
    };
}

} // namespace Features
} // namespace WebCore::MQ
