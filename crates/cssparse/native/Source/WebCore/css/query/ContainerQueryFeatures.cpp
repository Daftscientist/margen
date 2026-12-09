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
#include "ContainerQueryFeatures.h"

#include <wtf/NeverDestroyed.h>

namespace WebCore::CQ {

using namespace MQ;

namespace Features {

// MARK: - Singleton readonly instances of FeatureSchemas

static const FeatureSchema& widthFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema { FeatureID::ContainerWidth, "width"_s, FeatureSchema::Type::Range, FeatureSchema::ValueType::Length, MediaQueryDynamicDependency::Viewport };
    return schema;
}

static const FeatureSchema& heightFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema { FeatureID::ContainerHeight, "height"_s, FeatureSchema::Type::Range, FeatureSchema::ValueType::Length, MediaQueryDynamicDependency::Viewport };
    return schema;
}

static const FeatureSchema& inlineSizeFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema { FeatureID::ContainerInlineSize, "inline-size"_s, FeatureSchema::Type::Range, FeatureSchema::ValueType::Length, MediaQueryDynamicDependency::Viewport };
    return schema;
}

static const FeatureSchema& blockSizeFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema { FeatureID::ContainerBlockSize, "block-size"_s, FeatureSchema::Type::Range, FeatureSchema::ValueType::Length, MediaQueryDynamicDependency::Viewport };
    return schema;
}

static const FeatureSchema& aspectRatioFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema { FeatureID::ContainerAspectRatio, "aspect-ratio"_s, FeatureSchema::Type::Range, FeatureSchema::ValueType::Ratio, MediaQueryDynamicDependency::Viewport };
    return schema;
}

static const FeatureSchema& orientationFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema { FeatureID::ContainerOrientation, "orientation"_s, FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier, MediaQueryDynamicDependency::Viewport, FixedVector { CSSValuePortrait, CSSValueLandscape } };
    return schema;
}

static const FeatureSchema& styleFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema { FeatureID::ContainerStyle, "style"_s, FeatureSchema::Type::Range, FeatureSchema::ValueType::CustomProperty, OptionSet<MediaQueryDynamicDependency>() };
    return schema;
}

static const FeatureSchema& scrollableFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema { FeatureID::ContainerScrollable, "scrollable"_s, FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier, OptionSet<MediaQueryDynamicDependency>(), FixedVector<CSSValueID> { CSSValueNone, CSSValueTop, CSSValueRight, CSSValueBottom, CSSValueLeft, CSSValueBlockStart, CSSValueBlockEnd, CSSValueInlineStart, CSSValueInlineEnd, CSSValueBlock, CSSValueInline, CSSValueX, CSSValueY } };
    return schema;
}

static const FeatureSchema& scrolledFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema { FeatureID::ContainerScrolled, "scrolled"_s, FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier, OptionSet<MediaQueryDynamicDependency>(), FixedVector<CSSValueID> { CSSValueNone, CSSValueTop, CSSValueRight, CSSValueBottom, CSSValueLeft, CSSValueBlockStart, CSSValueBlockEnd, CSSValueInlineStart, CSSValueInlineEnd, CSSValueBlock, CSSValueInline, CSSValueX, CSSValueY } };
    return schema;
}

static const FeatureSchema& stuckFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema { FeatureID::ContainerStuck, "stuck"_s, FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier, OptionSet<MediaQueryDynamicDependency>(), FixedVector<CSSValueID> { CSSValueNone, CSSValueTop, CSSValueRight, CSSValueBottom, CSSValueLeft, CSSValueBlockStart, CSSValueBlockEnd, CSSValueInlineStart, CSSValueInlineEnd } };
    return schema;
}

static const FeatureSchema& snappedFeatureSchema()
{
    static MainThreadNeverDestroyed<FeatureSchema> schema { FeatureID::ContainerSnapped, "snapped"_s, FeatureSchema::Type::Discrete, FeatureSchema::ValueType::Identifier, OptionSet<MediaQueryDynamicDependency>(), FixedVector<CSSValueID> { CSSValueNone, CSSValueX, CSSValueY, CSSValueBlock, CSSValueInline, CSSValueBoth } };
    return schema;
}

// MARK: - Type erased exposed schemas

const MQ::FeatureSchema& width()
{
    return widthFeatureSchema();
}

const MQ::FeatureSchema& height()
{
    return heightFeatureSchema();
}

const MQ::FeatureSchema& inlineSize()
{
    return inlineSizeFeatureSchema();
}

const MQ::FeatureSchema& blockSize()
{
    return blockSizeFeatureSchema();
}

const MQ::FeatureSchema& aspectRatio()
{
    return aspectRatioFeatureSchema();
}

const MQ::FeatureSchema& orientation()
{
    return orientationFeatureSchema();
}

const MQ::FeatureSchema& style()
{
    return styleFeatureSchema();
}

const MQ::FeatureSchema* scrollState(const AtomString& name)
{
    if (name == "scrollable"_s)
        return &scrollableFeatureSchema();
    if (name == "scrolled"_s)
        return &scrolledFeatureSchema();
    if (name == "stuck"_s)
        return &stuckFeatureSchema();
    if (name == "snapped"_s)
        return &snappedFeatureSchema();
    return nullptr;
}

bool isScrollStateFeature(const MQ::FeatureSchema* schema)
{
    return schema == &scrollableFeatureSchema()
        || schema == &scrolledFeatureSchema()
        || schema == &stuckFeatureSchema()
        || schema == &snappedFeatureSchema();
}

Vector<const MQ::FeatureSchema*> allSchemas()
{
    return {
        &Features::width(),
        &Features::height(),
        &Features::inlineSize(),
        &Features::blockSize(),
        &Features::aspectRatio(),
        &Features::orientation(),
    };
}

} // namespace Features
} // namespace WebCore::CQ
