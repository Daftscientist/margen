// Copyright 2015 The Chromium Authors. All rights reserved.
// Copyright (C) 2016-2022 Apple Inc. All rights reserved.
// Copyright (C) 2024-2025 Samuel Weinig <sam@webkit.org>
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are
// met:
//
//    * Redistributions of source code must retain the above copyright
// notice, this list of conditions and the following disclaimer.
//    * Redistributions in binary form must reproduce the above
// copyright notice, this list of conditions and the following disclaimer
// in the documentation and/or other materials provided with the
// distribution.
//    * Neither the name of Google Inc. nor the names of its
// contributors may be used to endorse or promote products derived from
// this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#include "config.h"
#include "StyleCustomPropertyParsing.h"
#include "CSSRegisteredCustomProperty.h"
#include "CSSParserContextForDocument.h"
#include "Document.h"
#include "CSSCustomIdentValue.h"
#include "CSSParserContext.h"
#include "CSSParserIdioms.h"
#include "CSSPrimitiveValue.h"
#include "CSSPropertyParser.h"
#include "CSSPropertyParserConsumer+Primitives.h"
#include "CSSPropertyParserConsumer+Ident.h"
#include "CSSPropertyParserState.h"
#include "CSSStringValue.h"
#include "CSSSubstitutionParser.h"
#include "CSSTransformListValue.h"
#include "CSSURLValue.h"
#include "CSSValueList.h"
#include "CSSVariableData.h"
#include "CSSWideKeyword.h"
#include "StyleBuilder.h"
#include "StyleCustomProperty.h"
#include "StylePrimitiveNumericTypes+CSSValueConversion.h"
#include "StyleValueTypes+CSSValueConversion.h"

namespace WebCore {

// Transitional entry points for callers migrated by the closing packages.
CSSParserContext::CSSParserContext(const Document& document)
{
    *this = document.cssParserContext();
}

CSSParserContext::CSSParserContext(const Document& document, const URL& sheetBaseURL, ASCIILiteral charset)
    : CSSParserContext(makeCSSParserContext(document, sheetBaseURL, charset))
{
}

CSSParserContext::CSSParserContext(const Settings& settings)
    : CSSParserContext(makeCSSParserContext(settings))
{
}

CSSSelectorParserContext::CSSSelectorParserContext(const Document& document)
    : CSSSelectorParserContext(makeSelectorParserContext(document))
{
}

CSSRegisteredCustomProperty::~CSSRegisteredCustomProperty() = default;

namespace Style {

using namespace CSSPropertyParserHelpers;

static std::optional<Variant<Ref<const Style::CustomProperty>, CSSWideKeyword>> consumeTypedCustomPropertyValue(CSSParserTokenRange& range, CSS::PropertyParserState& state, const AtomString& name, const CSSCustomPropertySyntax& syntax, Style::BuilderState& builderState, Style::IsAttrTainted isAttrTainted = Style::IsAttrTainted::No)
{
    if (syntax.isUniversal()) {
        auto data = CSSVariableData::create(range.consumeAll(), isAttrTainted);
        return { { Style::CustomProperty::createForVariableData(name, WTF::move(data)) } };
    }

    range.consumeWhitespace();

    if (auto keyword = consumeCSSWideKeyword(range))
        return { { *keyword } };

    auto [value, syntaxType] = CSSPropertyParser::consumeCustomPropertyValueWithSyntax(range, state, syntax);
    if (!value)
        return { };

    auto resolveSyntaxValue = [&, syntaxType = syntaxType](const CSSValue& value) -> std::optional<Style::CustomProperty::Value> {
        switch (syntaxType) {
        case CSSCustomPropertySyntax::Type::LengthPercentage:
            return Style::toStyleFromCSSValue<Style::LengthPercentage<CSS::AllUnzoomed>>(builderState, downcast<CSSPrimitiveValue>(value));
        case CSSCustomPropertySyntax::Type::Length:
            return Style::toStyleFromCSSValue<Style::Length<CSS::AllUnzoomed>>(builderState, downcast<CSSPrimitiveValue>(value));
        case CSSCustomPropertySyntax::Type::Integer:
        case CSSCustomPropertySyntax::Type::Number:
            return Style::toStyleFromCSSValue<Style::Number<>>(builderState, downcast<CSSPrimitiveValue>(value));
        case CSSCustomPropertySyntax::Type::Percentage:
            return Style::toStyleFromCSSValue<Style::Percentage<>>(builderState, downcast<CSSPrimitiveValue>(value));
        case CSSCustomPropertySyntax::Type::Angle:
            return Style::toStyleFromCSSValue<Style::Angle<>>(builderState, downcast<CSSPrimitiveValue>(value));
        case CSSCustomPropertySyntax::Type::Time:
            return Style::toStyleFromCSSValue<Style::Time<>>(builderState, downcast<CSSPrimitiveValue>(value));
        case CSSCustomPropertySyntax::Type::Resolution:
            return Style::toStyleFromCSSValue<Style::Resolution<>>(builderState, downcast<CSSPrimitiveValue>(value));
        case CSSCustomPropertySyntax::Type::Color:
            return Style::toStyleFromCSSValue<Style::Color>(builderState, value, Style::ForVisitedLink::No);
        case CSSCustomPropertySyntax::Type::Image:
            if (RefPtr styleImage = builderState.createStyleImage(value))
                return Style::ImageWrapper { styleImage.releaseNonNull() };
            return { };
        case CSSCustomPropertySyntax::Type::URL:
            return Style::toStyleFromCSSValue<Style::URL>(builderState, downcast<CSSURLValue>(value));
        case CSSCustomPropertySyntax::Type::Ident:
        case CSSCustomPropertySyntax::Type::CustomIdent:
            return Style::toStyleFromCSSValue<Style::CustomIdent>(builderState, downcast<CSSCustomIdentValue>(value));
        case CSSCustomPropertySyntax::Type::String:
            return Style::toStyleFromCSSValue<Style::String>(builderState, downcast<CSSStringValue>(value));
        case CSSCustomPropertySyntax::Type::TransformFunction:
        case CSSCustomPropertySyntax::Type::TransformList:
            return Style::toStyleFromCSSValue<Style::TransformFunction>(builderState, value);
        case CSSCustomPropertySyntax::Type::Unknown:
            return { };
        }
        ASSERT_NOT_REACHED();
        return { };
    };

    if (is<CSSValueList>(value.get()) || is<CSSTransformListValue>(value.get())) {
        Ref valueList = downcast<CSSValueContainingVector>(value.releaseNonNull());
        auto syntaxValueList = Style::CustomProperty::ValueList { { }, valueList->separator() };
        for (Ref listValue : valueList.get()) {
            auto syntaxValue = resolveSyntaxValue(listValue);
            if (!syntaxValue)
                return { };
            syntaxValueList.values.append(WTF::move(*syntaxValue));
        }
        return { { Style::CustomProperty::createForValueList(name, WTF::move(syntaxValueList), isAttrTainted) } };
    };

    auto syntaxValue = resolveSyntaxValue(*value);
    if (!syntaxValue)
        return { };

    return { { Style::CustomProperty::createForValue(name, WTF::move(*syntaxValue), isAttrTainted) } };
}

std::optional<Variant<Ref<const Style::CustomProperty>, CSSWideKeyword>> parseTypedCustomPropertyValue(const AtomString& name, const CSSCustomPropertySyntax& syntax, CSSParserTokenRange range, Style::BuilderState& builderState, const CSSParserContext& context, Style::IsAttrTainted isAttrTainted)
{
    auto state = CSS::PropertyParserState {
        .context = context,
        .currentRule = StyleRuleType::Style,
        .currentProperty = CSSPropertyCustom,
        .important = IsImportant::No,
    };

    auto value = consumeTypedCustomPropertyValue(range, state, name, syntax, builderState, isAttrTainted);
    if (!value || !range.atEnd())
        return { };
    return value;
}

RefPtr<const Style::CustomProperty> parseTypedCustomPropertyInitialValue(const AtomString& name, const CSSCustomPropertySyntax& syntax, CSSParserTokenRange range, Style::BuilderState& builderState, const CSSParserContext& context)
{
    if (syntax.isUniversal()) {
        auto data = CSSSubstitutionParser::parseInitialValueForUniversalSyntax(range);
        if (!data)
            return nullptr;
        return Style::CustomProperty::createForVariableData(name, data.releaseNonNull());
    }

    auto state = CSS::PropertyParserState {
        .context = context,
        .currentRule = StyleRuleType::Style,
        .currentProperty = CSSPropertyCustom,
        .important = IsImportant::No,
    };

    auto value = consumeTypedCustomPropertyValue(range, state, name, syntax, builderState);
    if (!value || !range.atEnd())
        return { };

    return WTF::switchOn(*value,
        [](const Ref<const Style::CustomProperty>& resolved) -> RefPtr<const Style::CustomProperty> {
            return resolved.copyRef();
        },
        [](const CSSWideKeyword&) -> RefPtr<const Style::CustomProperty> {
            return nullptr;
        }
    );
}


} // namespace Style
} // namespace WebCore
