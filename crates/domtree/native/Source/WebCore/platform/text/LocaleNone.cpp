/*
 * Copyright (C) 2012 Google Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include "config.h"
#include "PlatformLocale.h"

#include "HostLocalization.h"
#include <wtf/DateMath.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

// Margen: the locale of every crate build. WebKit's LocaleNone is a plain locale (ASCII digits, ISO-style patterns,
// English month names) for ports without locale data. Margen keeps those as the defaults and takes what the host's
// locale provider gives (platform/margen/HostLocalization.h) in their place, member by member; with no provider, or
// one that does not know the locale, it is WebKit's LocaleNone unchanged.
class LocaleNone final : public Locale {
    WTF_MAKE_TZONE_ALLOCATED(LocaleNone);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(LocaleNone);
public:
    explicit LocaleNone(std::optional<HostLocaleData>&&);
    virtual ~LocaleNone();

private:
    void initializeLocaleData() final;
    WritingDirection defaultWritingDirection() const final;
    String dateFormat() final;
    String monthFormat() final;
    String shortMonthFormat() final;
    String timeFormat() final;
    String shortTimeFormat() final;
    String dateTimeFormatWithSeconds() final;
    String dateTimeFormatWithoutSeconds() final;
    const Vector<String>& monthLabels() final;
    const Vector<String>& shortMonthLabels() final;
    const Vector<String>& standAloneMonthLabels() final;
    const Vector<String>& shortStandAloneMonthLabels() final;
    const Vector<String>& timeAMPMLabels() final;

    // The host's value of a pattern, or the plain one.
    String pattern(String HostLocaleData::*, ASCIILiteral plain) const;

    std::optional<HostLocaleData> m_host;
    bool m_didInitializeLocaleData { false };
    Vector<String> m_timeAMPMLabels;
    Vector<String> m_shortMonthLabels;
    Vector<String> m_monthLabels;
};

WTF_MAKE_TZONE_ALLOCATED_IMPL(LocaleNone);

std::unique_ptr<Locale> Locale::create(const AtomString& localeIdentifier)
{
    return makeUnique<LocaleNone>(HostLocalization::localeData(localeIdentifier));
}

LocaleNone::LocaleNone(std::optional<HostLocaleData>&& host)
    : m_host(WTF::move(host))
{
    if (!m_host)
        return;
    // Lists of the wrong length are ignored, as if the host had not given them.
    auto keepIfSized = [](Vector<String>& list, size_t size) {
        if (list.size() != size)
            list.clear();
    };
    keepIfSized(m_host->monthLabels, 12);
    keepIfSized(m_host->shortMonthLabels, 12);
    keepIfSized(m_host->standAloneMonthLabels, 12);
    keepIfSized(m_host->shortStandAloneMonthLabels, 12);
    keepIfSized(m_host->timeAMPMLabels, 2);
    m_monthLabels = m_host->monthLabels;
    m_shortMonthLabels = m_host->shortMonthLabels;
    m_timeAMPMLabels = m_host->timeAMPMLabels;
}

LocaleNone::~LocaleNone() = default;

void LocaleNone::initializeLocaleData()
{
    // Without the host's digits and decimal separator the plain locale has no locale data, and Locale leaves
    // numbers as they are (HTML's own format).
    if (m_didInitializeLocaleData)
        return;
    m_didInitializeLocaleData = true;
    if (!m_host || m_host->decimalSeparator.isEmpty())
        return;
    for (auto& digit : m_host->digits) {
        if (digit.isEmpty())
            return;
    }
    Vector<String, DecimalSymbolsSize> symbols;
    for (auto& digit : m_host->digits)
        symbols.append(digit);
    symbols.append(m_host->decimalSeparator);
    symbols.append(m_host->groupSeparator.isEmpty() ? ","_s : m_host->groupSeparator);
    // Locale compares these as text, so a missing one is the empty string, not a null one.
    auto orEmpty = [](const String& text) { return text.isNull() ? emptyString() : text; };
    bool hasSign = !m_host->positivePrefix.isEmpty() || !m_host->positiveSuffix.isEmpty() || !m_host->negativePrefix.isEmpty() || !m_host->negativeSuffix.isEmpty();
    setLocaleData(symbols, orEmpty(m_host->positivePrefix), orEmpty(m_host->positiveSuffix), hasSign ? orEmpty(m_host->negativePrefix) : "-"_s, orEmpty(m_host->negativeSuffix));
}

Locale::WritingDirection LocaleNone::defaultWritingDirection() const
{
    return m_host ? m_host->writingDirection : WritingDirection::Default;
}

String LocaleNone::pattern(String HostLocaleData::* member, ASCIILiteral plain) const
{
    if (m_host && !((*m_host).*member).isEmpty())
        return (*m_host).*member;
    return plain;
}

const Vector<String>& LocaleNone::monthLabels()
{
    if (!m_monthLabels.isEmpty())
        return m_monthLabels;
    for (auto name : WTF::monthFullName)
        m_monthLabels.append(name);
    return m_monthLabels;
}

String LocaleNone::dateFormat()
{
    return pattern(&HostLocaleData::dateFormat, "yyyy-MM-dd"_s);
}

String LocaleNone::monthFormat()
{
    return pattern(&HostLocaleData::monthFormat, "yyyy-MM"_s);
}

String LocaleNone::shortMonthFormat()
{
    return pattern(&HostLocaleData::shortMonthFormat, "yyyy-MM"_s);
}

String LocaleNone::timeFormat()
{
    return pattern(&HostLocaleData::timeFormat, "HH:mm:ss"_s);
}

String LocaleNone::shortTimeFormat()
{
    return pattern(&HostLocaleData::shortTimeFormat, "HH:mm"_s);
}

String LocaleNone::dateTimeFormatWithSeconds()
{
    return pattern(&HostLocaleData::dateTimeFormatWithSeconds, "yyyy-MM-dd'T'HH:mm:ss"_s);
}

String LocaleNone::dateTimeFormatWithoutSeconds()
{
    return pattern(&HostLocaleData::dateTimeFormatWithoutSeconds, "yyyy-MM-dd'T'HH:mm"_s);
}

const Vector<String>& LocaleNone::shortMonthLabels()
{
    if (!m_shortMonthLabels.isEmpty())
        return m_shortMonthLabels;
    for (auto name : WTF::monthName)
        m_shortMonthLabels.append(name);
    return m_shortMonthLabels;
}

const Vector<String>& LocaleNone::shortStandAloneMonthLabels()
{
    if (m_host && !m_host->shortStandAloneMonthLabels.isEmpty())
        return m_host->shortStandAloneMonthLabels;
    return shortMonthLabels();
}

const Vector<String>& LocaleNone::standAloneMonthLabels()
{
    if (m_host && !m_host->standAloneMonthLabels.isEmpty())
        return m_host->standAloneMonthLabels;
    return monthLabels();
}

const Vector<String>& LocaleNone::timeAMPMLabels()
{
    if (!m_timeAMPMLabels.isEmpty())
        return m_timeAMPMLabels;
    m_timeAMPMLabels.appendList({ "AM"_s, "PM"_s });
    return m_timeAMPMLabels;
}

} // namespace WebCore
