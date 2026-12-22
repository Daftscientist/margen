// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// The file chooser popup: a small file browser (directories and files of the current directory, navigation,
// single or multiple selection with Ctrl and Shift, the `accept` filter, a typed path field, Open and Cancel).

#include "popups.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <sstream>

using namespace Margen;
namespace fs = std::filesystem;

namespace MargenView {

namespace {

struct Entry {
    std::string name;
    fs::path path;
    bool directory { false };
    uintmax_t size { 0 };
};

std::string lowerCase(std::string text)
{
    for (char& c : text)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

// The MIME type a file name suggests (by extension), for `accept` tokens like "image/*".
std::string mimeOf(const std::string& name)
{
    static const struct {
        const char* ext;
        const char* mime;
    } table[] = {
        { "png", "image/png" }, { "jpg", "image/jpeg" }, { "jpeg", "image/jpeg" }, { "gif", "image/gif" }, { "webp", "image/webp" },
        { "bmp", "image/bmp" }, { "svg", "image/svg+xml" }, { "ico", "image/x-icon" }, { "avif", "image/avif" }, { "tif", "image/tiff" },
        { "tiff", "image/tiff" }, { "mp3", "audio/mpeg" }, { "wav", "audio/wav" }, { "ogg", "audio/ogg" }, { "flac", "audio/flac" },
        { "m4a", "audio/mp4" }, { "aac", "audio/aac" }, { "mp4", "video/mp4" }, { "webm", "video/webm" }, { "mkv", "video/x-matroska" },
        { "mov", "video/quicktime" }, { "avi", "video/x-msvideo" }, { "ogv", "video/ogg" }, { "txt", "text/plain" }, { "html", "text/html" },
        { "htm", "text/html" }, { "css", "text/css" }, { "csv", "text/csv" }, { "md", "text/markdown" }, { "xml", "text/xml" },
        { "json", "application/json" }, { "pdf", "application/pdf" }, { "zip", "application/zip" }, { "js", "text/javascript" },
        { "events", "text/plain" }, { "sh", "text/x-shellscript" }, { "c", "text/x-c" }, { "cpp", "text/x-c++" }, { "h", "text/x-c" },
        { "py", "text/x-python" },
    };
    size_t dot = name.rfind('.');
    if (dot == std::string::npos)
        return std::string();
    std::string ext = lowerCase(name.substr(dot + 1));
    for (const auto& row : table) {
        if (ext == row.ext)
            return row.mime;
    }
    return std::string();
}

class Accept {
public:
    explicit Accept(const std::string& list)
    {
        std::stringstream in(list);
        std::string token;
        while (std::getline(in, token, ',')) {
            size_t a = token.find_first_not_of(" \t"), b = token.find_last_not_of(" \t");
            if (a != std::string::npos)
                m_tokens.push_back(lowerCase(token.substr(a, b - a + 1)));
        }
        for (const std::string& t : m_tokens)
            m_label += (m_label.empty() ? "" : ", ") + t;
    }
    bool any() const { return !m_tokens.empty(); }
    const std::string& label() const { return m_label; }
    bool matches(const std::string& name) const
    {
        if (m_tokens.empty())
            return true;
        std::string lower = lowerCase(name), mime = mimeOf(name);
        for (const std::string& t : m_tokens) {
            if (t[0] == '.') {
                if (lower.size() > t.size() && lower.compare(lower.size() - t.size(), t.size(), t) == 0)
                    return true;
            } else if (t.size() > 2 && t.compare(t.size() - 2, 2, "/*") == 0) {
                if (!mime.empty() && mime.compare(0, t.size() - 1, t, 0, t.size() - 1) == 0)
                    return true;
            } else if (t == mime)
                return true;
        }
        return false;
    }

private:
    std::vector<std::string> m_tokens;
    std::string m_label;
};

std::string sizeText(uintmax_t size)
{
    char buffer[32];
    if (size < 1024)
        std::snprintf(buffer, sizeof buffer, "%ju B", size);
    else if (size < 1024 * 1024)
        std::snprintf(buffer, sizeof buffer, "%.1f KB", static_cast<double>(size) / 1024);
    else
        std::snprintf(buffer, sizeof buffer, "%.1f MB", static_cast<double>(size) / (1024 * 1024));
    return buffer;
}

class FilePopup final : public Popup {
public:
    FilePopup(const PickerRequest& request, const Env& env)
        : m_multiple(request.multiple)
        , m_accept(request.accept ? request.accept : "")
    {
        int w = std::max(300, std::min(560, env.viewWidth - 24));
        int h = std::max(240, std::min(420, env.viewHeight - 24));
        rect.w = w;
        rect.h = h;
        rect.x = std::max(0, (env.viewWidth - w) / 2);
        rect.y = std::max(0, (env.viewHeight - h) / 2);
        m_list = { 12, 98, w - 24, h - 98 - 56 };

        std::error_code ec;
        fs::path start = env.startDirectory.empty() ? fs::current_path(ec) : fs::path(env.startDirectory);
        enter(start);
    }

    std::string html() const override
    {
        const Rect& l = m_list;
        int innerW = l.w - 2, innerH = l.h - 2;
        int rowsW = innerW - (m_scroller.scrollable() ? Scroller::barWidth : 0);
        std::ostringstream out;
        out << "<!DOCTYPE html><html><head><meta charset=utf-8><style>" << baseCss()
            << ".title{position:absolute;left:16px;top:0;height:36px;line-height:36px;font-weight:600;font-size:15px}"
            << ".hint{position:absolute;right:16px;top:0;height:36px;line-height:38px;font-size:12px;color:#6a737d;max-width:300px;white-space:nowrap;overflow:hidden}"
            << ".path{position:absolute;left:52px;top:40px;height:28px;line-height:26px;border:1px solid #c4c9d0;border-radius:4px;padding:0 8px;white-space:nowrap;overflow:hidden;background:#fff;font-size:13px}"
            << ".path.err{border-color:#d1242f}.sel{background:#cfe0ff}.caret{display:inline-block;width:1px;height:15px;background:#1f2328;vertical-align:middle}"
            << ".cap{position:absolute;top:78px;height:18px;line-height:18px;font-size:11px;color:#6a737d}"
            << ".lst{position:absolute;border:1px solid #dcdfe3;border-radius:3px}"
            << ".row{position:absolute;left:0;height:" << rowH << "px;line-height:" << rowH << "px;white-space:nowrap}"
            << ".row.h{background:#eef1f5}.row.k{background:#2d6cdf;color:#fff}.row.k .sz{color:#dbe6fb}.row.f{outline:2px solid #1b4fb8;outline-offset:-2px}"
            << ".nm{position:absolute;left:34px;right:96px;overflow:hidden;text-overflow:ellipsis}"
            << ".sz{position:absolute;right:12px;width:76px;text-align:right;color:#6a737d;font-size:12px}"
            << ".fold{position:absolute;left:11px;top:8px;width:16px;height:12px;border-radius:2px;background:#f0b84a}"
            << ".fold i{position:absolute;left:0;top:-3px;width:7px;height:4px;border-radius:2px 2px 0 0;background:#f0b84a}"
            << ".file{position:absolute;left:13px;top:6px;width:12px;height:16px;border:1px solid #8a929a;border-radius:2px;background:#fff}"
            << ".empty{position:absolute;left:0;right:0;top:12px;text-align:center;color:#6a737d}"
            << ".status{position:absolute;left:16px;height:28px;line-height:28px;color:#6a737d;font-size:12px}"
            << ".up{left:12px;top:40px;width:32px}"
            << "</style></head><body><div class=frame0 style=\"width:" << rect.w << "px;height:" << rect.h << "px\">";

        out << "<div class=title>" << (m_multiple ? "Open files" : "Open file") << "</div>";
        if (m_accept.any())
            out << "<div class=hint>Accepts " << htmlEscape(m_accept.label()) << "</div>";
        // Path field.
        out << "<div class=\"btn up" << (m_zone == Zone::Up ? " f" : "") << (hoverUp() ? " hov" : "") << "\">&#8593;</div>";
        out << "<div class=\"path" << (m_pathError ? " err" : "") << (m_zone == Zone::Path ? " f" : "") << "\" style=\"width:" << rect.w - 64 << "px\">";
        if (m_zone == Zone::Path) {
            if (m_pathFresh)
                out << "<span class=sel>" << htmlEscape(m_pathText) << "</span>";
            else
                out << htmlEscape(m_pathText) << "<span class=caret></span>";
        } else
            out << htmlEscape(m_dir.string());
        out << "</div>";
        out << "<div class=cap style=\"left:" << l.x + 10 << "px\">Name</div><div class=cap style=\"right:" << rect.w - (l.x + l.w) + 12 + (m_scroller.scrollable() ? Scroller::barWidth : 0) << "px\">Size</div>";

        // List.
        out << "<div class=lst style=\"left:" << l.x << "px;top:" << l.y << "px;width:" << l.w << "px;height:" << l.h << "px\">"
            << "<div class=abs style=\"left:0;top:0;width:" << rowsW << "px;height:" << innerH << "px;overflow:hidden\">";
        if (m_entries.empty())
            out << "<div class=empty>" << (m_accept.any() ? "No matching files" : "Empty folder") << "</div>";
        int top = m_scroller.top();
        int hover = hoverRow();
        for (size_t i = 0; i < m_entries.size(); ++i) {
            int y = static_cast<int>(i) * rowH - top;
            if (y + rowH <= 0 || y >= innerH)
                continue;
            const Entry& e = m_entries[i];
            std::string cls = "row";
            if (m_selected.count(static_cast<int>(i)))
                cls += " k";
            else if (static_cast<int>(i) == hover)
                cls += " h";
            if (m_zone == Zone::List && static_cast<int>(i) == m_cursor)
                cls += " f";
            out << "<div class=\"" << cls << "\" style=\"top:" << y << "px;width:" << rowsW << "px\">"
                << (e.directory ? "<div class=fold><i></i></div>" : "<div class=file></div>")
                << "<div class=nm>" << htmlEscape(e.name) << (e.directory ? "/" : "") << "</div>"
                << "<div class=sz>" << (e.directory ? "" : sizeText(e.size)) << "</div></div>";
        }
        out << "</div>" << m_scroller.html(innerW) << "</div>";

        // Footer.
        out << "<div class=status style=\"top:" << rect.h - 40 << "px;width:" << cancelX - 24 << "px\">" << htmlEscape(status()) << "</div>";
        bool canOpen = openEnabled();
        out << "<div class=\"btn" << (m_zone == Zone::Cancel ? " f" : "") << (hoverButton(cancelX) ? " hov" : "") << "\" style=\"left:" << cancelX << "px;top:" << rect.h - 44 << "px;width:" << buttonW << "px\">Cancel</div>"
            << "<div class=\"btn pri" << (canOpen ? "" : " dis") << (m_zone == Zone::Open ? " f" : "") << (canOpen && hoverButton(openX()) ? " hov" : "") << "\" style=\"left:" << openX() << "px;top:" << rect.h - 44 << "px;width:" << buttonW << "px"
            << (canOpen ? "" : ";opacity:.45") << "\">Open</div>";
        out << "<div class=bd></div></div></body></html>";
        return out.str();
    }

    void mouse(MouseAction action, int x, int y, unsigned modifiers, int clicks) override
    {
        m_mouseX = x;
        m_mouseY = y;
        int ix = x - (m_list.x + 1), iy = y - (m_list.y + 1), innerW = m_list.w - 2;
        if (m_scroller.mouse(action, ix, iy, innerW)) {
            invalidate();
            return;
        }
        if (action == MouseAction::Down) {
            m_pressed = Pressed::None;
            if (inRect(x, y, 12, 40, 32, 28)) {
                m_pressed = Pressed::Up;
            } else if (inRect(x, y, 52, 40, rect.w - 64, 28)) {
                setZone(Zone::Path);
                m_pathFresh = false;
            } else if (inRect(x, y, cancelX, buttonY(), buttonW, 28)) {
                m_pressed = Pressed::Cancel;
                setZone(Zone::Cancel);
            } else if (inRect(x, y, openX(), buttonY(), buttonW, 28)) {
                m_pressed = Pressed::Open;
                setZone(Zone::Open);
            } else if (ix >= 0 && iy >= 0 && ix < innerW && iy < m_list.h - 2) {
                setZone(Zone::List);
                int row = (iy + m_scroller.top()) / rowH;
                if (row >= 0 && row < static_cast<int>(m_entries.size())) {
                    if (clicks >= 2) {
                        select(row);
                        activate(row);
                    } else
                        clickRow(row, modifiers);
                }
            }
            invalidate();
        } else if (action == MouseAction::Up) {
            Pressed pressed = m_pressed;
            m_pressed = Pressed::None;
            if (pressed == Pressed::Up && inRect(x, y, 12, 40, 32, 28))
                goUp();
            else if (pressed == Pressed::Cancel && inRect(x, y, cancelX, buttonY(), buttonW, 28))
                requestCancel();
            else if (pressed == Pressed::Open && inRect(x, y, openX(), buttonY(), buttonW, 28))
                openSelection();
            invalidate();
        } else
            invalidate(); // hover
    }

    void wheel(int, int, double dy) override
    {
        m_scroller.scrollBy(dy);
        invalidate();
    }

    bool capturing() const override { return m_scroller.dragging(); }

    PopupCursor cursorAt(int x, int y) const override
    {
        if (inRect(x, y, 52, 40, rect.w - 64, 28))
            return PopupCursor::IBeam;
        if (inRect(x, y, 12, 40, 32, 28) || inRect(x, y, cancelX, buttonY(), buttonW, 28) || inRect(x, y, openX(), buttonY(), buttonW, 28))
            return PopupCursor::Hand;
        return PopupCursor::Arrow;
    }

    void key(const std::string& key, unsigned modifiers) override
    {
        bool shift = modifiers & ModShift, ctrl = modifiers & (ModCtrl | ModMeta), alt = modifiers & ModAlt;
        if (key == "Escape") {
            requestCancel();
            return;
        }
        if (key == "Tab") {
            cycle(shift ? -1 : 1);
            return;
        }
        if (ctrl && key == "l") {
            beginPathEdit(m_dir.string() + "/", true);
            return;
        }
        if (key == "Enter") {
            switch (m_zone) {
            case Zone::List:
                if (m_cursor >= 0 && m_cursor < static_cast<int>(m_entries.size())) {
                    if (m_selected.empty())
                        select(m_cursor);
                    activate(m_cursor, true);
                }
                break;
            case Zone::Path: submitPath(); break;
            case Zone::Up: goUp(); break;
            case Zone::Cancel: requestCancel(); break;
            case Zone::Open: openSelection(); break;
            }
            invalidate();
            return;
        }
        if (m_zone == Zone::Path) {
            if (key == "Backspace") {
                if (m_pathFresh)
                    m_pathText.clear();
                else
                    while (!m_pathText.empty()) {
                        bool continuation = (static_cast<unsigned char>(m_pathText.back()) & 0xC0) == 0x80;
                        m_pathText.pop_back();
                        if (!continuation)
                            break;
                    }
                m_pathFresh = false;
                m_pathError = false;
            }
            invalidate();
            return;
        }
        if (m_zone != Zone::List) {
            invalidate();
            return;
        }
        int count = static_cast<int>(m_entries.size());
        int page = std::max(1, (m_list.h - 2) / rowH - 1);
        int target = m_cursor;
        if (key == "ArrowDown" && !alt)
            target = std::min(count - 1, m_cursor + 1);
        else if (key == "ArrowUp" && !alt)
            target = std::max(0, m_cursor - 1);
        else if (key == "Home")
            target = 0;
        else if (key == "End")
            target = count - 1;
        else if (key == "PageDown")
            target = std::min(count - 1, m_cursor + page);
        else if (key == "PageUp")
            target = std::max(0, m_cursor - page);
        else if (key == "Backspace" || (alt && key == "ArrowUp")) {
            goUp();
            invalidate();
            return;
        } else if (ctrl && key == "a" && m_multiple) {
            m_selected.clear();
            for (int i = 0; i < count; ++i) {
                if (!m_entries[i].directory)
                    m_selected.insert(i);
            }
            invalidate();
            return;
        } else
            return;
        if (target >= 0 && target < count) {
            m_cursor = target;
            if (shift && m_multiple)
                extend(target);
            else
                select(target);
            m_scroller.ensureVisible(target * rowH, target * rowH + rowH);
        }
        invalidate();
    }

    void text(const std::string& text) override
    {
        if (m_zone == Zone::Path) {
            if (m_pathFresh) {
                m_pathText.clear();
                m_pathFresh = false;
            }
            for (char c : text) {
                if (static_cast<unsigned char>(c) >= 0x20)
                    m_pathText += c;
            }
            m_pathError = false;
            invalidate();
            return;
        }
        if (m_zone == Zone::Cancel || m_zone == Zone::Open || m_zone == Zone::Up) {
            if (text == " ")
                key("Enter", 0);
            return;
        }
        if (text == "/" || text == "~") {
            beginPathEdit(text, false);
            return;
        }
        if (text == " ") {
            if (m_typed.empty() || popupNow() - m_typedAt > 1000) {
                if (m_cursor >= 0 && m_cursor < static_cast<int>(m_entries.size())) {
                    if (m_multiple && m_selected.count(m_cursor) && !m_entries[m_cursor].directory)
                        m_selected.erase(m_cursor);
                    else
                        m_selected.insert(m_cursor);
                    if (!m_multiple) {
                        m_selected.clear();
                        m_selected.insert(m_cursor);
                    }
                    invalidate();
                }
                return;
            }
        }
        typeAhead(text);
    }

private:
    enum class Zone { List, Path, Up, Cancel, Open };
    enum class Pressed { None, Up, Cancel, Open };

    static constexpr int rowH = 28;
    static constexpr int buttonW = 80;
    int cancelX = 0;
    int openX() const { return rect.w - 12 - buttonW; }
    int buttonY() const { return rect.h - 44; }

    static bool inRect(int x, int y, int rx, int ry, int rw, int rh) { return x >= rx && x < rx + rw && y >= ry && y < ry + rh; }
    bool hoverUp() const { return inRect(m_mouseX, m_mouseY, 12, 40, 32, 28); }
    bool hoverButton(int x) const { return inRect(m_mouseX, m_mouseY, x, buttonY(), buttonW, 28); }
    int hoverRow() const
    {
        int ix = m_mouseX - (m_list.x + 1), iy = m_mouseY - (m_list.y + 1);
        if (ix < 0 || iy < 0 || ix >= m_list.w - 2 - (m_scroller.scrollable() ? Scroller::barWidth : 0) || iy >= m_list.h - 2)
            return -1;
        int row = (iy + m_scroller.top()) / rowH;
        return row < static_cast<int>(m_entries.size()) ? row : -1;
    }

    bool openEnabled() const
    {
        for (int i : m_selected) {
            if (i >= 0 && i < static_cast<int>(m_entries.size()))
                return true;
        }
        return false;
    }

    std::string status() const
    {
        int files = 0, dirs = 0;
        for (int i : m_selected) {
            if (i >= 0 && i < static_cast<int>(m_entries.size()))
                (m_entries[i].directory ? dirs : files)++;
        }
        if (files + dirs == 0)
            return std::to_string(m_entries.size()) + (m_entries.size() == 1 ? " item" : " items");
        if (files == 1 && dirs == 0) {
            for (int i : m_selected) {
                if (i >= 0 && i < static_cast<int>(m_entries.size()))
                    return m_entries[i].name;
            }
        }
        if (files == 0)
            return "Folder selected";
        return std::to_string(files) + " files selected";
    }

    void setZone(Zone zone)
    {
        if (zone == Zone::Path && m_zone != Zone::Path)
            beginPathEdit(m_dir.string() + "/", true);
        else if (m_zone == Zone::Path && zone != Zone::Path)
            m_pathError = false;
        m_zone = zone;
    }

    void beginPathEdit(const std::string& text, bool fresh)
    {
        m_zone = Zone::Path;
        m_pathText = text;
        m_pathFresh = fresh;
        m_pathError = false;
        invalidate();
    }

    void cycle(int dir)
    {
        static const Zone order[] = { Zone::List, Zone::Path, Zone::Up, Zone::Cancel, Zone::Open };
        int at = 0;
        for (int i = 0; i < 5; ++i) {
            if (order[i] == m_zone)
                at = i;
        }
        at = (at + 5 + dir) % 5;
        if (order[at] == Zone::Path)
            beginPathEdit(m_dir.string() + "/", true);
        else
            m_zone = order[at];
        invalidate();
    }

    void enter(const fs::path& target)
    {
        std::error_code ec;
        fs::path resolved = fs::weakly_canonical(target, ec);
        if (ec || !fs::is_directory(resolved, ec))
            resolved = fs::current_path(ec);
        m_dir = resolved;
        m_entries.clear();
        for (fs::directory_iterator it(m_dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
            Entry e;
            e.name = it->path().filename().string();
            if (e.name.empty() || e.name[0] == '.')
                continue;
            e.path = it->path();
            std::error_code e2;
            e.directory = it->is_directory(e2);
            if (!e.directory) {
                e.size = it->is_regular_file(e2) ? it->file_size(e2) : 0;
                if (!m_accept.matches(e.name))
                    continue;
            }
            m_entries.push_back(std::move(e));
        }
        std::sort(m_entries.begin(), m_entries.end(), [](const Entry& a, const Entry& b) {
            if (a.directory != b.directory)
                return a.directory;
            std::string la = lowerCase(a.name), lb = lowerCase(b.name);
            return la != lb ? la < lb : a.name < b.name;
        });
        m_selected.clear();
        m_cursor = m_entries.empty() ? -1 : 0;
        m_anchor = 0;
        m_typed.clear();
        m_scroller.setSizes(m_list.h - 2, static_cast<int>(m_entries.size()) * rowH);
        m_scroller.setTop(0);
        m_zone = Zone::List;
        m_pathError = false;
        cancelX = openX() - 8 - buttonW;
        invalidate();
    }

    void goUp()
    {
        if (m_dir.has_parent_path() && m_dir != m_dir.root_path()) {
            fs::path previous = m_dir;
            enter(m_dir.parent_path());
            for (size_t i = 0; i < m_entries.size(); ++i) {
                if (m_entries[i].path == previous) {
                    m_cursor = static_cast<int>(i);
                    m_scroller.ensureVisible(m_cursor * rowH, m_cursor * rowH + rowH);
                    break;
                }
            }
        }
    }

    void select(int row)
    {
        m_selected.clear();
        m_selected.insert(row);
        m_cursor = row;
        m_anchor = row;
    }

    void extend(int row)
    {
        m_selected.clear();
        for (int i = std::min(m_anchor, row); i <= std::max(m_anchor, row); ++i) {
            if (!m_entries[i].directory || i == row)
                m_selected.insert(i);
        }
        m_cursor = row;
    }

    void clickRow(int row, unsigned modifiers)
    {
        if (m_multiple && (modifiers & (ModCtrl | ModMeta))) {
            if (m_selected.count(row))
                m_selected.erase(row);
            else
                m_selected.insert(row);
            m_cursor = row;
            m_anchor = row;
        } else if (m_multiple && (modifiers & ModShift))
            extend(row);
        else
            select(row);
    }

    // Double click or Enter: folders open, files are chosen (Enter chooses the whole selection).
    void activate(int row, bool wholeSelection = false)
    {
        if (m_entries[row].directory) {
            enter(m_entries[row].path);
            return;
        }
        if (!wholeSelection) {
            select(row);
        }
        openSelection();
    }

    void openSelection()
    {
        std::vector<std::string> paths;
        bool onlyFolder = false;
        for (int i : m_selected) {
            if (i < 0 || i >= static_cast<int>(m_entries.size()))
                continue;
            if (m_entries[i].directory)
                onlyFolder = true;
            else
                paths.push_back(m_entries[i].path.string());
        }
        if (paths.empty()) {
            if (onlyFolder && m_cursor >= 0 && m_entries[m_cursor].directory)
                enter(m_entries[m_cursor].path);
            return;
        }
        choosePaths(std::move(paths));
    }

    void submitPath()
    {
        std::string text = m_pathText;
        if (!text.empty() && text[0] == '~') {
            const char* home = std::getenv("HOME");
            text = (home ? std::string(home) : std::string("/")) + text.substr(1);
        }
        fs::path p(text);
        if (p.is_relative())
            p = m_dir / p;
        std::error_code ec;
        p = fs::weakly_canonical(p, ec);
        if (!ec && fs::is_directory(p, ec)) {
            enter(p);
        } else if (!ec && fs::is_regular_file(p, ec)) {
            choosePaths({ p.string() });
        } else
            m_pathError = true;
    }

    void typeAhead(const std::string& text)
    {
        uint32_t now = popupNow();
        if (now - m_typedAt > 1000)
            m_typed.clear();
        m_typedAt = now;
        m_typed += lowerCase(text);
        bool repeated = m_typed.size() > 1 && m_typed.find_first_not_of(m_typed[0]) == std::string::npos;
        std::string needle = repeated ? m_typed.substr(0, 1) : m_typed;
        int n = static_cast<int>(m_entries.size());
        int start = m_cursor + ((m_typed.size() == 1 || repeated) ? 1 : 0);
        for (int k = 0; k < n; ++k) {
            int i = ((start + k) % n + n) % n;
            if (lowerCase(m_entries[i].name).compare(0, needle.size(), needle) == 0) {
                select(i);
                m_scroller.ensureVisible(i * rowH, i * rowH + rowH);
                invalidate();
                return;
            }
        }
    }

    bool m_multiple { false };
    Accept m_accept;
    Rect m_list;
    fs::path m_dir;
    std::vector<Entry> m_entries;
    std::set<int> m_selected;
    int m_cursor { -1 }, m_anchor { 0 };
    Scroller m_scroller;
    Zone m_zone { Zone::List };
    Pressed m_pressed { Pressed::None };
    std::string m_pathText;
    bool m_pathFresh { false }, m_pathError { false };
    std::string m_typed;
    uint32_t m_typedAt { 0 };
    int m_mouseX { -1 }, m_mouseY { -1 };
};

} // namespace

std::unique_ptr<Popup> makeFilePopup(const PickerRequest& request, const Env& env)
{
    return std::make_unique<FilePopup>(request, env);
}

} // namespace MargenView
