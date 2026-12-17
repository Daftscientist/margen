// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The installed localization providers, and the rules for using what they return. See HostLocalization.h.

#include "config.h"
#include "HostLocalization.h"

#include <wtf/Lock.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/StringBuilder.h>

namespace WebCore::HostLocalization {

namespace {

Lock providersLock;

RefPtr<UserStringsProvider>& userStringsSlot() WTF_REQUIRES_LOCK(providersLock)
{
    static NeverDestroyed<RefPtr<UserStringsProvider>> slot;
    return slot.get();
}

RefPtr<LocaleProvider>& localeSlot() WTF_REQUIRES_LOCK(providersLock)
{
    static NeverDestroyed<RefPtr<LocaleProvider>> slot;
    return slot.get();
}

// The providers are read under the lock and called outside it, so a provider may call back into the engine (or
// install another provider) without deadlocking, and one being replaced stays alive until its call returns.
RefPtr<UserStringsProvider> currentUserStrings()
{
    Locker locker { providersLock };
    return userStringsSlot();
}

RefPtr<LocaleProvider> currentLocaleProvider()
{
    Locker locker { providersLock };
    return localeSlot();
}

// What the printf conversions of a format read: for each argument, in argument order, the kind of value ("d" for
// int, "ld" for long, "s" for a C string, ...; null for a position no conversion uses). nullopt when the format has a conversion the engine never
// uses in its messages and that a translation must not introduce: "*" widths and precisions (they read an extra
// int), "%n" (it writes), and anything unrecognised.
std::optional<Vector<String>> argumentsOf(std::span<const char> format)
{
    Vector<String> arguments;
    unsigned nextSequential = 1;
    bool positional = false;
    bool sequential = false;
    size_t i = 0;
    auto isDigit = [](char c) { return c >= '0' && c <= '9'; };
    while (i < format.size()) {
        if (format[i++] != '%')
            continue;
        if (i < format.size() && format[i] == '%') {
            ++i;
            continue;
        }
        // An explicit argument position: "%2$d".
        unsigned position = 0;
        size_t start = i;
        while (i < format.size() && isDigit(format[i]))
            position = position * 10 + (format[i++] - '0');
        if (i < format.size() && format[i] == '$' && i > start && position) {
            ++i;
            positional = true;
        } else {
            i = start;
            position = nextSequential++;
            sequential = true;
        }
        // Flags, width and precision.
        while (i < format.size() && (format[i] == '-' || format[i] == '+' || format[i] == ' ' || format[i] == '#' || format[i] == '0' || format[i] == '\''))
            ++i;
        while (i < format.size() && isDigit(format[i]))
            ++i;
        if (i < format.size() && format[i] == '.') {
            ++i;
            while (i < format.size() && isDigit(format[i]))
                ++i;
        }
        // The length modifier is part of the argument's type.
        StringBuilder type;
        while (i < format.size() && (format[i] == 'h' || format[i] == 'l' || format[i] == 'L' || format[i] == 'j' || format[i] == 'z' || format[i] == 't'))
            type.append(format[i++]);
        if (i >= format.size())
            return std::nullopt;
        switch (format[i++]) {
        case 'd':
        case 'i':
            type.append('d');
            break;
        case 'o':
        case 'u':
        case 'x':
        case 'X':
            type.append('u');
            break;
        case 'e':
        case 'E':
        case 'f':
        case 'F':
        case 'g':
        case 'G':
        case 'a':
        case 'A':
            type.append('f');
            break;
        case 'c':
            type.append('c');
            break;
        case 's':
            type.append('s');
            break;
        case 'p':
            type.append('p');
            break;
        default:
            return std::nullopt;
        }
        // The engine's messages have a handful of arguments; a larger position is not a format it would pass.
        if (position > 32)
            return std::nullopt;
        if (arguments.size() < position)
            arguments.grow(position);
        auto& slot = arguments[position - 1];
        if (!slot.isNull() && slot != type.toString())
            return std::nullopt;
        slot = type.toString();
    }
    // printf does not allow mixing "%1$d" with "%d".
    if (positional && sequential)
        return std::nullopt;
    return arguments;
}

// Replace each "%d" in `text` with `count` and each "%%" with "%". Null if `text` has any other conversion.
String substituteCount(const String& text, uint64_t count)
{
    StringBuilder builder;
    for (unsigned i = 0; i < text.length(); ++i) {
        if (text[i] != '%') {
            builder.append(text[i]);
            continue;
        }
        if (i + 1 < text.length() && text[i + 1] == '%') {
            builder.append('%');
            ++i;
        } else if (i + 1 < text.length() && text[i + 1] == 'd') {
            builder.append(count);
            ++i;
        } else
            return { };
    }
    return builder.toString();
}

} // namespace

void setUserStringsProvider(RefPtr<UserStringsProvider>&& provider)
{
    RefPtr<UserStringsProvider> previous;
    {
        Locker locker { providersLock };
        previous = std::exchange(userStringsSlot(), WTF::move(provider));
    }
    // `previous` is released here, outside the lock.
}

void setLocaleProvider(RefPtr<LocaleProvider>&& provider)
{
    RefPtr<LocaleProvider> previous;
    {
        Locker locker { providersLock };
        previous = std::exchange(localeSlot(), WTF::move(provider));
    }
}

String userString(const char* english, const char* context)
{
    auto englishString = String::fromUTF8(english);
    if (RefPtr provider = currentUserStrings()) {
        auto translation = provider->translate(englishString, context ? String::fromUTF8(context) : String());
        if (!translation.isNull())
            return translation;
    }
    return englishString;
}

String userPluralString(const char* singular, const char* plural, uint64_t count)
{
    auto singularString = String::fromUTF8(singular);
    auto pluralString = String::fromUTF8(plural);
    if (RefPtr provider = currentUserStrings()) {
        auto translation = provider->translatePlural(singularString, pluralString, count);
        if (!translation.isNull()) {
            auto text = substituteCount(translation, count);
            if (!text.isNull())
                return text;
        }
    }
    // English: "one" for exactly one, "other" for everything else, including zero.
    return substituteCount(count == 1 ? singularString : pluralString, count);
}

CString userFormat(const char* format)
{
    if (RefPtr provider = currentUserStrings()) {
        auto translation = provider->translate(String::fromUTF8(format), String());
        if (!translation.isNull()) {
            auto translated = translation.utf8();
            auto englishArguments = argumentsOf(unsafeSpan(format));
            auto translatedArguments = argumentsOf(translated.span());
            if (englishArguments && translatedArguments && *englishArguments == *translatedArguments)
                return translated;
        }
    }
    return CString(format);
}

std::optional<HostLocaleData> localeData(const String& identifier)
{
    if (RefPtr provider = currentLocaleProvider())
        return provider->localeData(identifier);
    return std::nullopt;
}

} // namespace WebCore::HostLocalization
