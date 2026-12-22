// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// The date and time picker popup for the input types date, month, week, time and datetime-local: a calendar
// month grid (days, or 12 months for `month`, with a week-number column for `week`), previous/next buttons,
// a today shortcut, hour and minute lists for the types that have a time, min/max honoured. The value goes
// back in the input's own format (YYYY-MM-DD, YYYY-MM, YYYY-Www, HH:MM, YYYY-MM-DDTHH:MM).

#include "popups.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sstream>

using namespace Margen;

namespace MargenView {

namespace {

// ---- Calendar arithmetic (proleptic Gregorian, days since 1970-01-01) --------------------------------

long floorDiv(long a, long b) { return a / b - ((a % b != 0) && ((a < 0) != (b < 0)) ? 1 : 0); }

long daysFromCivil(int y, int m, int d)
{
    y -= m <= 2;
    long era = floorDiv(y, 400);
    long yoe = y - era * 400;
    long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void civilFromDays(long z, int& y, int& m, int& d)
{
    z += 719468;
    long era = floorDiv(z, 146097);
    long doe = z - era * 146097;
    long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long yy = yoe + era * 400;
    long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long mp = (5 * doy + 2) / 153;
    d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    y = static_cast<int>(yy + (m <= 2));
}

int daysInMonth(int y, int m)
{
    static const int days[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    return days[m - 1] + (m == 2 && leap ? 1 : 0);
}

int weekdayOf(long day) { return static_cast<int>(((day + 4) % 7 + 7) % 7); } // 0 = Sunday

void isoWeekOf(long day, int& isoYear, int& week)
{
    int wd = weekdayOf(day);
    if (wd == 0)
        wd = 7;
    long thursday = day + (4 - wd);
    int y, m, d;
    civilFromDays(thursday, y, m, d);
    isoYear = y;
    week = static_cast<int>((thursday - daysFromCivil(y, 1, 1)) / 7 + 1);
}

long isoWeekMonday(int isoYear, int week)
{
    long jan4 = daysFromCivil(isoYear, 1, 4);
    int wd = weekdayOf(jan4);
    if (wd == 0)
        wd = 7;
    return jan4 - (wd - 1) + 7L * (week - 1);
}

const char* const monthNames[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
const char* const monthShort[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

constexpr double msPerDay = 86400000.0;

struct Now {
    long day { 0 };
    int hour { 0 }, minute { 0 };
};

// The viewer's clock; MARGEN_VIEW_NOW=YYYY-MM-DDTHH:MM replaces it (for reproducible scripted sessions).
Now currentNow()
{
    Now now;
    int y = 0, mo = 0, d = 0, h = 0, mi = 0;
    if (const char* fixed = std::getenv("MARGEN_VIEW_NOW")) {
        if (std::sscanf(fixed, "%d-%d-%dT%d:%d", &y, &mo, &d, &h, &mi) >= 3) {
            now.day = daysFromCivil(y, mo, d);
            now.hour = h;
            now.minute = mi;
            return now;
        }
    }
    std::time_t t = std::time(nullptr);
    std::tm local {};
    localtime_r(&t, &local);
    now.day = daysFromCivil(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
    now.hour = local.tm_hour;
    now.minute = local.tm_min;
    return now;
}

enum class Kind { Date, Month, Week, Time, DateTime };

class DateTimePopup final : public Popup {
public:
    DateTimePopup(const PickerRequest& request, const Env& env)
    {
        std::string type = request.inputType ? request.inputType : "";
        m_kind = type == "month" ? Kind::Month : type == "week" ? Kind::Week : type == "time" ? Kind::Time : type == "datetime-local" ? Kind::DateTime : Kind::Date;
        m_hasMin = std::fabs(request.minimum) < unbounded;
        m_hasMax = std::fabs(request.maximum) < unbounded;
        m_min = request.minimum;
        m_max = request.maximum;
        m_now = currentNow();

        // The minute list's granularity from the step (milliseconds in the input's units).
        if (request.step >= 60000 && std::fmod(request.step, 60000.0) == 0) {
            int minutes = static_cast<int>(request.step / 60000);
            m_minuteStep = (minutes < 60 && 60 % minutes == 0) ? minutes : (minutes >= 60 ? 60 : 1);
        }

        parseValue(request.value ? request.value : "");

        m_hasCalendar = m_kind != Kind::Time;
        m_hasTime = m_kind == Kind::Time || m_kind == Kind::DateTime;
        m_calendarW = 280;
        m_timeColW = m_kind == Kind::Time ? 72 : 56;
        m_timeX = m_kind == Kind::Time ? 0 : m_calendarW + 1;
        m_width = m_kind == Kind::Time ? 200 : m_kind == Kind::DateTime ? m_calendarW + 1 + 148 : m_calendarW;

        // Footer buttons, right-aligned except the first.
        const char* left = m_kind == Kind::Month ? "This month" : m_kind == Kind::Week ? "This week" : m_hasTime ? "Now" : "Today";
        int leftW = (m_kind == Kind::Month || m_kind == Kind::Week) ? 96 : m_kind == Kind::Time ? 48 : 64;
        int bw = m_kind == Kind::Time ? 50 : 64;
        m_buttons.push_back({ left, Button::Today, 12, leftW });
        int x = m_width - 12 - bw;
        if (m_hasTime) {
            m_buttons.push_back({ "OK", Button::Ok, x, bw });
            x -= 6 + bw;
        }
        m_buttons.push_back({ "Clear", Button::Clear, x, bw });

        m_hourScroll.setSizes(listH, 24 * rowH);
        m_minuteScroll.setSizes(listH, static_cast<int>(minutes().size()) * rowH);
        m_hourScroll.centerOn(m_hour * rowH, m_hour * rowH + rowH);
        m_minuteScroll.centerOn(minuteIndex() * rowH, minuteIndex() * rowH + rowH);

        m_zone = m_hasCalendar ? Zone::Grid : Zone::Hour;
        rect = placeNear(env.anchor, m_width, height, env.viewWidth, env.viewHeight);
    }

    std::string html() const override
    {
        std::ostringstream out;
        out << "<!DOCTYPE html><html><head><meta charset=utf-8><style>" << baseCss()
            << ".nav{position:absolute;top:8px;width:28px;height:28px;line-height:26px;text-align:center;font-size:18px;border-radius:4px;color:#3b434b}"
            << ".nav.hov{background:#eceff3}.nav.dis{color:#c5cad0}"
            << ".title{position:absolute;top:0;height:44px;line-height:44px;text-align:center;font-weight:600;font-size:15px}"
            << ".wd{position:absolute;top:44px;height:24px;line-height:24px;text-align:center;font-size:12px;color:#6a737d}"
            << ".c{position:absolute;text-align:center;border-radius:6px;color:#1f2328}"
            << ".c.o{color:#9aa1a9}.c.x{color:#c5cad0}.c.h{background:#eef1f5}.c.t{box-shadow:inset 0 0 0 1.5px #2d6cdf}"
            << ".c.w{background:#eef3fd}.c.s{background:#dbe6fb;font-weight:600}.c.k{background:#2d6cdf;color:#fff;font-weight:600}"
            << ".c.wn{color:#6a737d;font-size:12px}"
            << ".col{position:absolute;top:68px;height:" << listH << "px;overflow:hidden;border:0}"
            << ".divider{position:absolute;top:0;width:1px;height:" << height - 2 << "px;background:#dcdfe3}"
            << ".foot{position:absolute;left:0;top:" << footY << "px;height:1px;width:" << m_width << "px;background:#e6e8eb}"
            << "</style></head><body><div class=frame0 style=\"width:" << m_width << "px;height:" << height << "px\">";

        if (m_hasCalendar)
            calendarHtml(out);
        if (m_hasTime) {
            if (m_hasCalendar)
                out << "<div class=divider style=\"left:" << m_calendarW << "px\"></div>";
            timeHtml(out);
        }
        out << "<div class=foot></div>";
        for (size_t i = 0; i < m_buttons.size(); ++i) {
            const Button& b = m_buttons[i];
            bool hover = inRect(m_mouseX, m_mouseY, b.x, footY + 9, b.w, 28);
            bool pri = b.action == Button::Ok;
            out << "<div class=\"btn" << (pri ? " pri" : "") << (hover ? " hov" : "") << (m_zone == Zone::Buttons && static_cast<int>(i) == m_buttonCursor ? " f" : "") << "\" style=\"left:" << b.x << "px;top:" << footY + 9 << "px;width:" << b.w << "px\">" << b.label << "</div>";
        }
        out << "<div class=bd></div></div></body></html>";
        return out.str();
    }

    void mouse(MouseAction action, int x, int y, unsigned, int) override
    {
        m_mouseX = x;
        m_mouseY = y;
        if (action == MouseAction::Down) {
            m_press = Press {};
            // Time lists (and their scrollbars).
            if (m_hasTime) {
                for (int column = 0; column < 2; ++column) {
                    Scroller& s = column == 0 ? m_hourScroll : m_minuteScroll;
                    int cx = timeColX(column) + 1, cy = listY + 1;
                    if (inRect(x, y, cx, cy, m_timeColW, listH)) {
                        setZone(column == 0 ? Zone::Hour : Zone::Minute);
                        if (s.mouse(MouseAction::Down, x - cx, y - cy, m_timeColW)) {
                            m_scrolling = column;
                        } else {
                            int row = (y - cy + s.top()) / rowH;
                            if (column == 0 && row >= 0 && row < 24 && hourAllowed(row))
                                m_hour = row;
                            else if (column == 1 && row >= 0 && row < static_cast<int>(minutes().size()) && minuteAllowed(minutes()[row]))
                                m_minute = minutes()[row];
                        }
                        invalidate();
                        return;
                    }
                }
            }
            for (size_t i = 0; i < m_buttons.size(); ++i) {
                if (inRect(x, y, m_buttons[i].x, footY + 9, m_buttons[i].w, 28)) {
                    m_press.button = static_cast<int>(i);
                    setZone(Zone::Buttons);
                    m_buttonCursor = static_cast<int>(i);
                    invalidate();
                    return;
                }
            }
            if (m_hasCalendar) {
                int nav = navAt(x, y);
                if (nav) {
                    m_press.nav = nav;
                    invalidate();
                    return;
                }
                long cell;
                if (cellAt(x, y, cell)) {
                    m_press.cell = cell;
                    setZone(Zone::Grid);
                    invalidate();
                }
            }
        } else if (action == MouseAction::Move) {
            if (m_scrolling >= 0) {
                Scroller& s = m_scrolling == 0 ? m_hourScroll : m_minuteScroll;
                s.mouse(MouseAction::Move, 0, y - (listY + 1), m_timeColW);
            }
            invalidate();
        } else if (action == MouseAction::Up) {
            if (m_scrolling >= 0) {
                (m_scrolling == 0 ? m_hourScroll : m_minuteScroll).mouse(MouseAction::Up, 0, 0, m_timeColW);
                m_scrolling = -1;
            } else if (m_press.button >= 0) {
                const Button& b = m_buttons[m_press.button];
                if (inRect(x, y, b.x, footY + 9, b.w, 28))
                    activate(b.action);
            } else if (m_press.nav && navAt(x, y) == m_press.nav)
                navigate(m_press.nav);
            else if (m_press.cell != noCell) {
                long cell;
                if (cellAt(x, y, cell) && cell == m_press.cell)
                    pickCell(cell);
            }
            m_press = Press {};
            invalidate();
        }
    }

    void wheel(int x, int y, double dy) override
    {
        if (m_hasTime && x >= m_timeX + 1 && y >= listY) {
            int column = x < timeColX(1) ? 0 : 1;
            (column == 0 ? m_hourScroll : m_minuteScroll).scrollBy(dy);
        } else if (m_hasCalendar) {
            int dir = dy > 0 ? 1 : -1;
            if (m_kind == Kind::Month)
                setView(m_viewYear + dir, m_viewMonth);
            else
                stepMonth(dir);
        }
        invalidate();
    }

    bool capturing() const override { return m_scrolling >= 0; }

    PopupCursor cursorAt(int x, int y) const override
    {
        long cell;
        if (navAt(x, y) || (m_hasCalendar && cellAt(x, y, cell)))
            return PopupCursor::Hand;
        for (const Button& b : m_buttons) {
            if (inRect(x, y, b.x, footY + 9, b.w, 28))
                return PopupCursor::Hand;
        }
        if (m_hasTime && inRect(x, y, m_timeX + 1, listY + 1, 2 * m_timeColW + 16, listH))
            return PopupCursor::Hand;
        return PopupCursor::Arrow;
    }

    void key(const std::string& key, unsigned modifiers) override
    {
        bool shift = modifiers & ModShift, ctrl = modifiers & (ModCtrl | ModMeta);
        if (key == "Escape") {
            requestCancel();
            return;
        }
        if (key == "Tab") {
            cycle(shift ? -1 : 1);
            return;
        }
        if (key == "Enter") {
            if (m_zone == Zone::Buttons)
                activate(m_buttons[m_buttonCursor].action);
            else
                commit();
            return;
        }
        switch (m_zone) {
        case Zone::Grid:
            gridKey(key, shift || ctrl);
            break;
        case Zone::Hour:
        case Zone::Minute:
            listKey(key);
            break;
        case Zone::Buttons:
            if (key == "ArrowLeft" || key == "ArrowUp")
                m_buttonCursor = std::max(0, m_buttonCursor - 1);
            else if (key == "ArrowRight" || key == "ArrowDown")
                m_buttonCursor = std::min(static_cast<int>(m_buttons.size()) - 1, m_buttonCursor + 1);
            break;
        }
        invalidate();
    }

    void text(const std::string& text) override
    {
        if (text == " " && m_zone == Zone::Buttons)
            activate(m_buttons[m_buttonCursor].action);
        else if (text == " " && m_zone == Zone::Grid && m_kind != Kind::DateTime)
            commit();
    }

private:
    static constexpr double unbounded = 1e14;
    static constexpr long noCell = -(1L << 40);
    static constexpr int height = 316;
    static constexpr int footY = 272;
    static constexpr int listY = 68;
    static constexpr int listH = 204;
    static constexpr int rowH = 34;
    static constexpr int gridX = 14, gridY = 68, cellH = 34;

    enum class Zone { Grid, Hour, Minute, Buttons };
    struct Button {
        enum Action { Today, Clear, Ok };
        const char* label;
        Action action;
        int x, w;
    };
    struct Press {
        int button { -1 };
        int nav { 0 };
        long cell { noCell };
    };

    static bool inRect(int x, int y, int rx, int ry, int rw, int rh) { return x >= rx && x < rx + rw && y >= ry && y < ry + rh; }

    // ---- Value, limits ------------------------------------------------------------------------------

    void parseValue(const std::string& value)
    {
        int y = 0, mo = 0, d = 0, h = 0, mi = 0, w = 0;
        m_cursor = m_now.day;
        m_hour = m_now.hour;
        m_minute = m_now.minute;
        bool ok = false;
        const char* s = value.c_str();
        switch (m_kind) {
        case Kind::Date:
            ok = std::sscanf(s, "%d-%d-%d", &y, &mo, &d) == 3;
            break;
        case Kind::DateTime:
            ok = std::sscanf(s, "%d-%d-%dT%d:%d", &y, &mo, &d, &h, &mi) == 5 || std::sscanf(s, "%d-%d-%d %d:%d", &y, &mo, &d, &h, &mi) == 5;
            break;
        case Kind::Month:
            ok = std::sscanf(s, "%d-%d", &y, &mo) == 2;
            d = 1;
            break;
        case Kind::Week:
            if (std::sscanf(s, "%d-W%d", &y, &w) == 2) {
                ok = true;
                m_cursor = isoWeekMonday(y, w);
            }
            break;
        case Kind::Time:
            if (std::sscanf(s, "%d:%d", &h, &mi) == 2) {
                m_hour = h;
                m_minute = mi;
                m_hasValue = true;
            }
            break;
        }
        if (ok && m_kind != Kind::Week && mo >= 1 && mo <= 12 && d >= 1 && d <= daysInMonth(y, mo))
            m_cursor = daysFromCivil(y, mo, d);
        else if (!(ok && m_kind == Kind::Week))
            ok = false;
        if (ok) {
            m_hasValue = true;
            m_selected = m_cursor;
            if (m_kind == Kind::DateTime) {
                m_hour = std::max(0, std::min(23, h));
                m_minute = std::max(0, std::min(59, mi));
            }
        } else if (m_kind != Kind::Time)
            m_cursor = clampDay(m_cursor);
        m_hour = std::max(0, std::min(23, m_hour));
        m_minute = snapMinute(std::max(0, std::min(59, m_minute)));
        if (m_kind == Kind::Time && !timeAllowed(m_hour, m_minute))
            clampTime();
        int yy, mm, dd;
        civilFromDays(m_cursor, yy, mm, dd);
        m_viewYear = yy;
        m_viewMonth = mm;
    }

    int snapMinute(int minute) const { return m_minuteStep > 1 && m_minuteStep < 60 ? minute / m_minuteStep * m_minuteStep : (m_minuteStep >= 60 ? 0 : minute); }

    std::vector<int> minutes() const
    {
        std::vector<int> list;
        int step = m_minuteStep >= 60 ? 60 : m_minuteStep;
        for (int m = 0; m < 60; m += step)
            list.push_back(m);
        return list;
    }

    int minuteIndex() const
    {
        std::vector<int> list = minutes();
        for (size_t i = 0; i < list.size(); ++i) {
            if (list[i] == m_minute)
                return static_cast<int>(i);
        }
        return 0;
    }

    bool inLimits(double ms) const { return (!m_hasMin || ms >= m_min) && (!m_hasMax || ms <= m_max); }

    bool dayAllowed(long day) const
    {
        if (m_kind == Kind::DateTime) {
            double start = day * msPerDay;
            return (!m_hasMin || start + msPerDay - 1 >= m_min) && (!m_hasMax || start <= m_max);
        }
        if (m_kind == Kind::Week) {
            int iy, w;
            isoWeekOf(day, iy, w);
            return inLimits(isoWeekMonday(iy, w) * msPerDay);
        }
        return inLimits(day * msPerDay);
    }

    bool monthAllowed(int year, int month) const { return inLimits((year - 1970) * 12 + month - 1); }

    long clampDay(long day) const
    {
        double start = day * msPerDay;
        if (m_hasMin && start < m_min)
            day = static_cast<long>(m_kind == Kind::DateTime ? std::floor(m_min / msPerDay) : std::ceil(m_min / msPerDay));
        if (m_hasMax && day * msPerDay > m_max)
            day = static_cast<long>(std::floor(m_max / msPerDay));
        return day;
    }

    bool timeAllowed(int hour, int minute) const
    {
        if (m_kind == Kind::Time)
            return inLimits((hour * 60 + minute) * 60000.0);
        return inLimits((m_cursor * 1440.0 + hour * 60 + minute) * 60000.0);
    }

    bool hourAllowed(int hour) const
    {
        for (int minute : minutes()) {
            if (timeAllowed(hour, minute))
                return true;
        }
        return false;
    }

    bool minuteAllowed(int minute) const { return timeAllowed(m_hour, minute); }

    void clampTime()
    {
        for (int h = 0; h < 24; ++h) {
            for (int m : minutes()) {
                if (timeAllowed(h, m)) {
                    m_hour = h;
                    m_minute = m;
                    return;
                }
            }
        }
    }

    // ---- Actions ------------------------------------------------------------------------------------

    std::string format() const
    {
        char buffer[64];
        int y, m, d;
        switch (m_kind) {
        case Kind::Date:
            civilFromDays(m_cursor, y, m, d);
            std::snprintf(buffer, sizeof buffer, "%04d-%02d-%02d", y, m, d);
            break;
        case Kind::DateTime:
            civilFromDays(m_cursor, y, m, d);
            std::snprintf(buffer, sizeof buffer, "%04d-%02d-%02dT%02d:%02d", y, m, d, m_hour, m_minute);
            break;
        case Kind::Month:
            civilFromDays(m_cursor, y, m, d);
            std::snprintf(buffer, sizeof buffer, "%04d-%02d", y, m);
            break;
        case Kind::Week:
            isoWeekOf(m_cursor, y, m);
            std::snprintf(buffer, sizeof buffer, "%04d-W%02d", y, m);
            break;
        case Kind::Time:
            std::snprintf(buffer, sizeof buffer, "%02d:%02d", m_hour, m_minute);
            break;
        }
        return buffer;
    }

    void commit()
    {
        bool ok = true;
        if (m_kind == Kind::Month) {
            int y, m, d;
            civilFromDays(m_cursor, y, m, d);
            ok = monthAllowed(y, m);
        } else if (m_kind == Kind::Time)
            ok = timeAllowed(m_hour, m_minute);
        else {
            ok = dayAllowed(m_cursor);
            if (ok && m_kind == Kind::DateTime)
                ok = timeAllowed(m_hour, m_minute);
        }
        if (ok)
            choose(format());
    }

    void activate(int action)
    {
        if (action == Button::Clear) {
            choose(std::string());
        } else if (action == Button::Ok) {
            commit();
        } else {
            // Today / this month / this week / now.
            if (m_hasCalendar)
                m_cursor = m_kind == Kind::DateTime ? m_now.day : clampDay(m_now.day);
            if (m_hasTime) {
                m_hour = m_now.hour;
                m_minute = snapMinute(m_now.minute);
                if (!timeAllowed(m_hour, m_minute))
                    clampTime();
                m_hourScroll.centerOn(m_hour * rowH, m_hour * rowH + rowH);
                m_minuteScroll.centerOn(minuteIndex() * rowH, minuteIndex() * rowH + rowH);
            }
            followCursor();
            if (!m_hasTime)
                commit();
        }
    }

    void pickCell(long cell)
    {
        if (m_kind == Kind::Month) {
            int year = m_viewYear, month = static_cast<int>(cell) + 1;
            if (!monthAllowed(year, month))
                return;
            m_cursor = daysFromCivil(year, month, 1);
            commit();
            return;
        }
        if (!dayAllowed(cell))
            return;
        m_cursor = cell;
        m_selected = cell;
        followCursor();
        if (!m_hasTime)
            commit();
    }

    int navAt(int x, int y) const
    {
        if (!m_hasCalendar || y < 8 || y >= 36)
            return 0;
        if (m_kind == Kind::Month) {
            if (x >= 8 && x < 36)
                return 2;     // previous year
            if (x >= m_calendarW - 36 && x < m_calendarW - 8)
                return 3;     // next year
            return 0;
        }
        if (x >= 8 && x < 36)
            return 1;         // previous year
        if (x >= 40 && x < 68)
            return 2;         // previous month
        if (x >= m_calendarW - 68 && x < m_calendarW - 40)
            return 3;         // next month
        if (x >= m_calendarW - 36 && x < m_calendarW - 8)
            return 4;         // next year
        return 0;
    }

    void navigate(int nav)
    {
        if (m_kind == Kind::Month) {
            setView(m_viewYear + (nav == 2 ? -1 : 1), m_viewMonth);
            return;
        }
        if (nav == 1)
            setView(m_viewYear - 1, m_viewMonth);
        else if (nav == 4)
            setView(m_viewYear + 1, m_viewMonth);
        else
            stepMonth(nav == 2 ? -1 : 1);
    }

    void setView(int year, int month)
    {
        m_viewYear = year;
        m_viewMonth = month;
    }

    void stepMonth(int delta)
    {
        int index = m_viewYear * 12 + (m_viewMonth - 1) + delta;
        m_viewYear = static_cast<int>(floorDiv(index, 12));
        m_viewMonth = static_cast<int>(index - floorDiv(index, 12) * 12) + 1;
    }

    void followCursor()
    {
        int y, m, d;
        civilFromDays(m_cursor, y, m, d);
        m_viewYear = y;
        m_viewMonth = m;
    }

    // The grid cell under a point: a day number, or the month index (0..11) for the month picker.
    bool cellAt(int x, int y, long& cell) const
    {
        if (m_kind == Kind::Month) {
            int col = (x - gridX) / 84, row = (y - monthY) / 54;
            if (x < gridX || y < monthY || col > 2 || row > 3 || (x - gridX) % 84 >= 80 || (y - monthY) % 54 >= 48)
                return false;
            cell = row * 3 + col;
            return true;
        }
        if (x < gridX || y < gridY)
            return false;
        int row = (y - gridY) / cellH;
        int col;
        if (m_kind == Kind::Week) {
            int rx = x - gridX;
            col = rx < 28 ? 0 : 1 + (rx - 28) / 32;
        } else
            col = (x - gridX) / 36;
        int cols = m_kind == Kind::Week ? 8 : 7;
        if (row > 5 || col >= cols)
            return false;
        if (m_kind == Kind::Week && col == 0)
            col = 1; // the week number selects the week like its days do
        cell = gridStart() + row * 7 + (col - (m_kind == Kind::Week ? 1 : 0));
        return true;
    }

    int weekStart() const { return m_kind == Kind::Week ? 1 : 0; }

    long gridStart() const
    {
        long first = daysFromCivil(m_viewYear, m_viewMonth, 1);
        int offset = (weekdayOf(first) - weekStart() + 7) % 7;
        return first - offset;
    }

    void cycle(int dir)
    {
        std::vector<Zone> zones;
        if (m_hasCalendar)
            zones.push_back(Zone::Grid);
        if (m_hasTime) {
            zones.push_back(Zone::Hour);
            zones.push_back(Zone::Minute);
        }
        zones.push_back(Zone::Buttons);
        size_t at = 0;
        for (size_t i = 0; i < zones.size(); ++i) {
            if (zones[i] == m_zone)
                at = i;
        }
        at = (at + zones.size() + dir) % zones.size();
        m_zone = zones[at];
        invalidate();
    }

    void setZone(Zone zone)
    {
        m_zone = zone;
        invalidate();
    }

    void moveDays(long delta)
    {
        long target = m_cursor + delta;
        if (m_kind != Kind::DateTime && !dayAllowed(target))
            return;
        if (m_kind == Kind::DateTime && !dayAllowed(target))
            return;
        m_cursor = target;
        followCursor();
    }

    void moveMonths(int delta)
    {
        int y, m, d;
        civilFromDays(m_cursor, y, m, d);
        int index = y * 12 + (m - 1) + delta;
        y = static_cast<int>(floorDiv(index, 12));
        m = static_cast<int>(index - floorDiv(index, 12) * 12) + 1;
        d = std::min(d, daysInMonth(y, m));
        if (m_kind == Kind::Month) {
            if (!monthAllowed(y, m))
                return;
            d = 1;
        } else if (!dayAllowed(daysFromCivil(y, m, d)))
            return;
        m_cursor = daysFromCivil(y, m, d);
        followCursor();
    }

    void gridKey(const std::string& key, bool big)
    {
        if (m_kind == Kind::Month) {
            if (key == "ArrowLeft")
                moveMonths(-1);
            else if (key == "ArrowRight")
                moveMonths(1);
            else if (key == "ArrowUp")
                moveMonths(-3);
            else if (key == "ArrowDown")
                moveMonths(3);
            else if (key == "PageUp")
                moveMonths(-12);
            else if (key == "PageDown")
                moveMonths(12);
            else if (key == "Home" || key == "End") {
                int y, m, d;
                civilFromDays(m_cursor, y, m, d);
                moveMonths((key == "Home" ? 1 : 12) - m);
            }
            return;
        }
        if (key == "ArrowLeft")
            moveDays(-1);
        else if (key == "ArrowRight")
            moveDays(1);
        else if (key == "ArrowUp")
            moveDays(-7);
        else if (key == "ArrowDown")
            moveDays(7);
        else if (key == "PageUp")
            moveMonths(big ? -12 : -1);
        else if (key == "PageDown")
            moveMonths(big ? 12 : 1);
        else if (key == "Home")
            moveDays(-((weekdayOf(m_cursor) - weekStart() + 7) % 7));
        else if (key == "End")
            moveDays(6 - (weekdayOf(m_cursor) - weekStart() + 7) % 7);
    }

    void listKey(const std::string& key)
    {
        bool hour = m_zone == Zone::Hour;
        if (key == "ArrowLeft" && !hour) {
            m_zone = Zone::Hour;
            return;
        }
        if (key == "ArrowRight" && hour) {
            m_zone = Zone::Minute;
            return;
        }
        int dir = key == "ArrowDown" ? 1 : key == "ArrowUp" ? -1 : key == "PageDown" ? 6 : key == "PageUp" ? -6 : 0;
        if (hour) {
            int target = key == "Home" ? 0 : key == "End" ? 23 : m_hour + dir;
            target = std::max(0, std::min(23, target));
            int step = target >= m_hour ? 1 : -1;
            for (int h = target; h >= 0 && h < 24; h += step) {
                if (hourAllowed(h)) {
                    m_hour = h;
                    break;
                }
            }
            if (!minuteAllowed(m_minute)) {
                for (int m : minutes()) {
                    if (minuteAllowed(m)) {
                        m_minute = m;
                        break;
                    }
                }
            }
            m_hourScroll.ensureVisible(m_hour * rowH, m_hour * rowH + rowH);
            m_minuteScroll.ensureVisible(minuteIndex() * rowH, minuteIndex() * rowH + rowH);
        } else {
            std::vector<int> list = minutes();
            int at = minuteIndex();
            int target = key == "Home" ? 0 : key == "End" ? static_cast<int>(list.size()) - 1 : at + dir * (std::abs(dir) == 6 ? 5 : 1);
            target = std::max(0, std::min(static_cast<int>(list.size()) - 1, target));
            int step = target >= at ? 1 : -1;
            for (int i = target; i >= 0 && i < static_cast<int>(list.size()); i += step) {
                if (minuteAllowed(list[i])) {
                    m_minute = list[i];
                    break;
                }
            }
            m_minuteScroll.ensureVisible(minuteIndex() * rowH, minuteIndex() * rowH + rowH);
        }
    }

    // ---- HTML ---------------------------------------------------------------------------------------

    std::string navButton(int x, const char* glyph, int nav) const
    {
        bool hover = inRect(m_mouseX, m_mouseY, x, 8, 28, 28);
        (void)nav;
        std::ostringstream out;
        out << "<div class=\"nav" << (hover ? " hov" : "") << "\" style=\"left:" << x << "px\">" << glyph << "</div>";
        return out.str();
    }

    void calendarHtml(std::ostringstream& out) const
    {
        char title[64];
        if (m_kind == Kind::Month) {
            std::snprintf(title, sizeof title, "%d", m_viewYear);
            out << navButton(8, "&#8249;", 2) << navButton(m_calendarW - 36, "&#8250;", 3);
            out << "<div class=title style=\"left:44px;width:" << m_calendarW - 88 << "px\">" << title << "</div>";
        } else {
            std::snprintf(title, sizeof title, "%s %d", monthNames[m_viewMonth - 1], m_viewYear);
            out << navButton(8, "&#171;", 1) << navButton(40, "&#8249;", 2) << navButton(m_calendarW - 68, "&#8250;", 3) << navButton(m_calendarW - 36, "&#187;", 4);
            out << "<div class=title style=\"left:72px;width:" << m_calendarW - 144 << "px\">" << title << "</div>";
        }
        bool focus = m_zone == Zone::Grid;
        long hover = noCell;
        cellAt(m_mouseX, m_mouseY, hover);
        if (m_kind == Kind::Month) {
            int y0, m0, d0;
            civilFromDays(m_now.day, y0, m0, d0);
            int cy, cm, cd;
            civilFromDays(m_cursor, cy, cm, cd);
            for (int i = 0; i < 12; ++i) {
                int col = i % 3, row = i / 3;
                bool cursor = cy == m_viewYear && cm == i + 1;
                std::string cls = "c";
                if (!monthAllowed(m_viewYear, i + 1))
                    cls += " x";
                else if (hover == static_cast<long>(i))
                    cls += " h";
                if (y0 == m_viewYear && m0 == i + 1)
                    cls += " t";
                if (cursor)
                    cls += " k";
                if (cursor && focus)
                    cls += " f";
                out << "<div class=\"" << cls << "\" style=\"left:" << gridX + col * 84 << "px;top:" << monthY + row * 54 << "px;width:80px;height:48px;line-height:48px\">" << monthShort[i] << "</div>";
            }
            return;
        }
        static const char* const names[] = { "Su", "Mo", "Tu", "We", "Th", "Fr", "Sa" };
        int cols = m_kind == Kind::Week ? 8 : 7;
        auto colX = [&](int col) { return m_kind == Kind::Week ? gridX + (col == 0 ? 0 : 28 + (col - 1) * 32) : gridX + col * 36; };
        auto colW = [&](int col) { return m_kind == Kind::Week ? (col == 0 ? 28 : 32) : 36; };
        for (int col = 0; col < cols; ++col) {
            const char* label = "Wk";
            if (m_kind != Kind::Week || col > 0)
                label = names[(weekStart() + col - (m_kind == Kind::Week ? 1 : 0)) % 7];
            out << "<div class=wd style=\"left:" << colX(col) << "px;width:" << colW(col) << "px\">" << label << "</div>";
        }
        long start = gridStart();
        int cursorIso = 0, cursorWeek = 0;
        isoWeekOf(m_cursor, cursorIso, cursorWeek);
        for (int row = 0; row < 6; ++row) {
            if (m_kind == Kind::Week) {
                int iy, w;
                isoWeekOf(start + row * 7, iy, w);
                out << "<div class=\"c wn\" style=\"left:" << colX(0) + 2 << "px;top:" << gridY + row * cellH + 2 << "px;width:" << colW(0) - 4 << "px;height:" << cellH - 4 << "px;line-height:" << cellH - 4 << "px\">" << w << "</div>";
            }
            for (int i = 0; i < 7; ++i) {
                long day = start + row * 7 + i;
                int y, m, d;
                civilFromDays(day, y, m, d);
                int col = i + (m_kind == Kind::Week ? 1 : 0);
                std::string cls = "c";
                bool allowed = dayAllowed(day);
                if (!allowed)
                    cls += " x";
                else if (m != m_viewMonth)
                    cls += " o";
                if (allowed && hover == day)
                    cls += " h";
                if (day == m_now.day)
                    cls += " t";
                if (m_kind == Kind::Week) {
                    int iy, w;
                    isoWeekOf(day, iy, w);
                    if (iy == cursorIso && w == cursorWeek)
                        cls += " w";
                }
                if (day == m_selected)
                    cls += " s";
                if (day == m_cursor)
                    cls += " k";
                if (day == m_cursor && focus)
                    cls += " f";
                out << "<div class=\"" << cls << "\" style=\"left:" << colX(col) + 2 << "px;top:" << gridY + row * cellH + 2 << "px;width:" << colW(col) - 4 << "px;height:" << cellH - 4 << "px;line-height:" << cellH - 4 << "px\">" << d << "</div>";
            }
        }
    }

    int timeColX(int column) const { return m_timeX + (m_kind == Kind::Time ? 24 : 14) + column * (m_timeColW + 8); }

    void timeHtml(std::ostringstream& out) const
    {
        out << "<div class=title style=\"left:" << m_timeX << "px;width:" << (m_kind == Kind::Time ? m_width : m_width - m_calendarW) << "px\">" << (m_kind == Kind::Time ? "Select time" : "Time") << "</div>";
        for (int column = 0; column < 2; ++column) {
            const Scroller& s = column == 0 ? m_hourScroll : m_minuteScroll;
            Zone zone = column == 0 ? Zone::Hour : Zone::Minute;
            int x = timeColX(column) - 1;
            out << "<div class=wd style=\"left:" << x << "px;width:" << m_timeColW << "px\">" << (column == 0 ? "Hour" : "Min") << "</div>";
            out << "<div class=col style=\"left:" << x << "px;width:" << m_timeColW << "px\">";
            std::vector<int> items;
            if (column == 0) {
                for (int h = 0; h < 24; ++h)
                    items.push_back(h);
            } else
                items = minutes();
            for (size_t i = 0; i < items.size(); ++i) {
                int top = static_cast<int>(i) * rowH - s.top();
                if (top + rowH <= 0 || top >= listH)
                    continue;
                int value = items[i];
                bool selected = column == 0 ? value == m_hour : value == m_minute;
                bool allowed = column == 0 ? hourAllowed(value) : minuteAllowed(value);
                std::string cls = "c";
                if (!allowed)
                    cls += " x";
                if (selected)
                    cls += " k";
                if (selected && m_zone == zone)
                    cls += " f";
                char label[8];
                std::snprintf(label, sizeof label, "%02d", value);
                out << "<div class=\"" << cls << "\" style=\"left:2px;top:" << top + 2 << "px;width:" << m_timeColW - 4 - (s.scrollable() ? 8 : 0) << "px;height:" << rowH - 4 << "px;line-height:" << rowH - 4 << "px\">" << label << "</div>";
            }
            out << s.html(m_timeColW) << "</div>";
        }
    }

    static constexpr int monthY = 52;

    Kind m_kind { Kind::Date };
    bool m_hasMin { false }, m_hasMax { false };
    double m_min { 0 }, m_max { 0 };
    int m_minuteStep { 1 };
    Now m_now;
    bool m_hasCalendar { true }, m_hasTime { false }, m_hasValue { false };
    int m_calendarW { 280 }, m_timeColW { 56 }, m_timeX { 0 }, m_width { 280 };
    long m_cursor { 0 };
    long m_selected { noCell };
    int m_viewYear { 1970 }, m_viewMonth { 1 };
    int m_hour { 0 }, m_minute { 0 };
    Zone m_zone { Zone::Grid };
    int m_buttonCursor { 0 };
    Scroller m_hourScroll, m_minuteScroll;
    int m_scrolling { -1 };
    int m_mouseX { -1 }, m_mouseY { -1 };
    Press m_press;
    std::vector<Button> m_buttons;
};

} // namespace

std::unique_ptr<Popup> makeDateTimePopup(const PickerRequest& request, const Env& env)
{
    return std::make_unique<DateTimePopup>(request, env);
}

} // namespace MargenView
