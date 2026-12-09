/*
 * Copyright (C) 2025-2026 Samuel Weinig <sam@webkit.org>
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
#include "StyleMaskBorder.h"

#include "CSSMaskBorder.h"
#include "StyleKeyword+CSSValueCreation.h"
#include "StyleKeyword+Logging.h"
#include "StyleKeyword+Serialization.h"
#include "StylePrimitiveNumericTypes+Logging.h"
#include "StylePrimitiveNumericTypes+Serialization.h"

namespace WebCore {
namespace Style {

using namespace CSS::Literals;

MaskBorder::MaskBorder()
    : maskBorderSource { CSS::Keyword::None { } }
    , maskBorderSlice { 0_css_number }
    , maskBorderWidth { CSS::Keyword::Auto { } }
    , maskBorderOutset { 0_css_number }
    , maskBorderRepeat { CSS::Keyword::Stretch { } }
{
}

MaskBorder::MaskBorder(MaskBorderSource&& source, MaskBorderSlice&& slice, MaskBorderWidth&& width, MaskBorderOutset&& outset, MaskBorderRepeat&& repeat)
    : maskBorderSource { WTF::move(source) }
    , maskBorderSlice { WTF::move(slice) }
    , maskBorderWidth { WTF::move(width) }
    , maskBorderOutset { WTF::move(outset) }
    , maskBorderRepeat { WTF::move(repeat) }
{
}

// MARK: - Serialization

void Serialize<MaskBorder>::operator()(StringBuilder& builder, const CSS::SerializationContext& context, const Style::ComputedStyle& style, const MaskBorder& value)
{
    if (value.maskBorderSource.isNone()) {
        serializationForCSS(builder, context, style, value.maskBorderSource);
        return;
    }

    // FIXME: Omit values that have their initial value.

    serializationForCSS(builder, context, style, value.maskBorderSource);
    builder.append(' ');
    serializationForCSS(builder, context, style, value.maskBorderSlice);
    builder.append(" / "_s);
    serializationForCSS(builder, context, style, value.maskBorderWidth);
    builder.append(" / "_s);
    serializationForCSS(builder, context, style, value.maskBorderOutset);
    builder.append(' ');
    serializationForCSS(builder, context, style, value.maskBorderRepeat);
}

// MARK: - Logging

TextStream& operator<<(TextStream& ts, const MaskBorder& value)
{
    return ts << "style-image "_s << value.maskBorderSource << " slices "_s << value.maskBorderSlice;
}

} // namespace Style
} // namespace WebCore
