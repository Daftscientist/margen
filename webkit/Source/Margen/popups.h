// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// margen-view popups: the default interaction layer of the demo viewer. A popup is a small piece of UI
// (select list, colour picker, date and time picker, file chooser, context menu) that the viewer shows over the
// page. Each popup keeps its own state, reacts to the pointer and the keyboard in popup coordinates, and
// describes itself as plain HTML/CSS; the viewer renders that HTML with the engine itself (a small Margen
// page), composites the bitmap over the frame and feeds input back. A popup never touches the engine or SDL:
// it only uses the picker structs of margen.h.
#pragma once

#include "margen/margen.h"
#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace MargenView {

struct Rect {
    int x { 0 }, y { 0 }, w { 0 }, h { 0 };
    bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

enum class PopupCursor { Arrow, Hand, IBeam };

// What a popup may know about its surroundings when it is created. All in CSS pixels, window coordinates.
struct Env {
    int viewWidth { 0 }, viewHeight { 0 };
    Rect anchor;                  // the element that asked (pickers) or the pointer (context menu)
    // Widths of texts rendered with the given CSS (by the engine); empty when unavailable.
    std::function<std::vector<double>(const std::vector<std::string>&, const std::string&)> measure;
    std::string startDirectory;   // file chooser: where to start
};

class Popup {
public:
    enum class State { Open, Chosen, Cancelled };

    virtual ~Popup() = default;

    Rect rect;                    // position (window) and size; set by the constructor, read by the viewer

    State state() const { return m_state; }
    const std::string& value() const { return m_value; }
    int index() const { return m_index; }
    const std::vector<std::string>& paths() const { return m_paths; }
    void requestCancel() { m_state = State::Cancelled; }
    // True once after something changed that needs the page to be regenerated.
    bool takeDirty()
    {
        bool dirty = m_dirty;
        m_dirty = false;
        return dirty;
    }

    virtual std::string html() const = 0;
    // Input, in popup coordinates (0,0 is the popup's top-left).
    virtual void mouse(Margen::MouseAction, int /*x*/, int /*y*/, unsigned /*modifiers*/, int /*clicks*/) { }
    virtual void wheel(int /*x*/, int /*y*/, double /*deltaY*/) { }
    // DOM key names: "ArrowDown", "Enter", "Escape", "Tab", "Backspace", ..., or a lower-case letter with
    // Ctrl/Meta held. Characters typed (including " ") arrive through text().
    virtual void key(const std::string& /*key*/, unsigned /*modifiers*/) { }
    virtual void text(const std::string& /*text*/) { }
    // True while a drag that started inside the popup goes on: the viewer then sends pointer events from
    // anywhere in the window.
    virtual bool capturing() const { return false; }
    virtual PopupCursor cursorAt(int /*x*/, int /*y*/) const { return PopupCursor::Arrow; }

protected:
    void choose(const std::string& value, int index = -1)
    {
        m_value = value;
        m_index = index;
        m_state = State::Chosen;
    }
    void choosePaths(std::vector<std::string> paths)
    {
        m_paths = std::move(paths);
        m_state = State::Chosen;
    }
    void invalidate() { m_dirty = true; }

private:
    State m_state { State::Open };
    bool m_dirty { true };
    std::string m_value;
    int m_index { -1 };
    std::vector<std::string> m_paths;
};

struct MenuItem {
    std::string label;
    std::string action;           // reported through Popup::value()
    std::string shortcut;
    bool enabled { true };
    bool separator { false };
};

std::unique_ptr<Popup> makeSelectPopup(const Margen::PickerRequest&, const Env&);
std::unique_ptr<Popup> makeContextMenu(std::vector<MenuItem> items, const Env&);
std::unique_ptr<Popup> makeColorPopup(const Margen::PickerRequest&, const Env&);
std::unique_ptr<Popup> makeDateTimePopup(const Margen::PickerRequest&, const Env&);
std::unique_ptr<Popup> makeFilePopup(const Margen::PickerRequest&, const Env&);

// ---- Shared helpers (popups.cpp) -------------------------------------------------------------------

// The clock popups use for type-ahead timeouts, in milliseconds; the viewer installs SDL_GetTicks.
void setPopupClock(uint32_t (*clock)());
uint32_t popupNow();

std::string htmlEscape(const std::string&);
// Reset, font and colours shared by every popup page ("<style>...</style>" content, no tags).
const std::string& baseCss();
// Opens below the anchor when it fits, else above when there is more room there; clamped into the window.
Rect placeNear(const Rect& anchor, int width, int height, int viewWidth, int viewHeight);
std::string px(int value);

// A vertical scrollbar for a clipped list: scroll state, wheel, drag, track clicks, and its HTML. Coordinates
// are relative to the top-left of the list viewport.
class Scroller {
public:
    static constexpr int barWidth = 10;

    void setSizes(int viewport, int content);
    bool scrollable() const { return m_content > m_viewport; }
    int top() const { return m_top; }
    void setTop(int top);
    int viewport() const { return m_viewport; }
    int content() const { return m_content; }
    void scrollBy(double delta) { setTop(m_top + static_cast<int>(delta)); }
    void ensureVisible(int y0, int y1);
    void centerOn(int y0, int y1);
    bool dragging() const { return m_dragging; }
    // Handles a pointer event in list coordinates; true when the scrollbar consumed it.
    bool mouse(Margen::MouseAction, int x, int y, int listWidth);
    bool overBar(int x, int listWidth) const { return scrollable() && x >= listWidth - barWidth; }
    // Absolutely positioned track and thumb for a list of the given width (inside a position:relative parent).
    std::string html(int listWidth) const;

private:
    int maxTop() const { return std::max(0, m_content - m_viewport); }
    int thumbHeight() const;
    int thumbTop() const;

    int m_viewport { 0 }, m_content { 0 }, m_top { 0 };
    bool m_dragging { false };
    int m_grab { 0 };
};

} // namespace MargenView
