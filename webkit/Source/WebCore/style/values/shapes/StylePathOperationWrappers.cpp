/*
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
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
#include "StylePathOperationWrappers.h"

#include "AcceleratedEffectOffsetPath.h"
#include "Document.h"
#include <pal/text/TextEncoding.h>
#include "CSSBasicShapeValue.h"
#include "CSSKeywordValue.h"
#include "CSSRayValue.h"
#include "CSSURLValue.h"
#include "CSSValueList.h"
#include "StyleKeyword+CSSValueCreation.h"
#include "StyleKeyword+Logging.h"
#include "StyleKeyword+Serialization.h"
#include "StylePrimitiveNumericTypes+Logging.h"

namespace WebCore {
namespace Style {

AtomString referencePathFragment(const URL& url, const Document& document)
{
    auto& iri = url.resolved.string();
    size_t start = iri.find('#');
    if (start == notFound)
        return emptyAtom();
    if (!start)
        return AtomString(PAL::decodeURLEscapeSequences(StringView(iri).substring(1)));
    auto parsedURL = document.encodingParseURL(iri);
    if (equalIgnoringFragmentIdentifier(parsedURL, document.url()))
        return AtomString(PAL::decodeURLEscapeSequences(parsedURL.fragmentIdentifier()));
    return emptyAtom();
}

// MARK: - Serialization

void Serialize<BasicShapePath>::operator()(StringBuilder& builder, const CSS::SerializationContext& context, const Style::ComputedStyle& style, const BasicShapePath& shape, PathConversion conversion)
{
    if (shape.referenceBox() == CSSBoxType::BoxMissing) {
        serializationForCSS(builder, context, style, shape.shape(), conversion);
        return;
    }

    serializationForCSS(builder, context, style, shape.shape(), conversion);
    builder.append(' ');
    serializationForCSS(builder, context, style, shape.referenceBox());
}

// MARK: - Evaluation

#if ENABLE(THREADED_ANIMATIONS)

static std::optional<AcceleratedEffectCoordBox> toAcceleratedEffectCoordBox(CSSBoxType boxType)
{
    switch (boxType) {
    case CSSBoxType::BoxMissing:
        return std::nullopt;
    case CSSBoxType::MarginBox:
        return AcceleratedEffectCoordBox::MarginBox;
    case CSSBoxType::BorderBox:
        return AcceleratedEffectCoordBox::BorderBox;
    case CSSBoxType::PaddingBox:
        return AcceleratedEffectCoordBox::PaddingBox;
    case CSSBoxType::ContentBox:
        return AcceleratedEffectCoordBox::ContentBox;
    case CSSBoxType::FillBox:
        return AcceleratedEffectCoordBox::FillBox;
    case CSSBoxType::StrokeBox:
        return AcceleratedEffectCoordBox::StrokeBox;
    case CSSBoxType::ViewBox:
        return AcceleratedEffectCoordBox::ViewBox;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

AcceleratedEffectRayPath Evaluation<RayPath, AcceleratedEffectRayPath>::operator()(const RayPath& value, const TransformOperationData& data, ZoomFactor zoom)
{
    return {
        .ray = evaluate<AcceleratedEffectRayFunction>(value.ray(), data, zoom),
        .box = toAcceleratedEffectCoordBox(value.referenceBox()),
    };
}

AcceleratedEffectReferencePath Evaluation<ReferencePath, AcceleratedEffectReferencePath>::operator()(const ReferencePath& value, const TransformOperationData&, ZoomFactor)
{
    return {
        .url = value.url().resolved,
        .path = value.path(),
        .box = toAcceleratedEffectCoordBox(value.referenceBox()),
    };
}

AcceleratedEffectBasicShapePath Evaluation<BasicShapePath, AcceleratedEffectBasicShapePath>::operator()(const BasicShapePath& value, const FloatRect& containingBlock, ZoomFactor zoom)
{
    return {
        .basicShape = evaluate<AcceleratedEffectBasicShape>(value.shape(), containingBlock, zoom),
        .box = toAcceleratedEffectCoordBox(value.referenceBox()),
    };
}

AcceleratedEffectBoxPath Evaluation<BoxPath, AcceleratedEffectBoxPath>::operator()(const BoxPath& value, const TransformOperationData&, ZoomFactor)
{
    return { .box = *toAcceleratedEffectCoordBox(value.referenceBox()) };
}

#endif

// MARK: - Logging

WTF::TextStream& operator<<(WTF::TextStream& ts, const RayPath& value)
{
    logForCSSOnVariantLike(ts, value);
    return ts;
}

WTF::TextStream& operator<<(WTF::TextStream& ts, const ReferencePath& value)
{
    logForCSSOnVariantLike(ts, value);
    return ts;
}

WTF::TextStream& operator<<(WTF::TextStream& ts, const BasicShapePath& value)
{
    logForCSSOnVariantLike(ts, value);
    return ts;
}

WTF::TextStream& operator<<(WTF::TextStream& ts, const BoxPath& value)
{
    logForCSSOnVariantLike(ts, value);
    return ts;
}

} // namespace Style
} // namespace WebCore
