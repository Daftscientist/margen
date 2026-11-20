// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// The colour picker popup: a saturation/value square, a hue slider (and an alpha slider when the input uses
// alpha), a hex field that can be typed in, recent and preset swatches, OK and Cancel. Everything has a fixed
// geometry, so the popup hit-tests its own pixels; the engine only renders the HTML.

#include "popups.h"
#include <cctype>
#include <cmath>
#include <cstdio>
#include <sstream>

using namespace Margen;

namespace MargenView {

namespace {

std::vector<std::string>& recentColors()
{
    static std::vector<std::string> recent;
    return recent;
}

const char* const presets[] = { "#000000", "#444444", "#888888", "#cccccc", "#ffffff", "#e03131", "#f08c00", "#fcc419", "#2f9e44", "#1c7ed6",
    "#7048e8", "#d6336c", "#ff8787", "#ffc078", "#ffe066", "#8ce99a", "#74c0fc", "#b197fc", "#faa2c1", "#a5d8ff" };

double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

void hsvToRgb(double h, double s, double v, int& r, int& g, int& b)
{
    h = std::fmod(h, 360.0);
    if (h < 0)
        h += 360;
    double c = v * s, hp = h / 60.0, x = c * (1 - std::fabs(std::fmod(hp, 2.0) - 1)), m = v - c;
    double rr = 0, gg = 0, bb = 0;
    if (hp < 1) { rr = c; gg = x; }
    else if (hp < 2) { rr = x; gg = c; }
    else if (hp < 3) { gg = c; bb = x; }
    else if (hp < 4) { gg = x; bb = c; }
    else if (hp < 5) { rr = x; bb = c; }
    else { rr = c; bb = x; }
    r = static_cast<int>(std::lround((rr + m) * 255));
    g = static_cast<int>(std::lround((gg + m) * 255));
    b = static_cast<int>(std::lround((bb + m) * 255));
}

void rgbToHsv(int r, int g, int b, double& h, double& s, double& v)
{
    double rr = r / 255.0, gg = g / 255.0, bb = b / 255.0;
    double mx = std::max({ rr, gg, bb }), mn = std::min({ rr, gg, bb }), d = mx - mn;
    v = mx;
    s = mx <= 0 ? 0 : d / mx;
    if (d <= 0)
        return; // grey: keep the previous hue
    if (mx == rr)
        h = 60 * std::fmod((gg - bb) / d, 6.0);
    else if (mx == gg)
        h = 60 * ((bb - rr) / d + 2);
    else
        h = 60 * ((rr - gg) / d + 4);
    if (h < 0)
        h += 360;
}

bool parseHex(const std::string& text, bool allowAlpha, int& r, int& g, int& b, int& a, bool& hasAlpha)
{
    std::string digits = text;
    if (!digits.empty() && digits[0] == '#')
        digits.erase(0, 1);
    for (char c : digits) {
        if (!std::isxdigit(static_cast<unsigned char>(c)))
            return false;
    }
    hasAlpha = false;
    unsigned v[8] = { 0 };
    auto digit = [](char c) { return static_cast<unsigned>(std::isdigit(static_cast<unsigned char>(c)) ? c - '0' : std::tolower(c) - 'a' + 10); };
    if (digits.size() == 6 || (allowAlpha && digits.size() == 8)) {
        for (size_t i = 0; i < digits.size(); ++i)
            v[i] = digit(digits[i]);
        r = static_cast<int>(v[0] * 16 + v[1]);
        g = static_cast<int>(v[2] * 16 + v[3]);
        b = static_cast<int>(v[4] * 16 + v[5]);
        if (digits.size() == 8) {
            a = static_cast<int>(v[6] * 16 + v[7]);
            hasAlpha = true;
        }
        return true;
    }
    if (digits.size() == 3) {
        r = static_cast<int>(digit(digits[0]) * 17);
        g = static_cast<int>(digit(digits[1]) * 17);
        b = static_cast<int>(digit(digits[2]) * 17);
        return true;
    }
    return false;
}

std::string hexOf(int r, int g, int b)
{
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "#%02x%02x%02x", r, g, b);
    return buffer;
}

class ColorPopup final : public Popup {
public:
    ColorPopup(const PickerRequest& request, const Env& env)
        : m_alphaOn(request.supportsAlpha)
    {
        int r = 0, g = 0, b = 0, a = 255;
        bool hasAlpha = false;
        if (parseHex(request.color ? request.color : "", m_alphaOn, r, g, b, a, hasAlpha)) {
            m_r = r;
            m_g = g;
            m_b = b;
            m_a = a;
        }
        rgbToHsv(m_r, m_g, m_b, m_h, m_s, m_v);
        m_hex = currentHex();

        // Vertical layout.
        m_hexY = 216;
        int y = 256;
        const auto& recent = recentColors();
        m_recentCount = static_cast<int>(std::min<size_t>(recent.size(), 10));
        if (m_recentCount) {
            m_recentCaptionY = y;
            m_recentY = y + 16;
            y += 16 + 20 + 8;
        }
        m_presetCaptionY = y;
        m_presetY = y + 16;
        y += 16 + 44 + 8;
        m_buttonY = y + 4;
        int height = m_buttonY + 28 + 12;
        for (int i = 0; i < m_recentCount; ++i)
            m_swatches.push_back(recent[i]);
        for (const char* preset : presets)
            m_swatches.push_back(preset);

        rect = placeNear(env.anchor, width, height, env.viewWidth, env.viewHeight);
        m_zone = Zone::Square;
    }

    std::string html() const override
    {
        int hr, hg, hb;
        hsvToRgb(m_h, 1, 1, hr, hg, hb);
        std::string hueColor = hexOf(hr, hg, hb);
        std::string current = hexOf(m_r, m_g, m_b);
        std::ostringstream out;
        out << "<!DOCTYPE html><html><head><meta charset=utf-8><style>" << baseCss()
            << ".sv{left:12px;top:12px;width:236px;height:150px;border-radius:3px;background:linear-gradient(to top,#000,rgba(0,0,0,0)),linear-gradient(to right,#fff," << hueColor << ")}"
            << ".knob{width:14px;height:14px;border-radius:7px;border:2px solid #fff;box-shadow:0 0 0 1px rgba(0,0,0,.5)}"
            << ".track{height:12px;border-radius:6px}"
            << ".chk{background-color:#fff;background-image:linear-gradient(45deg,#ccc 25%,transparent 25%,transparent 75%,#ccc 75%),linear-gradient(45deg,#ccc 25%,transparent 25%,transparent 75%,#ccc 75%);background-size:8px 8px;background-position:0 0,4px 4px}"
            << ".cap{font-size:11px;color:#6a737d;height:14px;line-height:14px;left:12px}"
            << ".sw{width:20px;height:20px;border-radius:3px;border:1px solid rgba(0,0,0,.35)}"
            << ".hex{left:44px;width:120px;height:28px;line-height:26px;border:1px solid #c4c9d0;border-radius:4px;padding:0 8px;font-family:monospace;font-size:14px;background:#fff}"
            << ".sel{background:#cfe0ff}.caret{display:inline-block;width:1px;height:16px;background:#1f2328;vertical-align:middle}"
            << "</style></head><body><div class=frame0 style=\"width:" << rect.w << "px;height:" << rect.h << "px\">";

        // Saturation/value square.
        out << "<div class=\"abs sv" << focus(Zone::Square) << "\"></div>"
            << "<div class=\"abs knob\" style=\"left:" << 12 + static_cast<int>(std::lround(m_s * svW)) - 7 << "px;top:" << 12 + static_cast<int>(std::lround((1 - m_v) * svH)) - 7 << "px;background:" << current << "\"></div>";
        // Preview.
        out << "<div class=\"abs chk\" style=\"left:12px;top:172px;width:32px;height:32px;border-radius:16px\"></div>"
            << "<div class=abs style=\"left:12px;top:172px;width:32px;height:32px;border-radius:16px;border:1px solid rgba(0,0,0,.3);background:rgba(" << m_r << "," << m_g << "," << m_b << "," << m_a / 255.0 << ")\"></div>";
        // Hue slider.
        out << "<div class=\"abs track" << focus(Zone::Hue) << "\" style=\"left:" << sliderX << "px;top:" << hueY() << "px;width:" << sliderW << "px;background:linear-gradient(to right,#f00,#ff0,#0f0,#0ff,#00f,#f0f,#f00)\"></div>"
            << "<div class=\"abs knob\" style=\"left:" << sliderX + static_cast<int>(std::lround(m_h / 360.0 * sliderW)) - 8 << "px;top:" << hueY() - 2 << "px;width:16px;height:16px;border-radius:8px;background:" << hueColor << "\"></div>";
        if (m_alphaOn) {
            out << "<div class=\"abs track chk\" style=\"left:" << sliderX << "px;top:" << alphaY << "px;width:" << sliderW << "px\"></div>"
                << "<div class=\"abs track" << focus(Zone::Alpha) << "\" style=\"left:" << sliderX << "px;top:" << alphaY << "px;width:" << sliderW << "px;background:linear-gradient(to right,rgba(" << m_r << "," << m_g << "," << m_b << ",0)," << current << ")\"></div>"
                << "<div class=\"abs knob\" style=\"left:" << sliderX + static_cast<int>(std::lround(m_a / 255.0 * sliderW)) - 8 << "px;top:" << alphaY - 2 << "px;width:16px;height:16px;border-radius:8px;background:rgba(" << m_r << "," << m_g << "," << m_b << "," << m_a / 255.0 << ")\"></div>";
        }
        // Hex field.
        out << "<div class=\"abs\" style=\"left:12px;top:" << m_hexY << "px;width:32px;line-height:28px\">Hex</div>"
            << "<div class=\"abs hex" << focus(Zone::Hex) << "\" style=\"top:" << m_hexY << "px\">";
        if (m_zone == Zone::Hex && m_hexFresh)
            out << "<span class=sel>" << htmlEscape(m_hex) << "</span>";
        else {
            out << htmlEscape(m_hex);
            if (m_zone == Zone::Hex)
                out << "<span class=caret></span>";
        }
        out << "</div>";
        // Swatches.
        if (m_recentCount)
            out << "<div class=\"abs cap\" style=\"top:" << m_recentCaptionY << "px\">Recent</div>";
        out << "<div class=\"abs cap\" style=\"top:" << m_presetCaptionY << "px\">Presets</div>";
        for (size_t i = 0; i < m_swatches.size(); ++i) {
            int sx, sy;
            swatchPosition(static_cast<int>(i), sx, sy);
            bool cursor = m_zone == Zone::Swatches && static_cast<int>(i) == m_swatchCursor;
            out << "<div class=\"abs sw" << (cursor ? " f" : "") << "\" style=\"left:" << sx << "px;top:" << sy << "px;background:" << m_swatches[i] << "\"></div>";
        }
        // Buttons.
        out << button(Zone::Cancel, "Cancel", cancelX, false) << button(Zone::Ok, "OK", okX, true);
        out << "<div class=bd></div></div></body></html>";
        return out.str();
    }

    void mouse(MouseAction action, int x, int y, unsigned, int) override
    {
        m_mouseX = x;
        m_mouseY = y;
        if (action == MouseAction::Down) {
            m_pressedButton = Zone::Square; // none
            m_hexFresh = false;
            if (inRect(x, y, 12, 12, svW, svH)) {
                setZone(Zone::Square);
                m_drag = Drag::Square;
                dragTo(x, y);
            } else if (inRect(x, y, sliderX, hueY() - 4, sliderW, 20)) {
                setZone(Zone::Hue);
                m_drag = Drag::Hue;
                dragTo(x, y);
            } else if (m_alphaOn && inRect(x, y, sliderX, alphaY - 4, sliderW, 20)) {
                setZone(Zone::Alpha);
                m_drag = Drag::Alpha;
                dragTo(x, y);
            } else if (inRect(x, y, 44, m_hexY, 120, 28)) {
                setZone(Zone::Hex);
                m_hexFresh = true;
            } else if (int swatch = swatchAt(x, y); swatch >= 0) {
                m_swatchCursor = swatch;
                setZone(Zone::Swatches);
                applySwatch(swatch);
            } else if (inRect(x, y, cancelX, m_buttonY, buttonW, 28)) {
                m_pressedButton = Zone::Cancel;
                setZone(Zone::Cancel);
            } else if (inRect(x, y, okX, m_buttonY, buttonW, 28)) {
                m_pressedButton = Zone::Ok;
                setZone(Zone::Ok);
            }
            invalidate();
        } else if (action == MouseAction::Move) {
            if (m_drag != Drag::None)
                dragTo(x, y);
            invalidate(); // hover state of the buttons
        } else if (action == MouseAction::Up) {
            if (m_drag != Drag::None)
                m_drag = Drag::None;
            else if (m_pressedButton == Zone::Ok && inRect(x, y, okX, m_buttonY, buttonW, 28))
                commit();
            else if (m_pressedButton == Zone::Cancel && inRect(x, y, cancelX, m_buttonY, buttonW, 28))
                requestCancel();
            m_pressedButton = Zone::Square;
            invalidate();
        }
    }

    bool capturing() const override { return m_drag != Drag::None; }

    PopupCursor cursorAt(int x, int y) const override
    {
        if (inRect(x, y, 44, m_hexY, 120, 28))
            return PopupCursor::IBeam;
        if (inRect(x, y, 12, 12, svW, svH) || inRect(x, y, sliderX, hueY() - 4, sliderW, 20) || (m_alphaOn && inRect(x, y, sliderX, alphaY - 4, sliderW, 20)) || swatchAt(x, y) >= 0
            || inRect(x, y, cancelX, m_buttonY, buttonW, 28) || inRect(x, y, okX, m_buttonY, buttonW, 28))
            return PopupCursor::Hand;
        return PopupCursor::Arrow;
    }

    void key(const std::string& key, unsigned modifiers) override
    {
        bool shift = modifiers & ModShift;
        if (key == "Escape") {
            requestCancel();
            return;
        }
        if (key == "Tab") {
            cycle(shift ? -1 : 1);
            return;
        }
        if (key == "Enter") {
            if (m_zone == Zone::Cancel)
                requestCancel();
            else {
                if (m_zone == Zone::Hex && !applyHex())
                    return;
                if (m_zone == Zone::Swatches)
                    applySwatch(m_swatchCursor);
                commit();
            }
            return;
        }
        double step = shift ? 0.1 : 0.01;
        int dx = key == "ArrowRight" ? 1 : key == "ArrowLeft" ? -1 : 0;
        int dy = key == "ArrowDown" ? 1 : key == "ArrowUp" ? -1 : 0;
        switch (m_zone) {
        case Zone::Square:
            if (dx || dy) {
                m_s = clamp01(m_s + dx * step);
                m_v = clamp01(m_v - dy * step);
                fromHsv();
            }
            break;
        case Zone::Hue:
            if (dx || dy) {
                m_h = std::fmod(std::max(0.0, std::min(360.0, m_h + (dx + dy) * (shift ? 10 : 1))), 360.0001);
                fromHsv();
            } else if (key == "Home" || key == "End") {
                m_h = key == "Home" ? 0 : 359;
                fromHsv();
            }
            break;
        case Zone::Alpha:
            if (dx || dy) {
                m_a = std::max(0, std::min(255, m_a + (dx + dy) * (shift ? 26 : 3)));
                m_hex = currentHex();
                invalidate();
            }
            break;
        case Zone::Hex:
            if (key == "Backspace") {
                if (m_hexFresh)
                    m_hex.clear();
                else if (!m_hex.empty())
                    m_hex.pop_back();
                m_hexFresh = false;
                tryLiveHex();
                invalidate();
            }
            break;
        case Zone::Swatches: {
            int total = static_cast<int>(m_swatches.size());
            int target = m_swatchCursor;
            if (dx)
                target += dx;
            else if (key == "ArrowDown")
                target = m_swatchCursor < m_recentCount ? m_recentCount + std::min(m_swatchCursor, 9) : m_swatchCursor + 10;
            else if (key == "ArrowUp")
                target = m_swatchCursor >= m_recentCount + 10 ? m_swatchCursor - 10 : (m_swatchCursor >= m_recentCount && m_recentCount ? std::min(m_swatchCursor - m_recentCount, m_recentCount - 1) : m_swatchCursor);
            if (target >= 0 && target < total && target != m_swatchCursor) {
                m_swatchCursor = target;
                invalidate();
            }
            break;
        }
        case Zone::Ok:
        case Zone::Cancel:
            break;
        }
    }

    void text(const std::string& text) override
    {
        if (m_zone == Zone::Hex) {
            for (char c : text) {
                if (!(std::isxdigit(static_cast<unsigned char>(c)) || c == '#'))
                    continue;
                if (m_hexFresh) {
                    m_hex = c == '#' ? "" : "#";
                    m_hexFresh = false;
                }
                if (m_hex.size() < static_cast<size_t>(m_alphaOn ? 9 : 7))
                    m_hex += c;
            }
            tryLiveHex();
            invalidate();
        } else if (text == " ") {
            if (m_zone == Zone::Ok)
                commit();
            else if (m_zone == Zone::Cancel)
                requestCancel();
            else if (m_zone == Zone::Swatches)
                applySwatch(m_swatchCursor);
        }
    }

private:
    enum class Zone { Square, Hue, Alpha, Hex, Swatches, Ok, Cancel };
    enum class Drag { None, Square, Hue, Alpha };

    static constexpr int width = 260;
    static constexpr int svW = 236, svH = 150;
    static constexpr int sliderX = 56, sliderW = 192;
    static constexpr int alphaY = 196;
    static constexpr int buttonW = 72;
    static constexpr int okX = width - 12 - buttonW;
    static constexpr int cancelX = okX - 8 - buttonW;

    int hueY() const { return m_alphaOn ? 176 : 182; }
    static bool inRect(int x, int y, int rx, int ry, int rw, int rh) { return x >= rx && x < rx + rw && y >= ry && y < ry + rh; }
    const char* focus(Zone zone) const { return m_zone == zone ? " f" : ""; }

    std::string currentHex() const
    {
        std::string hex = hexOf(m_r, m_g, m_b);
        if (m_alphaOn && m_a != 255) {
            char buffer[8];
            std::snprintf(buffer, sizeof buffer, "%02x", m_a);
            hex += buffer;
        }
        return hex;
    }

    std::string button(Zone zone, const char* label, int x, bool primary) const
    {
        bool hover = inRect(m_mouseX, m_mouseY, x, m_buttonY, buttonW, 28);
        std::ostringstream out;
        out << "<div class=\"btn" << (primary ? " pri" : "") << (hover ? " hov" : "") << focus(zone) << "\" style=\"left:" << x << "px;top:" << m_buttonY << "px;width:" << buttonW << "px\">" << label << "</div>";
        return out.str();
    }

    void swatchPosition(int i, int& x, int& y) const
    {
        if (i < m_recentCount) {
            x = 12 + i * 24;
            y = m_recentY;
        } else {
            int k = i - m_recentCount;
            x = 12 + (k % 10) * 24;
            y = m_presetY + (k / 10) * 24;
        }
    }

    int swatchAt(int px, int py) const
    {
        for (size_t i = 0; i < m_swatches.size(); ++i) {
            int x, y;
            swatchPosition(static_cast<int>(i), x, y);
            if (inRect(px, py, x, y, 20, 20))
                return static_cast<int>(i);
        }
        return -1;
    }

    void setZone(Zone zone)
    {
        if (zone == m_zone)
            return;
        if (m_zone == Zone::Hex)
            m_hex = currentHex(); // leaving the field drops what was typed but not applied
        m_zone = zone;
        m_hexFresh = zone == Zone::Hex;
        invalidate();
    }

    void cycle(int dir)
    {
        std::vector<Zone> zones { Zone::Square, Zone::Hue };
        if (m_alphaOn)
            zones.push_back(Zone::Alpha);
        zones.insert(zones.end(), { Zone::Hex, Zone::Swatches, Zone::Ok, Zone::Cancel });
        size_t at = 0;
        for (size_t i = 0; i < zones.size(); ++i) {
            if (zones[i] == m_zone)
                at = i;
        }
        at = (at + zones.size() + dir) % zones.size();
        setZone(zones[at]);
    }

    void dragTo(int x, int y)
    {
        if (m_drag == Drag::Square) {
            m_s = clamp01((x - 12) / static_cast<double>(svW - 1));
            m_v = 1 - clamp01((y - 12) / static_cast<double>(svH - 1));
            fromHsv();
        } else if (m_drag == Drag::Hue) {
            m_h = clamp01((x - sliderX) / static_cast<double>(sliderW - 1)) * 359.99;
            fromHsv();
        } else if (m_drag == Drag::Alpha) {
            m_a = static_cast<int>(std::lround(clamp01((x - sliderX) / static_cast<double>(sliderW - 1)) * 255));
            m_hex = currentHex();
            invalidate();
        }
    }

    void fromHsv()
    {
        hsvToRgb(m_h, m_s, m_v, m_r, m_g, m_b);
        m_hex = currentHex();
        invalidate();
    }

    void setRgb(int r, int g, int b)
    {
        m_r = r;
        m_g = g;
        m_b = b;
        rgbToHsv(r, g, b, m_h, m_s, m_v);
        m_hex = currentHex();
        invalidate();
    }

    void applySwatch(int index)
    {
        int r, g, b, a = m_a;
        bool hasAlpha;
        if (index >= 0 && index < static_cast<int>(m_swatches.size()) && parseHex(m_swatches[index], false, r, g, b, a, hasAlpha))
            setRgb(r, g, b);
    }

    // While typing: a complete colour updates the preview, the text stays as typed.
    void tryLiveHex()
    {
        int r, g, b, a = m_a;
        bool hasAlpha = false;
        std::string digits = m_hex.size() && m_hex[0] == '#' ? m_hex.substr(1) : m_hex;
        if (digits.size() != 6 && !(m_alphaOn && digits.size() == 8))
            return;
        if (parseHex(m_hex, m_alphaOn, r, g, b, a, hasAlpha)) {
            if (hasAlpha)
                m_a = a;
            m_r = r;
            m_g = g;
            m_b = b;
            rgbToHsv(r, g, b, m_h, m_s, m_v);
        }
    }

    bool applyHex()
    {
        int r, g, b, a = m_a;
        bool hasAlpha = false;
        if (!parseHex(m_hex, m_alphaOn, r, g, b, a, hasAlpha)) {
            m_hex = currentHex(); // not a colour: back to the current one
            invalidate();
            return false;
        }
        if (hasAlpha)
            m_a = a;
        setRgb(r, g, b);
        return true;
    }

    void commit()
    {
        std::string value = currentHex();
        auto& recent = recentColors();
        std::string six = hexOf(m_r, m_g, m_b);
        for (size_t i = 0; i < recent.size(); ++i) {
            if (recent[i] == six) {
                recent.erase(recent.begin() + static_cast<long>(i));
                break;
            }
        }
        recent.insert(recent.begin(), six);
        if (recent.size() > 10)
            recent.resize(10);
        choose(value);
    }

    bool m_alphaOn { false };
    int m_r { 0 }, m_g { 0 }, m_b { 0 }, m_a { 255 };
    double m_h { 0 }, m_s { 0 }, m_v { 0 };
    std::string m_hex;
    bool m_hexFresh { false };
    Zone m_zone { Zone::Square };
    Drag m_drag { Drag::None };
    Zone m_pressedButton { Zone::Square };
    int m_mouseX { -1 }, m_mouseY { -1 };
    int m_hexY { 0 }, m_recentCount { 0 }, m_recentCaptionY { 0 }, m_recentY { 0 }, m_presetCaptionY { 0 }, m_presetY { 0 }, m_buttonY { 0 };
    int m_swatchCursor { 0 };
    std::vector<std::string> m_swatches;
};

} // namespace

std::unique_ptr<Popup> makeColorPopup(const PickerRequest& request, const Env& env)
{
    return std::make_unique<ColorPopup>(request, env);
}

} // namespace MargenView
