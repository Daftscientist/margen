/*
 * Copyright (C) 2016-2024 Apple Inc. All rights reserved.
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
#include "FontFace.h"

#include "CSSFontFaceSource.h"
#include "CSSFontSelector.h"
#include "CSSParserContext.h"
#include "CSSPropertyParserConsumer+Font.h"
#include "CSSValueList.h"
#include "CSSValuePool.h"
#include "CommonAtomStrings.h"
#include "Document.h"
#include "StyleKeyword+Mappings.h"
#include "TrustedFonts.h"

namespace WebCore {

static CSSParserContext fontDescriptorParserContext(ScriptExecutionContext& context)
{
    auto* document = dynamicDowncast<Document>(context);
    return CSSParserContext { document && document->inQuirksMode() ? HTMLQuirksMode : HTMLStandardMode };
}


void FontFace::setErrorState()
{
    protect(m_backing)->setErrorState();
}

Ref<FontFace> FontFace::create(ScriptExecutionContext& context, const AtomString& family, const String& source, const Descriptors& descriptors)
{
    ASSERT(context.cssFontSelector());
    auto result = adoptRef(*new FontFace(*context.cssFontSelector()));
    result->suspendIfNeeded();

    auto setFamilyResult = result->setFamily(context, family);
    if (setFamilyResult.hasException()) {
        result->setErrorState();
        return result;
    }

    auto sourceValue = [&] {
        RefPtr document = dynamicDowncast<Document>(context);
        auto parserContext = document ? document->cssParserContext() : CSSParserContext { HTMLStandardMode };
        return CSSPropertyParserHelpers::parseFontFaceSrc(source, parserContext, [&]() -> CSSValuePool& { return context.cssValuePool(); });
    }();
    if (!sourceValue) {
        result->setErrorState();
        return result;
    }
    CSSFontFace::appendSources(protect(result->backing()), *sourceValue, &context, false);

    // These ternaries match the default strings inside the FontFaceDescriptors dictionary inside FontFace.idl.
    auto setStyleResult = result->setStyle(context, descriptors.style.isEmpty() ? "normal"_s : descriptors.style);
    if (setStyleResult.hasException()) {
        result->setErrorState();
        return result;
    }
    auto setWeightResult = result->setWeight(context, descriptors.weight.isEmpty() ? "normal"_s : descriptors.weight);
    if (setWeightResult.hasException()) {
        result->setErrorState();
        return result;
    }
    auto setWidthResult = result->setWidth(context, descriptors.width.isEmpty() ? "normal"_s : descriptors.width);
    if (setWidthResult.hasException()) {
        result->setErrorState();
        return result;
    }
    auto setUnicodeRangeResult = result->setUnicodeRange(context, descriptors.unicodeRange.isEmpty() ? "U+0-10FFFF"_s : descriptors.unicodeRange);
    if (setUnicodeRangeResult.hasException()) {
        result->setErrorState();
        return result;
    }
    auto setFeatureSettingsResult = result->setFeatureSettings(context, descriptors.featureSettings.isEmpty() ? "normal"_s : descriptors.featureSettings);
    if (setFeatureSettingsResult.hasException()) {
        result->setErrorState();
        return result;
    }
    auto setDisplayResult = result->setDisplay(context, descriptors.display.isEmpty() ? "auto"_s : descriptors.display);
    if (setDisplayResult.hasException()) {
        result->setErrorState();
        return result;
    }
    if (context.settingsValues().cssFontFaceMetricOverrideDescriptorsEnabled) {
        auto setAscentOverrideResult = result->setAscentOverride(context, descriptors.ascentOverride.isEmpty() ? "normal"_s : descriptors.ascentOverride);
        if (setAscentOverrideResult.hasException()) {
            result->setErrorState();
            return result;
        }
        auto setDescentOverrideResult = result->setDescentOverride(context, descriptors.descentOverride.isEmpty() ? "normal"_s : descriptors.descentOverride);
        if (setDescentOverrideResult.hasException()) {
            result->setErrorState();
            return result;
        }
        auto setLineGapOverrideResult = result->setLineGapOverride(context, descriptors.lineGapOverride.isEmpty() ? "normal"_s : descriptors.lineGapOverride);
        if (setLineGapOverrideResult.hasException()) {
            result->setErrorState();
            return result;
        }
    }
    auto setSizeAdjustResult = result->setSizeAdjust(context, descriptors.sizeAdjust.isEmpty() ? "100%"_s : descriptors.sizeAdjust);
    if (setSizeAdjustResult.hasException()) {
        result->setErrorState();
        return result;
    }

    return result;
}

Ref<FontFace> FontFace::create(ScriptExecutionContext* context, CSSFontFace& face)
{
    auto fontFace = adoptRef(*new FontFace(context, face));
    fontFace->suspendIfNeeded();
    return fontFace;
}

FontFace::FontFace(CSSFontSelector& fontSelector)
    : ActiveDOMObject(fontSelector.scriptExecutionContext())
    , m_backing(CSSFontFace::create(fontSelector, nullptr, this))
{
    protect(m_backing)->addClient(*this);
}

FontFace::FontFace(ScriptExecutionContext* context, CSSFontFace& face)
    : ActiveDOMObject(context)
    , m_backing(face)
{
    protect(m_backing)->addClient(*this);
}

FontFace::~FontFace()
{
    protect(m_backing)->removeClient(*this);
}

ExceptionOr<void> FontFace::setFamily(ScriptExecutionContext& context, const AtomString& family)
{
    protect(m_backing)->setFamily(context.cssValuePool().createFontFamilyNameValue(family));
    return { };
}

ExceptionOr<void> FontFace::setStyle(ScriptExecutionContext& context, const String& style)
{
    if (auto value = CSSPropertyParserHelpers::parseFontFaceFontStyle(style, fontDescriptorParserContext(context), [&]() -> CSSValuePool& { return context.cssValuePool(); })) {
        protect(m_backing)->setStyle(*value);
        return { };
    }
    return Exception { ExceptionCode::SyntaxError };
}

ExceptionOr<void> FontFace::setWeight(ScriptExecutionContext& context, const String& weight)
{
    if (auto value = CSSPropertyParserHelpers::parseFontFaceFontWeight(weight, fontDescriptorParserContext(context), [&]() -> CSSValuePool& { return context.cssValuePool(); })) {
        protect(m_backing)->setWeight(*value);
        return { };
    }
    return Exception { ExceptionCode::SyntaxError };
}

ExceptionOr<void> FontFace::setWidth(ScriptExecutionContext& context, const String& width)
{
    if (auto value = CSSPropertyParserHelpers::parseFontFaceFontWidth(width, fontDescriptorParserContext(context), [&]() -> CSSValuePool& { return context.cssValuePool(); })) {
        protect(m_backing)->setWidth(*value);
        return { };
    }
    return Exception { ExceptionCode::SyntaxError };
}

ExceptionOr<void> FontFace::setUnicodeRange(ScriptExecutionContext& context, const String& unicodeRange)
{
    if (auto value = CSSPropertyParserHelpers::parseFontFaceUnicodeRange(unicodeRange, fontDescriptorParserContext(context))) {
        protect(m_backing)->setUnicodeRange(*value);
        return { };
    }
    return Exception { ExceptionCode::SyntaxError };
}

ExceptionOr<void> FontFace::setFeatureSettings(ScriptExecutionContext& context, const String& featureSettings)
{
    if (auto value = CSSPropertyParserHelpers::parseFontFaceFeatureSettings(featureSettings, fontDescriptorParserContext(context), [&]() -> CSSValuePool& { return context.cssValuePool(); })) {
        protect(m_backing)->setFeatureSettings(*value);
        return { };
    }
    return Exception { ExceptionCode::SyntaxError };
}

ExceptionOr<void> FontFace::setDisplay(ScriptExecutionContext& context, const String& display)
{
    if (auto value = CSSPropertyParserHelpers::parseFontFaceDisplay(display, fontDescriptorParserContext(context))) {
        protect(m_backing)->setDisplay(*value);
        return { };
    }
    return Exception { ExceptionCode::SyntaxError };
}

ExceptionOr<void> FontFace::setSizeAdjust(ScriptExecutionContext& context, const String& sizeAdjust)
{
    if (auto value = CSSPropertyParserHelpers::parseFontFaceSizeAdjust(sizeAdjust, fontDescriptorParserContext(context), [&]() -> CSSValuePool& { return context.cssValuePool(); })) {
        protect(m_backing)->setSizeAdjust(*value);
        return { };
    }
    return Exception { ExceptionCode::SyntaxError };
}

ExceptionOr<void> FontFace::setAscentOverride(ScriptExecutionContext& context, const String& ascentOverride)
{
    if (auto value = CSSPropertyParserHelpers::parseFontFaceAscentOverride(ascentOverride, fontDescriptorParserContext(context), [&]() -> CSSValuePool& { return context.cssValuePool(); })) {
        protect(m_backing)->setAscentOverride(*value);
        return { };
    }
    return Exception { ExceptionCode::SyntaxError };
}

ExceptionOr<void> FontFace::setDescentOverride(ScriptExecutionContext& context, const String& descentOverride)
{
    if (auto value = CSSPropertyParserHelpers::parseFontFaceDescentOverride(descentOverride, fontDescriptorParserContext(context), [&]() -> CSSValuePool& { return context.cssValuePool(); })) {
        protect(m_backing)->setDescentOverride(*value);
        return { };
    }
    return Exception { ExceptionCode::SyntaxError };
}

ExceptionOr<void> FontFace::setLineGapOverride(ScriptExecutionContext& context, const String& lineGapOverride)
{
    if (auto value = CSSPropertyParserHelpers::parseFontFaceLineGapOverride(lineGapOverride, fontDescriptorParserContext(context), [&]() -> CSSValuePool& { return context.cssValuePool(); })) {
        protect(m_backing)->setLineGapOverride(*value);
        return { };
    }
    return Exception { ExceptionCode::SyntaxError };
}

AtomString FontFace::family() const
{
    if (auto value = protect(m_backing)->family(); !value.isNull())
        return value;
    return "normal"_s;
}

String FontFace::style() const
{
    if (auto value = protect(m_backing)->style(); !value.isNull())
        return value;
    return "normal"_s;
}

String FontFace::weight() const
{
    if (auto value = protect(m_backing)->weight(); !value.isNull())
        return value;
    return "normal"_s;
}

String FontFace::width() const
{
    if (auto value = protect(m_backing)->width(); !value.isNull())
        return value;
    return "normal"_s;
}

String FontFace::unicodeRange() const
{
    if (auto value = protect(m_backing)->unicodeRange(); !value.isNull())
        return value;
    return "U+0-10FFFF"_s;
}

String FontFace::featureSettings() const
{
    if (auto value = protect(m_backing)->featureSettings(); !value.isNull())
        return value;
    return "normal"_s;
}

String FontFace::sizeAdjust() const
{
    if (auto value = protect(m_backing)->sizeAdjust(); !value.isNull())
        return value;
    return "100%"_s;
}

String FontFace::ascentOverride() const
{
    if (auto value = protect(m_backing)->ascentOverride(); !value.isNull())
        return value;
    return "normal"_s;
}

String FontFace::descentOverride() const
{
    if (auto value = protect(m_backing)->descentOverride(); !value.isNull())
        return value;
    return "normal"_s;
}

String FontFace::lineGapOverride() const
{
    if (auto value = protect(m_backing)->lineGapOverride(); !value.isNull())
        return value;
    return "normal"_s;
}

String FontFace::display() const
{
    if (auto value = protect(m_backing)->display(); !value.isNull())
        return value;
    return autoAtom();
}

auto FontFace::status() const -> LoadStatus
{
    switch (m_backing->status()) {
    case CSSFontFace::Status::Pending:
        return LoadStatus::Unloaded;
    case CSSFontFace::Status::Loading:
        return LoadStatus::Loading;
    case CSSFontFace::Status::TimedOut:
        return LoadStatus::Error;
    case CSSFontFace::Status::Success:
        return LoadStatus::Loaded;
    case CSSFontFace::Status::Failure:
        return LoadStatus::Error;
    }
    ASSERT_NOT_REACHED();
    return LoadStatus::Error;
}

void FontFace::adopt(CSSFontFace& newFace)
{
    protect(m_backing)->removeClient(*this);
    m_backing = newFace;
    protect(m_backing)->addClient(*this);
    newFace.setWrapper(*this);
}

void FontFace::fontStateChanged(CSSFontFace& face, CSSFontFace::Status, CSSFontFace::Status newState)
{
    // The load state is read through status(); there is no promise to settle.
    ASSERT_UNUSED(face, &face == m_backing.ptr());
    ASSERT_UNUSED(newState, newState != CSSFontFace::Status::Pending);
}

void FontFace::load()
{
    protect(m_backing)->load();
}

}
