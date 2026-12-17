/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * Test support for the localization tests: C functions that call the engine's own string and locale functions
 * (LocalizedStrings.h, PlatformLocale.h), so a test sees exactly what an element would show. Linked only by the
 * tests. Every function must be called on the document thread.
 */
#ifndef MARGEN_LOCALIZATION_FIXTURE_H
#define MARGEN_LOCALIZATION_FIXTURE_H

#include <margen/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Make the calling thread the document thread and set up the engine's common strings. Returns false if another
 * thread is the document thread. */
bool margen_test_localization_initialize(void);

/* The engine's strings, as the named WebCore functions return them. */
margen_string margen_test_submit_button_label(void);              /* submitButtonDefaultLabel() */
margen_string margen_test_input_alt_text(void);                   /* inputElementAltText(): "Submit", with a context */
margen_string margen_test_reset_button_label(void);               /* resetButtonDefaultLabel() */
margen_string margen_test_choose_file_label(void);                /* fileButtonChooseFileLabel() */
margen_string margen_test_details_summary_text(void);             /* defaultDetailsSummaryText() */
margen_string margen_test_value_missing_message(void);            /* validationMessageValueMissingText() */
margen_string margen_test_too_short_message(int32_t min_length);  /* validationMessageTooShortText() */
margen_string margen_test_too_long_message(int32_t max_length);   /* validationMessageTooLongText() */
margen_string margen_test_range_overflow_message(margen_str maximum);               /* validationMessageRangeOverflowText() */
margen_string margen_test_step_mismatch_message(margen_str base, margen_str step);  /* validationMessageStepMismatchText() */
margen_string margen_test_month_field_label(void);                /* AXDateFieldMonthText() */

/* Locale::create(locale) and then the named Locale function. */
margen_string margen_test_localize_number(margen_str locale, margen_str number);       /* convertToLocalizedNumber() */
margen_string margen_test_delocalize_number(margen_str locale, margen_str localized);  /* convertFromLocalizedNumber() */
margen_string margen_test_decimal_separator(margen_str locale);                        /* localizedDecimalSeparator() */
margen_string margen_test_month_label(margen_str locale, uint32_t month);              /* monthLabels()[month] */
margen_string margen_test_am_pm_label(margen_str locale, uint32_t index);              /* timeAMPMLabels()[index] */
uint32_t margen_test_writing_direction(margen_str locale);  /* defaultWritingDirection(), as a margen_writing_direction */
/* formatDateTime() of an HTML date (yyyy-mm-dd), time (hh:mm[:ss]) or month (yyyy-mm) value; short_format selects
 * the short format. Null for a value that does not parse. */
margen_string margen_test_format_date(margen_str locale, margen_str value);
margen_string margen_test_format_time(margen_str locale, margen_str value, bool short_format);
margen_string margen_test_format_month(margen_str locale, margen_str value, bool short_format);

/* The shadow-tree style sheet of <details>, as the engine adds it (detailsElementShadowUserAgentStyleSheet). */
margen_string margen_test_details_shadow_style_sheet(void);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_LOCALIZATION_FIXTURE_H */
