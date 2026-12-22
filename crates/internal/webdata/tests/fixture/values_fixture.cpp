// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// Test support for tests/numbers_dates.rs: C functions over the HTML number and date value types (Decimal,
// DateComponents, DateTimeFormat), linked only by the tests. Strings go in as NUL-terminated UTF-8 and come out
// in a buffer the caller gives (`out`, `size` bytes); each function returns the length of the full result, or -1
// when there is no result (a value that does not parse). A result longer than the buffer is cut.

#include "config.h"
#include "DateComponents.h"
#include "DateTimeFormat.h"
#include "Decimal.h"
#include <cstring>
#include <wtf/text/CString.h>
#include <wtf/text/StringBuilder.h>

using namespace WebCore;

namespace {

long copyOut(const String& result, char* out, size_t size)
{
    if (result.isNull())
        return -1;
    auto utf8 = result.utf8();
    if (size) {
        size_t length = std::min(utf8.length(), size - 1);
        std::memcpy(out, utf8.data(), length);
        out[length] = 0;
    }
    return static_cast<long>(utf8.length());
}

Decimal decimal(const char* text)
{
    return Decimal::fromString(String::fromUTF8(text));
}

// The kinds of HTML date and time input values, in the order the Rust test numbers them.
std::optional<DateComponents> parseDateValue(unsigned kind, const char* value)
{
    auto text = String::fromUTF8(value);
    switch (kind) {
    case 0: return DateComponents::fromParsingDate(text);
    case 1: return DateComponents::fromParsingDateTimeLocal(text);
    case 2: return DateComponents::fromParsingMonth(text);
    case 3: return DateComponents::fromParsingTime(text);
    case 4: return DateComponents::fromParsingWeek(text);
    }
    return std::nullopt;
}

std::optional<DateComponents> dateValueFromNumber(unsigned kind, double number)
{
    switch (kind) {
    case 0: return DateComponents::fromMillisecondsSinceEpochForDate(number);
    case 1: return DateComponents::fromMillisecondsSinceEpochForDateTimeLocal(number);
    case 2: return DateComponents::fromMonthsSinceEpoch(number);
    case 3: return DateComponents::fromMillisecondsSinceMidnight(number);
    case 4: return DateComponents::fromMillisecondsSinceEpochForWeek(number);
    }
    return std::nullopt;
}

// Writes an LDML pattern's tokens as "y4 '-' M2 '-' d2": each field as its letter and length, each literal quoted.
class TokenWriter final : public DateTimeFormat::TokenHandler {
public:
    void visitField(DateTimeFormat::FieldType type, int count) final
    {
        separate();
        m_builder.append(static_cast<char>(type), count);
    }
    void visitLiteral(const String& text) final
    {
        separate();
        m_builder.append('\'', text, '\'');
    }
    String result() { return m_builder.toString(); }

private:
    void separate()
    {
        if (!m_builder.isEmpty())
            m_builder.append(' ');
    }
    StringBuilder m_builder;
};

} // namespace

extern "C" {

// Decimal arithmetic: op is one of + - * / % (remainder), or, ignoring b, f (floor), c (ceil), r (round), a (abs), n (negate).
long margen_test_decimal(const char* a, char op, const char* b, char* out, size_t size)
{
    Decimal x = decimal(a);
    Decimal y = decimal(b);
    Decimal result;
    switch (op) {
    case '+': result = x + y; break;
    case '-': result = x - y; break;
    case '*': result = x * y; break;
    case '/': result = x / y; break;
    case '%': result = x.remainder(y); break;
    case 'f': result = x.floor(); break;
    case 'c': result = x.ceil(); break;
    case 'r': result = x.round(); break;
    case 'a': result = x.abs(); break;
    case 'n': result = -x; break;
    default: return -1;
    }
    return copyOut(result.toString(), out, size);
}

// -1, 0 or 1 as a is less than, equal to or greater than b (Decimal::compareTo through the operators).
int margen_test_decimal_compare(const char* a, const char* b)
{
    Decimal x = decimal(a);
    Decimal y = decimal(b);
    return x < y ? -1 : x == y ? 0 : 1;
}

long margen_test_decimal_from_double(double value, char* out, size_t size)
{
    return copyOut(Decimal::fromDouble(value).toString(), out, size);
}

double margen_test_decimal_to_double(const char* text)
{
    return decimal(text).toDouble();
}

// An input value of `kind` (0 date, 1 datetime-local, 2 month, 3 time, 4 week) parsed and serialised again, with
// seconds as the value had them.
long margen_test_date_value(unsigned kind, const char* value, char* out, size_t size)
{
    auto date = parseDateValue(kind, value);
    if (!date)
        return -1;
    return copyOut(date->toString(SecondFormat::None), out, size);
}

// The number HTML uses for a value of `kind`: months since 1970-01 for a month, milliseconds otherwise. NaN when
// the value does not parse.
double margen_test_date_number(unsigned kind, const char* value)
{
    auto date = parseDateValue(kind, value);
    if (!date)
        return std::numeric_limits<double>::quiet_NaN();
    return kind == 2 ? date->monthsSinceEpoch() : date->millisecondsSinceEpoch();
}

// The value of `kind` for an HTML number, serialised; -1 when out of range.
long margen_test_date_from_number(unsigned kind, double number, char* out, size_t size)
{
    auto date = dateValueFromNumber(kind, number);
    if (!date)
        return -1;
    return copyOut(date->toString(SecondFormat::None), out, size);
}

// The tokens of an LDML date pattern (see TokenWriter); -1 when the pattern is malformed.
long margen_test_ldml_tokens(const char* pattern, char* out, size_t size)
{
    TokenWriter writer;
    if (!DateTimeFormat::parse(String::fromUTF8(pattern), writer))
        return -1;
    return copyOut(writer.result(), out, size);
}

} // extern "C"
