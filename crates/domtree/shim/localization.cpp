// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The C functions of margen/localization.h: a host's C callbacks become the engine's providers
// (platform/margen/HostLocalization.h). src/localization.rs builds the Rust API on these functions.

#include "config.h"
#include <margen/abi_glue.h>
#include <margen/localization.h>

#include "HostLocalization.h"
#include <wtf/text/CString.h>

// Every C function defined here is declared in margen/localization.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

struct margen_text_out {
    String text;
};

struct margen_locale_out {
    HostLocaleData data;
    // Which items of each list were set: a list is used only when all of them were.
    std::array<bool, 10> digitsSet { };
    std::array<std::array<bool, 12>, 4> monthLabelsSet { };
    std::array<bool, 2> amPMLabelsSet { };
};

namespace {

margen_str borrow(const CString& text)
{
    return { text.data(), text.length() };
}

margen_str borrowOrNull(const CString& text, bool isNull)
{
    return isNull ? margen_str { nullptr, 0 } : borrow(text);
}

// A C callback struct's user data, freed exactly once when the provider holding it goes.
class OwnedUserData {
    WTF_MAKE_NONCOPYABLE(OwnedUserData);
public:
    OwnedUserData(void* data, margen_free_fn free)
        : m_data(data)
        , m_free(free)
    {
    }
    ~OwnedUserData()
    {
        if (m_free)
            m_free(m_data);
    }
    void* get() const { return m_data; }

private:
    void* m_data;
    margen_free_fn m_free;
};

class CUserStrings final : public UserStringsProvider {
public:
    explicit CUserStrings(const margen_user_strings& callback)
        : m_invoke(callback.invoke)
        , m_userData(callback.user_data, callback.free_user_data)
    {
    }

    String translate(const String& english, const String& context) final
    {
        auto englishUTF8 = english.utf8();
        auto contextUTF8 = context.utf8();
        margen_text_out out;
        m_invoke(m_userData.get(), borrow(englishUTF8), borrowOrNull(contextUTF8, context.isNull()), margen_str { nullptr, 0 }, 0, &out);
        return out.text;
    }

    String translatePlural(const String& singular, const String& plural, uint64_t count) final
    {
        auto singularUTF8 = singular.utf8();
        auto pluralUTF8 = plural.utf8();
        margen_text_out out;
        m_invoke(m_userData.get(), borrow(singularUTF8), margen_str { nullptr, 0 }, borrow(pluralUTF8), count, &out);
        return out.text;
    }

private:
    decltype(margen_user_strings::invoke) m_invoke;
    OwnedUserData m_userData;
};

class CLocaleProvider final : public LocaleProvider {
public:
    explicit CLocaleProvider(const margen_locale_provider& callback)
        : m_invoke(callback.invoke)
        , m_userData(callback.user_data, callback.free_user_data)
    {
    }

    std::optional<HostLocaleData> localeData(const String& identifier) final
    {
        auto identifierUTF8 = identifier.utf8();
        margen_locale_out out;
        bool anySet = false;
        out.data.writingDirection = Locale::WritingDirection::Default;
        m_invoke(m_userData.get(), borrow(identifierUTF8), &out);

        // Keep only complete lists.
        auto keepIfComplete = [&](auto& list, const auto& itemsSet) {
            if (std::ranges::any_of(itemsSet, [](bool itemSet) { return itemSet; }))
                anySet = true;
            if (!std::ranges::all_of(itemsSet, [](bool itemSet) { return itemSet; }))
                list = { };
        };
        keepIfComplete(out.data.digits, out.digitsSet);
        keepIfComplete(out.data.monthLabels, out.monthLabelsSet[0]);
        keepIfComplete(out.data.shortMonthLabels, out.monthLabelsSet[1]);
        keepIfComplete(out.data.standAloneMonthLabels, out.monthLabelsSet[2]);
        keepIfComplete(out.data.shortStandAloneMonthLabels, out.monthLabelsSet[3]);
        keepIfComplete(out.data.timeAMPMLabels, out.amPMLabelsSet);

        auto& data = out.data;
        for (auto* text : { &data.decimalSeparator, &data.groupSeparator, &data.positivePrefix, &data.positiveSuffix, &data.negativePrefix, &data.negativeSuffix,
                 &data.dateFormat, &data.monthFormat, &data.shortMonthFormat, &data.timeFormat, &data.shortTimeFormat, &data.dateTimeFormatWithSeconds, &data.dateTimeFormatWithoutSeconds }) {
            if (!text->isNull())
                anySet = true;
        }
        if (data.writingDirection != Locale::WritingDirection::Default)
            anySet = true;
        if (!anySet)
            return std::nullopt;
        return WTF::move(out.data);
    }

private:
    decltype(margen_locale_provider::invoke) m_invoke;
    OwnedUserData m_userData;
};

} // namespace

extern "C" {

void margen_text_out_set(margen_text_out* out, margen_str text)
{
    out->text = margen::abi::toString(text);
}

void margen_localization_set_user_strings(const margen_user_strings* provider)
{
    RefPtr<UserStringsProvider> strings;
    if (provider && provider->invoke)
        strings = adoptRef(*new CUserStrings(*provider));
    HostLocalization::setUserStringsProvider(WTF::move(strings));
}

margen_status margen_locale_out_set(margen_locale_out* out, margen_locale_field field, uint32_t index, margen_str value)
{
    auto& data = out->data;
    auto text = margen::abi::toString(value);
    auto setListItem = [&](Vector<String>& list, std::array<bool, 12>& set) {
        if (index >= 12)
            return margen::abi::setLastError(MARGEN_RANGE_ERROR, "a month index is 0 to 11"_s);
        if (list.size() < 12)
            list.grow(12);
        list[index] = text;
        set[index] = !text.isEmpty();
        return MARGEN_OK;
    };
    if (field == MARGEN_LOCALE_DIGIT) {
        if (index >= 10)
            return margen::abi::setLastError(MARGEN_RANGE_ERROR, "a digit index is 0 to 9"_s);
        data.digits[index] = text;
        out->digitsSet[index] = !text.isEmpty();
        return MARGEN_OK;
    }
    if (field == MARGEN_LOCALE_AM_PM_LABEL) {
        if (index >= 2)
            return margen::abi::setLastError(MARGEN_RANGE_ERROR, "the AM/PM index is 0 or 1"_s);
        if (data.timeAMPMLabels.size() < 2)
            data.timeAMPMLabels.grow(2);
        data.timeAMPMLabels[index] = text;
        out->amPMLabelsSet[index] = !text.isEmpty();
        return MARGEN_OK;
    }
    switch (field) {
    case MARGEN_LOCALE_MONTH_LABEL:
        return setListItem(data.monthLabels, out->monthLabelsSet[0]);
    case MARGEN_LOCALE_SHORT_MONTH_LABEL:
        return setListItem(data.shortMonthLabels, out->monthLabelsSet[1]);
    case MARGEN_LOCALE_STAND_ALONE_MONTH_LABEL:
        return setListItem(data.standAloneMonthLabels, out->monthLabelsSet[2]);
    case MARGEN_LOCALE_SHORT_STAND_ALONE_MONTH_LABEL:
        return setListItem(data.shortStandAloneMonthLabels, out->monthLabelsSet[3]);
    default:
        break;
    }
    String* member = nullptr;
    switch (field) {
    case MARGEN_LOCALE_DECIMAL_SEPARATOR: member = &data.decimalSeparator; break;
    case MARGEN_LOCALE_GROUP_SEPARATOR: member = &data.groupSeparator; break;
    case MARGEN_LOCALE_POSITIVE_PREFIX: member = &data.positivePrefix; break;
    case MARGEN_LOCALE_POSITIVE_SUFFIX: member = &data.positiveSuffix; break;
    case MARGEN_LOCALE_NEGATIVE_PREFIX: member = &data.negativePrefix; break;
    case MARGEN_LOCALE_NEGATIVE_SUFFIX: member = &data.negativeSuffix; break;
    case MARGEN_LOCALE_DATE_FORMAT: member = &data.dateFormat; break;
    case MARGEN_LOCALE_MONTH_FORMAT: member = &data.monthFormat; break;
    case MARGEN_LOCALE_SHORT_MONTH_FORMAT: member = &data.shortMonthFormat; break;
    case MARGEN_LOCALE_TIME_FORMAT: member = &data.timeFormat; break;
    case MARGEN_LOCALE_SHORT_TIME_FORMAT: member = &data.shortTimeFormat; break;
    case MARGEN_LOCALE_DATE_TIME_FORMAT_WITH_SECONDS: member = &data.dateTimeFormatWithSeconds; break;
    case MARGEN_LOCALE_DATE_TIME_FORMAT_WITHOUT_SECONDS: member = &data.dateTimeFormatWithoutSeconds; break;
    default:
        return margen::abi::setLastError(MARGEN_RANGE_ERROR, "unknown locale field"_s);
    }
    if (index)
        return margen::abi::setLastError(MARGEN_RANGE_ERROR, "this locale field takes index 0"_s);
    *member = text;
    return MARGEN_OK;
}

margen_status margen_locale_out_set_writing_direction(margen_locale_out* out, margen_writing_direction direction)
{
    switch (direction) {
    case MARGEN_WRITING_DIRECTION_DEFAULT:
        out->data.writingDirection = Locale::WritingDirection::Default;
        return MARGEN_OK;
    case MARGEN_WRITING_DIRECTION_LEFT_TO_RIGHT:
        out->data.writingDirection = Locale::WritingDirection::LeftToRight;
        return MARGEN_OK;
    case MARGEN_WRITING_DIRECTION_RIGHT_TO_LEFT:
        out->data.writingDirection = Locale::WritingDirection::RightToLeft;
        return MARGEN_OK;
    }
    return margen::abi::setLastError(MARGEN_RANGE_ERROR, "unknown writing direction"_s);
}

void margen_localization_set_locale_provider(const margen_locale_provider* provider)
{
    RefPtr<LocaleProvider> locales;
    if (provider && provider->invoke)
        locales = adoptRef(*new CLocaleProvider(*provider));
    HostLocalization::setLocaleProvider(WTF::move(locales));
}

} // extern "C"
