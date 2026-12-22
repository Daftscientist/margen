// SPDX-License-Identifier: MIT OR Apache-2.0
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
// everything else is ignored with a message.
//
// The viewer is a webview with the interface users know from the web: select popups, a colour picker, date and
// time pickers, a file chooser and a context menu (popups.h; each is a small Margen page rendered by the
// engine itself and composited over the frame), standard cursors, and page scrolling with Space, Shift+Space,
// PageUp/PageDown, Home/End and the arrow keys when no field has the keyboard.
//
// Event script, one command per line (# starts a comment):
//   size W H | move X Y | down X Y | up X Y | click X Y [COUNT] [ctrl] [shift] | rclick X Y
//   drag X1 Y1 X2 Y2 | scroll DY (at the last pointer position) | text STRING | comp STRING
//   key NAME [ctrl] [shift] [alt]   (NAME: SDL names or DOM names such as ArrowDown, Enter, Escape, Space, a)
//   shot FILE.png | hash | pos (prints the page scroll position) | cursor (prints the last cursor type)
//   focused (prints the id of the focused element) | pick TYPE VALUE|- X Y W H [MIN MAX STEP] (opens a date/time popup)
//   wait MS | quit
// MARGEN_VIEW_NOW=YYYY-MM-DDTHH:MM fixes the clock of the date pickers, MARGEN_VIEW_FILE_DIR the folder
// the file chooser starts in (the default is the folder of the shown document).

#include "FileProvider.h"
#include "MargenResources.h"
#include "PngWriter.h"
#include "RenderPage.h"
#include "popups.h"
#include "view_support.h"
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
namespace MV = MargenView;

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
    std::unique_ptr<MV::Popup> logic;
    std::unique_ptr<Page> page;
    PageId owner { 0 };
    uint32_t pickerId { 0 };
    bool menu { false };
    std::string linkUrl; // context menu: the link under the pointer
};

// WebCore's Cursor::Type values (platform/Cursor.h, PlatformCursorType) that the viewer maps to SDL cursors.
enum CursorType { CursorCross = 2, CursorHand = 3, CursorIBeam = 4, CursorWait = 5, CursorEastResize = 7, CursorNorthResize = 8, CursorNorthEastResize = 9, CursorNorthWestResize = 10,
    CursorSouthResize = 11, CursorSouthEastResize = 12, CursorSouthWestResize = 13, CursorWestResize = 14, CursorNorthSouthResize = 15, CursorEastWestResize = 16,
    CursorNorthEastSouthWestResize = 17, CursorNorthWestSouthEastResize = 18, CursorColumnResize = 19, CursorRowResize = 20, CursorMiddlePanning = 21, CursorWestPanning = 29,
    CursorMove = 30, CursorVerticalText = 31, CursorCell = 32, CursorProgress = 35, CursorNoDrop = 36, CursorNotAllowed = 39, CursorGrab = 42, CursorGrabbing = 43 };

SDL_SystemCursor systemCursorFor(int type)
{
    switch (type) {
    case CursorCross:
    case CursorCell: return SDL_SYSTEM_CURSOR_CROSSHAIR;
    case CursorHand:
    case CursorGrab:
    case CursorGrabbing: return SDL_SYSTEM_CURSOR_HAND;
    case CursorIBeam:
    case CursorVerticalText: return SDL_SYSTEM_CURSOR_IBEAM;
    case CursorWait: return SDL_SYSTEM_CURSOR_WAIT;
    case CursorProgress: return SDL_SYSTEM_CURSOR_WAITARROW;
    case CursorEastResize:
    case CursorWestResize:
    case CursorEastWestResize:
    case CursorColumnResize: return SDL_SYSTEM_CURSOR_SIZEWE;
    case CursorNorthResize:
    case CursorSouthResize:
    case CursorNorthSouthResize:
    case CursorRowResize: return SDL_SYSTEM_CURSOR_SIZENS;
    case CursorNorthEastResize:
    case CursorSouthWestResize:
    case CursorNorthEastSouthWestResize: return SDL_SYSTEM_CURSOR_SIZENESW;
    case CursorNorthWestResize:
    case CursorSouthEastResize:
    case CursorNorthWestSouthEastResize: return SDL_SYSTEM_CURSOR_SIZENWSE;
    case CursorMove: return SDL_SYSTEM_CURSOR_SIZEALL;
    case CursorNoDrop:
    case CursorNotAllowed: return SDL_SYSTEM_CURSOR_NO;
    default:
        if (type >= CursorMiddlePanning && type <= CursorWestPanning)
            return SDL_SYSTEM_CURSOR_SIZEALL;
        return SDL_SYSTEM_CURSOR_ARROW;
    }
}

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
    void onCursorChange(PageId, int type);
    void onFocusChange(PageId, bool textInput, int x, int y, int width, int height);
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
    MV::Env makeEnv(MV::Rect anchor);
    std::string fileDirectory() const;
    void startPopup(std::unique_ptr<MV::Popup>, PageId owner, uint32_t pickerId, bool menu);
    void refreshPopup();
    void finishPopup();
    void closePopup();
    void openContextMenu(int x, int y);
    void runMenuAction(Page& owner, const std::string& action, const std::string& linkUrl);
    void setCursor(SDL_SystemCursor);
    void scrollByKey(const std::string& key, unsigned modifiers);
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
    int m_pageCursor { 1 };     // the last cursor type the page asked for (Cursor::Type)
    int m_lastCursorReport { 0 };
    std::map<PageId, std::string> m_urls;
    std::string m_fileDirectory;
    MV::Rect m_focusRect;       // the focused element, window coordinates
};

Viewer* gViewer = nullptr;

void hostNavigate(void*, const NavigationRequest* request) { gViewer->onNavigate(*request); }
void hostInvalidate(void*, PageId, int, int, int, int) { gViewer->onInvalidate(); }
void hostCursor(void*, PageId page, int type) { gViewer->onCursorChange(page, type); }
void hostFocus(void*, PageId page, bool textInput, int x, int y, int w, int h) { gViewer->onFocusChange(page, textInput, x, y, w, h); }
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
    m_urls[page.id()] = url;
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
    MV::setPopupClock(SDL_GetTicks);
    return true;
}

void Viewer::onNavigate(const NavigationRequest& request)
{
    if (m_popup.page && request.page == m_popup.page->id())
        return; // popups have no links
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

void Viewer::setCursor(SDL_SystemCursor system)
{
    auto found = m_cursors.find(system);
    if (found == m_cursors.end())
        found = m_cursors.emplace(system, SDL_CreateSystemCursor(system)).first;
    if (found->second)
        SDL_SetCursor(found->second);
}

void Viewer::onCursorChange(PageId page, int type)
{
    if (m_popup.page && page == m_popup.page->id())
        return;
    m_pageCursor = type;
    m_lastCursorReport = type;
    if (m_popup.logic && m_popup.logic->rect.contains(m_mouseX, m_mouseY))
        return; // the popup owns the pointer
    setCursor(systemCursorFor(type));
}

void Viewer::onFocusChange(PageId page, bool textInput, int x, int y, int width, int height)
{
    if (m_popup.page && page == m_popup.page->id())
        return;
    m_textInput = textInput;
    m_focusRect = { x, y, width, height };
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

std::string Viewer::fileDirectory() const
{
    if (const char* fixed = std::getenv("MARGEN_VIEW_FILE_DIR"))
        return fixed;
    if (!m_fileDirectory.empty())
        return m_fileDirectory;
    return std::filesystem::absolute(m_options.input).parent_path().string();
}

MV::Env Viewer::makeEnv(MV::Rect anchor)
{
    MV::Env env;
    env.viewWidth = m_width;
    env.viewHeight = m_height;
    env.anchor = anchor;
    env.measure = [this](const std::vector<std::string>& texts, const std::string& css) { return MV::measureTexts(m_engine, texts, css); };
    env.startDirectory = fileDirectory();
    return env;
}

void Viewer::onPicker(const PickerRequest& request)
{
    Page* owner = pageById(request.page);
    if (!owner)
        return;
    if (m_popup.logic) {
        owner->cancelPicker(request.id); // one popup at a time
        return;
    }
    MV::Rect anchor { static_cast<int>(request.x), static_cast<int>(request.y), static_cast<int>(request.width), static_cast<int>(request.height) };
    MV::Env env = makeEnv(anchor);
    std::unique_ptr<MV::Popup> popup;
    switch (request.kind) {
    case PickerKind::Select: popup = MV::makeSelectPopup(request, env); break;
    case PickerKind::Color: popup = MV::makeColorPopup(request, env); break;
    case PickerKind::DateTime: popup = MV::makeDateTimePopup(request, env); break;
    case PickerKind::File: popup = MV::makeFilePopup(request, env); break;
    }
    if (!popup) {
        owner->cancelPicker(request.id);
        return;
    }
    startPopup(std::move(popup), request.page, request.id, false);
}

void Viewer::startPopup(std::unique_ptr<MV::Popup> popup, PageId owner, uint32_t pickerId, bool menu)
{
    auto page = m_engine.createPage("margen-popup", popup->rect.w, popup->rect.h, m_dpr);
    if (!page) {
        if (Page* p = pageById(owner); p && !menu)
            p->cancelPicker(pickerId);
        return;
    }
    configurePage(*page, m_options);
    m_popup.logic = std::move(popup);
    m_popup.page = std::move(page);
    m_popup.owner = owner;
    m_popup.pickerId = pickerId;
    m_popup.menu = menu;
    refreshPopup();
    setCursor(SDL_SYSTEM_CURSOR_ARROW);
}

void Viewer::refreshPopup()
{
    if (!m_popup.logic || !m_popup.page)
        return;
    if (m_popup.logic->takeDirty()) {
        m_popup.page->loadHTML(m_popup.logic->html(), "margen-popup:///", "text/html");
        m_dirty = true;
    }
}

void Viewer::closePopup()
{
    m_popup.page.reset();
    m_popup.logic.reset();
    m_popup.pickerId = 0;
    m_popup.menu = false;
    m_popup.linkUrl.clear();
    setCursor(systemCursorFor(m_pageCursor));
    m_dirty = true;
}

void Viewer::finishPopup()
{
    Page* owner = pageById(m_popup.owner);
    uint32_t id = m_popup.pickerId;
    bool menu = m_popup.menu;
    bool chosen = m_popup.logic->state() == MV::Popup::State::Chosen;
    std::string value = m_popup.logic->value();
    int index = m_popup.logic->index();
    std::vector<std::string> paths = m_popup.logic->paths();
    std::string linkUrl = m_popup.linkUrl;
    closePopup();
    if (!owner)
        return;
    if (menu) {
        if (chosen)
            runMenuAction(*owner, value, linkUrl);
        return;
    }
    if (!chosen) {
        owner->cancelPicker(id);
        return;
    }
    if (!paths.empty()) {
        m_fileDirectory = std::filesystem::path(paths.front()).parent_path().string();
    }
    PickerResult result;
    result.value = value.c_str();
    result.index = index;
    result.paths = std::move(paths);
    owner->completePicker(id, result);
}

void Viewer::runMenuAction(Page& owner, const std::string& action, const std::string& linkUrl)
{
    if (action == "copy")
        owner.copy();
    else if (action == "cut")
        owner.cut();
    else if (action == "paste")
        owner.paste();
    else if (action == "selectAll")
        owner.selectAll();
    else if (action == "copyLink")
        onClipboardWrite(linkUrl.c_str());
    else if (action == "openLink") {
        NavigationRequest request;
        request.page = owner.id();
        request.url = linkUrl.c_str();
        request.target = "_self";
        request.button = MouseButton::Left;
        request.userInitiated = true;
        onNavigate(request);
    }
    m_dirty = true;
}

void Viewer::openContextMenu(int x, int y)
{
    if (!m_current)
        return;
    // Refresh the cursor under the pointer; a click into an unfocused text field focuses it (as in a browser).
    m_current->mouseEvent(MouseAction::Move, x, y);
    if (m_current->selectedText().empty() && m_lastCursorReport == CursorIBeam) {
        m_current->mouseEvent(MouseAction::Down, x, y, MouseButton::Left, 0, 1);
        m_current->mouseEvent(MouseAction::Up, x, y, MouseButton::Left, 0, 1);
    }
    std::string link = MV::linkAt(*m_current, m_urls[m_current->id()], x, y);
    bool selection = !m_current->selectedText().empty();
    bool paste = m_textInput && clipboardText() != nullptr;
    std::vector<MV::MenuItem> items;
    if (!link.empty()) {
        items.push_back({ "Open link", "openLink", "", true, false });
        items.push_back({ "Copy link address", "copyLink", "", true, false });
        items.push_back({ "", "", "", true, true });
    }
    items.push_back({ "Copy", "copy", "Ctrl+C", selection, false });
    items.push_back({ "Cut", "cut", "Ctrl+X", selection && m_textInput, false });
    items.push_back({ "Paste", "paste", "Ctrl+V", paste, false });
    items.push_back({ "", "", "", true, true });
    items.push_back({ "Select all", "selectAll", "Ctrl+A", true, false });
    startPopup(MV::makeContextMenu(std::move(items), makeEnv({ x, y, 0, 0 })), m_current->id(), 0, true);
    m_popup.linkUrl = link;
}

void Viewer::scrollByKey(const std::string& key, unsigned modifiers)
{
    if (!m_current || (modifiers & (ModCtrl | ModAlt | ModMeta)))
        return;
    bool shift = modifiers & ModShift;
    double x = 0, y = 0;
    m_current->scrollPosition(x, y);
    double page = std::max(40.0, m_height * 0.875), line = 40;
    double nx = x, ny = y;
    if (key == " ")
        ny += shift ? -page : page;
    else if (shift)
        return;
    else if (key == "PageDown")
        ny += page;
    else if (key == "PageUp")
        ny -= page;
    else if (key == "Home")
        ny = 0;
    else if (key == "End")
        ny = 1e7;
    else if (key == "ArrowDown")
        ny += line;
    else if (key == "ArrowUp")
        ny -= line;
    else if (key == "ArrowRight")
        nx += line;
    else if (key == "ArrowLeft")
        nx -= line;
    else
        return;
    m_current->scrollTo(std::max(nx, 0.0), std::max(ny, 0.0));
    m_dirty = true;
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
    if (m_popup.logic)
        m_popup.logic->requestCancel(); // a popup does not survive a resize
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
    case SDLK_F4: return "F4";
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

    const char* name = namedKey(sym);
    std::string key;
    if (name)
        key = name;
    else if ((modifiers & (ModCtrl | ModMeta)) && sym > 0 && sym < 128 && std::isalnum(sym))
        key = std::string(1, static_cast<char>(std::tolower(sym)));

    if (m_popup.logic) {
        // Popups get named keys here and typed characters (including the space) through text input.
        if (down && !key.empty())
            m_popup.logic->key(key, modifiers);
        return;
    }
    if (!m_current)
        return;
    if (key.empty() && sym == SDLK_SPACE && !m_textInput)
        key = " "; // activates buttons and checkboxes; in a text field the text-input event types the space
    if (key.empty())
        return;
    if (m_composing)
        return; // the input method owns the keyboard during a composition
    // Alt+Down or F4 on a focused control opens its picker (date and time inputs have no visible indicator).
    if (down && (key == "F4" || (key == "ArrowDown" && (modifiers & ModAlt)))) {
        std::string focused = m_current->focusedElementId();
        if (focused.empty() && m_focusRect.w > 0)
            focused = MV::controlIdAt(*m_current, m_focusRect.x + m_focusRect.w / 2, m_focusRect.y + m_focusRect.h / 2);
        if (!focused.empty() && m_current->showPicker(focused))
            return;
    }
    bool handled = m_current->keyEvent(down ? KeyAction::Down : KeyAction::Up, key, "", modifiers);
    // Nothing used the key and no field has the keyboard: it scrolls the page.
    if (down && !handled && !m_textInput)
        scrollByKey(key, modifiers);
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

    if (m_popup.logic) {
        const MV::Rect& rect = m_popup.logic->rect;
        bool inside = rect.contains(x, y);
        bool capturing = m_popup.logic->capturing();
        if (action == MouseAction::Down && !inside && !capturing)
            m_popup.logic->requestCancel(); // a click outside closes the popup (and is not passed on)
        else if ((inside || capturing) && button == MouseButton::Left)
            m_popup.logic->mouse(action, x - rect.x, y - rect.y, modifiers, clickCount);
        SDL_SystemCursor cursor = SDL_SYSTEM_CURSOR_ARROW;
        if (inside) {
            MV::PopupCursor kind = m_popup.logic->cursorAt(x - rect.x, y - rect.y);
            cursor = kind == MV::PopupCursor::Hand ? SDL_SYSTEM_CURSOR_HAND : kind == MV::PopupCursor::IBeam ? SDL_SYSTEM_CURSOR_IBEAM : SDL_SYSTEM_CURSOR_ARROW;
        }
        setCursor(cursor);
        m_dirty = true;
        return;
    }
    if (button == MouseButton::Right && action != MouseAction::Move) {
        if (action == MouseAction::Down)
            openContextMenu(x, y);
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
        if (!m_current)
            break;
        double dx = event.wheel.preciseX, dy = event.wheel.preciseY;
        if (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
            dx = -dx;
            dy = -dy;
        }
        if (m_popup.logic) {
            // The wheel over a popup scrolls the popup only; elsewhere it does nothing while a popup is open.
            const MV::Rect& rect = m_popup.logic->rect;
            if (rect.contains(m_mouseX, m_mouseY))
                m_popup.logic->wheel(m_mouseX - rect.x, m_mouseY - rect.y, -dy * 40);
            m_dirty = true;
            break;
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
        if (m_popup.logic) {
            m_popup.logic->text(event.text.text);
            m_dirty = true;
            break;
        }
        if (!m_current)
            break;
        if (m_composing) {
            m_current->commitComposition(event.text.text);
            m_composing = false;
        } else
            m_current->insertText(event.text.text);
        m_dirty = true;
        break;
    case SDL_TEXTEDITING:
        if (m_popup.logic || !m_current)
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

// Work that must not happen inside a callback or an event: closing popups, answering pickers, regenerating
// the popup page after its state changed.
void Viewer::settle()
{
    if (!m_popup.logic)
        return;
    if (m_popup.logic->state() != MV::Popup::State::Open)
        finishPopup();
    else
        refreshPopup();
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
    if (m_popup.page && m_popup.logic) {
        Bitmap popup;
        if (m_popup.page->paint(popup)) {
            int originX = static_cast<int>(m_popup.logic->rect.x * m_dpr), originY = static_cast<int>(m_popup.logic->rect.y * m_dpr);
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
        } else if (command == "down" || command == "up" || command == "click" || command == "rclick") {
            args >> a >> b;
            std::string flag;
            Uint16 mod = 0;
            while (args >> flag) {
                if (flag == "ctrl")
                    mod |= KMOD_CTRL;
                else if (flag == "shift")
                    mod |= KMOD_SHIFT;
                else if (flag == "alt")
                    mod |= KMOD_ALT;
                else
                    c = std::atoi(flag.c_str());
            }
            SDL_SetModState(static_cast<SDL_Keymod>(mod));
            // A pointer move first, as a real pointer would, so hover and the cursor are current.
            SDL_Event motion;
            SDL_zero(motion);
            motion.type = SDL_MOUSEMOTION;
            motion.motion.x = a;
            motion.motion.y = b;
            SDL_PushEvent(&motion);
            Uint8 which = command == "rclick" ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
            auto button = [&](Uint32 type) {
                SDL_Event e;
                SDL_zero(e);
                e.type = type;
                e.button.button = which;
                e.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
                e.button.clicks = static_cast<Uint8>(c);
                e.button.x = a;
                e.button.y = b;
                SDL_PushEvent(&e);
            };
            if (command != "up")
                button(SDL_MOUSEBUTTONDOWN);
            if (command != "down" && command != "rclick")
                button(SDL_MOUSEBUTTONUP);
            if (command == "rclick")
                button(SDL_MOUSEBUTTONUP);
        } else if (command == "drag") {
            int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
            args >> x1 >> y1 >> x2 >> y2;
            auto motion = [&](int x, int y) {
                SDL_Event e;
                SDL_zero(e);
                e.type = SDL_MOUSEMOTION;
                e.motion.x = x;
                e.motion.y = y;
                SDL_PushEvent(&e);
            };
            auto button = [&](Uint32 type, int x, int y) {
                SDL_Event e;
                SDL_zero(e);
                e.type = type;
                e.button.button = SDL_BUTTON_LEFT;
                e.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
                e.button.clicks = 1;
                e.button.x = x;
                e.button.y = y;
                SDL_PushEvent(&e);
            };
            motion(x1, y1);
            button(SDL_MOUSEBUTTONDOWN, x1, y1);
            for (int step = 1; step <= 8; ++step)
                motion(x1 + (x2 - x1) * step / 8, y1 + (y2 - y1) * step / 8);
            button(SDL_MOUSEBUTTONUP, x2, y2);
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
            static const std::map<std::string, std::string> aliases { { "ArrowUp", "Up" }, { "ArrowDown", "Down" }, { "ArrowLeft", "Left" }, { "ArrowRight", "Right" }, { "Enter", "Return" },
                { "Esc", "Escape" } };
            auto alias = aliases.find(name);
            SDL_Keycode sym = SDL_GetKeyFromName(alias != aliases.end() ? alias->second.c_str() : name.c_str());
            SDL_SetModState(static_cast<SDL_Keymod>(mod));
            auto keyEvent = [&](Uint32 type) {
                SDL_Event e;
                SDL_zero(e);
                e.type = type;
                e.key.keysym.sym = sym;
                e.key.keysym.mod = mod;
                e.key.state = type == SDL_KEYDOWN ? SDL_PRESSED : SDL_RELEASED;
                SDL_PushEvent(&e);
            };
            keyEvent(SDL_KEYDOWN);
            if (sym == SDLK_SPACE && !(mod & (KMOD_CTRL | KMOD_ALT))) { // SDL also reports the typed space
                event.type = SDL_TEXTINPUT;
                std::snprintf(event.text.text, sizeof event.text.text, " ");
                push(event);
            }
            keyEvent(SDL_KEYUP);
        } else if (command == "shot") {
            pump();
            std::string path = (std::filesystem::path(m_options.screenshotDir) / rest).string();
            if (!savePNG(path)) {
                std::fprintf(stderr, "margen-view: cannot write %s\n", path.c_str());
                status = 1;
            } else
                std::printf("shot %s %dx%d fnv1a=%016llx\n", path.c_str(), m_frameWidth, m_frameHeight, static_cast<unsigned long long>(fnv1a(m_frame.data(), m_frame.size())));
            continue;
        } else if (command == "pos") {
            pump();
            double sx = 0, sy = 0;
            if (m_current)
                m_current->scrollPosition(sx, sy);
            std::printf("pos %g %g\n", sx, sy);
            continue;
        } else if (command == "pick") {
            // Test hook: open a date/time popup as if the engine had asked for it, without needing an input in
            // the page (the engine raises the same request for date, time, datetime-local, month and week
            // inputs). pick TYPE VALUE|- X Y W H [MIN MAX STEP]
            std::string type, value;
            int px = 0, py = 0, pw = 0, ph = 0;
            double minimum = 0, maximum = 0, step = 0;
            args >> type >> value >> px >> py >> pw >> ph >> minimum >> maximum >> step;
            if (value == "-")
                value.clear();
            if (!args.fail() || args.eof()) {
                if (!(minimum || maximum))
                    minimum = -1e15, maximum = 1e15;
                PickerRequest request;
                request.page = m_current ? m_current->id() : 0;
                request.id = 9999;
                request.kind = PickerKind::DateTime;
                request.x = px;
                request.y = py;
                request.width = pw;
                request.height = ph;
                request.inputType = type.c_str();
                request.value = value.c_str();
                request.minimum = minimum;
                request.maximum = maximum;
                request.step = step;
                onPicker(request);
            }
        } else if (command == "focused") {
            pump();
            std::printf("focused '%s'\n", m_current ? m_current->focusedElementId().c_str() : "");
            continue;
        } else if (command == "cursor") {
            pump();
            std::printf("cursor %d\n", m_lastCursorReport);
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
        SDL_SetModState(KMOD_NONE);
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
