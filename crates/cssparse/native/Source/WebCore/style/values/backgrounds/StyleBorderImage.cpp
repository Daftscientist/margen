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
#include "StyleBorderImage.h"

#include "CSSBorderImage.h"
#include "CSSValueList.h"
#include "StyleKeyword+CSSValueCreation.h"
#include "StyleKeyword+Logging.h"
#include "StyleKeyword+Serialization.h"
#include "StylePrimitiveNumericTypes+Logging.h"
#include "StylePrimitiveNumericTypes+Serialization.h"

namespace WebCore {
namespace Style {

using namespace CSS::Literals;

BorderImage::BorderImage()
    : borderImageSource { CSS::Keyword::None { } }
    , borderImageSlice { 100_css_percentage }
    , borderImageWidth { 1_css_number }
    , borderImageOutset { 0_css_number }
    , borderImageRepeat { CSS::Keyword::Stretch { } }
{
}

BorderImage::BorderImage(BorderImageSource&& source, BorderImageSlice&& slice, BorderImageWidth&& width, BorderImageOutset&& outset, BorderImageRepeat&& repeat)
    : borderImageSource { WTF::move(source) }
    , borderImageSlice { WTF::move(slice) }
    , borderImageWidth { WTF::move(width) }
    , borderImageOutset { WTF::move(outset) }
    , borderImageRepeat { WTF::move(repeat) }
{
}

// MARK: - Serialization

void Serialize<BorderImage>::operator()(StringBuilder& builder, const CSS::SerializationContext& context, const Style::ComputedStyle& style, const BorderImage& value)
{
    if (value.borderImageSource.isNone()) {
        serializationForCSS(builder, context, style, value.borderImageSource);
        return;
    }

    // FIXME: Omit values that have their initial value.

    serializationForCSS(builder, context, style, value.borderImageSource);
    builder.append(' ');
    serializationForCSS(builder, context, style, value.borderImageSlice);
    builder.append(" / "_s);
    serializationForCSS(builder, context, style, value.borderImageWidth);
    builder.append(" / "_s);
    serializationForCSS(builder, context, style, value.borderImageOutset);
    builder.append(' ');
    serializationForCSS(builder, context, style, value.borderImageRepeat);
}

// MARK: - Logging

TextStream& operator<<(TextStream& ts, const BorderImage& value)
{
    return ts << "style-image "_s << value.borderImageSource << " slices "_s << value.borderImageSlice;
}

} // namespace Style
} // namespace WebCore
