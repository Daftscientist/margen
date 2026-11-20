// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// margen-view: the demo viewer (Margen View layer). A small SDL2 host over the public API:
//   margen-view [--size WxH] [--dpr N] [--dark] [--print] [--reduce-motion] page.html
//       opens a window: resize, wheel scrolling, hover, click, text input, selection, clipboard, links
//   margen-view --screenshot out.png [--size WxH] [--dpr N] [--seek MS] page.html
//       headless: no window and no display needed
//   margen-view --events script.txt [--screenshot-dir DIR] page.html
//       window mode driven by a script of synthetic SDL events (see below); works with
//       SDL_VIDEODRIVER=offscreen, which is how the viewer's input path is tested without a display
//
// Links to local files load into this window (target _self) or into another page (named targets);
// everything else is ignored with a message. Select popups and colour pickers are drawn by the viewer as
// small Margen pages (the engine renders its own UI); file and date/time pickers are declined with a message.
//
// Event script, one command per line (# starts a comment):
//   size W H | move X Y | down X Y | up X Y | click X Y [COUNT] | scroll DY | text STRING | comp STRING
//   key NAME [ctrl] [shift] [alt] | shot FILE.png | hash | wait MS | quit

#include "FileProvider.h"
#include "MargenResources.h"
#include "PngWriter.h"
#include "RenderPage.h"
#include "margen/margen.h"
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace Margen;

namespace {

struct Options {
    int width { 800 };
    int height { 600 };
    float dpr { 1.0f };
    std::string input;
    std::string screenshot;
    std::string events;
    std::string screenshotDir { "." };
    double seek { -1 };
    int exitAfterFrames { -1 };
    MediaFeatures media;
};

bool readFile(const std::string& path, std::string& out)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
        return false;
    out.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    return true;
}

std::string percentDecode(const std::string& text)
{
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size() + 0 && std::isxdigit(static_cast<unsigned char>(text[i + 1])) && std::isxdigit(static_cast<unsigned char>(text[i + 2]))) {
            out += static_cast<char>(std::strtol(text.substr(i + 1, 2).c_str(), nullptr, 16));
            i += 2;
        } else
            out += text[i];
    }
    return out;
}

// "file:///a/b.html?q#frag" -> path "/a/b.html" and fragment "frag".
bool splitFileURL(const std::string& url, std::string& path, std::string& fragment)
{
    const std::string prefix = "file://";
    if (url.compare(0, prefix.size(), prefix) != 0)
        return false;
    std::string rest = url.substr(prefix.size());
    size_t hash = rest.find('#');
    fragment = hash == std::string::npos ? std::string() : rest.substr(hash + 1);
    if (hash != std::string::npos)
        rest.resize(hash);
    size_t query = rest.find('?');
    if (query != std::string::npos)
        rest.resize(query);
    path = percentDecode(rest);
    return true;
}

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

bool parseSize(const char* text, int& width, int& height)
{
    return std::sscanf(text, "%dx%d", &width, &height) == 2 && width > 0 && height > 0;
}

void configurePage(Page& page, const Options& options)
{
    page.setMediaFeatures(options.media);
}

// ---- The viewer ----------------------------------------------------------------------------------

struct PopupState {
    std::unique_ptr<Page> page;
    PageId owner { 0 };
    uint32_t pickerId { 0 };
    PickerKind kind { PickerKind::Select };
    int x { 0 }, y { 0 }, width { 0 }, height { 0 }; // CSS pixels
};

class Viewer {
public:
    Viewer(Engine& engine, Options options)
        : m_engine(engine)
        , m_options(std::move(options))
    {
    }

    ~Viewer()
    {
        m_popup.page.reset();
        m_pages.clear();
        for (auto& [type, cursor] : m_cursors)
            SDL_FreeCursor(cursor);
        if (m_texture)
            SDL_DestroyTexture(m_texture);
        if (m_renderer)
            SDL_DestroyRenderer(m_renderer);
        if (m_window)
            SDL_DestroyWindow(m_window);
    }

    bool open();
    int run();
    int runScript(const std::string& script);

    // Host callbacks.
    void onNavigate(const NavigationRequest&);
    void onInvalidate() { m_dirty = true; }
    void onCursorChange(int type);
    void onFocusChange(bool textInput, int x, int y, int width, int height);
    void onPicker(const PickerRequest&);
    void onClipboardWrite(const char* text);
    const char* clipboardText();
    bool isLinkVisited(const char* url) const { return m_visited.count(url) > 0; }

private:
    Page* pageById(PageId id);
    bool loadFile(Page&, const std::string& path, const std::string& fragment);
    Page* createNamedPage(const std::string& name);
    void handleEvent(const SDL_Event&);
    void handleMouse(const SDL_Event&);
    void handleKey(const SDL_Event&);
    void settle();
    void render();
    void resizeTo(int width, int height);
    void openPopup(const PickerRequest&);
    void answerPopup(const std::string& value);
    void closePopup();
    bool savePNG(const std::string& path);

    Engine& m_engine;
    Options m_options;
    SDL_Window* m_window { nullptr };
    SDL_Renderer* m_renderer { nullptr };
    SDL_Texture* m_texture { nullptr };
    int m_textureWidth { 0 }, m_textureHeight { 0 };
    std::map<std::string, std::unique_ptr<Page>> m_pages;
    Page* m_current { nullptr };
    int m_blankCount { 0 };
    int m_width { 0 }, m_height { 0 };
    float m_dpr { 1.0f };
    int m_mouseX { 0 }, m_mouseY { 0 };
    bool m_dirty { true };
    bool m_quit { false };
    bool m_textInput { false };
    bool m_composing { false };
    int m_frames { 0 };
    std::vector<uint8_t> m_frame;
    int m_frameWidth { 0 }, m_frameHeight { 0 };
    std::set<std::string> m_visited;
    std::string m_clipboard;
    std::map<int, SDL_Cursor*> m_cursors;
    PopupState m_popup;
    std::string m_pendingPick;  // answer chosen in the popup, applied after the event returns
    bool m_hasPendingPick { false };
    bool m_pendingCancel { false };
};

Viewer* gViewer = nullptr;

void hostNavigate(void*, const NavigationRequest* request) { gViewer->onNavigate(*request); }
void hostInvalidate(void*, PageId, int, int, int, int) { gViewer->onInvalidate(); }
void hostCursor(void*, PageId, int type) { gViewer->onCursorChange(type); }
void hostFocus(void*, PageId, bool textInput, int x, int y, int w, int h) { gViewer->onFocusChange(textInput, x, y, w, h); }
void hostPicker(void*, const PickerRequest* request) { gViewer->onPicker(*request); }
void hostClipboardWrite(void*, const char* text, const char*) { gViewer->onClipboardWrite(text); }
const char* hostClipboardRead(void*) { return gViewer->clipboardText(); }
bool hostVisited(void*, const char* url) { return gViewer->isLinkVisited(url); }

Page* Viewer::pageById(PageId id)
{
    if (m_popup.page && m_popup.page->id() == id)
        return m_popup.page.get();
    for (auto& [name, page] : m_pages) {
        if (page->id() == id)
            return page.get();
    }
    return nullptr;
}

Page* Viewer::createNamedPage(const std::string& name)
{
    auto found = m_pages.find(name);
    if (found != m_pages.end())
        return found->second.get();
    auto page = m_engine.createPage(name, m_width, m_height, m_dpr);
    if (!page)
        return nullptr;
    configurePage(*page, m_options);
    Page* raw = page.get();
    m_pages[name] = std::move(page);
    return raw;
}

bool Viewer::loadFile(Page& page, const std::string& path, const std::string& fragment)
{
    std::string content;
    if (!readFile(path, content)) {
        std::fprintf(stderr, "margen-view: cannot read %s\n", path.c_str());
        return false;
    }
    std::string url = "file://" + path;
    m_visited.insert(url);
    bool ok = page.loadHTML(content, url, mimeTypeForPath(path));
    if (ok && !fragment.empty())
        page.scrollToFragment(fragment);
    m_visited.insert(fragment.empty() ? url : url + "#" + fragment);
    m_dirty = true;
    return ok;
}

bool Viewer::open()
{
    m_width = m_options.width;
    m_height = m_options.height;
    m_dpr = m_options.dpr;

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "margen-view: SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }
    m_window = SDL_CreateWindow("Margen", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, m_width, m_height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!m_window) {
        std::fprintf(stderr, "margen-view: cannot create a window: %s\n", SDL_GetError());
        return false;
    }
    m_renderer = SDL_CreateRenderer(m_window, -1, 0);
    if (!m_renderer)
        m_renderer = SDL_CreateRenderer(m_window, -1, SDL_RENDERER_SOFTWARE);
    if (!m_renderer) {
        std::fprintf(stderr, "margen-view: cannot create a renderer: %s\n", SDL_GetError());
        return false;
    }
    int outputWidth = 0, outputHeight = 0;
    SDL_GetRendererOutputSize(m_renderer, &outputWidth, &outputHeight);
    SDL_GetWindowSize(m_window, &m_width, &m_height);
    if (m_width > 0 && outputWidth > 0)
        m_dpr = static_cast<float>(outputWidth) / static_cast<float>(m_width);

    HostClient client;
    client.userData = this;
    client.onNavigate = hostNavigate;
    client.onInvalidate = hostInvalidate;
    client.onCursorChange = hostCursor;
    client.onFocusChange = hostFocus;
    client.onPicker = hostPicker;
    client.onClipboardWrite = hostClipboardWrite;
    client.clipboardReadText = hostClipboardRead;
    client.isLinkVisited = hostVisited;
    m_engine.setHostClient(client);
    gViewer = this;

    Page* page = createNamedPage("main");
    if (!page)
        return false;
    m_current = page;
    std::string absolute = std::filesystem::absolute(m_options.input).string();
    if (!loadFile(*page, absolute, std::string()))
        return false;
    std::string title = std::filesystem::path(m_options.input).filename().string() + " - Margen";
    SDL_SetWindowTitle(m_window, title.c_str());
    SDL_StartTextInput();
    return true;
}

void Viewer::onNavigate(const NavigationRequest& request)
{
    if (m_popup.page && request.page == m_popup.page->id()) {
        const std::string prefix = "margen-pick:";
        std::string url = request.url;
        if (url.compare(0, prefix.size(), prefix) == 0) {
            m_pendingPick = url.substr(prefix.size());
            m_hasPendingPick = true;
        }
        return; // the popup is closed after the event that caused this returns
    }
    std::string path, fragment;
    if (!splitFileURL(request.url, path, fragment)) {
        std::fprintf(stderr, "margen-view: not following %s (only file: links are followed)\n", request.url);
        return;
    }
    std::string target = request.target;
    Page* destination = m_current;
    if (target != "_self") {
        std::string name = target == "_blank" ? "blank-" + std::to_string(++m_blankCount) : target;
        destination = createNamedPage(name);
        if (!destination)
            return;
        m_current = destination;
    }
    // A link to a fragment of the document already shown just scrolls.
    std::string currentPath, currentFragment;
    (void)currentFragment;
    if (target == "_self" && !fragment.empty() && !path.empty()) {
        std::string shown = std::filesystem::absolute(m_options.input).string();
        if (path == shown && destination == m_pages["main"].get()) {
            m_visited.insert(request.url);
            destination->scrollToFragment(fragment);
            m_dirty = true;
            return;
        }
    }
    loadFile(*destination, path, fragment);
}

void Viewer::onCursorChange(int type)
{
    SDL_SystemCursor system = SDL_SYSTEM_CURSOR_ARROW;
    if (type == 2) // Cursor::Type::Hand
        system = SDL_SYSTEM_CURSOR_HAND;
    else if (type == 3) // IBeam
        system = SDL_SYSTEM_CURSOR_IBEAM;
    auto found = m_cursors.find(system);
    if (found == m_cursors.end())
        found = m_cursors.emplace(system, SDL_CreateSystemCursor(system)).first;
    if (found->second)
        SDL_SetCursor(found->second);
}

void Viewer::onFocusChange(bool textInput, int x, int y, int width, int height)
{
    m_textInput = textInput;
    if (textInput) {
        SDL_Rect rect { x, y + height, width, 1 };
        SDL_SetTextInputRect(&rect);
    }
    m_dirty = true;
}

void Viewer::onClipboardWrite(const char* text)
{
    m_clipboard = text;
    SDL_SetClipboardText(text);
}

const char* Viewer::clipboardText()
{
    char* text = SDL_GetClipboardText();
    if (text) {
        m_clipboard = text;
        SDL_free(text);
    }
    return m_clipboard.empty() ? nullptr : m_clipboard.c_str();
}

void Viewer::onPicker(const PickerRequest& request)
{
    if (request.kind != PickerKind::Select && request.kind != PickerKind::Color) {
        std::fprintf(stderr, "margen-view: the demo viewer has no %s picker; declined\n", request.kind == PickerKind::File ? "file" : "date/time");
        Page* owner = pageById(request.page);
        if (owner)
            owner->cancelPicker(request.id);
        return;
    }
    if (m_popup.page) {
        // One popup at a time: decline the new request.
        Page* owner = pageById(request.page);
        if (owner)
            owner->cancelPicker(request.id);
        return;
    }
    openPopup(request);
}

void Viewer::openPopup(const PickerRequest& request)
{
    std::ostringstream html;
    html << "<!DOCTYPE html><html><head><style>"
            "body{margin:0;font:14px sans-serif;background:#fff;color:#111;border:1px solid #888;box-sizing:border-box;padding:2px 0}"
            "a{display:block;padding:3px 10px;color:#111;text-decoration:none;white-space:nowrap}"
            "a:hover{background:#2d6cdf;color:#fff} .sel{font-weight:bold} .off{padding:3px 10px;color:#999}"
            ".grp{padding:3px 10px;font-weight:bold;color:#555} hr{margin:2px 0;border:0;border-top:1px solid #ccc}"
            ".sw{display:inline-block;width:24px;height:24px;margin:3px;border:1px solid #666}"
            ".sw:hover{border-color:#000;outline:2px solid #2d6cdf}"
            "</style></head><body>";
    int rows = 0, widest = std::max(request.width, 80.0);
    if (request.kind == PickerKind::Select) {
        for (int i = 0; i < request.optionCount; ++i) {
            std::string label = htmlEscape(request.optionLabels[i]);
            int flags = request.optionFlags[i];
            if (flags & OptionSeparator)
                html << "<hr>";
            else if (flags & OptionGroupLabel)
                html << "<div class=grp>" << label << "</div>";
            else if (flags & OptionDisabled)
                html << "<div class=off>" << label << "</div>";
            else
                html << "<a href=\"margen-pick:" << i << "\"" << (i == request.selectedIndex ? " class=sel" : "") << ">" << label << "</a>";
            widest = std::max(widest, static_cast<int>(label.size()) * 9 + 24);
            ++rows;
        }
    } else {
        static const char* palette[] = { "#000000", "#444444", "#888888", "#cccccc", "#ffffff", "#e03131", "#f08c00", "#fcc419", "#2f9e44", "#1c7ed6", "#7048e8", "#d6336c",
            "#ff8787", "#ffc078", "#ffe066", "#8ce99a", "#74c0fc", "#b197fc", "#faa2c1", "#a5d8ff" };
        html << "<div style=\"width:" << 6 * 32 << "px;padding:2px\">";
        for (const char* color : palette)
            html << "<a class=sw style=\"background:" << color << "\" href=\"margen-pick:" << color << "\"></a>";
        html << "</div>";
        widest = 6 * 32 + 8;
        rows = 4 * 32 / 22;
    }
    html << "</body></html>";

    int popupHeight = request.kind == PickerKind::Select ? std::min(rows * 26 + 8, std::max(m_height - 20, 60)) : 4 * 32 + 8;
    int popupWidth = std::min(widest, std::max(m_width - 4, 60));
    int x = std::min(static_cast<int>(request.x), std::max(m_width - popupWidth, 0));
    int y = static_cast<int>(request.y + request.height);
    if (y + popupHeight > m_height)
        y = std::max(static_cast<int>(request.y) - popupHeight, 0);

    m_popup.page = m_engine.createPage("margen-popup", popupWidth, popupHeight, m_dpr);
    if (!m_popup.page) {
        if (Page* owner = pageById(request.page))
            owner->cancelPicker(request.id);
        return;
    }
    m_popup.owner = request.page;
    m_popup.pickerId = request.id;
    m_popup.kind = request.kind;
    m_popup.x = x;
    m_popup.y = y;
    m_popup.width = popupWidth;
    m_popup.height = popupHeight;
    m_popup.page->loadHTML(html.str(), "margen-popup:///", "text/html");
    m_dirty = true;
}

void Viewer::closePopup()
{
    m_popup.page.reset();
    m_popup.pickerId = 0;
    m_dirty = true;
}

void Viewer::answerPopup(const std::string& value)
{
    Page* owner = pageById(m_popup.owner);
    uint32_t id = m_popup.pickerId;
    PickerKind kind = m_popup.kind;
    closePopup();
    if (!owner)
        return;
    PickerResult result;
    if (kind == PickerKind::Select)
        result.index = std::atoi(value.c_str());
    else
        result.value = value.c_str();
    owner->completePicker(id, result);
}

void Viewer::resizeTo(int width, int height)
{
    int outputWidth = 0, outputHeight = 0;
    SDL_GetRendererOutputSize(m_renderer, &outputWidth, &outputHeight);
    m_width = width;
    m_height = height;
    if (width > 0 && outputWidth > 0)
        m_dpr = static_cast<float>(outputWidth) / static_cast<float>(width);
    for (auto& [name, page] : m_pages)
        page->setViewport(m_width, m_height, m_dpr);
    m_dirty = true;
}

// Key names that act on the page as keys (not as text).
const char* namedKey(SDL_Keycode key)
{
    switch (key) {
    case SDLK_RETURN:
    case SDLK_KP_ENTER: return "Enter";
    case SDLK_BACKSPACE: return "Backspace";
    case SDLK_TAB: return "Tab";
    case SDLK_ESCAPE: return "Escape";
    case SDLK_DELETE: return "Delete";
    case SDLK_LEFT: return "ArrowLeft";
    case SDLK_RIGHT: return "ArrowRight";
    case SDLK_UP: return "ArrowUp";
    case SDLK_DOWN: return "ArrowDown";
    case SDLK_HOME: return "Home";
    case SDLK_END: return "End";
    case SDLK_PAGEUP: return "PageUp";
    case SDLK_PAGEDOWN: return "PageDown";
    default: return nullptr;
    }
}

unsigned modifiersFrom(Uint16 mod)
{
    unsigned result = 0;
    if (mod & KMOD_SHIFT)
        result |= ModShift;
    if (mod & KMOD_CTRL)
        result |= ModCtrl;
    if (mod & KMOD_ALT)
        result |= ModAlt;
    if (mod & KMOD_GUI)
        result |= ModMeta;
    return result;
}

void Viewer::handleKey(const SDL_Event& event)
{
    bool down = event.type == SDL_KEYDOWN;
    SDL_Keycode sym = event.key.keysym.sym;
    unsigned modifiers = modifiersFrom(event.key.keysym.mod);

    if (m_popup.page) {
        if (down && sym == SDLK_ESCAPE)
            m_pendingCancel = true;
        return;
    }
    if (!m_current)
        return;
    const char* name = namedKey(sym);
    std::string key;
    if (name)
        key = name;
    else if ((modifiers & (ModCtrl | ModMeta)) && sym > 0 && sym < 128 && std::isalnum(sym))
        key = std::string(1, static_cast<char>(std::tolower(sym)));
    else if (sym == SDLK_SPACE && !m_textInput)
        key = " "; // activates buttons and checkboxes; in a text field the text-input event types the space
    if (key.empty())
        return;
    if (m_composing)
        return; // the input method owns the keyboard during a composition
    m_current->keyEvent(down ? KeyAction::Down : KeyAction::Up, key, "", modifiers);
    m_dirty = true;
}

void Viewer::handleMouse(const SDL_Event& event)
{
    int x = 0, y = 0;
    if (event.type == SDL_MOUSEMOTION) {
        x = event.motion.x;
        y = event.motion.y;
    } else if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) {
        x = event.button.x;
        y = event.button.y;
    }
    m_mouseX = x;
    m_mouseY = y;

    MouseButton button = MouseButton::Left;
    if (event.type != SDL_MOUSEMOTION) {
        switch (event.button.button) {
        case SDL_BUTTON_MIDDLE: button = MouseButton::Middle; break;
        case SDL_BUTTON_RIGHT: button = MouseButton::Right; break;
        default: break;
        }
    }
    unsigned modifiers = modifiersFrom(static_cast<Uint16>(SDL_GetModState()));
    MouseAction action = event.type == SDL_MOUSEMOTION ? MouseAction::Move : event.type == SDL_MOUSEBUTTONDOWN ? MouseAction::Down : MouseAction::Up;
    int clickCount = event.type == SDL_MOUSEMOTION ? 0 : std::clamp(static_cast<int>(event.button.clicks), 1, 3);

    if (m_popup.page) {
        bool inside = x >= m_popup.x && x < m_popup.x + m_popup.width && y >= m_popup.y && y < m_popup.y + m_popup.height;
        if (inside)
            m_popup.page->mouseEvent(action, x - m_popup.x, y - m_popup.y, button, modifiers, clickCount);
        else if (action == MouseAction::Down)
            m_pendingCancel = true;
        m_dirty = true;
        return;
    }
    if (m_current)
        m_current->mouseEvent(action, x, y, button, modifiers, clickCount);
    m_dirty = true;
}

void Viewer::handleEvent(const SDL_Event& event)
{
    switch (event.type) {
    case SDL_QUIT:
        m_quit = true;
        break;
    case SDL_WINDOWEVENT:
        if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED || event.window.event == SDL_WINDOWEVENT_RESIZED) {
            int width = 0, height = 0;
            SDL_GetWindowSize(m_window, &width, &height);
            if (width != m_width || height != m_height)
                resizeTo(width, height);
        } else if (event.window.event == SDL_WINDOWEVENT_EXPOSED)
            m_dirty = true;
        break;
    case SDL_MOUSEMOTION:
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
        handleMouse(event);
        break;
    case SDL_MOUSEWHEEL: {
        if (m_popup.page || !m_current)
            break;
        double dx = event.wheel.preciseX, dy = event.wheel.preciseY;
        if (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
            dx = -dx;
            dy = -dy;
        }
        // SDL: positive y is away from the user (scroll up); a line is about 40 CSS pixels.
        m_current->wheelEvent(m_mouseX, m_mouseY, -dx * 40, -dy * 40, modifiersFrom(static_cast<Uint16>(SDL_GetModState())));
        m_dirty = true;
        break;
    }
    case SDL_KEYDOWN:
    case SDL_KEYUP:
        handleKey(event);
        break;
    case SDL_TEXTINPUT:
        if (m_popup.page || !m_current)
            break;
        if (m_composing) {
            m_current->commitComposition(event.text.text);
            m_composing = false;
        } else
            m_current->insertText(event.text.text);
        m_dirty = true;
        break;
    case SDL_TEXTEDITING:
        if (m_popup.page || !m_current)
            break;
        if (event.edit.text[0]) {
            m_current->setComposition(event.edit.text, static_cast<unsigned>(std::max(event.edit.start, 0)));
            m_composing = true;
        } else if (m_composing) {
            m_current->cancelComposition();
            m_composing = false;
        }
        m_dirty = true;
        break;
    default:
        break;
    }
}

// Work that must not happen inside a callback or an event: closing the popup, answering pickers.
void Viewer::settle()
{
    if (m_hasPendingPick) {
        std::string value = m_pendingPick;
        m_hasPendingPick = false;
        m_pendingCancel = false;
        answerPopup(value);
    }
    if (m_pendingCancel) {
        m_pendingCancel = false;
        if (m_popup.page) {
            Page* owner = pageById(m_popup.owner);
            uint32_t id = m_popup.pickerId;
            closePopup();
            if (owner)
                owner->cancelPicker(id);
        }
    }
}

void Viewer::render()
{
    if (!m_current)
        return;
    Bitmap bitmap;
    if (!m_current->paint(bitmap))
        return;
    m_frame = bitmap.rgba;
    m_frameWidth = bitmap.width;
    m_frameHeight = bitmap.height;
    if (m_popup.page) {
        Bitmap popup;
        if (m_popup.page->paint(popup)) {
            int originX = static_cast<int>(m_popup.x * m_dpr), originY = static_cast<int>(m_popup.y * m_dpr);
            for (int row = 0; row < popup.height; ++row) {
                int destinationY = originY + row;
                if (destinationY < 0 || destinationY >= m_frameHeight)
                    continue;
                for (int column = 0; column < popup.width; ++column) {
                    int destinationX = originX + column;
                    if (destinationX < 0 || destinationX >= m_frameWidth)
                        continue;
                    std::memcpy(&m_frame[(static_cast<size_t>(destinationY) * m_frameWidth + destinationX) * 4], &popup.rgba[(static_cast<size_t>(row) * popup.width + column) * 4], 4);
                }
            }
        }
    }
    if (!m_texture || m_textureWidth != m_frameWidth || m_textureHeight != m_frameHeight) {
        if (m_texture)
            SDL_DestroyTexture(m_texture);
        m_texture = SDL_CreateTexture(m_renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, m_frameWidth, m_frameHeight);
        m_textureWidth = m_frameWidth;
        m_textureHeight = m_frameHeight;
    }
    if (!m_texture)
        return;
    SDL_UpdateTexture(m_texture, nullptr, m_frame.data(), m_frameWidth * 4);
    SDL_RenderClear(m_renderer);
    SDL_RenderCopy(m_renderer, m_texture, nullptr, nullptr);
    SDL_RenderPresent(m_renderer);
    m_dirty = false;
    ++m_frames;
}

bool Viewer::savePNG(const std::string& path)
{
    if (m_dirty || m_frame.empty())
        render();
    return Margen::writePNG(path.c_str(), m_frame.data(), m_frameWidth, m_frameHeight);
}

int Viewer::run()
{
    render();
    SDL_Event event;
    while (!m_quit) {
        if (SDL_WaitEventTimeout(&event, 100)) {
            do
                handleEvent(event);
            while (SDL_PollEvent(&event));
        }
        settle();
        if (m_dirty)
            render();
        if (m_options.exitAfterFrames >= 0 && m_frames >= m_options.exitAfterFrames)
            break;
    }
    return 0;
}

int Viewer::runScript(const std::string& script)
{
    auto pump = [&] {
        SDL_Event event;
        while (SDL_PollEvent(&event))
            handleEvent(event);
        settle();
        render();
    };
    pump();
    std::istringstream lines(script);
    std::string line;
    int status = 0;
    while (std::getline(lines, line) && !m_quit) {
        std::istringstream in(line);
        std::string command;
        in >> command;
        if (command.empty() || command[0] == '#')
            continue;
        std::string rest;
        std::getline(in >> std::ws, rest);
        std::istringstream args(rest);
        std::printf("> %s\n", line.c_str());

        auto push = [](SDL_Event& event) { SDL_PushEvent(&event); };
        SDL_Event event;
        SDL_zero(event);
        int a = 0, b = 0, c = 1;
        if (command == "size") {
            args >> a >> b;
            SDL_SetWindowSize(m_window, a, b);
            SDL_Delay(30);
            SDL_PumpEvents();
            // Some video drivers do not report the new size as an event; apply it directly as well.
            int width = 0, height = 0;
            SDL_GetWindowSize(m_window, &width, &height);
            resizeTo(width, height);
        } else if (command == "move") {
            args >> a >> b;
            event.type = SDL_MOUSEMOTION;
            event.motion.x = a;
            event.motion.y = b;
            push(event);
        } else if (command == "down" || command == "up" || command == "click") {
            args >> a >> b >> c;
            auto button = [&](Uint32 type) {
                SDL_Event e;
                SDL_zero(e);
                e.type = type;
                e.button.button = SDL_BUTTON_LEFT;
                e.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
                e.button.clicks = static_cast<Uint8>(c);
                e.button.x = a;
                e.button.y = b;
                SDL_PushEvent(&e);
            };
            if (command != "up")
                button(SDL_MOUSEBUTTONDOWN);
            if (command != "down")
                button(SDL_MOUSEBUTTONUP);
        } else if (command == "scroll") {
            double dy = 0;
            args >> dy;
            event.type = SDL_MOUSEWHEEL;
            event.wheel.preciseY = static_cast<float>(-dy / 40.0); // script: positive scrolls down
            event.wheel.y = static_cast<Sint32>(-dy / 40.0);
            event.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
            push(event);
        } else if (command == "text") {
            event.type = SDL_TEXTINPUT;
            std::snprintf(event.text.text, sizeof event.text.text, "%s", rest.c_str());
            push(event);
        } else if (command == "comp") {
            event.type = SDL_TEXTEDITING;
            std::snprintf(event.edit.text, sizeof event.edit.text, "%s", rest.c_str());
            event.edit.start = static_cast<Sint32>(rest.size());
            push(event);
        } else if (command == "key") {
            std::string name, flag;
            args >> name;
            Uint16 mod = 0;
            while (args >> flag) {
                if (flag == "ctrl")
                    mod |= KMOD_CTRL;
                else if (flag == "shift")
                    mod |= KMOD_SHIFT;
                else if (flag == "alt")
                    mod |= KMOD_ALT;
            }
            SDL_Keycode sym = SDL_GetKeyFromName(name.c_str());
            for (Uint32 type : { static_cast<Uint32>(SDL_KEYDOWN), static_cast<Uint32>(SDL_KEYUP) }) {
                SDL_Event e;
                SDL_zero(e);
                e.type = type;
                e.key.keysym.sym = sym;
                e.key.keysym.mod = mod;
                e.key.state = type == SDL_KEYDOWN ? SDL_PRESSED : SDL_RELEASED;
                SDL_PushEvent(&e);
            }
        } else if (command == "shot") {
            pump();
            std::string path = (std::filesystem::path(m_options.screenshotDir) / rest).string();
            if (!savePNG(path)) {
                std::fprintf(stderr, "margen-view: cannot write %s\n", path.c_str());
                status = 1;
            } else
                std::printf("shot %s %dx%d fnv1a=%016llx\n", path.c_str(), m_frameWidth, m_frameHeight, static_cast<unsigned long long>(fnv1a(m_frame.data(), m_frame.size())));
            continue;
        } else if (command == "hash") {
            pump();
            std::printf("hash %dx%d fnv1a=%016llx\n", m_frameWidth, m_frameHeight, static_cast<unsigned long long>(fnv1a(m_frame.data(), m_frame.size())));
            continue;
        } else if (command == "wait") {
            args >> a;
            SDL_Delay(static_cast<Uint32>(a));
        } else if (command == "quit") {
            break;
        } else {
            std::fprintf(stderr, "margen-view: unknown script command '%s'\n", command.c_str());
            status = 2;
        }
        pump();
    }
    return status;
}

// ---- Headless screenshot -------------------------------------------------------------------------

int screenshotMode(const Options& options)
{
    Engine& engine = toolEngine();
    Margen::setResourceProvider(makeFileProvider("", ""));
    auto page = engine.createPage("main", options.width, options.height, options.dpr);
    if (!page) {
        std::fprintf(stderr, "margen-view: cannot create a page\n");
        return 1;
    }
    page->setMediaFeatures(options.media);
    std::string content;
    std::string absolute = std::filesystem::absolute(options.input).string();
    if (!readFile(absolute, content)) {
        std::fprintf(stderr, "margen-view: cannot read %s\n", options.input.c_str());
        return 2;
    }
    if (!page->loadHTML(content, "file://" + absolute, mimeTypeForPath(absolute))) {
        std::fprintf(stderr, "margen-view: cannot load %s\n", options.input.c_str());
        return 1;
    }
    if (options.seek >= 0)
        page->seekAnimations(options.seek);
    Bitmap bitmap;
    if (!page->paint(bitmap)) {
        std::fprintf(stderr, "margen-view: cannot paint\n");
        return 1;
    }
    if (!Margen::writePNG(options.screenshot.c_str(), bitmap.rgba.data(), bitmap.width, bitmap.height)) {
        std::fprintf(stderr, "margen-view: cannot write %s\n", options.screenshot.c_str());
        return 1;
    }
    std::printf("margen-view: wrote %s (%dx%d) fnv1a=%016llx\n", options.screenshot.c_str(), bitmap.width, bitmap.height, static_cast<unsigned long long>(fnv1a(bitmap.rgba.data(), bitmap.rgba.size())));
    return 0;
}

void usage()
{
    std::fprintf(stderr,
        "usage: margen-view [--size WxH] [--dpr N] [--dark] [--print] [--reduce-motion] page.html\n"
        "       margen-view --screenshot out.png [--size WxH] [--dpr N] [--seek MS] page.html   (headless)\n"
        "       margen-view --events script.txt [--screenshot-dir DIR] page.html                (scripted window)\n");
}

} // namespace

int main(int argc, char** argv)
{
    Options options;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto value = [&]() -> const char* { return i + 1 < argc ? argv[++i] : nullptr; };
        if (arg == "--size") {
            const char* v = value();
            if (!v || !parseSize(v, options.width, options.height)) {
                std::fprintf(stderr, "bad --size\n");
                return 2;
            }
        } else if (arg == "--dpr") {
            const char* v = value();
            options.dpr = v ? static_cast<float>(std::atof(v)) : 1.0f;
            if (options.dpr <= 0)
                options.dpr = 1.0f;
        } else if (arg == "--screenshot") {
            const char* v = value();
            options.screenshot = v ? v : "";
        } else if (arg == "--events") {
            const char* v = value();
            options.events = v ? v : "";
        } else if (arg == "--screenshot-dir") {
            const char* v = value();
            options.screenshotDir = v ? v : ".";
        } else if (arg == "--seek") {
            const char* v = value();
            options.seek = v ? std::atof(v) : -1;
        } else if (arg == "--exit-after-frames") {
            const char* v = value();
            options.exitAfterFrames = v ? std::atoi(v) : -1;
        } else if (arg == "--dark")
            options.media.colorScheme = MediaFeatures::ColorScheme::Dark;
        else if (arg == "--print")
            options.media.mediaType = MediaFeatures::MediaType::Print;
        else if (arg == "--reduce-motion")
            options.media.reducedMotion = true;
        else if (arg == "-h" || arg == "--help") {
            usage();
            return 0;
        } else if (options.input.empty())
            options.input = arg;
        else {
            usage();
            return 2;
        }
    }
    if (options.input.empty()) {
        usage();
        return 2;
    }

    if (!options.screenshot.empty())
        return screenshotMode(options);

    Engine& engine = toolEngine();
    Margen::setResourceProvider(makeFileProvider("", ""));
    int status = 0;
    {
        Viewer viewer(engine, options);
        if (!viewer.open())
            return 1;
        if (!options.events.empty()) {
            std::string script;
            if (!readFile(options.events, script)) {
                std::fprintf(stderr, "margen-view: cannot read %s\n", options.events.c_str());
                return 2;
            }
            status = viewer.runScript(script);
        } else
            status = viewer.run();
        gViewer = nullptr;
    }
    SDL_Quit();
    return status;
}
