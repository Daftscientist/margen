/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/localization.h used from C, the way a C host installs its providers. Built as strict C11 with warnings as
 * errors (which also checks that the header is valid C), and run by tests/localization.rs, which calls
 * margen_localization_c_tests() on the document thread and expects zero failures. The engine's answers are read
 * through the test fixture (localization_fixture.h).
 */
#include "localization_fixture.h"

#include <margen/localization.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            fprintf(stderr, "localization_test.c:%d: check failed: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

/* True if the owned string holds exactly `expected`; frees it. */
static int take_is(margen_string s, const char* expected)
{
    int same = s.data && s.len == strlen(expected) && memcmp(s.data, expected, s.len) == 0;
    margen_string_free(s);
    return same;
}

static int str_is(margen_str s, const char* expected)
{
    return s.data && s.len == strlen(expected) && memcmp(s.data, expected, s.len) == 0;
}

/* A user-strings provider in pirate English, counting its calls and how often its user data was freed. */
struct pirate {
    int calls;
    int freed;
};

static void pirate_translate(void* user_data, margen_str english, margen_str context, margen_str english_plural, uint64_t count, margen_text_out* out)
{
    struct pirate* pirate = user_data;
    pirate->calls++;
    if (english_plural.data) {
        margen_text_out_set(out, margen_str_from_cstr(count == 1 ? "Arr, one letter at least" : "Arr, %d letters at least"));
        return;
    }
    if (str_is(english, "Submit") && !context.data)
        margen_text_out_set(out, margen_str_from_cstr("Fire!"));
    else if (str_is(english, "Submit") && str_is(context, "Submit (input element)"))
        margen_text_out_set(out, margen_str_from_cstr("Cannon"));
    else if (str_is(english, "Value must be less than or equal to %s"))
        margen_text_out_set(out, margen_str_from_cstr("No more than %s, matey"));
    /* Anything else: no answer, so the English stays. */
}

static void pirate_free(void* user_data)
{
    ((struct pirate*)user_data)->freed++;
}

/* A locale provider that knows one locale, "fr-FR", in part. */
static void french(void* user_data, margen_str locale_identifier, margen_locale_out* out)
{
    static const char* const digits[10] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" };
    uint32_t i;
    (void)user_data;
    if (!str_is(locale_identifier, "fr-FR"))
        return;
    for (i = 0; i < 10; i++)
        CHECK(margen_locale_out_set(out, MARGEN_LOCALE_DIGIT, i, margen_str_from_cstr(digits[i])) == MARGEN_OK);
    CHECK(margen_locale_out_set(out, MARGEN_LOCALE_DECIMAL_SEPARATOR, 0, margen_str_from_cstr(",")) == MARGEN_OK);
    CHECK(margen_locale_out_set(out, MARGEN_LOCALE_DATE_FORMAT, 0, margen_str_from_cstr("dd/MM/yyyy")) == MARGEN_OK);
    /* Out of range: refused, and nothing changes. */
    CHECK(margen_locale_out_set(out, MARGEN_LOCALE_DIGIT, 10, margen_str_from_cstr("x")) == MARGEN_RANGE_ERROR);
    CHECK(margen_locale_out_set(out, MARGEN_LOCALE_DATE_FORMAT, 1, margen_str_from_cstr("x")) == MARGEN_RANGE_ERROR);
    CHECK(margen_locale_out_set(out, 99, 0, margen_str_from_cstr("x")) == MARGEN_RANGE_ERROR);
    CHECK(margen_locale_out_set_writing_direction(out, 7) == MARGEN_RANGE_ERROR);
}

int margen_localization_c_tests(void)
{
    struct pirate pirate = { 0, 0 };
    margen_user_strings strings;
    margen_locale_provider locales;
    margen_str fr = margen_str_from_cstr("fr-FR");

    failures = 0;

    /* No provider: WebKit's English and the plain locale. */
    margen_localization_set_user_strings(NULL);
    margen_localization_set_locale_provider(NULL);
    CHECK(take_is(margen_test_submit_button_label(), "Submit"));
    CHECK(take_is(margen_test_too_long_message(1), "Use no more than one character"));
    CHECK(take_is(margen_test_localize_number(fr, margen_str_from_cstr("1234.5")), "1234.5"));

    strings.invoke = pirate_translate;
    strings.user_data = &pirate;
    strings.free_user_data = pirate_free;
    margen_localization_set_user_strings(&strings);
    CHECK(take_is(margen_test_submit_button_label(), "Fire!"));
    CHECK(take_is(margen_test_input_alt_text(), "Cannon"));
    CHECK(take_is(margen_test_reset_button_label(), "Reset"));
    CHECK(take_is(margen_test_too_long_message(1), "Arr, one letter at least"));
    CHECK(take_is(margen_test_too_long_message(3), "Arr, 3 letters at least"));
    CHECK(take_is(margen_test_range_overflow_message(margen_str_from_cstr("10")), "No more than 10, matey"));
    CHECK(pirate.calls == 6);
    CHECK(pirate.freed == 0);

    locales.invoke = french;
    locales.user_data = NULL;
    locales.free_user_data = NULL;
    margen_localization_set_locale_provider(&locales);
    CHECK(take_is(margen_test_localize_number(fr, margen_str_from_cstr("1234.5")), "1234,5"));
    CHECK(take_is(margen_test_format_date(fr, margen_str_from_cstr("2026-12-17")), "17/12/2026"));
    /* A locale the provider does not know is the plain one. */
    CHECK(take_is(margen_test_localize_number(margen_str_from_cstr("de-DE"), margen_str_from_cstr("1234.5")), "1234.5"));
    CHECK(take_is(margen_test_format_date(margen_str_from_cstr("de-DE"), margen_str_from_cstr("2026-12-17")), "2026-12-17"));

    /* Removing the providers frees the user data once and brings the defaults back. */
    margen_localization_set_user_strings(NULL);
    CHECK(pirate.freed == 1);
    margen_localization_set_user_strings(NULL);
    CHECK(pirate.freed == 1);
    margen_localization_set_locale_provider(NULL);
    CHECK(take_is(margen_test_submit_button_label(), "Submit"));
    CHECK(take_is(margen_test_localize_number(fr, margen_str_from_cstr("1234.5")), "1234.5"));

    return failures;
}
