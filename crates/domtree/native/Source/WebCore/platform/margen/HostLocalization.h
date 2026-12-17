// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "PlatformLocale.h"
#include <array>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/ThreadSafeRefCounted.h>
#include <wtf/Vector.h>
#include <wtf/text/CString.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

// What the application tells the engine about the user's language.
//
// The words the engine shows by itself (form control labels, validation messages, accessibility labels) and the
// way it writes numbers and dates for a user depend on the user's language, which only the application knows.
// WebKit's ports read them from gettext, ICU or the system; a Margen crate may do none of that (ARCHITECTURE.md:
// no platform code in a crate). So the host installs two providers. Without them the engine shows WebKit's
// English strings (LocalizedStrings.cpp) and formats with the plain locale (LocaleNone.cpp): ASCII digits, a "."
// decimal separator, ISO-style date patterns and English month names.
//
// The C functions that install providers are in the crate's shim (margen/localization.h); the Rust API is
// domtree::localization. Providers are process-wide and may be installed from any thread. The engine calls them on
// whichever thread is running it, so they must be safe to call from there.

// Translates the engine's English strings.
class UserStringsProvider : public ThreadSafeRefCounted<UserStringsProvider> {
public:
    virtual ~UserStringsProvider() = default;

    // The text to show for `english`, or a null String to show the English. `context` is null, or a short note
    // that tells apart strings whose English is the same ("Submit (input element)").
    virtual String translate(const String& english, const String& context) = 0;

    // The text to show for a message about `count` things, or a null String to show the English: `singular`
    // when English uses its singular form for `count`, `plural` otherwise. The text may contain "%d", which is
    // replaced with the count.
    virtual String translatePlural(const String& singular, const String& plural, uint64_t count) = 0;
};

// How a locale writes numbers and dates. Members left null or empty keep the plain locale's value.
struct HostLocaleData {
    // Numbers: the ten digits (all ten, or none), the decimal and group separators, and what goes before and after
    // a positive or negative number ("-" before a negative one, in English). Numbers are localised only when the
    // digits and the decimal separator are given.
    std::array<String, 10> digits;
    String decimalSeparator;
    String groupSeparator;
    String positivePrefix;
    String positiveSuffix;
    String negativePrefix;
    String negativeSuffix;

    // Dates and times, as Unicode LDML patterns (https://unicode.org/reports/tr35/tr35-dates.html#Date_Format_Patterns).
    String dateFormat; // day, month and year: "dd/MM/y"
    String monthFormat; // month and year: "MMMM y"
    String shortMonthFormat; // month and year with a short month: "MMM y"
    String timeFormat; // hours, minutes and seconds: "HH:mm:ss"
    String shortTimeFormat; // hours and minutes: "HH:mm"
    String dateTimeFormatWithSeconds;
    String dateTimeFormatWithoutSeconds;

    // Names: twelve of each (January first), or none; two AM/PM labels, or none.
    Vector<String> monthLabels;
    Vector<String> shortMonthLabels;
    Vector<String> standAloneMonthLabels;
    Vector<String> shortStandAloneMonthLabels;
    Vector<String> timeAMPMLabels;

    Locale::WritingDirection writingDirection { Locale::WritingDirection::Default };
};

// Describes locales.
class LocaleProvider : public ThreadSafeRefCounted<LocaleProvider> {
public:
    virtual ~LocaleProvider() = default;

    // The data of the locale `identifier` (a BCP 47 language tag such as "fr-FR", or empty for the default
    // language), or nullopt to use the plain locale.
    virtual std::optional<HostLocaleData> localeData(const String& identifier) = 0;
};

namespace HostLocalization {

// Install a provider, or remove it with nullptr. A provider replaced or removed is released after any call in
// progress returns. Documents cache their locales, so a locale provider affects the documents created after it.
WEBCORE_EXPORT void setUserStringsProvider(RefPtr<UserStringsProvider>&&);
WEBCORE_EXPORT void setLocaleProvider(RefPtr<LocaleProvider>&&);

// The text to show for the English `english` (and `context`, which may be null): the provider's, or the English.
String userString(const char* english, const char* context);

// A message about `count` things: the provider's text, or English's `singular` or `plural`, with each "%d"
// replaced by the count. A translation that contains any other conversion than "%d" or "%%" is not used.
String userPluralString(const char* singular, const char* plural, uint64_t count);

// The printf format to use for the English `format`: the provider's translation when its conversions take the
// same arguments as the English (same types, in the same order or with the same positions), otherwise the English.
// So a translation can never make the engine read an argument it did not pass.
CString userFormat(const char* format);

// The host's data for a locale, if a provider is installed and knows the locale.
std::optional<HostLocaleData> localeData(const String& identifier);

} // namespace HostLocalization

} // namespace WebCore
