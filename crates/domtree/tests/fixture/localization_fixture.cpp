// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// See localization_fixture.h. Linked only by the tests.

#include "config.h"
#include <margen/abi_glue.h>
#include <margen/localization.h>
#include "localization_fixture.h"

#include "CommonAtomStrings.h"
#include "DateComponents.h"
#include "LocalizedStrings.h"
#include "PlatformLocale.h"
#include "UserAgentStyleSheets.h"
#include <wtf/text/AtomString.h>

using namespace WebCore;
using margen::abi::toOwned;
using margen::abi::toString;

namespace {

std::unique_ptr<Locale> localeFor(margen_str identifier)
{
    return Locale::create(AtomString { toString(identifier) });
}

margen_string format(margen_str locale, std::optional<DateComponents>&& date, Locale::FormatType formatType)
{
    if (!date)
        return toOwned(String());
    return toOwned(localeFor(locale)->formatDateTime(*date, formatType));
}

} // namespace

extern "C" {

bool margen_test_localization_initialize(void)
{
    if (!margen_init_document_thread())
        return false;
    initializeCommonAtomStrings();
    return true;
}

margen_string margen_test_submit_button_label(void) { return toOwned(submitButtonDefaultLabel()); }
margen_string margen_test_input_alt_text(void) { return toOwned(inputElementAltText()); }
margen_string margen_test_reset_button_label(void) { return toOwned(resetButtonDefaultLabel()); }
margen_string margen_test_choose_file_label(void) { return toOwned(fileButtonChooseFileLabel()); }
margen_string margen_test_details_summary_text(void) { return toOwned(defaultDetailsSummaryText()); }
margen_string margen_test_value_missing_message(void) { return toOwned(validationMessageValueMissingText()); }
margen_string margen_test_too_short_message(int32_t minLength) { return toOwned(validationMessageTooShortText(0, minLength)); }
margen_string margen_test_too_long_message(int32_t maxLength) { return toOwned(validationMessageTooLongText(0, maxLength)); }
margen_string margen_test_month_field_label(void) { return toOwned(AXDateFieldMonthText()); }

margen_string margen_test_range_overflow_message(margen_str maximum)
{
    return toOwned(validationMessageRangeOverflowText(toString(maximum)));
}

margen_string margen_test_step_mismatch_message(margen_str base, margen_str step)
{
    return toOwned(validationMessageStepMismatchText(toString(base), toString(step)));
}

margen_string margen_test_localize_number(margen_str locale, margen_str number)
{
    return toOwned(localeFor(locale)->convertToLocalizedNumber(toString(number)));
}

margen_string margen_test_delocalize_number(margen_str locale, margen_str localized)
{
    return toOwned(localeFor(locale)->convertFromLocalizedNumber(toString(localized)));
}

margen_string margen_test_decimal_separator(margen_str locale)
{
    return toOwned(localeFor(locale)->localizedDecimalSeparator());
}

margen_string margen_test_month_label(margen_str locale, uint32_t month)
{
    auto theLocale = localeFor(locale);
    auto& labels = theLocale->monthLabels();
    return toOwned(month < labels.size() ? labels[month] : String());
}

margen_string margen_test_am_pm_label(margen_str locale, uint32_t index)
{
    auto theLocale = localeFor(locale);
    auto& labels = theLocale->timeAMPMLabels();
    return toOwned(index < labels.size() ? labels[index] : String());
}

uint32_t margen_test_writing_direction(margen_str locale)
{
    switch (localeFor(locale)->defaultWritingDirection()) {
    case Locale::WritingDirection::Default:
        return MARGEN_WRITING_DIRECTION_DEFAULT;
    case Locale::WritingDirection::LeftToRight:
        return MARGEN_WRITING_DIRECTION_LEFT_TO_RIGHT;
    case Locale::WritingDirection::RightToLeft:
        return MARGEN_WRITING_DIRECTION_RIGHT_TO_LEFT;
    }
    return MARGEN_WRITING_DIRECTION_DEFAULT;
}

margen_string margen_test_format_date(margen_str locale, margen_str value)
{
    return format(locale, DateComponents::fromParsingDate(toString(value)), Locale::FormatTypeUnspecified);
}

margen_string margen_test_format_time(margen_str locale, margen_str value, bool shortFormat)
{
    return format(locale, DateComponents::fromParsingTime(toString(value)), shortFormat ? Locale::FormatTypeShort : Locale::FormatTypeUnspecified);
}

margen_string margen_test_format_month(margen_str locale, margen_str value, bool shortFormat)
{
    return format(locale, DateComponents::fromParsingMonth(toString(value)), shortFormat ? Locale::FormatTypeShort : Locale::FormatTypeUnspecified);
}

margen_string margen_test_details_shadow_style_sheet(void)
{
    return toOwned(String::fromUTF8(std::span { detailsElementShadowUserAgentStyleSheet }));
}

} // extern "C"
