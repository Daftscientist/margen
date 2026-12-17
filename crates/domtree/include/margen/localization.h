/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/localization.h: the user's language, as the application tells it to the engine.
 *
 * The engine shows some words by itself: the labels of form controls ("Submit", "Choose File", "No file
 * selected"), validation messages ("Fill out this field", "Use at least 5 characters"), the default text of
 * <summary> ("Details") and accessibility labels. It also writes numbers and dates for the user: the value of an
 * <input type=number> as the user would type it ("1 234,5" in French), the fields of date and time inputs. What
 * those look like depends on the user's language, which only the application knows, so the application can
 * install two providers:
 *
 *   - user strings: translates the engine's English strings;
 *   - locale:       describes how a locale writes numbers and dates.
 *
 * Both are optional. Without them the engine shows WebKit's English strings and uses a plain locale: ASCII digits,
 * a "." decimal separator, ISO-style date patterns (yyyy-MM-dd, HH:mm) and English month names.
 *
 * Conventions are those of margen/abi.h: margen_str is a borrowed UTF-8 string, callbacks are structs of
 * { invoke, user_data, free_user_data }. Unlike document callbacks, these providers are process-wide: they may be
 * installed from any thread, and the engine calls them on whichever thread is running it (the document thread), so
 * they must be safe to call from that thread. free_user_data runs once, when the provider has been replaced or
 * removed and no call into it is in progress.
 *
 * Install the providers before creating documents: a document asks for each locale once and keeps it.
 */
#ifndef MARGEN_LOCALIZATION_H
#define MARGEN_LOCALIZATION_H

#include <margen/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== User strings ========================================================================================== */

/* Where a provider writes its answer. Valid only during the call it is passed to. */
typedef struct margen_text_out margen_text_out;

/*
 * Answer with `text` (copied before this returns). Not calling it, or passing a null string, keeps the English.
 * The last call wins.
 */
MARGEN_API void margen_text_out_set(margen_text_out* out, margen_str text);

/*
 * Translates the engine's English strings.
 *
 * invoke is called with:
 *   english         the English text ("Submit", "Fill out this field", "Use at least %d characters");
 *   context         null, or a short note telling apart strings with the same English ("Submit (input element)"),
 *                   as gettext's message contexts do;
 *   english_plural  null for an ordinary string. For a message about a number of things it is the English plural
 *                   form, `english` is the singular form ("Use at least one character", "Use at least %d
 *                   characters") and `count` is the number: answer with the form your language uses for `count`.
 *                   "%d" in the answer is replaced with the count; an answer with any other % conversion (except
 *                   "%%") is not used.
 *   count           the number, for plurals; 0 otherwise.
 *
 * Some strings are printf formats ("Value must be less than or equal to %s"). A translation of one is used only if
 * its conversions read the same arguments as the English (the same types, in the same order, or with the same
 * positions when written as %1$s, %2$d); otherwise the English is shown. So a translation cannot make the engine
 * read the wrong argument.
 */
typedef struct margen_user_strings {
    void (*invoke)(void* user_data, margen_str english, margen_str context, margen_str english_plural, uint64_t count, margen_text_out* out);
    void* user_data;
    margen_free_fn free_user_data;
} margen_user_strings;

/* Install a user-strings provider (copied), or remove it with NULL. The previous one is freed. */
MARGEN_API void margen_localization_set_user_strings(const margen_user_strings* provider);

/* ==== Locales ================================================================================================ */

/* What a locale provider describes. Fields that take an index say which item; the others take index 0. */
typedef uint32_t margen_locale_field;
#define MARGEN_LOCALE_DIGIT 0                          /* index 0 to 9: the digits; give all ten, or none */
#define MARGEN_LOCALE_DECIMAL_SEPARATOR 1
#define MARGEN_LOCALE_GROUP_SEPARATOR 2
#define MARGEN_LOCALE_POSITIVE_PREFIX 3
#define MARGEN_LOCALE_POSITIVE_SUFFIX 4
#define MARGEN_LOCALE_NEGATIVE_PREFIX 5                /* "-" in English */
#define MARGEN_LOCALE_NEGATIVE_SUFFIX 6
#define MARGEN_LOCALE_DATE_FORMAT 7                    /* day, month and year, as an LDML pattern: "dd/MM/y" */
#define MARGEN_LOCALE_MONTH_FORMAT 8                   /* month and year: "MMMM y" */
#define MARGEN_LOCALE_SHORT_MONTH_FORMAT 9             /* month and year with a short month: "MMM y" */
#define MARGEN_LOCALE_TIME_FORMAT 10                   /* hours, minutes, seconds: "HH:mm:ss" */
#define MARGEN_LOCALE_SHORT_TIME_FORMAT 11             /* hours and minutes: "HH:mm" */
#define MARGEN_LOCALE_DATE_TIME_FORMAT_WITH_SECONDS 12
#define MARGEN_LOCALE_DATE_TIME_FORMAT_WITHOUT_SECONDS 13
#define MARGEN_LOCALE_MONTH_LABEL 14                   /* index 0 (January) to 11 */
#define MARGEN_LOCALE_SHORT_MONTH_LABEL 15             /* index 0 to 11 */
#define MARGEN_LOCALE_STAND_ALONE_MONTH_LABEL 16       /* index 0 to 11: the name on its own, not in a date */
#define MARGEN_LOCALE_SHORT_STAND_ALONE_MONTH_LABEL 17 /* index 0 to 11 */
#define MARGEN_LOCALE_AM_PM_LABEL 18                   /* index 0 (AM) and 1 (PM) */

typedef uint32_t margen_writing_direction;
#define MARGEN_WRITING_DIRECTION_DEFAULT 0
#define MARGEN_WRITING_DIRECTION_LEFT_TO_RIGHT 1
#define MARGEN_WRITING_DIRECTION_RIGHT_TO_LEFT 2

/* Where a locale provider writes its answer. Valid only during the call it is passed to. */
typedef struct margen_locale_out margen_locale_out;

/*
 * Set one field (the text is copied before this returns). MARGEN_RANGE_ERROR for an unknown field or an index out
 * of range for it, MARGEN_OK otherwise. Fields not set keep the plain locale's value. Numbers are written in the
 * locale's way only when all ten digits and the decimal separator are set; a list of names is used only when all
 * its items are set.
 */
MARGEN_API margen_status margen_locale_out_set(margen_locale_out* out, margen_locale_field field, uint32_t index, margen_str value);

/* Set the locale's writing direction (MARGEN_RANGE_ERROR for an unknown value). */
MARGEN_API margen_status margen_locale_out_set_writing_direction(margen_locale_out* out, margen_writing_direction direction);

/*
 * Describes locales. invoke is called with a BCP 47 language tag ("fr-FR"; empty for the default language) and
 * describes it with margen_locale_out_set. Returning without setting anything means the plain locale.
 */
typedef struct margen_locale_provider {
    void (*invoke)(void* user_data, margen_str locale_identifier, margen_locale_out* out);
    void* user_data;
    margen_free_fn free_user_data;
} margen_locale_provider;

/* Install a locale provider (copied), or remove it with NULL. The previous one is freed. */
MARGEN_API void margen_localization_set_locale_provider(const margen_locale_provider* provider);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_LOCALIZATION_H */
