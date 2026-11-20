// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// Shared popup helpers, the scrollbar, and the list popups: the <select> popup and the context menu.

#include "popups.h"
#include <cctype>
#include <sstream>

using namespace Margen;

namespace MargenView {

namespace {
uint32_t (*gClock)() = nullptr;
}

void setPopupClock(uint32_t (*clock)()) { gClock = clock; }
uint32_t popupNow() { return gClock ? gClock() : 0; }

std::string htmlEscape(const std::string& text)
{
    std::string out;
    for (char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default: out += c;
        }
    }
    return out;
}

std::string px(int value) { return std::to_string(value) + "px"; }

const std::string& baseCss()
{
    static const std::string css =
        "*{box-sizing:border-box}"
        "html,body{margin:0;padding:0;background:#fff}"
        "body{font:14px sans-serif;color:#1f2328;overflow:hidden;cursor:default}"
        ".frame{position:relative;overflow:hidden;background:#fff;border:1px solid #b8bec6}"
        ".frame0{position:relative;overflow:hidden;background:#fff}"
        ".bd{position:absolute;left:0;top:0;right:0;bottom:0;border:1px solid #b8bec6}"
        ".abs{position:absolute}"
        ".btn{position:absolute;height:28px;line-height:26px;text-align:center;border:1px solid #c4c9d0;border-radius:4px;background:#f6f7f9;color:#1f2328;white-space:nowrap}"
        ".btn.hov{background:#e8ecf1}"
        ".btn.pri{background:#2d6cdf;border-color:#2d6cdf;color:#fff}"
        ".btn.pri.hov{background:#2459b8}"
        ".btn.dis{color:#a0a6ad;background:#f6f7f9}"
        ".f{outline:2px solid #2d6cdf;outline-offset:1px}"
        ".muted{color:#6a737d}";
    return css;
}

Rect placeNear(const Rect& anchor, int width, int height, int viewWidth, int viewHeight)
{
    Rect r;
    r.w = width;
    r.h = height;
    int below = viewHeight - (anchor.y + anchor.h);
    int above = anchor.y;
    r.y = (height <= below || below >= above) ? anchor.y + anchor.h : anchor.y - height;
    r.x = anchor.x;
    r.x = std::max(0, std::min(r.x, viewWidth - width));
    r.y = std::max(0, std::min(r.y, viewHeight - height));
    return r;
}

// ---- Scroller -------------------------------------------------------------------------------------

void Scroller::setSizes(int viewport, int content)
{
    m_viewport = viewport;
    m_content = content;
    setTop(m_top);
}

void Scroller::setTop(int top) { m_top = std::max(0, std::min(top, maxTop())); }

void Scroller::ensureVisible(int y0, int y1)
{
    if (y0 < m_top)
        setTop(y0);
    else if (y1 > m_top + m_viewport)
        setTop(y1 - m_viewport);
}

void Scroller::centerOn(int y0, int y1) { setTop((y0 + y1) / 2 - m_viewport / 2); }

int Scroller::thumbHeight() const
{
    if (!scrollable())
        return 0;
    return std::max(24, std::min(m_viewport, static_cast<int>(static_cast<long long>(m_viewport) * m_viewport / m_content)));
}

int Scroller::thumbTop() const
{
    int range = m_viewport - thumbHeight();
    return maxTop() ? static_cast<int>(static_cast<long long>(m_top) * range / maxTop()) : 0;
}

bool Scroller::mouse(MouseAction action, int x, int y, int listWidth)
{
    if (!scrollable())
        return false;
    int range = std::max(1, m_viewport - thumbHeight());
    if (action == MouseAction::Down && overBar(x, listWidth) && y >= 0 && y < m_viewport) {
        int tt = thumbTop();
        if (y >= tt && y < tt + thumbHeight()) {
            m_dragging = true;
            m_grab = y - tt;
        } else
            setTop(m_top + (y < tt ? -m_viewport : m_viewport) + (y < tt ? 20 : -20));
        return true;
    }
    if (action == MouseAction::Move && m_dragging) {
        setTop(static_cast<int>(static_cast<long long>(y - m_grab) * maxTop() / range));
        return true;
    }
    if (action == MouseAction::Up && m_dragging) {
        m_dragging = false;
        return true;
    }
    return false;
}

std::string Scroller::html(int listWidth) const
{
    if (!scrollable())
        return std::string();
    (void)listWidth;
    std::ostringstream out;
    out << "<div class=abs style=\"right:0;top:0;width:" << barWidth << "px;height:" << m_viewport << "px;background:#f1f3f5\"></div>"
        << "<div class=abs style=\"right:2px;top:" << thumbTop() << "px;width:6px;height:" << thumbHeight() << "px;border-radius:3px;background:" << (m_dragging ? "#7d858e" : "#a9b0b8") << "\"></div>";
    return out.str();
}

// ---- List popups ----------------------------------------------------------------------------------

namespace {

struct Row {
    enum class Kind { Item, Group, Separator };
    Kind kind { Kind::Item };
    std::string label, shortcut, action;
    bool enabled { true };
    bool indented { false };
    int y { 0 }, h { 0 };
    int source { -1 };     // option index in the request (select) or position (menu)
    bool selectable() const { return kind == Kind::Item && enabled; }
};

std::string lowered(const std::string& text)
{
    std::string out = text;
    for (char& c : out)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

class ListPopup final : public Popup {
public:
    struct Config {
        int rowHeight { 24 };
        int maxHeight { 320 };
        bool menu { false };
        bool typeAhead { true };
        int minWidth { 0 };
    };

    ListPopup(std::vector<Row> rows, int checked, const Config& config, const Env& env)
        : m_rows(std::move(rows))
        , m_config(config)
        , m_checked(checked)
    {
        // Row geometry.
        int y = pad;
        for (Row& row : m_rows) {
            row.y = y;
            row.h = row.kind == Row::Kind::Separator ? 9 : m_config.rowHeight;
            y += row.h;
        }
        int content = y + pad;

        // Width from the engine's own text measurement.
        std::vector<std::string> texts;
        for (const Row& row : m_rows) {
            texts.push_back(row.label);
            if (!row.shortcut.empty())
                texts.push_back(row.shortcut);
        }
        std::vector<double> widths;
        if (env.measure && !texts.empty())
            widths = env.measure(texts, "font:600 14px sans-serif");
        double widest = 0;
        size_t at = 0;
        for (const Row& row : m_rows) {
            double w = 0;
            auto textWidth = [&](const std::string& t) { return at < widths.size() ? widths[at] : static_cast<double>(t.size()) * 8.5; };
            w = textWidth(row.label);
            ++at;
            if (!row.shortcut.empty()) {
                w += 28 + textWidth(row.shortcut);
                ++at;
            }
            if (row.indented)
                w += 14;
            widest = std::max(widest, w);
        }
        int width = static_cast<int>(widest) + 2 * padX + 4;
        width = std::max(width, m_config.minWidth);

        // Height and placement.
        int wanted = std::min(content + 2, m_config.maxHeight);
        const Rect& a = env.anchor;
        int margin = 4;
        int below = env.viewHeight - (a.y + a.h) - margin;
        int above = a.y - margin;
        int height;
        bool placeAbove = false;
        if (m_config.menu) {
            height = std::min(wanted, env.viewHeight - 2 * margin);
        } else if (wanted <= below)
            height = wanted;
        else if (wanted <= above) {
            height = wanted;
            placeAbove = true;
        } else {
            placeAbove = above > below;
            height = std::max(std::min(wanted, placeAbove ? above : below), std::min(wanted, 3 * m_config.rowHeight + 2 * pad + 2));
        }
        if (content + 2 > height)
            width += Scroller::barWidth;
        width = std::min(width, std::max(env.viewWidth - 2 * margin, 60));
        rect.w = width;
        rect.h = height;
        if (m_config.menu) {
            rect.x = a.x + width > env.viewWidth ? a.x - width : a.x;
            rect.y = a.y + height > env.viewHeight ? a.y - height : a.y;
        } else {
            rect.x = a.x;
            rect.y = placeAbove ? a.y - height : a.y + a.h;
        }
        rect.x = std::max(0, std::min(rect.x, env.viewWidth - width));
        rect.y = std::max(0, std::min(rect.y, env.viewHeight - height));

        m_scroller.setSizes(height - 2, content);
        if (!m_config.menu) {
            for (size_t i = 0; i < m_rows.size(); ++i) {
                if (m_rows[i].source == m_checked && m_rows[i].selectable()) {
                    m_highlight = static_cast<int>(i);
                    break;
                }
            }
            if (m_highlight < 0)
                m_highlight = step(-1, 1);
            if (m_highlight >= 0)
                m_scroller.centerOn(m_rows[m_highlight].y, m_rows[m_highlight].y + m_rows[m_highlight].h);
        }
    }

    std::string html() const override
    {
        int innerW = rect.w - 2;
        int rowsW = innerW - (m_scroller.scrollable() ? Scroller::barWidth : 0);
        std::ostringstream out;
        out << "<!DOCTYPE html><html><head><meta charset=utf-8><style>" << baseCss()
            << ".r{position:absolute;left:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;padding:0 " << padX << "px}"
            << ".hl{background:#2d6cdf;color:#fff}"
            << ".ck{background:#e6edfb;font-weight:600}.hl.ck{background:#2d6cdf}"
            << ".dis{color:#9aa0a6}.grp{font-weight:700;color:#4a5159}.ind{padding-left:" << padX + 14 << "px}"
            << ".sp{position:absolute;left:8px;right:8px;height:1px;background:#dcdfe3}"
            << ".sc{position:absolute;right:" << padX << "px;top:0;color:#6a737d}.hl .sc{color:#e6edfb}.dis .sc{color:#b4b9bf}"
            << "</style></head><body><div class=frame style=\"width:" << rect.w << "px;height:" << rect.h << "px\">"
            << "<div class=abs style=\"left:0;top:0;width:" << rowsW << "px;height:" << m_scroller.viewport() << "px;overflow:hidden\">";
        int top = m_scroller.top();
        for (size_t i = 0; i < m_rows.size(); ++i) {
            const Row& row = m_rows[i];
            if (row.y + row.h <= top || row.y >= top + m_scroller.viewport())
                continue;
            int y = row.y - top;
            if (row.kind == Row::Kind::Separator) {
                out << "<div class=sp style=\"top:" << y + 4 << "px\"></div>";
                continue;
            }
            out << "<div class=\"r";
            if (row.kind == Row::Kind::Group)
                out << " grp";
            if (row.indented)
                out << " ind";
            if (!row.enabled && row.kind == Row::Kind::Item)
                out << " dis";
            if (static_cast<int>(i) == m_highlight)
                out << " hl";
            if (!m_config.menu && row.source == m_checked && row.kind == Row::Kind::Item)
                out << " ck";
            out << "\" style=\"top:" << y << "px;width:" << rowsW << "px;height:" << row.h << "px;line-height:" << row.h << "px\">" << htmlEscape(row.label);
            if (!row.shortcut.empty())
                out << "<span class=sc style=\"line-height:" << row.h << "px\">" << htmlEscape(row.shortcut) << "</span>";
            out << "</div>";
        }
        out << "</div>" << m_scroller.html(innerW) << "</div></body></html>";
        return out.str();
    }

    void mouse(MouseAction action, int x, int y, unsigned, int) override
    {
        int lx = x - 1, ly = y - 1;
        int innerW = rect.w - 2;
        if (m_scroller.mouse(action, lx, ly, innerW)) {
            invalidate();
            return;
        }
        int row = -1;
        if (lx >= 0 && lx < innerW - (m_scroller.scrollable() ? Scroller::barWidth : 0))
            row = rowAt(ly + m_scroller.top());
        bool selectable = row >= 0 && m_rows[row].selectable();
        if (action == MouseAction::Move) {
            m_moved = true;
            if (selectable && row != m_highlight) {
                m_highlight = row;
                invalidate();
            }
        } else if (action == MouseAction::Down) {
            if (selectable) {
                m_highlight = row;
                m_pressed = true;
                invalidate();
            }
        } else if (action == MouseAction::Up) {
            if ((m_pressed || m_moved) && selectable && row == m_highlight)
                commit();
            m_pressed = false;
        }
    }

    void wheel(int, int, double dy) override
    {
        m_scroller.scrollBy(dy);
        invalidate();
    }

    bool capturing() const override { return m_scroller.dragging(); }

    void key(const std::string& key, unsigned modifiers) override
    {
        (void)modifiers;
        int page = std::max(1, m_scroller.viewport() / m_config.rowHeight - 1);
        if (key == "Escape")
            requestCancel();
        else if (key == "ArrowDown")
            moveTo(step(m_highlight, 1, m_config.menu));
        else if (key == "ArrowUp")
            moveTo(step(m_highlight < 0 ? static_cast<int>(m_rows.size()) : m_highlight, -1, m_config.menu));
        else if (key == "Home")
            moveTo(step(-1, 1));
        else if (key == "End")
            moveTo(step(static_cast<int>(m_rows.size()), -1));
        else if (key == "PageDown") {
            int at = m_highlight;
            int target = at;
            for (int i = 0; i < page; ++i) {
                int next = step(target, 1);
                if (next < 0)
                    break;
                target = next;
            }
            moveTo(target);
        } else if (key == "PageUp") {
            int target = m_highlight;
            for (int i = 0; i < page; ++i) {
                int next = step(target, -1);
                if (next < 0)
                    break;
                target = next;
            }
            moveTo(target);
        } else if (key == "Enter" || key == "Tab")
            commit();
    }

    void text(const std::string& text) override
    {
        if (text == " ") {
            if (!m_typed.empty() && popupNow() - m_typedAt <= 1000 && m_config.typeAhead)
                typeAhead(" ");
            else
                commit();
            return;
        }
        if (m_config.typeAhead)
            typeAhead(text);
    }

private:
    static constexpr int pad = 4;
    static constexpr int padX = 12;

    int rowAt(int y) const
    {
        for (size_t i = 0; i < m_rows.size(); ++i) {
            if (y >= m_rows[i].y && y < m_rows[i].y + m_rows[i].h)
                return static_cast<int>(i);
        }
        return -1;
    }

    // The next selectable row after `from` in direction `dir`; -1 when there is none (or wraps).
    int step(int from, int dir, bool wrap = false) const
    {
        int n = static_cast<int>(m_rows.size());
        for (int i = from + dir; i >= 0 && i < n; i += dir) {
            if (m_rows[i].selectable())
                return i;
        }
        if (wrap && n) {
            for (int i = dir > 0 ? 0 : n - 1; i >= 0 && i < n; i += dir) {
                if (m_rows[i].selectable())
                    return i;
            }
        }
        return -1;
    }

    void moveTo(int row)
    {
        if (row < 0 || row == m_highlight)
            return;
        m_highlight = row;
        m_scroller.ensureVisible(m_rows[row].y - (row == firstRow() ? pad : 0), m_rows[row].y + m_rows[row].h + (row == lastRow() ? pad : 0));
        invalidate();
    }

    int firstRow() const { return step(-1, 1); }
    int lastRow() const { return step(static_cast<int>(m_rows.size()), -1); }

    void commit()
    {
        if (m_highlight < 0 || !m_rows[m_highlight].selectable())
            return;
        choose(m_config.menu ? m_rows[m_highlight].action : std::string(), m_rows[m_highlight].source);
    }

    void typeAhead(const std::string& text)
    {
        uint32_t now = popupNow();
        if (now - m_typedAt > 1000)
            m_typed.clear();
        m_typedAt = now;
        m_typed += lowered(text);
        bool repeated = m_typed.size() > 1 && m_typed.find_first_not_of(m_typed[0]) == std::string::npos;
        std::string needle = repeated ? m_typed.substr(0, 1) : m_typed;
        int n = static_cast<int>(m_rows.size());
        // One character (or the same one repeated) starts after the highlight; a longer prefix may keep it.
        int start = m_highlight + ((m_typed.size() == 1 || repeated) ? 1 : 0);
        for (int k = 0; k < n; ++k) {
            int i = ((start + k) % n + n) % n;
            if (!m_rows[i].selectable())
                continue;
            std::string label = lowered(m_rows[i].label);
            size_t first = label.find_first_not_of(' ');
            if (first != std::string::npos && label.compare(first, needle.size(), needle) == 0) {
                moveTo(i);
                return;
            }
        }
    }

    std::vector<Row> m_rows;
    Config m_config;
    int m_checked { -1 };
    int m_highlight { -1 };
    Scroller m_scroller;
    bool m_pressed { false }, m_moved { false };
    std::string m_typed;
    uint32_t m_typedAt { 0 };
};

} // namespace

std::unique_ptr<Popup> makeSelectPopup(const PickerRequest& request, const Env& env)
{
    std::vector<Row> rows;
    bool inGroup = false;
    for (int i = 0; i < request.optionCount; ++i) {
        int flags = request.optionFlags ? request.optionFlags[i] : 0;
        Row row;
        row.label = request.optionLabels[i] ? request.optionLabels[i] : "";
        row.source = i;
        if (flags & OptionSeparator) {
            row.kind = Row::Kind::Separator;
            inGroup = false;
        } else if (flags & OptionGroupLabel) {
            row.kind = Row::Kind::Group;
            inGroup = true;
        } else {
            row.enabled = !(flags & OptionDisabled);
            row.indented = inGroup;
        }
        rows.push_back(std::move(row));
    }
    ListPopup::Config config;
    config.minWidth = static_cast<int>(request.width);
    return std::make_unique<ListPopup>(std::move(rows), request.selectedIndex, config, env);
}

std::unique_ptr<Popup> makeContextMenu(std::vector<MenuItem> items, const Env& env)
{
    std::vector<Row> rows;
    int position = 0;
    for (MenuItem& item : items) {
        Row row;
        row.label = item.label;
        row.shortcut = item.shortcut;
        row.action = item.action;
        row.enabled = item.enabled;
        row.source = position++;
        if (item.separator)
            row.kind = Row::Kind::Separator;
        rows.push_back(std::move(row));
    }
    ListPopup::Config config;
    config.rowHeight = 28;
    config.menu = true;
    config.typeAhead = false;
    config.minWidth = 180;
    return std::make_unique<ListPopup>(std::move(rows), -1, config, env);
}

} // namespace MargenView
