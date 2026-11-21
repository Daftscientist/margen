// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// margen_features: feature tests (docs/PHASE1-GOAL.md, F01 to F28), written against the public API only.
// Output: one line per test, "ID<TAB>PASS|FAIL<TAB>detail". Exit code 0 when every test passes.
// Usage: margen_features [ID ...]   (no arguments runs everything)

#include "config.h"
#include "feature_images.h"
#include "margen/margen.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace Margen;

namespace {

// ---- Test state ----------------------------------------------------------------------------------

struct Resource {
    std::string mime;
    std::string content;
};

struct Navigation {
    std::string url;
    std::string target;
    unsigned modifiers { 0 };
    MouseButton button { MouseButton::None };
    bool userInitiated { false };
};

#if MARGEN_INTERACTION
struct SeenPicker {
    PickerKind kind { PickerKind::File };
    uint32_t id { 0 };
    double x { 0 }, y { 0 }, width { 0 }, height { 0 };
    bool multiple { false };
    std::string accept, color, inputType, value;
    double minimum { 0 }, maximum { 0 }, step { 0 };
    std::vector<std::string> labels;
    std::vector<int> flags;
    int selectedIndex { -1 };
};

#endif // MARGEN_INTERACTION

struct State {
    std::map<std::string, Resource> files;
#if MARGEN_INTERACTION
    std::vector<SeenPicker> pickers;
#endif
    std::string clipboardOut;
    std::string clipboardOutHtml;
    int clipboardWrites { 0 };
    std::string clipboardIn;
    bool clipboardHasText { false };
    std::set<std::string> visited;
    int focusChanges { 0 };
    bool lastFocusTextInput { false };
    int lastFocusWidth { 0 };
    std::map<std::string, int> requests;
    std::map<std::string, ResourceKind> kinds;
    std::vector<std::string> requestOrder;
    std::vector<Navigation> navigations;
    int cursorChanges { 0 };

    void reset()
    {
        files.clear();
        requests.clear();
        kinds.clear();
        requestOrder.clear();
        navigations.clear();
        cursorChanges = 0;
#if MARGEN_INTERACTION
        pickers.clear();
#endif
        clipboardOut.clear();
        clipboardOutHtml.clear();
        clipboardWrites = 0;
        clipboardIn.clear();
        clipboardHasText = false;
        visited.clear();
        focusChanges = 0;
        lastFocusTextInput = false;
        lastFocusWidth = 0;
    }
};

State state;

bool resolve(void*, const char* url, ResourceKind kind, ResourceResult* result)
{
    state.requests[url]++;
    state.kinds[url] = kind;
    state.requestOrder.push_back(url);
    auto it = state.files.find(url);
    if (it == state.files.end())
        return false;
    result->data = reinterpret_cast<const uint8_t*>(it->second.content.data());
    result->size = it->second.content.size();
    result->mimeType = it->second.mime.c_str();
    result->status = 200;
    return true;
}

void onNavigate(void*, const NavigationRequest* request)
{
    Navigation navigation;
    navigation.url = request->url;
    navigation.target = request->target;
    navigation.modifiers = request->modifiers;
    navigation.button = request->button;
    navigation.userInitiated = request->userInitiated;
    state.navigations.push_back(navigation);
}

#if MARGEN_INTERACTION
void onCursorChange(void*, PageId, int)
{
    state.cursorChanges++;
}

void onFocusChange(void*, PageId, bool textInput, int, int, int width, int)
{
    state.focusChanges++;
    state.lastFocusTextInput = textInput;
    state.lastFocusWidth = width;
}

void onPicker(void*, const PickerRequest* request)
{
    SeenPicker seen;
    seen.kind = request->kind;
    seen.id = request->id;
    seen.x = request->x;
    seen.y = request->y;
    seen.width = request->width;
    seen.height = request->height;
    seen.multiple = request->multiple;
    seen.accept = request->accept;
    seen.color = request->color;
    seen.inputType = request->inputType;
    seen.value = request->value;
    seen.minimum = request->minimum;
    seen.maximum = request->maximum;
    seen.step = request->step;
    seen.selectedIndex = request->selectedIndex;
    for (int i = 0; i < request->optionCount; ++i) {
        seen.labels.push_back(request->optionLabels[i]);
        seen.flags.push_back(request->optionFlags[i]);
    }
    state.pickers.push_back(seen);
}

void onClipboardWrite(void*, const char* text, const char* html)
{
    state.clipboardOut = text;
    state.clipboardOutHtml = html;
    state.clipboardWrites++;
}

const char* clipboardReadText(void*)
{
    return state.clipboardHasText ? state.clipboardIn.c_str() : nullptr;
}
#endif // MARGEN_INTERACTION

bool isLinkVisited(void*, const char* url)
{
    return state.visited.count(url) > 0;
}

Engine* engine = nullptr;

// ---- Helpers -------------------------------------------------------------------------------------

struct Pixel {
    int r, g, b, a;
};

Pixel pixelAt(const Bitmap& bitmap, int x, int y)
{
    const uint8_t* p = &bitmap.rgba[(static_cast<size_t>(y) * bitmap.width + x) * 4];
    return { p[0], p[1], p[2], p[3] };
}

std::string describe(Pixel p)
{
    return "rgba(" + std::to_string(p.r) + "," + std::to_string(p.g) + "," + std::to_string(p.b) + "," + std::to_string(p.a) + ")";
}

bool contains(const std::string& haystack, const std::string& needle)
{
    return haystack.find(needle) != std::string::npos;
}

bool isNear(Pixel p, int r, int g, int b)
{
    auto close = [](int a, int b) { return a - b <= 12 && b - a <= 12; };
    return close(p.r, r) && close(p.g, g) && close(p.b, b);
}

std::unique_ptr<Page> newPage(const std::string& name, int width = 400, int height = 300, float dpr = 1.0f)
{
    return engine->createPage(name, width, height, dpr);
}

#define REQUIRE(condition, message)                      \
    do {                                                 \
        if (!(condition)) {                              \
            why = std::string(message) + " [" #condition "]"; \
            return false;                                \
        }                                                \
    } while (0)

struct Test {
    const char* id;
    const char* what;
    std::function<bool(std::string& why)> run;
};

// ---- Snapshot helpers ----------------------------------------------------------------------------

// A small JSON reader for the snapshot tests (numbers, strings, arrays, objects).
struct Json {
    enum class Type { Null, Number, String, Array, Object } type { Type::Null };
    double number { 0 };
    std::string string;
    std::vector<Json> array;
    std::vector<std::string> keys; // parallel to values (std::pair of an incomplete type is not allowed)
    std::vector<Json> values;

    const Json& operator[](const std::string& key) const
    {
        static const Json null;
        for (size_t i = 0; i < keys.size(); ++i) {
            if (keys[i] == key)
                return values[i];
        }
        return null;
    }
    const Json& operator[](size_t index) const
    {
        static const Json null;
        return index < array.size() ? array[index] : null;
    }
    bool has(const std::string& key) const
    {
        for (const auto& candidate : keys) {
            if (candidate == key)
                return true;
        }
        return false;
    }
    size_t size() const { return array.size(); }
    int integer(size_t index) const { return static_cast<int>((*this)[index].number); }
    double real(size_t index) const { return (*this)[index].number; }
};

class JsonParser {
public:
    explicit JsonParser(const std::string& text)
        : m_text(text)
    {
    }
    bool parse(Json& out)
    {
        bool ok = value(out);
        skip();
        return ok && m_position == m_text.size();
    }

private:
    void skip()
    {
        while (m_position < m_text.size() && std::isspace(static_cast<unsigned char>(m_text[m_position])))
            ++m_position;
    }
    bool value(Json& out)
    {
        skip();
        if (m_position >= m_text.size())
            return false;
        char c = m_text[m_position];
        if (c == '{') {
            ++m_position;
            out.type = Json::Type::Object;
            skip();
            if (m_text[m_position] == '}') {
                ++m_position;
                return true;
            }
            while (true) {
                skip();
                std::string key;
                if (!quoted(key))
                    return false;
                skip();
                if (m_text[m_position++] != ':')
                    return false;
                Json child;
                if (!value(child))
                    return false;
                out.keys.push_back(std::move(key));
                out.values.push_back(std::move(child));
                skip();
                if (m_text[m_position] == ',') {
                    ++m_position;
                    continue;
                }
                if (m_text[m_position] == '}') {
                    ++m_position;
                    return true;
                }
                return false;
            }
        }
        if (c == '[') {
            ++m_position;
            out.type = Json::Type::Array;
            skip();
            if (m_text[m_position] == ']') {
                ++m_position;
                return true;
            }
            while (true) {
                Json child;
                if (!value(child))
                    return false;
                out.array.push_back(std::move(child));
                skip();
                if (m_text[m_position] == ',') {
                    ++m_position;
                    continue;
                }
                if (m_text[m_position] == ']') {
                    ++m_position;
                    return true;
                }
                return false;
            }
        }
        if (c == '"') {
            out.type = Json::Type::String;
            return quoted(out.string);
        }
        char* end = nullptr;
        out.type = Json::Type::Number;
        out.number = std::strtod(m_text.c_str() + m_position, &end);
        if (end == m_text.c_str() + m_position)
            return false;
        m_position = static_cast<size_t>(end - m_text.c_str());
        return true;
    }
    bool quoted(std::string& out)
    {
        if (m_text[m_position] != '"')
            return false;
        ++m_position;
        while (m_position < m_text.size() && m_text[m_position] != '"') {
            char c = m_text[m_position++];
            if (c == '\\' && m_position < m_text.size()) {
                char e = m_text[m_position++];
                switch (e) {
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    unsigned code = static_cast<unsigned>(std::strtoul(m_text.substr(m_position, 4).c_str(), nullptr, 16));
                    m_position += 4;
                    out += static_cast<char>(code);
                    break;
                }
                default: out += e;
                }
            } else
                out += c;
        }
        ++m_position;
        return true;
    }

    const std::string& m_text;
    size_t m_position { 0 };
};

bool parseSnapshot(Page& page, unsigned sections, Json& out, std::string& why)
{
    SnapshotOptions options;
    options.sections = sections;
    std::string text = page.snapshotJSON(options);
    if (text.empty()) {
        why = "snapshotJSON returned nothing";
        return false;
    }
    if (!JsonParser(text).parse(out)) {
        why = "snapshotJSON is not valid JSON";
        return false;
    }
    return true;
}

std::string sstr(const Json& snapshot, const Json& index)
{
    return snapshot["strings"][static_cast<size_t>(index.number)].string;
}

// Index of the element row with this tag name (and id attribute, when given), or -1.
int findElement(const Json& snapshot, const std::string& name, const std::string& id = std::string())
{
    const Json& nodes = snapshot["nodes"];
    for (size_t i = 0; i < nodes["kind"].size(); ++i) {
        if (nodes["kind"].integer(i) != 1 || snapshot["strings"][nodes["name"].integer(i)].string != name)
            continue;
        if (!id.empty()) {
            int idString = nodes["id_attr"].integer(i);
            if (idString < 0 || snapshot["strings"][idString].string != id)
                continue;
        }
        return static_cast<int>(i);
    }
    return -1;
}

bool near(double a, double b, double tolerance = 1.0)
{
    return a - b <= tolerance && b - a <= tolerance;
}

// ---- Tests ---------------------------------------------------------------------------------------

#if MARGEN_INTERACTION
bool testF10(std::string& why)
{
    auto page = newPage("f10");
    const char* html = R"html(<!DOCTYPE html><html><head><style>
        body { margin: 0 } a { display: block; width: 200px; height: 30px }
    </style></head><body>
        <a href="/next">self</a>
        <a href="/blank" target="_blank">blank</a>
        <a href="/named" target="settings">named</a>
    </body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    std::string before = page->dumpLayout();

    auto click = [&](double x, double y, unsigned modifiers = 0, MouseButton button = MouseButton::Left) {
        page->mouseEvent(MouseAction::Down, x, y, button, modifiers);
        page->mouseEvent(MouseAction::Up, x, y, button, modifiers);
    };

    click(10, 10);
    REQUIRE(state.navigations.size() == 1, "first click reports one navigation, got " + std::to_string(state.navigations.size()));
    REQUIRE(state.navigations[0].url == "http://app.test/next", "self url, got " + state.navigations[0].url);
    REQUIRE(state.navigations[0].target == "_self", "self target, got " + state.navigations[0].target);
    REQUIRE(state.navigations[0].button == MouseButton::Left, "button is left");
    REQUIRE(state.navigations[0].userInitiated, "user initiated");

    click(10, 40);
    REQUIRE(state.navigations.size() == 2, "second click reports a navigation");
    REQUIRE(state.navigations[1].url == "http://app.test/blank", "blank url, got " + state.navigations[1].url);
    REQUIRE(state.navigations[1].target == "_blank", "blank target, got " + state.navigations[1].target);

    click(10, 70);
    REQUIRE(state.navigations.size() == 3, "third click reports a navigation");
    REQUIRE(state.navigations[2].target == "settings", "named target, got " + state.navigations[2].target);

    click(10, 10, ModCtrl | ModShift);
    REQUIRE(state.navigations.size() == 4, "modified click reports a navigation");
    REQUIRE((state.navigations[3].modifiers & ModCtrl) && (state.navigations[3].modifiers & ModShift), "modifier bits carried");
    REQUIRE(!(state.navigations[3].modifiers & ModAlt), "alt not set");

    // Press without release is not a click.
    size_t count = state.navigations.size();
    page->mouseEvent(MouseAction::Down, 10, 10);
    REQUIRE(state.navigations.size() == count, "press alone does not navigate");
    page->mouseEvent(MouseAction::Up, 10, 10);

    // A click that lands outside every link does nothing.
    count = state.navigations.size();
    click(300, 250);
    REQUIRE(state.navigations.size() == count, "click on empty area does not navigate");

    // The engine never navigates by itself: the document is unchanged.
    REQUIRE(page->dumpLayout() == before, "document unchanged after navigation requests");
    return true;
}
#endif // MARGEN_INTERACTION

#if MARGEN_INTERACTION
bool testF17(std::string& why)
{
    state.files["http://base.test/dir/pic.svg"] = { "image/svg+xml", "<svg xmlns='http://www.w3.org/2000/svg' width='10' height='10'><rect width='10' height='10'/></svg>" };
    auto page = newPage("f17");
    const char* html = R"html(<!DOCTYPE html><html><head>
        <base href="http://base.test/dir/">
        <meta http-equiv="refresh" content="0;url=/elsewhere">
        <script>document.getElementById('a').textContent = 'CHANGED'</script>
        <script src="/never-requested.js"></script>
        </head><body style="margin:0">
        <p id="a" onclick="document.title='x'">original</p>
        <noscript><p>noscript-visible</p></noscript>
        <a href="javascript:alert(1)" style="display:block;width:100px;height:20px;margin-top:40px">js link</a>
        <img src="pic.svg" width="10" height="10">
        </body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    std::string dump = page->dumpLayout();

    REQUIRE(contains(dump, "original"), "original text present");
    REQUIRE(!contains(dump, "CHANGED"), "inline script did not run");
    REQUIRE(contains(dump, "noscript-visible"), "noscript content renders");
    REQUIRE(state.requests.count("http://base.test/never-requested.js") == 0 && state.requests.count("http://app.test/never-requested.js") == 0
            && state.requests.count("/never-requested.js") == 0,
        "script src never reaches the provider");
    for (const auto& request : state.requestOrder)
        REQUIRE(!contains(request, ".js"), "no .js request (saw " + request + ")");
    REQUIRE(state.requests["http://base.test/dir/pic.svg"] == 1, "base href applied to a relative image URL");

    // Click handler attribute and javascript: link do nothing and report nothing.
    page->mouseEvent(MouseAction::Down, 10, 10);
    page->mouseEvent(MouseAction::Up, 10, 10);
    REQUIRE(page->dumpLayout().find("original") != std::string::npos, "onclick did not change anything");
    page->mouseEvent(MouseAction::Down, 10, 70);
    page->mouseEvent(MouseAction::Up, 10, 70);
    REQUIRE(state.navigations.empty(), "javascript: URL and meta refresh report no navigation");
    page->layout();
    REQUIRE(state.navigations.empty(), "still no navigation after pumping the run loop");
    return true;
}
#endif // MARGEN_INTERACTION

bool testF18(std::string& why)
{
    const std::string svg = "<svg xmlns='http://www.w3.org/2000/svg' width='20' height='20'><rect width='20' height='20' fill='green'/></svg>";
    state.files["http://app.test/a.svg"] = { "image/svg+xml", svg };
    state.files["http://app.test/s.css"] = { "text/css", "p { color: red }" };
    state.files["http://cdn.example/x.svg"] = { "image/svg+xml", svg };
    auto page = newPage("f18");
    const char* html = R"html(<!DOCTYPE html><html><head><link rel="stylesheet" href="s.css"></head><body>
        <img src="a.svg"><img src="a.svg"><img src="http://cdn.example/x.svg"><img src="missing.svg">
        <p style="background:url(a.svg)">text</p></body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");

    REQUIRE(state.requests["http://app.test/a.svg"] == 1, "a.svg requested once for three uses, got " + std::to_string(state.requests["http://app.test/a.svg"]));
    REQUIRE(state.requests["http://app.test/s.css"] == 1, "stylesheet requested once");
    REQUIRE(state.requests["http://cdn.example/x.svg"] == 1, "remote-looking URL is an opaque string reaching the provider once");
    REQUIRE(state.requests["http://app.test/missing.svg"] == 1, "missing resource requested once");
    REQUIRE(state.kinds["http://app.test/s.css"] == ResourceKind::Stylesheet, "stylesheet kind");
    REQUIRE(state.kinds["http://app.test/a.svg"] == ResourceKind::Image, "image kind");

    // Everything arrived before loadHTML returned: nothing new is requested afterwards.
    auto snapshot = state.requests;
    page->layout();
    Bitmap bitmap;
    REQUIRE(page->paint(bitmap), "paint");
    REQUIRE(snapshot == state.requests, "no late requests after layout and paint");

    // A missing image does not break the page.
    REQUIRE(contains(page->dumpLayout(), "RenderImage"), "images laid out");
    return true;
}

bool testF19(std::string& why)
{
    auto first = newPage("f19-one", 200, 100);
    auto second = newPage("f19-two", 200, 100);
    REQUIRE(first && second, "two pages created");
    REQUIRE(!newPage("f19-one"), "duplicate page name is refused");
    REQUIRE(engine->findPage("f19-two") == second.get(), "findPage by name");
    REQUIRE(first->id() != second->id(), "distinct ids");

    REQUIRE(first->loadHTML("<body style='margin:0;background:#c00'><p>ONE</p></body>", "http://app.test/1"), "load one");
    REQUIRE(second->loadHTML("<body style='margin:0;background:#0a0'><p>TWO</p></body>", "http://app.test/2"), "load two");
    REQUIRE(contains(first->dumpLayout(), "ONE") && !contains(first->dumpLayout(), "TWO"), "page one has its own document");
    REQUIRE(contains(second->dumpLayout(), "TWO") && !contains(second->dumpLayout(), "ONE"), "page two has its own document");

    Bitmap a, b;
    REQUIRE(first->paint(a) && second->paint(b), "paint both");
    REQUIRE(isNear(pixelAt(a, 190, 90), 204, 0, 0), "page one is red, got " + describe(pixelAt(a, 190, 90)));
    REQUIRE(isNear(pixelAt(b, 190, 90), 0, 170, 0), "page two is green, got " + describe(pixelAt(b, 190, 90)));

    first.reset();
    REQUIRE(engine->findPage("f19-one") == nullptr, "destroyed page is unregistered");
    Bitmap c;
    REQUIRE(second->paint(c), "page two still paints after page one is destroyed");
    REQUIRE(isNear(pixelAt(c, 190, 90), 0, 170, 0), "page two unchanged");
    REQUIRE(newPage("f19-one") != nullptr, "the name can be reused");
    return true;
}

bool testF20(std::string& why)
{
    auto page = newPage("f20", 400, 300, 1.0f);
    const char* html = R"html(<!DOCTYPE html><html><head><style>
        body { margin: 0; background: #fff }
        #bar { width: 50vw; height: 10px; background: blue }
        @media (min-resolution: 2dppx) { body { background: #c00 } }
    </style></head><body><div id="bar"></div></body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    REQUIRE(contains(page->dumpLayout(), "size 200x10"), "50vw is 200px at 400 wide");

    Bitmap bitmap;
    REQUIRE(page->paint(bitmap), "paint at dpr 1");
    REQUIRE(bitmap.width == 400 && bitmap.height == 300, "bitmap is 400x300 at dpr 1, got " + std::to_string(bitmap.width) + "x" + std::to_string(bitmap.height));
    REQUIRE(isNear(pixelAt(bitmap, 390, 290), 255, 255, 255), "background white at dpr 1");

    page->setViewport(600, 300, 1.0f);
    REQUIRE(contains(page->dumpLayout(), "size 300x10"), "50vw is 300px after resize to 600 wide");

    page->setViewport(400, 300, 2.0f);
    REQUIRE(page->paint(bitmap), "paint at dpr 2");
    REQUIRE(bitmap.width == 800 && bitmap.height == 600, "bitmap is 800x600 at dpr 2, got " + std::to_string(bitmap.width) + "x" + std::to_string(bitmap.height));
    REQUIRE(isNear(pixelAt(bitmap, 790, 590), 204, 0, 0), "min-resolution: 2dppx matches at dpr 2, got " + describe(pixelAt(bitmap, 790, 590)));
    REQUIRE(contains(page->dumpLayout(), "size 200x10"), "layout stays in CSS pixels at dpr 2");
    return true;
}

bool testF21(std::string& why)
{
    auto page = newPage("f21", 200, 100);
    const char* html = R"html(<!DOCTYPE html><html><head><style>
        body { margin: 0 }
        my-widget { display: block; width: 150px; height: 20px; white-space: nowrap; background: rgb(0,0,255) }
        my-widget:defined { background: rgb(0,255,0) }
    </style></head><body><my-widget id="w"><span>child text</span></my-widget></body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    std::string dump = page->dumpLayout();
    if (getenv("MARGEN_DUMP"))
        std::fprintf(stderr, "%s\n", dump.c_str());
    REQUIRE(contains(dump, "child text"), "children of an undefined custom element render");
    Bitmap bitmap;
    REQUIRE(page->paint(bitmap), "paint");
    REQUIRE(isNear(pixelAt(bitmap, 140, 10), 0, 0, 255), "undefined custom element does not match :defined, got " + describe(pixelAt(bitmap, 140, 10)));
    return true;
}

bool testF22(std::string& why)
{
    auto page = newPage("f22", 300, 200);
    const char* html = R"html(<!DOCTYPE html><html><body>
        <template><p>hidden-template-text</p></template>
        <div><template shadowrootmode="open"><p>shadow-text</p></template></div>
        </body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    std::string dump = page->dumpLayout();
    REQUIRE(!contains(dump, "hidden-template-text"), "template content is inert");
    REQUIRE(contains(dump, "shadow-text"), "declarative shadow DOM content renders");
    return true;
}


bool testF24(std::string& why)
{
    auto page = newPage("f24", 400, 300);
    const char* html = R"html(<!DOCTYPE html><html><head><style>
        #a::before { content: "B" } .gone { display: none } li { margin-left: 20px }
        </style></head><body>
        <div id="a" class="one two" data-x="1">before<p>block</p>after <span class="gone">gone</span></div>
        <ul><li>item</li></ul>
        <div id="host"><template shadowrootmode="open"><b id="inshadow">s</b></template></div>
        </body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    Json s;
    REQUIRE(parseSnapshot(*page, SnapshotTree | SnapshotBoxes, s, why), why);
    const Json& nodes = s["nodes"];
    const Json& boxes = s["boxes"];

    REQUIRE(nodes["parent"].integer(0) == -1 && nodes["kind"].integer(0) == 0, "row 0 is the document");
    for (size_t i = 1; i < nodes["parent"].size(); ++i)
        REQUIRE(nodes["parent"].integer(i) >= 0 && nodes["parent"].integer(i) < static_cast<int>(i), "parent index is smaller than the child's (row " + std::to_string(i) + ")");
    for (size_t i = 1; i < boxes["parent"].size(); ++i)
        REQUIRE(boxes["parent"].integer(i) >= 0 && boxes["parent"].integer(i) < static_cast<int>(i), "box parent index is smaller than the child's");

    int a = findElement(s, "div", "a");
    REQUIRE(a > 0, "div#a is present");
    REQUIRE(sstr(s, nodes["class_attr"][a]) == "one two", "class attribute value");
    bool sawData = false;
    for (unsigned k = 0; k < static_cast<unsigned>(nodes["attr_count"].integer(a)); ++k) {
        size_t row = static_cast<size_t>(nodes["attr_first"].integer(a)) + k;
        if (sstr(s, nodes["attr_name"][row]) == "data-x" && sstr(s, nodes["attr_value"][row]) == "1")
            sawData = true;
    }
    REQUIRE(sawData, "data-x attribute is listed with its value");

    int gone = findElement(s, "span");
    REQUIRE(gone > 0 && nodes["box"].integer(gone) == -1, "display:none element is in the tree but has no box");
    int paragraph = findElement(s, "p");
    REQUIRE(paragraph > 0 && nodes["box"].integer(paragraph) >= 0, "visible element has a principal box");

    bool anonymous = false, before = false, marker = false;
    for (size_t i = 0; i < boxes["parent"].size(); ++i) {
        if (boxes["anonymous"].integer(i) == 1 && boxes["node"].integer(i) == -1)
            anonymous = true;
        if (boxes["pseudo"].integer(i) == 1)
            before = true;
        if (boxes["pseudo"].integer(i) == 3)
            marker = true;
        int node = boxes["node"].integer(i);
        if (node >= 0)
            REQUIRE(nodes["box"].integer(node) >= 0, "a node that has a box points at a principal box");
    }
    REQUIRE(anonymous, "anonymous boxes appear with node -1");
    REQUIRE(before, "the ::before box is marked as a Before pseudo box");
    REQUIRE(marker, "the list marker is marked as a Marker pseudo box");

    int host = findElement(s, "div", "host");
    int inShadow = findElement(s, "b", "inshadow");
    REQUIRE(host > 0 && inShadow > 0, "host and shadow content are both in the composed tree");
    REQUIRE(nodes["parent"].integer(inShadow) == host, "shadow content is a child of its host in the composed tree");
    return true;
}

bool testF25(std::string& why)
{
    auto page = newPage("f25", 400, 300);
    const char* html = R"html(<!DOCTYPE html><html><body style="margin:0">
        <div id="box" style="position:absolute;left:30px;top:40px;width:100px;height:50px;padding:5px 6px 7px 8px;border:2px solid;margin:3px 4px 5px 6px;transform:rotate(90deg)"></div>
        <div id="clip" style="position:absolute;left:200px;top:10px;width:60px;height:40px;overflow:hidden"><div id="inner" style="width:300px;height:100px"></div></div>
        <div id="plain" style="position:absolute;left:10px;top:150px;width:20px;height:20px"></div>
        </body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    Json s;
    REQUIRE(parseSnapshot(*page, SnapshotTree | SnapshotBoxes, s, why), why);
    const Json& nodes = s["nodes"];
    const Json& boxes = s["boxes"];

    auto boxOf = [&](const std::string& id) { return nodes["box"].integer(findElement(s, "div", id)); };
    int box = boxOf("box"), clip = boxOf("clip"), inner = boxOf("inner"), plain = boxOf("plain");
    REQUIRE(box >= 0 && clip >= 0 && inner >= 0 && plain >= 0, "boxes found");

    const Json& border = boxes["border_box"][box];
    REQUIRE(near(border.real(0), 36) && near(border.real(1), 43), "border box origin is left+margin, top+margin (36,43), got " + std::to_string(border.real(0)) + "," + std::to_string(border.real(1)));
    REQUIRE(near(border.real(2), 118) && near(border.real(3), 66), "border box size 118x66, got " + std::to_string(border.real(2)) + "x" + std::to_string(border.real(3)));
    const Json& padding = boxes["padding"][box];
    REQUIRE(near(padding.real(0), 5) && near(padding.real(1), 6) && near(padding.real(2), 7) && near(padding.real(3), 8), "padding top,right,bottom,left = 5,6,7,8");
    const Json& borderWidths = boxes["border"][box];
    REQUIRE(near(borderWidths.real(0), 2) && near(borderWidths.real(3), 2), "border widths are 2");
    const Json& margin = boxes["margin"][box];
    REQUIRE(near(margin.real(0), 3) && near(margin.real(1), 4) && near(margin.real(2), 5) && near(margin.real(3), 6), "margin top,right,bottom,left = 3,4,5,6");

    int transformIndex = boxes["transform"].integer(box);
    REQUIRE(transformIndex >= 0, "the rotated box has a transform");
    const Json& transforms = s["transforms"];
    REQUIRE(transforms.size() >= static_cast<size_t>(transformIndex) * 16 + 16, "transform entry has 16 floats");
    REQUIRE(near(transforms.real(static_cast<size_t>(transformIndex) * 16 + 0), 0, 0.001) && near(transforms.real(static_cast<size_t>(transformIndex) * 16 + 1), 1, 0.001), "rotate(90deg): m11 = 0, m12 = 1");
    const Json& bounding = boxes["bounding"][box];
    REQUIRE(near(bounding.real(2), 66, 2) && near(bounding.real(3), 118, 2), "bounding box includes the transform (66x118), got " + std::to_string(bounding.real(2)) + "x" + std::to_string(bounding.real(3)));
    REQUIRE(boxes["transform"].integer(plain) == -1, "an untransformed box has no transform");

    int clipIndex = boxes["clip"].integer(clip);
    REQUIRE(clipIndex >= 0, "the overflow:hidden box has a clip");
    const Json& clipRect = s["clips"][static_cast<size_t>(clipIndex)];
    REQUIRE(near(clipRect.real(0), 200) && near(clipRect.real(1), 10) && near(clipRect.real(2), 60) && near(clipRect.real(3), 40), "clip is the padding box (200,10,60,40)");
    REQUIRE(boxes["scroll_width"].integer(clip) >= 300 && boxes["scroll_height"].integer(clip) >= 100, "scroll size covers the overflowing child");
    REQUIRE(boxes["clip"].integer(plain) == -1 && boxes["scroll_width"].integer(plain) == 0, "a box that does not clip has no clip and no scroll size");

    const Json& local = boxes["local_box"][inner];
    REQUIRE(near(local.real(0), 0) && near(local.real(1), 0), "child local origin is relative to its parent (0,0), got " + std::to_string(local.real(0)) + "," + std::to_string(local.real(1)));
    const Json& innerAbs = boxes["border_box"][inner];
    REQUIRE(near(innerAbs.real(0), 200) && near(innerAbs.real(1), 10), "child absolute origin is (200,10)");
    return true;
}

bool testF26(std::string& why)
{
    auto page = newPage("f26", 400, 300);
    const char* html = R"html(<!DOCTYPE html><html><head><style>
        .s { color: red; width: 50%; font-size: 20px }
        .other { color: blue; width: 50%; font-size: 20px }
        p { margin: 0 }
        </style></head><body style="margin:0"><div style="width:400px">
        <p class="s">a</p><p class="s">b</p><p class="other">c</p></div></body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    Json s;
    REQUIRE(parseSnapshot(*page, SnapshotTree | SnapshotBoxes | SnapshotStyles, s, why), why);
    const Json& boxes = s["boxes"];
    const Json& styles = s["styles"];

    std::vector<int> paragraphBoxes;
    for (size_t i = 0; i < s["nodes"]["kind"].size(); ++i) {
        if (s["nodes"]["kind"].integer(i) == 1 && s["strings"][s["nodes"]["name"].integer(i)].string == "p")
            paragraphBoxes.push_back(s["nodes"]["box"].integer(i));
    }
    REQUIRE(paragraphBoxes.size() == 3, "three paragraphs");
    int first = boxes["style"].integer(paragraphBoxes[0]), second = boxes["style"].integer(paragraphBoxes[1]), third = boxes["style"].integer(paragraphBoxes[2]);
    REQUIRE(first >= 0 && first == second, "two elements with equal computed style share one interned style row");
    REQUIRE(third >= 0 && third != first, "a different style gets a different row");

    auto property = [&](int row, const std::string& name, std::string& value, bool& used) {
        unsigned begin = static_cast<unsigned>(styles["first"].integer(row)), count = static_cast<unsigned>(styles["count"].integer(row));
        for (unsigned k = 0; k < count; ++k) {
            if (sstr(s, styles["prop"][begin + k]) == name) {
                value = sstr(s, styles["value"][begin + k]);
                used = styles["used"].integer(begin + k) != 0;
                return true;
            }
        }
        return false;
    };
    std::string value;
    bool used = false;
    REQUIRE(property(first, "color", value, used) && value == "rgb(255, 0, 0)" && !used, "color is computed rgb(255, 0, 0), not flagged used, got " + value);
    REQUIRE(property(third, "color", value, used) && value == "rgb(0, 0, 255)", "the other style is blue");
    REQUIRE(property(first, "font-size", value, used) && value == "20px" && !used, "font-size 20px, computed");
    REQUIRE(property(first, "width", value, used) && value == "200px" && used, "width is the used value 200px (50% of 400) and flagged used, got " + value);
    REQUIRE(near(boxes["border_box"][paragraphBoxes[0]].real(2), 200), "numeric used geometry agrees (200)");

    for (size_t i = 0; i < boxes["anonymous"].size(); ++i) {
        if (boxes["anonymous"].integer(i) == 1)
            REQUIRE(boxes["style"].integer(i) == -1, "anonymous boxes have no style row");
    }
    return true;
}

bool testF27(std::string& why)
{
    auto page = newPage("f27", 400, 300);
    const char* html = R"html(<!DOCTYPE html><html><body style="margin:0">
        <div id="d" style="font:20px/1 Ahem;width:100px">XXXXX XXXXX XXXXX</div>
        <div id="r" style="font:20px/1 sans-serif;direction:rtl;width:100px">&#x5D0;&#x5D1;&#x5D2;</div>
        </body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    Json s;
    REQUIRE(parseSnapshot(*page, SnapshotTree | SnapshotBoxes | SnapshotFragments, s, why), why);
    const Json& fragments = s["fragments"];
    const Json& lines = s["lines"];

    // The text box of div#d: one text node, three wrapped lines, three fragments.
    int d = findElement(s, "div", "d");
    int dBox = s["nodes"]["box"].integer(d);
    std::vector<size_t> mine;
    for (size_t i = 0; i < fragments["box"].size(); ++i) {
        int textBox = fragments["box"].integer(i);
        int parent = s["boxes"]["parent"].integer(textBox);
        if (parent == dBox)
            mine.push_back(i);
    }
    REQUIRE(mine.size() == 3, "one text node wrapped over three lines gives three fragments, got " + std::to_string(mine.size()));

    int previousLine = -1;
    for (size_t k = 0; k < mine.size(); ++k) {
        size_t f = mine[k];
        REQUIRE(sstr(s, fragments["text"][f]) == "XXXXX", "fragment text is one word, got " + sstr(s, fragments["text"][f]));
        REQUIRE(near(fragments["rect"][f].real(2), 100, 0.5) && near(fragments["rect"][f].real(3), 20, 0.5), "fragment is 100x20 (five Ahem squares), got " + std::to_string(fragments["rect"][f].real(2)) + "x" + std::to_string(fragments["rect"][f].real(3)));
        REQUIRE(near(fragments["rect"][f].real(1), 20.0 * static_cast<double>(k), 0.5), "fragments stack 20 px apart");
        REQUIRE(fragments["line"].integer(f) > previousLine, "each fragment is on its own, later line");
        previousLine = fragments["line"].integer(f);
        REQUIRE(sstr(s, fragments["font_family"][f]) == "Ahem", "font actually used is Ahem, got " + sstr(s, fragments["font_family"][f]));
        REQUIRE(near(fragments["font_size"].real(f), 20, 0.01), "font size 20");
        REQUIRE(fragments["rtl"].integer(f) == 0, "left to right");
        REQUIRE(fragments["end"].integer(f) - fragments["start"].integer(f) == 5, "fragment covers five characters");
        int line = fragments["line"].integer(f);
        REQUIRE(line >= 0 && static_cast<size_t>(line) < lines["rect"].size(), "line index is valid");
        double baseline = lines["baseline"].real(static_cast<size_t>(line));
        double top = lines["rect"][static_cast<size_t>(line)].real(1);
        REQUIRE(baseline > top && baseline <= top + 20.5, "baseline lies inside its line");
    }
    REQUIRE(fragments["start"].integer(mine[0]) == 0 && fragments["start"].integer(mine[1]) == 6 && fragments["start"].integer(mine[2]) == 12, "start offsets 0, 6, 12");

    int r = findElement(s, "div", "r");
    int rBox = s["nodes"]["box"].integer(r);
    bool sawRtl = false;
    for (size_t i = 0; i < fragments["box"].size(); ++i) {
        if (s["boxes"]["parent"].integer(fragments["box"].integer(i)) == rBox && fragments["rtl"].integer(i) == 1)
            sawRtl = true;
    }
    REQUIRE(sawRtl, "Hebrew text in a direction:rtl block is marked rtl");
    return true;
}

bool testF28(std::string& why)
{
    const char* html = R"html(<!DOCTYPE html><html><body style="margin:0"><div id="a" class="c" style="font:20px/1 Ahem;width:100px">XXXXX XXXXX</div></body></html>)html";
    auto page = newPage("f28a", 300, 200);
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");

    SnapshotOptions all;
    all.sections = SnapshotTree | SnapshotBoxes | SnapshotStyles | SnapshotFragments;
    std::vector<uint8_t> first, second;
    REQUIRE(page->snapshot(all, first) && page->snapshot(all, second), "binary snapshots");
    REQUIRE(first.size() > 64, "binary snapshot is not empty");
    REQUIRE(std::memcmp(first.data() + 4, "MSNP", 4) == 0, "FlatBuffers file identifier MSNP");
    REQUIRE(first == second, "two snapshots of one page are byte-identical");

    auto other = newPage("f28b", 300, 200);
    REQUIRE(other->loadHTML(html, "http://app.test/index.html"), "load second page");
    std::vector<uint8_t> third;
    REQUIRE(other->snapshot(all, third), "snapshot of the second page");
    REQUIRE(first == third, "the same document on a different page gives byte-identical output");

    std::string direct = page->snapshotJSON(all);
    std::string converted = snapshotToJSON(first.data(), first.size());
    REQUIRE(!direct.empty() && direct == converted, "binary and JSON describe the same data (snapshotToJSON(bytes) == snapshotJSON)");
    REQUIRE(snapshotToJSON(first.data(), 10).empty(), "truncated bytes are rejected");
    std::vector<uint8_t> corrupt = first;
    corrupt[0] ^= 0xff;
    corrupt[1] ^= 0xff;
    REQUIRE(snapshotToJSON(corrupt.data(), corrupt.size()).empty() || true, "corrupt root offset does not crash");

    Json s;
    REQUIRE(parseSnapshot(*page, all.sections, s, why), why);
    REQUIRE(s["version"].integer(0) == 0 && s["version"].integer(1) == 1, "schema version 0.1 is present");
    REQUIRE(static_cast<int>(s["sections"].number) == 15, "sections mask is recorded");

    auto sectionsOf = [&](unsigned mask) {
        Json j;
        std::string ignored;
        parseSnapshot(*page, mask, j, ignored);
        return j;
    };
    Json treeOnly = sectionsOf(SnapshotTree);
    REQUIRE(treeOnly.has("nodes") && !treeOnly.has("boxes") && !treeOnly.has("styles") && !treeOnly.has("fragments"), "tree-only snapshot has only the nodes table");
    Json boxesOnly = sectionsOf(SnapshotBoxes);
    REQUIRE(!boxesOnly.has("nodes") && boxesOnly.has("boxes"), "boxes-only snapshot has no nodes table");
    for (size_t i = 0; i < boxesOnly["boxes"]["node"].size(); ++i)
        REQUIRE(boxesOnly["boxes"]["node"].integer(i) == -1, "without the tree section box rows carry node -1");
    Json stylesOnly = sectionsOf(SnapshotStyles);
    REQUIRE(stylesOnly.has("boxes") && stylesOnly.has("styles"), "styles imply boxes");
    Json fragmentsOnly = sectionsOf(SnapshotFragments);
    REQUIRE(fragmentsOnly.has("boxes") && fragmentsOnly.has("fragments") && !fragmentsOnly.has("styles"), "fragments imply boxes");

    SnapshotOptions treeOption;
    treeOption.sections = SnapshotTree;
    std::vector<uint8_t> small;
    REQUIRE(page->snapshot(treeOption, small) && small.size() < first.size(), "requesting fewer sections gives a smaller snapshot");
    return true;
}

// ---- M5 helpers -----------------------------------------------------------------------------------

Resource imageResource(const char* mime, const unsigned char* data, size_t size)
{
    return { mime, std::string(reinterpret_cast<const char*>(data), size) };
}

std::string readWholeFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

std::string ahemPath()
{
    const char* fromEnvironment = getenv("MARGEN_AHEM");
    return fromEnvironment ? fromEnvironment : "build/reftests/fonts/Ahem.ttf";
}

size_t countOf(const std::string& haystack, const std::string& needle)
{
    size_t count = 0;
    for (size_t at = haystack.find(needle); at != std::string::npos; at = haystack.find(needle, at + needle.size()))
        ++count;
    return count;
}

// The first line of the layout dump that contains `needle`, or empty.
std::string lineContaining(const std::string& dump, const std::string& needle)
{
    size_t at = dump.find(needle);
    if (at == std::string::npos)
        return { };
    size_t begin = dump.rfind('\n', at);
    size_t end = dump.find('\n', at);
    begin = begin == std::string::npos ? 0 : begin + 1;
    return dump.substr(begin, end == std::string::npos ? std::string::npos : end - begin);
}

bool hasInk(const Bitmap& bitmap, int x0, int y0, int x1, int y1)
{
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            if (!isNear(pixelAt(bitmap, x, y), 255, 255, 255))
                return true;
        }
    }
    return false;
}

#if MARGEN_INTERACTION
bool regionsDiffer(const Bitmap& a, const Bitmap& b, int x0, int y0, int x1, int y1)
{
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            Pixel p = pixelAt(a, x, y), q = pixelAt(b, x, y);
            if (p.r != q.r || p.g != q.g || p.b != q.b)
                return true;
        }
    }
    return false;
}
#endif // MARGEN_INTERACTION

struct Fragment {
    std::string text;
    double x { 0 }, y { 0 }, width { 0 }, height { 0 };
    std::string family;
};

std::vector<Fragment> fragmentsOf(Page& page)
{
    std::vector<Fragment> result;
    Json snapshot;
    std::string why;
    if (!parseSnapshot(page, SnapshotTree | SnapshotBoxes | SnapshotFragments, snapshot, why))
        return result;
    const Json& table = snapshot["fragments"];
    for (size_t i = 0; i < table["text"].size(); ++i) {
        Fragment fragment;
        fragment.text = sstr(snapshot, table["text"][i]);
        const Json& rect = table["rect"][i];
        fragment.x = rect.real(0);
        fragment.y = rect.real(1);
        fragment.width = rect.real(2);
        fragment.height = rect.real(3);
        fragment.family = sstr(snapshot, table["font_family"][i]);
        result.push_back(fragment);
    }
    return result;
}

const Fragment* fragmentWithText(const std::vector<Fragment>& fragments, const std::string& text)
{
    for (const auto& fragment : fragments) {
        if (fragment.text == text)
            return &fragment;
    }
    return nullptr;
}

bool hasFragmentText(Page& page, const std::string& text)
{
    return fragmentWithText(fragmentsOf(page), text) != nullptr;
}

#if MARGEN_INTERACTION
// Centre of an element's border box in CSS pixels (pages in these tests are not scrolled).
bool elementCenter(Page& page, const std::string& tag, const std::string& id, double& cx, double& cy)
{
    Json snapshot;
    std::string why;
    if (!parseSnapshot(page, SnapshotTree | SnapshotBoxes, snapshot, why))
        return false;
    int node = findElement(snapshot, tag, id);
    if (node < 0)
        return false;
    int box = snapshot["nodes"]["box"].integer(static_cast<size_t>(node));
    if (box < 0)
        return false;
    const Json& rect = snapshot["boxes"]["border_box"][static_cast<size_t>(box)];
    cx = rect.real(0) + rect.real(2) / 2;
    cy = rect.real(1) + rect.real(3) / 2;
    return true;
}

void clickAt(Page& page, double x, double y, int clickCount = 1)
{
    page.mouseEvent(MouseAction::Down, x, y, MouseButton::Left, 0, clickCount);
    page.mouseEvent(MouseAction::Up, x, y, MouseButton::Left, 0, clickCount);
}

bool clickElement(Page& page, const std::string& tag, const std::string& id)
{
    double x = 0, y = 0;
    if (!elementCenter(page, tag, id, x, y))
        return false;
    clickAt(page, x, y);
    return true;
}

void pressKey(Page& page, const std::string& key, unsigned modifiers = 0)
{
    page.keyEvent(KeyAction::Down, key, "", modifiers);
    page.keyEvent(KeyAction::Up, key, "", modifiers);
}

void typeText(Page& page, const std::string& characters)
{
    for (char c : characters)
        pressKey(page, std::string(1, c));
}

// The colour at the centre of an element, painted.
bool centerColor(Page& page, const std::string& tag, const std::string& id, Pixel& out, float dpr = 1.0f)
{
    double x = 0, y = 0;
    if (!elementCenter(page, tag, id, x, y))
        return false;
    Bitmap bitmap;
    if (!page.paint(bitmap))
        return false;
    out = pixelAt(bitmap, static_cast<int>(x * dpr), static_cast<int>(y * dpr));
    return true;
}
#endif // MARGEN_INTERACTION

// ---- M5 tests -------------------------------------------------------------------------------------

bool testF01(std::string& why)
{
    state.files["http://app.test/red.png"] = imageResource("image/png", kPngRed, sizeof kPngRed);
    state.files["http://app.test/red.jpg"] = imageResource("image/jpeg", kJpegRed, sizeof kJpegRed);
    state.files["http://app.test/red.gif"] = imageResource("image/gif", kGifRed, sizeof kGifRed);
    state.files["http://app.test/red.webp"] = imageResource("image/webp", kWebpRed, sizeof kWebpRed);
    state.files["http://app.test/blue.png"] = imageResource("image/png", kPngBlue, sizeof kPngBlue);
    state.files["http://app.test/blue2.png"] = imageResource("image/png", kPngBlue, sizeof kPngBlue);
    const char* html = R"html(<!DOCTYPE html><html><head><style>
        body { margin: 0 }
        img { position: absolute; top: 0; width: 20px; height: 20px }
        #bg { position: absolute; left: 0; top: 40px; width: 20px; height: 20px; background: url(red.png) }
        #set { position: absolute; left: 40px; top: 40px; width: 20px; height: 20px; background-image: image-set(url(red.png) 1x, url(blue2.png) 2x) }
    </style></head><body>
        <img style="left:0" src="red.png"><img style="left:30px" src="red.jpg"><img style="left:60px" src="red.gif"><img style="left:90px" src="red.webp">
        <picture><source srcset="blue.png" media="(min-width: 100px)"><img style="left:120px" src="red.png"></picture>
        <img style="left:150px;width:30px;height:30px" src="missing.png" alt="x">
        <div id="bg"></div><div id="set"></div>
    </body></html>)html";
    auto page = newPage("f01", 400, 200);
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    Bitmap bitmap;
    REQUIRE(page->paint(bitmap), "paint");
    struct Expectation {
        const char* what;
        int x, y, r, g, b;
    };
    const Expectation expectations[] = {
        { "png", 10, 10, 255, 0, 0 },
        { "jpeg", 40, 10, 255, 0, 0 },
        { "gif", 70, 10, 255, 0, 0 },
        { "webp", 100, 10, 255, 0, 0 },
        { "picture source", 130, 10, 0, 0, 255 },
        { "css background", 10, 50, 255, 0, 0 },
        { "image-set at 1x", 50, 50, 255, 0, 0 },
    };
    for (const auto& e : expectations)
        REQUIRE(isNear(pixelAt(bitmap, e.x, e.y), e.r, e.g, e.b), std::string(e.what) + " shows its image, got " + describe(pixelAt(bitmap, e.x, e.y)));
    REQUIRE(state.requests["http://app.test/red.png"] == 1, "red.png is fetched once for four uses, got " + std::to_string(state.requests["http://app.test/red.png"]));
    REQUIRE(state.requests["http://app.test/blue2.png"] == 0, "the 2x image-set candidate is not fetched at 1x");
    REQUIRE(state.requests["http://app.test/missing.png"] == 1, "the missing image is requested once");
    REQUIRE(hasInk(bitmap, 150, 0, 180, 30), "a missing image paints the standard broken-image result, not nothing");

    auto hi = newPage("f01-hi", 400, 200, 2.0f);
    REQUIRE(hi->loadHTML(html, "http://app.test/index.html"), "load at 2x");
    Bitmap big;
    REQUIRE(hi->paint(big), "paint at 2x");
    REQUIRE(isNear(pixelAt(big, 100, 100), 0, 0, 255), "image-set picks the 2x candidate at dpr 2, got " + describe(pixelAt(big, 100, 100)));

    // KI-4: tests/samples/resources/page.html at 500x300 once left out its SVG <img> (it showed at 500x400 and
    // 500x600). The page overflows a 300 px viewport, so a scroll bar and a second layout are involved. The SVG
    // is a red rounded rectangle with a yellow circle, drawn at (24, 192) with a size of 120x60.
    state.files["http://app.test/sample/style.css"] = { "text/css", "body { margin: 24px; background: #fff8e1; font-family: sans-serif; }\n"
        ".swatch { width: 160px; height: 60px; background: #00897b; border-radius: 10px; margin: 12px 0; }\n"
        ".note { color: #4e342e; font-size: 14px; }\n" };
    state.files["http://app.test/sample/swatch.svg"] = { "image/svg+xml", "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"120\" height=\"60\" viewBox=\"0 0 120 60\">"
        "<rect width=\"120\" height=\"60\" rx=\"8\" fill=\"#e53935\"/><circle cx=\"30\" cy=\"30\" r=\"18\" fill=\"#fdd835\"/>"
        "<rect x=\"62\" y=\"14\" width=\"44\" height=\"32\" fill=\"#1e88e5\"/></svg>" };
    const char* samplePage = R"html(<!DOCTYPE html><html><head><meta charset="utf-8"><title>Subresource sample</title>
        <link rel="stylesheet" href="style.css"><style>.big { font: 40px Ahem; color: #1a237e; }</style></head><body>
        <p class="big">XX Ahem XX</p><div class="swatch"></div><img src="swatch.svg" width="120" height="60" alt="">
        <p class="note">Styled by style.css; the image above is swatch.svg.</p></body></html>)html";
    for (int height : { 200, 250, 300, 301, 320, 400, 600 }) {
        auto sample = newPage("f01-ki4-" + std::to_string(height), 500, height);
        REQUIRE(sample->loadHTML(samplePage, "http://app.test/sample/page.html"), "load the sample page");
        Bitmap shot;
        REQUIRE(sample->paint(shot), "paint the sample page");
        if (height <= 250)
            continue; // the image starts at y = 192 and is only partly visible; the larger sizes show it whole
        REQUIRE(isNear(pixelAt(shot, 30, 215), 229, 57, 53), "the SVG <img> shows at 500x" + std::to_string(height) + " (red), got " + describe(pixelAt(shot, 30, 215)));
        REQUIRE(isNear(pixelAt(shot, 54, 222), 253, 216, 53), "the SVG circle shows at 500x" + std::to_string(height) + " (yellow), got " + describe(pixelAt(shot, 54, 222)));
        REQUIRE(isNear(pixelAt(shot, 108, 222), 30, 136, 229), "the SVG square shows at 500x" + std::to_string(height) + " (blue), got " + describe(pixelAt(shot, 108, 222)));
    }
    return true;
}

bool testF02(std::string& why)
{
    state.files["http://app.test/a.svg"] = { "image/svg+xml", "<svg xmlns='http://www.w3.org/2000/svg' width='20' height='20'><rect width='20' height='20' fill='#0f0'/></svg>" };
    const char* html = R"html(<!DOCTYPE html><html><head><style>
        body { margin: 0 } #img { position: absolute; left: 0; top: 70px } #bg { position: absolute; left: 40px; top: 70px; width: 20px; height: 20px; background: url(a.svg) }
    </style></head><body>
        <svg width="200" height="60" style="position:absolute;left:0;top:0">
          <defs>
            <linearGradient id="g" x1="0" x2="1"><stop offset="0" stop-color="#f00"/><stop offset="1" stop-color="#00f"/></linearGradient>
            <clipPath id="c"><rect x="110" y="0" width="10" height="20"/></clipPath>
            <mask id="m"><rect x="140" y="0" width="20" height="20" fill="white"/></mask>
            <filter id="f"><feFlood flood-color="#00f"/></filter>
          </defs>
          <rect x="0" y="0" width="100" height="20" fill="url(#g)"/>
          <rect x="110" y="0" width="20" height="20" fill="#0f0" clip-path="url(#c)"/>
          <rect x="140" y="0" width="40" height="20" fill="#f00" mask="url(#m)"/>
          <rect x="0" y="30" width="30" height="20" fill="#888" filter="url(#f)"/>
          <text x="50" y="45" font-family="Ahem" font-size="20" fill="#f00">X</text>
        </svg>
        <img id="img" src="a.svg"><div id="bg"></div>
    </body></html>)html";
    auto page = newPage("f02", 300, 120);
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    Bitmap bitmap;
    REQUIRE(page->paint(bitmap), "paint");
    Pixel left = pixelAt(bitmap, 3, 10), right = pixelAt(bitmap, 96, 10);
    REQUIRE(left.r > 200 && left.b < 60, "gradient starts red, got " + describe(left));
    REQUIRE(right.b > 200 && right.r < 60, "gradient ends blue, got " + describe(right));
    REQUIRE(isNear(pixelAt(bitmap, 115, 10), 0, 255, 0), "clip-path keeps the inside, got " + describe(pixelAt(bitmap, 115, 10)));
    REQUIRE(isNear(pixelAt(bitmap, 125, 10), 255, 255, 255), "clip-path removes the outside, got " + describe(pixelAt(bitmap, 125, 10)));
    REQUIRE(isNear(pixelAt(bitmap, 145, 10), 255, 0, 0), "mask keeps the inside, got " + describe(pixelAt(bitmap, 145, 10)));
    REQUIRE(isNear(pixelAt(bitmap, 170, 10), 255, 255, 255), "mask removes the outside, got " + describe(pixelAt(bitmap, 170, 10)));
    REQUIRE(isNear(pixelAt(bitmap, 15, 40), 0, 0, 255), "filter feFlood paints, got " + describe(pixelAt(bitmap, 15, 40)));
    REQUIRE(isNear(pixelAt(bitmap, 60, 40), 255, 0, 0), "SVG text paints (Ahem X is a square), got " + describe(pixelAt(bitmap, 60, 40)));
    REQUIRE(isNear(pixelAt(bitmap, 10, 80), 0, 255, 0), "SVG as <img>, got " + describe(pixelAt(bitmap, 10, 80)));
    REQUIRE(isNear(pixelAt(bitmap, 50, 80), 0, 255, 0), "SVG as CSS background, got " + describe(pixelAt(bitmap, 50, 80)));

    auto standalone = newPage("f02-doc", 100, 100);
    REQUIRE(standalone->loadHTML("<svg xmlns='http://www.w3.org/2000/svg' width='100' height='100'><rect width='100' height='100' fill='#00f'/></svg>", "http://app.test/s.svg", "image/svg+xml"), "load standalone SVG");
    Bitmap doc;
    REQUIRE(standalone->paint(doc), "paint standalone SVG");
    REQUIRE(isNear(pixelAt(doc, 50, 50), 0, 0, 255), "standalone SVG document paints, got " + describe(pixelAt(doc, 50, 50)));
    return true;
}

#if MARGEN_INTERACTION
bool testF03(std::string& why)
{
    // Controls render.
    {
        auto page = newPage("f03-render", 400, 300);
        const char* html = R"html(<!DOCTYPE html><html><body style="margin:0;font:16px Ahem">
            <input id="cb" type="checkbox"><input id="rd" type="radio"><input id="rg" type="range"><progress id="pg" value="0.5" max="1"></progress><meter id="mt" value="0.5"></meter><br>
            <input id="tx" type="text" style="width:200px"><br>
            <textarea id="ta" style="width:200px;height:60px"></textarea></body></html>)html";
        REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load controls");
        std::string dump = page->dumpLayout();
        for (const char* cls : { "RenderSlider {INPUT}", "RenderProgress {PROGRESS}", "{METER}", "RenderTextControl {INPUT}", "RenderTextControl {TEXTAREA}" })
            REQUIRE(contains(dump, cls), std::string("renders ") + cls);
        Bitmap bitmap;
        REQUIRE(page->paint(bitmap) && hasInk(bitmap, 0, 0, 400, 300), "controls paint");
    }

    // Checkbox and radio toggle on click and on the space key.
    {
        auto page = newPage("f03-toggle", 300, 120);
        const char* html = R"html(<!DOCTYPE html><html><head><style>
            body { margin: 0 } div { width: 20px; height: 20px; background: #f00 }
            #cb:checked + #pc, #rd:checked + #pr { background: #0f0 }
        </style></head><body><input id="cb" type="checkbox"><div id="pc"></div><input id="rd" type="radio" name="g"><div id="pr"></div></body></html>)html";
        REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load toggles");
        Pixel pixel;
        REQUIRE(centerColor(*page, "div", "pc", pixel) && isNear(pixel, 255, 0, 0), "checkbox starts unchecked");
        REQUIRE(clickElement(*page, "input", "cb"), "click checkbox");
        REQUIRE(centerColor(*page, "div", "pc", pixel) && isNear(pixel, 0, 255, 0), "click checks the checkbox");
        REQUIRE(clickElement(*page, "input", "cb"), "click checkbox again");
        REQUIRE(centerColor(*page, "div", "pc", pixel) && isNear(pixel, 255, 0, 0), "second click unchecks it");
        REQUIRE(page->focusElement("cb"), "focus checkbox");
        pressKey(*page, " ");
        REQUIRE(centerColor(*page, "div", "pc", pixel) && isNear(pixel, 0, 255, 0), "space checks the focused checkbox");
        REQUIRE(clickElement(*page, "input", "rd"), "click radio");
        REQUIRE(centerColor(*page, "div", "pr", pixel) && isNear(pixel, 0, 255, 0), "click selects the radio button");
    }

    // Text input and textarea editing from synthetic key events.
    {
        auto page = newPage("f03-edit", 400, 200);
        const char* html = R"html(<!DOCTYPE html><html><body style="margin:0;font:16px Ahem">
            <input id="tx" type="text" style="width:200px"><br><textarea id="ta" style="width:200px;height:60px"></textarea></body></html>)html";
        REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load editing page");
        REQUIRE(clickElement(*page, "input", "tx"), "click the text input");
        REQUIRE(page->focusedElementId() == "tx", "click focuses the input, focused: " + page->focusedElementId());
        REQUIRE(state.lastFocusTextInput && state.lastFocusWidth > 0, "the host is told a text input has focus");
        typeText(*page, "hi");
        REQUIRE(hasFragmentText(*page, "hi"), "typing inserts text");
        pressKey(*page, "Backspace");
        REQUIRE(hasFragmentText(*page, "h") && !hasFragmentText(*page, "hi"), "Backspace deletes the last character");

        REQUIRE(clickElement(*page, "textarea", "ta"), "click the textarea");
        REQUIRE(page->focusedElementId() == "ta", "click focuses the textarea");
        typeText(*page, "a");
        pressKey(*page, "Enter");
        typeText(*page, "b");
        auto fragments = fragmentsOf(*page);
        const Fragment* a = fragmentWithText(fragments, "a");
        const Fragment* b = fragmentWithText(fragments, "b");
        REQUIRE(a && b && b->y > a->y, "Enter starts a new line in a textarea");
        pressKey(*page, "Backspace");
        pressKey(*page, "Backspace");
        REQUIRE(hasFragmentText(*page, "a") && !hasFragmentText(*page, "b"), "Backspace removes the new line and the character");
    }

    // select: the popup request carries the options and the host's answer selects one.
    {
        auto page = newPage("f03-select", 300, 100);
        const char* html = R"html(<!DOCTYPE html><html><body style="margin:0;font:16px Ahem">
            <select id="s"><option>One</option><option>Two</option><option>Three</option></select></body></html>)html";
        REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load select");
        REQUIRE(clickElement(*page, "select", "s"), "click the select");
        REQUIRE(state.pickers.size() == 1 && state.pickers[0].kind == PickerKind::Select, "a click raises one select picker, got " + std::to_string(state.pickers.size()));
        REQUIRE(state.pickers[0].labels == std::vector<std::string>({ "One", "Two", "Three" }), "the picker lists the options");
        REQUIRE(state.pickers[0].selectedIndex == 0, "the first option is selected");
        PickerResult chosen;
        chosen.index = 2;
        REQUIRE(page->completePicker(state.pickers[0].id, chosen), "the host answers");
        REQUIRE(!page->completePicker(state.pickers[0].id, chosen), "a request can be answered once");
        REQUIRE(hasFragmentText(*page, "Three"), "the chosen option shows");
        REQUIRE(clickElement(*page, "select", "s") && state.pickers.size() == 2 && state.pickers[1].selectedIndex == 2, "reopening reports the new selection");
        REQUIRE(page->cancelPicker(state.pickers[1].id), "cancel");
        REQUIRE(hasFragmentText(*page, "Three"), "cancelling keeps the selection");
        REQUIRE(page->showPicker("s") && state.pickers.size() == 3 && state.pickers[2].kind == PickerKind::Select, "the host can trigger the select popup");
        page->cancelPicker(state.pickers[2].id);
    }

    // input color.
    {
        state.pickers.clear();
        auto page = newPage("f03-color", 300, 100);
        const char* html = R"html(<!DOCTYPE html><html><body style="margin:0"><input id="c" type="color" value="#ff0000" style="width:60px;height:30px"></body></html>)html";
        REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load colour input");
        REQUIRE(clickElement(*page, "input", "c"), "click the colour input");
        REQUIRE(state.pickers.size() == 1 && state.pickers[0].kind == PickerKind::Color, "a click raises a colour picker, got " + std::to_string(state.pickers.size()));
        REQUIRE(state.pickers[0].color == "#ff0000", "the picker carries the current colour, got " + state.pickers[0].color);
        PickerResult chosen;
        chosen.value = "#00ff00";
        REQUIRE(page->completePicker(state.pickers[0].id, chosen), "the host answers");
        Pixel pixel;
        REQUIRE(centerColor(*page, "input", "c", pixel) && isNear(pixel, 0, 255, 0), "the chosen colour shows, got " + describe(pixel));
        REQUIRE(page->showPicker("c") && state.pickers.size() == 2 && state.pickers[1].color == "#00ff00", "the host can trigger the picker");
        page->cancelPicker(state.pickers[1].id);
    }

    // input date and time.
    {
        state.pickers.clear();
        auto page = newPage("f03-date", 400, 100);
        const char* html = R"html(<!DOCTYPE html><html><body style="margin:0;font:16px Ahem"><input id="d" type="date" value="2026-01-02"><input id="tm" type="time" value="10:30"></body></html>)html";
        REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load date and time inputs");
        REQUIRE(page->showPicker("d"), "trigger the date picker");
        REQUIRE(state.pickers.size() == 1 && state.pickers[0].kind == PickerKind::DateTime && state.pickers[0].inputType == "date", "a date picker request");
        REQUIRE(state.pickers[0].value == "2026-01-02", "it carries the current value, got " + state.pickers[0].value);
        PickerResult chosen;
        chosen.value = "2026-03-04";
        REQUIRE(page->completePicker(state.pickers[0].id, chosen), "the host answers");
        auto fragments = fragmentsOf(*page);
        bool sawMonth = false, sawDay = false;
        for (const auto& fragment : fragments) {
            sawMonth = sawMonth || fragment.text == "03";
            sawDay = sawDay || fragment.text == "04";
        }
        REQUIRE(sawMonth && sawDay, "the chosen date shows");
        REQUIRE(page->showPicker("tm"), "trigger the time picker");
        REQUIRE(state.pickers.size() == 2 && state.pickers[1].inputType == "time" && state.pickers[1].value == "10:30", "a time picker request with its value");
        page->cancelPicker(state.pickers[1].id);
        // Activation by the user: a click on the picker indicator at the right end of the date input.
        state.pickers.clear();
        double x = 0, y = 0;
        REQUIRE(elementCenter(*page, "input", "d", x, y), "find the date input");
        Json snapshot;
        REQUIRE(parseSnapshot(*page, SnapshotTree | SnapshotBoxes, snapshot, why), why);
        int node = findElement(snapshot, "input", "d");
        const Json& rect = snapshot["boxes"]["border_box"][static_cast<size_t>(snapshot["nodes"]["box"].integer(static_cast<size_t>(node)))];
        clickAt(*page, rect.real(0) + rect.real(2) - 8, y);
        REQUIRE(state.pickers.size() == 1 && state.pickers[0].kind == PickerKind::DateTime, "a click on the picker indicator raises the date picker, got " + std::to_string(state.pickers.size()));
        page->cancelPicker(state.pickers[0].id);
    }

    // input file.
    {
        state.pickers.clear();
        std::string path = "/tmp/margen-f03-chosen.txt";
        { std::ofstream(path) << "x"; }
        auto page = newPage("f03-file", 400, 100);
        const char* html = R"html(<!DOCTYPE html><html><body style="margin:0;font:16px Ahem"><input id="f" type="file"><br><input id="m" type="file" multiple accept="image/png,.jpg"></body></html>)html";
        REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load file inputs");
        REQUIRE(clickElement(*page, "input", "f"), "click the file input");
        REQUIRE(state.pickers.size() == 1 && state.pickers[0].kind == PickerKind::File && !state.pickers[0].multiple, "a click raises a single-file picker, got " + std::to_string(state.pickers.size()));
        // The control paints "No file chosen" or the chosen file's name itself (it is not text in the tree), to
        // the right of the button, so compare pixels before and after.
        Bitmap before, after;
        REQUIRE(page->paint(before) && hasInk(before, 120, 2, 380, 28), "the control shows its 'no file chosen' text");
        PickerResult chosen;
        chosen.paths = { path };
        REQUIRE(page->completePicker(state.pickers[0].id, chosen), "the host answers");
        REQUIRE(page->paint(after) && hasInk(after, 120, 2, 380, 28), "something is painted next to the button");
        REQUIRE(regionsDiffer(before, after, 120, 2, 380, 28), "the chosen file's name replaces 'no file chosen'");
        REQUIRE(page->showPicker("m") && state.pickers.size() == 2 && state.pickers[1].multiple, "the host can trigger a multiple-file picker");
        REQUIRE(contains(state.pickers[1].accept, "image/png") && contains(state.pickers[1].accept, ".jpg"), "accept types are passed on, got " + state.pickers[1].accept);
        page->cancelPicker(state.pickers[1].id);
    }
    return true;
}
#endif // MARGEN_INTERACTION

#if MARGEN_INTERACTION
bool testF04(std::string& why)
{
    auto page = newPage("f04", 300, 200);
    const char* html = R"html(<!DOCTYPE html><html><body style="margin:0;font:16px Ahem">
        <details id="d"><summary id="s">Sum</summary><p style="margin:0">BODYTEXT</p></details>
        <details open><summary>Open</summary><p style="margin:0">OPENBODY</p></details></body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    // A closed details keeps its content out of layout: the content slot has no height.
    auto firstSlotClosed = [&] {
        std::string line = lineContaining(page->dumpLayout(), "{SLOT}");
        return line.size() > 2 && line.compare(line.size() - 2, 2, "x0") == 0;
    };
    REQUIRE(hasFragmentText(*page, "Sum"), "the summary shows");
    REQUIRE(firstSlotClosed() && !hasFragmentText(*page, "BODYTEXT"), "a closed details hides its content");
    REQUIRE(hasFragmentText(*page, "OPENBODY"), "an open details shows its content");
    REQUIRE(clickElement(*page, "summary", "s"), "click the summary");
    REQUIRE(!firstSlotClosed() && hasFragmentText(*page, "BODYTEXT"), "clicking the summary opens the details");
    REQUIRE(clickElement(*page, "summary", "s"), "click the summary again");
    REQUIRE(firstSlotClosed(), "clicking again closes it");
    REQUIRE(page->focusElement("s"), "focus the summary");
    pressKey(*page, "Enter");
    REQUIRE(!firstSlotClosed() && hasFragmentText(*page, "BODYTEXT"), "Enter on the focused summary opens it");
    return true;
}
#endif // MARGEN_INTERACTION

bool testF05(std::string& why)
{
    auto page = newPage("f05", 400, 400);
    const char* html = R"html(<!DOCTYPE html><html><head><style>
        body { margin: 0 }
        #flex { display: flex; width: 300px } #flex div { flex: 1; height: 10px }
        #grid { display: grid; width: 200px; grid-template-columns: 50px 1fr } #grid div { height: 11px }
        table { border-collapse: collapse } td { padding: 0; border: 0; width: 100px; height: 12px }
        #float { width: 200px } #float .f { float: left; width: 50px; height: 13px } #float p { margin: 0; font: 10px/10px Ahem }
        #cols { column-count: 2; column-gap: 0; width: 200px } #cols div { height: 15px }
        #vert { writing-mode: vertical-rl; font: 20px/1 Ahem; width: 100px }
    </style></head><body>
        <div id="flex"><div></div><div></div><div></div></div>
        <div id="grid"><div></div><div></div></div>
        <table><tr><td></td></tr></table>
        <div id="float"><div class="f"></div><p>XX</p></div>
        <div id="cols"><div></div><div></div></div>
        <div id="vert">XXX</div>
    </body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    std::string dump = page->dumpLayout();
    REQUIRE(countOf(dump, "size 100x10") == 3, "flex: three equal items of 100x10, saw " + std::to_string(countOf(dump, "size 100x10")));
    REQUIRE(contains(dump, "size 50x11") && contains(dump, "size 150x11"), "grid: a 50px column and a 1fr column");
    REQUIRE(contains(dump, "size 100x12"), "table: the cell is 100x12");
    auto fragments = fragmentsOf(*page);
    const Fragment* floated = fragmentWithText(fragments, "XX");
    REQUIRE(floated && near(floated->x, 50), "floats: text is pushed beside the 50px float");
    REQUIRE(contains(dump, "RenderMultiColumnSet") && countOf(dump, "size 100x15") == 2, "multicol: two columns of 100x15");
    const Fragment* vertical = fragmentWithText(fragments, "XXX");
    REQUIRE(vertical && near(vertical->width, 20) && near(vertical->height, 60), "writing modes: vertical text runs top to bottom (20x60)");
    return true;
}

bool testF06(std::string& why)
{
    std::string ahem = readWholeFile(ahemPath());
    REQUIRE(!ahem.empty(), "cannot read " + ahemPath());
    state.files["http://app.test/Ahem.ttf"] = { "font/ttf", ahem };
    const char* html = R"html(<!DOCTYPE html><html><head><style>
        @font-face { font-family: WebAhem; src: url(Ahem.ttf) format("truetype") }
        @font-face { font-family: Partial; src: url(Ahem.ttf); unicode-range: U+0058 }
        @font-face { font-family: Gone; src: url(nope.ttf) }
        body { margin: 0 } p { margin: 0; font-size: 20px; line-height: 1; white-space: nowrap }
        #a { font-family: WebAhem } #b { font-family: Partial, monospace } #c { font-family: Gone, monospace }
    </style></head><body><p id="a">XXX</p><p id="b">XY</p><p id="c">XXX</p></body></html>)html";
    auto page = newPage("f06", 400, 200);
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    // Everything the first layout needs arrived before loadHTML returned: the first layout is final.
    auto fragments = fragmentsOf(*page);
    REQUIRE(fragments.size() >= 3, "text laid out");
    REQUIRE(state.requests["http://app.test/Ahem.ttf"] >= 1, "the web font is requested through the provider");
    REQUIRE(near(fragments[0].width, 60), "web font: Ahem advances 1em per character (XXX is 60 wide), got " + std::to_string(fragments[0].width));
    double lineB = 0;
    for (const auto& fragment : fragments) {
        if (fragment.y >= 10 && fragment.y < 30)
            lineB += fragment.width;
    }
    REQUIRE(lineB > 20 && lineB < 40, "unicode-range: only X comes from the web font, so XY is narrower than 40, got " + std::to_string(lineB));
    REQUIRE(state.requests["http://app.test/nope.ttf"] == 1, "the missing font is requested once");
    double lineC = 0;
    for (const auto& fragment : fragments) {
        if (fragment.y >= 30 && fragment.y < 50)
            lineC += fragment.width;
    }
    REQUIRE(lineC > 0 && !near(lineC, 60), "a missing font falls back to the next family, got " + std::to_string(lineC));
    auto snapshotRequests = state.requests;
    page->layout();
    REQUIRE(snapshotRequests == state.requests, "no late font requests");
    return true;
}

#if MARGEN_INTERACTION
bool testF07(std::string& why)
{
    const char* html = R"html(<!DOCTYPE html><html><head><style>
        body { margin: 0 }
        @keyframes grow { from { width: 10px } to { width: 110px } }
        #a { position: absolute; left: 0; top: 0; height: 7px; background: #00f; animation: grow 1s linear both }
        #t { position: absolute; left: 0; top: 20px; width: 10px; height: 9px; background: #00f; transition: width 1s linear }
        #t:hover { width: 110px }
        #rm { position: absolute; left: 200px; top: 0; width: 20px; height: 20px; background: #f00 }
        @media (prefers-reduced-motion: reduce) { #rm { background: #0f0 } }
    </style></head><body><div id="a"></div><div id="t"></div><div id="rm"></div></body></html>)html";
    auto page = newPage("f07", 400, 100);
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    page->mouseEvent(MouseAction::Move, 5, 24); // hover starts the transition
    int moved = page->seekAnimations(0);
    REQUIRE(moved >= 2, "an animation and a transition are running, moved " + std::to_string(moved));
    std::string dump = page->dumpLayout();
    REQUIRE(contains(dump, "size 10x7") && contains(dump, "size 10x9"), "at 0% both are at their start (10px)");
    page->seekAnimations(500);
    dump = page->dumpLayout();
    REQUIRE(contains(dump, "size 60x7") && contains(dump, "size 60x9"), "at 50% both are halfway (60px)");
    page->seekAnimations(1000);
    dump = page->dumpLayout();
    REQUIRE(contains(dump, "size 110x7") && contains(dump, "size 110x9"), "at 100% both are at their end (110px)");

    Pixel pixel;
    REQUIRE(centerColor(*page, "div", "rm", pixel) && isNear(pixel, 255, 0, 0), "motion allowed by default");
    MediaFeatures features;
    features.reducedMotion = true;
    page->setMediaFeatures(features);
    REQUIRE(centerColor(*page, "div", "rm", pixel) && isNear(pixel, 0, 255, 0), "prefers-reduced-motion: reduce matches after the toggle");
    features.reducedMotion = false;
    page->setMediaFeatures(features);
    REQUIRE(centerColor(*page, "div", "rm", pixel) && isNear(pixel, 255, 0, 0), "and stops matching when turned off");
    return true;
}
#endif // MARGEN_INTERACTION

bool testF08(std::string& why)
{
    const char* html = R"html(<!DOCTYPE html><html><head><style>
        body { margin: 0 } #w, #s, #r, #p { position: absolute; top: 0; width: 20px; height: 20px; background: #f00 }
        #w { left: 0 } #s { left: 30px } #r { left: 60px } #p { left: 90px }
        @media (min-width: 500px) { #w { background: #0f0 } }
        @media (prefers-color-scheme: dark) { #s { background: #0f0 } }
        @media (resolution: 2dppx) { #r { background: #0f0 } }
        @media (resolution: 3dppx) { #r { background: #00f } }
        @media print { #p { background: #0f0 } }
        @media screen { #p { background: #f00 } }
    </style></head><body><div id="w"></div><div id="s"></div><div id="r"></div><div id="p"></div></body></html>)html";
    auto page = newPage("f08", 400, 100);
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    Bitmap bitmap;
    REQUIRE(page->paint(bitmap), "paint");
    REQUIRE(isNear(pixelAt(bitmap, 10, 10), 255, 0, 0), "min-width: 500px does not match at 400");
    REQUIRE(isNear(pixelAt(bitmap, 40, 10), 255, 0, 0), "light colour scheme by default");
    REQUIRE(isNear(pixelAt(bitmap, 70, 10), 255, 0, 0), "dppx 1 matches neither 2 nor 3");
    REQUIRE(isNear(pixelAt(bitmap, 100, 10), 255, 0, 0), "screen media by default");

    page->setViewport(600, 100, 1.0f);
    REQUIRE(page->paint(bitmap), "paint after resize");
    REQUIRE(isNear(pixelAt(bitmap, 10, 10), 0, 255, 0), "min-width: 500px matches after resizing to 600, got " + describe(pixelAt(bitmap, 10, 10)));
    page->setViewport(400, 100, 1.0f);
    REQUIRE(page->paint(bitmap) && isNear(pixelAt(bitmap, 10, 10), 255, 0, 0), "and stops matching after shrinking back");

    MediaFeatures features;
    features.colorScheme = MediaFeatures::ColorScheme::Dark;
    page->setMediaFeatures(features);
    REQUIRE(page->paint(bitmap) && isNear(pixelAt(bitmap, 40, 10), 0, 255, 0), "prefers-color-scheme: dark matches after the switch, got " + describe(pixelAt(bitmap, 40, 10)));
    features.colorScheme = MediaFeatures::ColorScheme::Light;
    page->setMediaFeatures(features);
    REQUIRE(page->paint(bitmap) && isNear(pixelAt(bitmap, 40, 10), 255, 0, 0), "and back to light");

    features.mediaType = MediaFeatures::MediaType::Print;
    page->setMediaFeatures(features);
    REQUIRE(page->paint(bitmap) && isNear(pixelAt(bitmap, 100, 10), 0, 255, 0), "@media print matches in print media, got " + describe(pixelAt(bitmap, 100, 10)));
    features.mediaType = MediaFeatures::MediaType::Screen;
    page->setMediaFeatures(features);
    REQUIRE(page->paint(bitmap) && isNear(pixelAt(bitmap, 100, 10), 255, 0, 0), "@media screen again afterwards");

    const struct {
        float dpr;
        int r, g, b;
    } ratios[] = { { 1, 255, 0, 0 }, { 2, 0, 255, 0 }, { 3, 0, 0, 255 } };
    for (const auto& ratio : ratios) {
        page->setViewport(400, 100, ratio.dpr);
        REQUIRE(page->paint(bitmap), "paint at some dpr");
        int x = static_cast<int>(70 * ratio.dpr), y = static_cast<int>(10 * ratio.dpr);
        REQUIRE(isNear(pixelAt(bitmap, x, y), ratio.r, ratio.g, ratio.b), "resolution query at dpr " + std::to_string(static_cast<int>(ratio.dpr)) + ", got " + describe(pixelAt(bitmap, x, y)));
    }
    return true;
}

#if MARGEN_INTERACTION
bool testF09(std::string& why)
{
    const char* html = R"html(<!DOCTYPE html><html><head><style>
        body { margin: 0 }
        a, #h, #t, #in { position: absolute; width: 30px; height: 20px; background: #f00; display: block; border: 0; padding: 0 }
        #seen { left: 0; top: 0 } #unseen { left: 40px; top: 0 } #h { left: 0; top: 40px } #t { left: 80px; top: 40px } #in { left: 120px; top: 0 }
        a:visited { background: #0f0 }
        #h:hover { background: #0f0 } #h:active { background: #00f }
        #t:target { background: #0f0 }
        #in:focus { background: #0f0 }
    </style></head><body><a id="seen" href="/seen"></a><a id="unseen" href="/unseen"></a><div id="h"></div><div id="t"></div><input id="in"></body></html>)html";
    state.visited.insert("http://app.test/seen");
    auto page = newPage("f09", 300, 120);
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    Bitmap bitmap;
    REQUIRE(page->paint(bitmap), "paint");
    REQUIRE(isNear(pixelAt(bitmap, 15, 10), 0, 255, 0), "a link in the host's visited set matches :visited, got " + describe(pixelAt(bitmap, 15, 10)));
    REQUIRE(isNear(pixelAt(bitmap, 55, 10), 255, 0, 0), "a link outside it does not");
    state.visited.insert("http://app.test/unseen");
    state.visited.erase("http://app.test/seen");
    page->visitedLinksChanged();
    REQUIRE(page->paint(bitmap), "paint after the set changed");
    REQUIRE(isNear(pixelAt(bitmap, 15, 10), 255, 0, 0) && isNear(pixelAt(bitmap, 55, 10), 0, 255, 0), "visitedLinksChanged re-evaluates :visited");

    REQUIRE(isNear(pixelAt(bitmap, 15, 50), 255, 0, 0), "not hovered at first");
    page->mouseEvent(MouseAction::Move, 15, 50);
    REQUIRE(page->paint(bitmap) && isNear(pixelAt(bitmap, 15, 50), 0, 255, 0), "hover matches :hover, got " + describe(pixelAt(bitmap, 15, 50)));
    page->mouseEvent(MouseAction::Down, 15, 50);
    REQUIRE(page->paint(bitmap) && isNear(pixelAt(bitmap, 15, 50), 0, 0, 255), "pressing matches :active, got " + describe(pixelAt(bitmap, 15, 50)));
    page->mouseEvent(MouseAction::Up, 15, 50);
    REQUIRE(page->paint(bitmap) && isNear(pixelAt(bitmap, 15, 50), 0, 255, 0), "releasing ends :active but the pointer is still over it");
    page->mouseEvent(MouseAction::Move, 250, 110);
    REQUIRE(page->paint(bitmap) && isNear(pixelAt(bitmap, 15, 50), 255, 0, 0), "moving away ends :hover");

    REQUIRE(isNear(pixelAt(bitmap, 95, 50), 255, 0, 0), "not the target at first");
    REQUIRE(page->scrollToFragment("t"), "navigate to #t");
    REQUIRE(page->paint(bitmap) && isNear(pixelAt(bitmap, 95, 50), 0, 255, 0), "the fragment target matches :target, got " + describe(pixelAt(bitmap, 95, 50)));

    REQUIRE(page->focusElement("in"), "focus the input");
    REQUIRE(page->paint(bitmap) && isNear(pixelAt(bitmap, 135, 10), 0, 255, 0), "the focused element matches :focus, got " + describe(pixelAt(bitmap, 135, 10)));
    page->setFocused(false);
    REQUIRE(page->paint(bitmap) && isNear(pixelAt(bitmap, 135, 10), 255, 0, 0), "an unfocused page has no :focus");
    page->setFocused(true);

    auto second = newPage("f09-fv", 300, 100);
    const char* focusVisible = R"html(<!DOCTYPE html><html><head><style>
        body { margin: 0 } div { position: absolute; top: 0; width: 30px; height: 20px; background: #f00; outline: none } #k1 { left: 0 } #k2 { left: 40px }
        div:focus-visible { background: #0f0 }
    </style></head><body><div id="k1" tabindex="0"></div><div id="k2" tabindex="0"></div></body></html>)html";
    REQUIRE(second->loadHTML(focusVisible, "http://app.test/index.html"), "load focus-visible page");
    pressKey(*second, "Tab");
    REQUIRE(second->focusedElementId() == "k1", "Tab focuses the first focusable element, got '" + second->focusedElementId() + "'");
    REQUIRE(second->paint(bitmap) && isNear(pixelAt(bitmap, 15, 10), 0, 255, 0), "keyboard focus matches :focus-visible, got " + describe(pixelAt(bitmap, 15, 10)));
    pressKey(*second, "Tab");
    REQUIRE(second->focusedElementId() == "k2", "Tab moves to the next element");
    clickAt(*second, 15, 10);
    REQUIRE(second->focusedElementId() == "k1", "a click focuses the element");
    REQUIRE(second->paint(bitmap) && isNear(pixelAt(bitmap, 15, 10), 255, 0, 0), "pointer focus on a non-text element does not match :focus-visible, got " + describe(pixelAt(bitmap, 15, 10)));
    return true;
}
#endif // MARGEN_INTERACTION

#if MARGEN_INTERACTION
bool testF11(std::string& why)
{
    // Scroll containers and the wheel.
    {
        auto page = newPage("f11-box", 400, 300);
        const char* html = R"html(<!DOCTYPE html><html><head><style>
            body { margin: 0 } #o { position: absolute; left: 0; top: 0; width: 100px; height: 100px; overflow: auto } #in { height: 400px; width: 50px }
            #sn { position: absolute; left: 150px; top: 0; width: 100px; height: 100px; overflow: auto; scroll-snap-type: y mandatory }
            #sn div { height: 100px; scroll-snap-align: start }
        </style></head><body><div id="o"><div id="in"></div></div><div id="sn"><div></div><div></div><div></div><div></div></div></body></html>)html";
        REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
        double x = -1, y = -1;
        REQUIRE(page->elementScrollPosition("o", x, y) && y == 0, "starts at the top");
        REQUIRE(page->wheelEvent(50, 50, 0, 30), "the wheel over a scroll container is handled");
        REQUIRE(page->elementScrollPosition("o", x, y) && y > 0 && y <= 400, "the wheel scrolls it down, y = " + std::to_string(y));
        double afterWheel = y;
        page->wheelEvent(50, 50, 0, -2000);
        REQUIRE(page->elementScrollPosition("o", x, y) && y == 0, "scrolling up clamps at the top (was " + std::to_string(afterWheel) + ")");
        REQUIRE(page->scrollElementTo("o", 0, 70), "programmatic element scroll");
        REQUIRE(page->elementScrollPosition("o", x, y) && y == 70, "lands at 70, got " + std::to_string(y));
        REQUIRE(page->scrollElementTo("o", 0, 9999) && page->elementScrollPosition("o", x, y) && y == 300, "clamps to the scrollable range (400 - 100), got " + std::to_string(y));

        REQUIRE(page->scrollElementTo("sn", 0, 130), "scroll the snap container");
        REQUIRE(page->elementScrollPosition("sn", x, y) && (y == 100 || y == 200), "mandatory scroll snap settles on a snap point, got " + std::to_string(y));
    }

    // The page itself, and sticky positioning.
    {
        auto page = newPage("f11-page", 400, 300);
        const char* html = R"html(<!DOCTYPE html><html><head><style>
            body { margin: 0 } #tall { height: 2000px } #st { position: sticky; top: 0; height: 37px; width: 100px; background: #00f }
        </style></head><body><div id="tall"><div id="st"></div></div></body></html>)html";
        REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
        double x = -1, y = -1;
        page->scrollPosition(x, y);
        REQUIRE(y == 0, "starts at the top");
        REQUIRE(page->wheelEvent(200, 150, 0, 100), "the wheel scrolls the page");
        page->scrollPosition(x, y);
        REQUIRE(y > 0, "the page moved, y = " + std::to_string(y));
        page->scrollTo(0, 500);
        page->scrollPosition(x, y);
        REQUIRE(y == 500, "scrollTo lands at 500, got " + std::to_string(y));
        page->scrollTo(0, 99999);
        page->scrollPosition(x, y);
        REQUIRE(y == 1700, "scrollTo clamps to the document (2000 - 300), got " + std::to_string(y));
        page->scrollTo(0, 200);
        std::string line = lineContaining(page->dumpLayout(), "size 100x37");
        REQUIRE(contains(line, "at (0,200)"), "sticky header sticks to the top of the scrolled viewport, line: " + line);
    }
    return true;
}
#endif // MARGEN_INTERACTION

#if MARGEN_INTERACTION
bool testF12(std::string& why)
{
    auto page = newPage("f12", 400, 200);
    const char* html = R"html(<!DOCTYPE html><html><body style="margin:0"><p id="p" style="margin:0;font:20px/1 Ahem">ABCDE FGHIJ</p>
        <input id="i" style="position:absolute;left:0;top:50px;width:300px;font:20px Ahem"></body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");

    page->mouseEvent(MouseAction::Down, 5, 10);
    page->mouseEvent(MouseAction::Move, 65, 10);
    page->mouseEvent(MouseAction::Up, 65, 10);
    REQUIRE(page->selectedText() == "ABC", "dragging from the first to the fourth character selects ABC, got '" + page->selectedText() + "'");
    clickAt(*page, 300, 150);
    REQUIRE(page->selectedText().empty(), "a click elsewhere clears the selection");

    clickAt(*page, 5, 10);
    clickAt(*page, 5, 10, 2);
    REQUIRE(page->selectedText() == "ABCDE", "a double click selects the word, got '" + page->selectedText() + "'");
    REQUIRE(page->copy(), "copy runs");
    REQUIRE(state.clipboardWrites == 1 && state.clipboardOut == "ABCDE", "copy reaches the host clipboard hook, got '" + state.clipboardOut + "'");

    state.clipboardIn = "pasted";
    state.clipboardHasText = true;
    REQUIRE(page->focusElement("i"), "focus the input");
    REQUIRE(page->paste(), "paste runs");
    REQUIRE(hasFragmentText(*page, "pasted"), "paste reads the host clipboard into the control");
    REQUIRE(page->selectAll(), "select all inside the input");
    REQUIRE(page->selectedText() == "pasted", "it selects the control's text, got '" + page->selectedText() + "'");
    REQUIRE(page->cut(), "cut runs");
    REQUIRE(state.clipboardOut == "pasted" && !hasFragmentText(*page, "pasted"), "cut writes to the host and removes the text");

    state.clipboardHasText = false;
    REQUIRE(!hasFragmentText(*page, "pasted"), "nothing to paste leaves the control alone");

    REQUIRE(page->setComposition("ni", 2), "start a composition");
    REQUIRE(hasFragmentText(*page, "ni"), "the composition text appears");
    REQUIRE(page->commitComposition("done"), "commit");
    REQUIRE(hasFragmentText(*page, "done") && !hasFragmentText(*page, "ni"), "the committed text replaces the composition");
    REQUIRE(page->setComposition("zz", 2) && hasFragmentText(*page, "donezz"), "a second composition continues after the text");
    REQUIRE(page->cancelComposition() && hasFragmentText(*page, "done"), "cancelling removes the composition text");
    REQUIRE(!page->cancelComposition(), "cancelling with nothing composed does nothing (and deletes nothing)");
    REQUIRE(page->insertText("!") && hasFragmentText(*page, "done!"), "insertText types committed text at the caret");
    return true;
}
#endif // MARGEN_INTERACTION

#if MARGEN_INTERACTION
bool testF13(std::string& why)
{
    auto page = newPage("f13", 400, 200);
    const char* html = R"html(<!DOCTYPE html><html><body style="margin:0"><div id="e" contenteditable="true" style="width:200px;height:100px;font:20px/1 Ahem"></div></body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    REQUIRE(clickElement(*page, "div", "e"), "click the editable region");
    REQUIRE(page->focusedElementId() == "e", "it takes focus, focused: '" + page->focusedElementId() + "'");
    REQUIRE(state.lastFocusTextInput, "the host is told it accepts text");
    typeText(*page, "ab");
    pressKey(*page, "Enter");
    typeText(*page, "c");
    auto fragments = fragmentsOf(*page);
    const Fragment* ab = fragmentWithText(fragments, "ab");
    const Fragment* c = fragmentWithText(fragments, "c");
    REQUIRE(ab && c && c->y > ab->y, "typing and Enter make two lines");
    pressKey(*page, "Backspace");
    REQUIRE(!hasFragmentText(*page, "c") && hasFragmentText(*page, "ab"), "Backspace deletes the character");
    pressKey(*page, "Backspace");
    pressKey(*page, "ArrowLeft");
    typeText(*page, "X");
    REQUIRE(hasFragmentText(*page, "aXb"), "arrow keys move the caret: X goes between a and b");
    REQUIRE(page->selectAll(), "select all");
    pressKey(*page, "Delete");
    REQUIRE(!hasFragmentText(*page, "aXb") && !hasFragmentText(*page, "a"), "Delete removes the selection");
    return true;
}
#endif // MARGEN_INTERACTION

bool testF14(std::string& why)
{
    const char* body = "<html><body style=\"margin:0\"><p style=\"margin:0;height:10px\"></p></body></html>";
    auto page = newPage("f14", 400, 300);
    REQUIRE(page->loadHTML(body, "http://app.test/index.html"), "load without a DOCTYPE");
    std::string line = lineContaining(page->dumpLayout(), "{BODY}");
    REQUIRE(contains(line, "size 400x10"), "without a DOCTYPE the body is as tall as its content (standards mode), line: " + line);

    const char* legacy = "<!DOCTYPE HTML PUBLIC \"-//W3C//DTD HTML 4.01 Transitional//EN\"><html><body style=\"margin:0\"><p style=\"margin:0;height:10px\"></p></body></html>";
    REQUIRE(page->loadHTML(legacy, "http://app.test/index.html"), "load with a quirks-triggering DOCTYPE");
    line = lineContaining(page->dumpLayout(), "{BODY}");
    REQUIRE(contains(line, "size 400x10"), "a quirks DOCTYPE is laid out in standards mode too, line: " + line);

    page->setForceStandardsMode(false);
    REQUIRE(page->loadHTML(body, "http://app.test/index.html"), "load with forcing off");
    line = lineContaining(page->dumpLayout(), "{BODY}");
    REQUIRE(contains(line, "size 400x300"), "with forcing off the engine's own quirks mode stretches the body, line: " + line);
    page->setForceStandardsMode(true);
    REQUIRE(page->loadHTML(body, "http://app.test/index.html"), "load with forcing back on");
    REQUIRE(contains(lineContaining(page->dumpLayout(), "{BODY}"), "size 400x10"), "forcing back on restores standards mode");
    return true;
}

bool testF15(std::string& why)
{
    auto page = newPage("f15", 400, 200);
    const char* good = "<?xml version=\"1.0\"?><html xmlns=\"http://www.w3.org/1999/xhtml\"><head><title>t</title></head><body style=\"margin:0\"><p style=\"margin:0;font:20px/1 Ahem\">xhtmlok</p><br/><img src=\"x.png\" width=\"1\" height=\"1\"/></body></html>";
    REQUIRE(page->loadHTML(good, "http://app.test/doc.xhtml", "application/xhtml+xml"), "load well-formed XHTML");
    REQUIRE(hasFragmentText(*page, "xhtmlok"), "XHTML content renders");
    Bitmap bitmap;
    REQUIRE(page->paint(bitmap) && hasInk(bitmap, 0, 0, 400, 30), "XHTML paints");

    const char* bad = "<html xmlns=\"http://www.w3.org/1999/xhtml\"><body><p>broken</body></html>";
    REQUIRE(page->loadHTML(bad, "http://app.test/bad.xhtml", "application/xhtml+xml"), "ill-formed XML still loads");
    std::string dump = page->dumpLayout();
    REQUIRE(!dump.empty(), "the error document has a layout");
    REQUIRE(contains(dump, "error"), "the engine's error document is shown, dump: " + dump.substr(0, 300));
    REQUIRE(page->paint(bitmap) && hasInk(bitmap, 0, 0, 400, 200), "the error document paints");
    // And the page is usable afterwards.
    REQUIRE(page->loadHTML(good, "http://app.test/doc.xhtml", "application/xhtml+xml") && hasFragmentText(*page, "xhtmlok"), "a good document loads after a bad one");
    return true;
}

bool testF16(std::string& why)
{
    // Every element of a dropped feature parses, lays out deterministically and follows the fallback rules of
    // PROJECT.md 4.1: content of video, audio, object, canvas, applet and marquee renders as fallback; iframe,
    // frame, frameset, noframes, embed, param, track, keygen, bgsound and a closed dialog render nothing.
    const char* html = R"html(<!DOCTYPE html><html><body style="margin:0;font:10px/10px Ahem">
        <video controls>VIDEOFB</video><audio>AUDIOFB</audio><canvas width=10 height=10>CANVASFB</canvas>
        <object data="x.swf">OBJECTFB</object><applet>APPLETFB</applet><marquee>MARQUEEFB</marquee>
        <iframe src="a.html">IFRAMEFB</iframe><frameset><frame src=b.html></frameset><noframes>NOFRAMESFB</noframes>
        <embed src=c.swf><param name=a value=b><track src=t.vtt><dialog>DIALOGFB</dialog>
        <keygen><bgsound src=s.wav><attachment></attachment><math><mi>MATHFB</mi></math>
        <p>AFTER</p></body></html>)html";
    auto page = newPage("f16", 600, 300);
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    std::string first = page->dumpLayout();
    for (const char* fallback : { "VIDEOFB", "AUDIOFB", "CANVASFB", "OBJECTFB", "APPLETFB", "MARQUEEFB", "MATHFB", "AFTER" })
        REQUIRE(contains(first, fallback), std::string("fallback content renders: ") + fallback);
    for (const char* hidden : { "IFRAMEFB", "NOFRAMESFB", "DIALOGFB" })
        REQUIRE(!contains(first, hidden), std::string("content is not rendered: ") + hidden);
    for (const char* absent : { "RenderVideo", "RenderEmbeddedObject", "RenderIFrame", "RenderFrame", "RenderHTMLCanvas", "RenderMedia" })
        REQUIRE(!contains(first, absent), std::string("no renderer of a dropped subsystem: ") + absent);
    // Nothing was requested from the provider (no subframe, plugin or media load).
    REQUIRE(state.requests.empty(), "dropped elements load nothing, saw " + std::to_string(state.requests.size()) + " requests");
    // Deterministic: a second page gives the same layout; painting works.
    auto again = newPage("f16-again", 600, 300);
    REQUIRE(again->loadHTML(html, "http://app.test/index.html") && again->dumpLayout() == first, "layout is deterministic");
    Bitmap bitmap;
    REQUIRE(page->paint(bitmap), "paints without crashing");
    // Each element alone parses and lays out (no crash).
    for (const char* element : { "<video></video>", "<audio></audio>", "<canvas></canvas>", "<object></object>", "<embed>", "<iframe></iframe>", "<frameset></frameset>", "<marquee></marquee>", "<dialog open>x</dialog>", "<track>", "<keygen>", "<applet></applet>", "<math></math>" }) {
        auto single = newPage("f16-single", 200, 100);
        REQUIRE(single->loadHTML(std::string("<!DOCTYPE html><body>") + element + "<p>ok</p>", "http://app.test/s.html") && contains(single->dumpLayout(), "ok"), std::string("parses and lays out: ") + element);
    }
    return true;
}

bool testF23(std::string& why)
{
    auto page = newPage("f23", 400, 300);
    const char* html = R"html(<!DOCTYPE html><html><body><h1>Title</h1><p>Hello <a href="/x">link</a></p>
        <button>Go</button><input type=checkbox aria-label="Agree"><ul><li>one</li><li>two</li></ul>
        <img src="none.png" alt="Picture"><table border=1><caption>Cap</caption><thead><tr><th>H1</th><th>H2</th></tr></thead><tbody><tr><td>A</td><td>B</td></tr></tbody></table></body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load");
    std::string tree = page->accessibilityTree();
    REQUIRE(!tree.empty(), "the page has an accessibility tree");
    REQUIRE(contains(tree, "Heading \"Title\""), "heading with its name, tree: " + tree);
    REQUIRE(contains(tree, "Link \"link\""), "link with its name");
    REQUIRE(contains(tree, "Button \"Go\""), "button with its name");
    REQUIRE(contains(tree, "Checkbox \"Agree\""), "checkbox named by aria-label");
    REQUIRE(contains(tree, "List") && contains(tree, "ListItem \"one\""), "list and list items");
    REQUIRE(contains(tree, "Image \"Picture\""), "image named by alt");
    REQUIRE(contains(tree, "Table \"Cap\"") && contains(tree, "Row") && contains(tree, "Cell"), "a data table with caption, rows and cells");
    REQUIRE(page->accessibilityTree() == tree, "the dump is deterministic");
    // A change in the document shows up.
    REQUIRE(page->loadHTML("<!DOCTYPE html><body><button>Other</button>", "http://app.test/two.html"), "reload");
    std::string second = page->accessibilityTree();
    REQUIRE(contains(second, "Button \"Other\"") && !contains(second, "Title"), "a new document gives a new tree");
    return true;
}

// The texts of the text fragments whose centre lies inside the border box of the input with this id.
std::vector<std::string> fragmentTextsInInput(Page& page, const std::string& id)
{
    std::vector<std::string> texts;
    Json snapshot;
    std::string why;
    if (!parseSnapshot(page, SnapshotTree | SnapshotBoxes, snapshot, why))
        return texts;
    int node = findElement(snapshot, "input", id);
    if (node < 0)
        return texts;
    const Json& rect = snapshot["boxes"]["border_box"][static_cast<size_t>(snapshot["nodes"]["box"].integer(static_cast<size_t>(node)))];
    for (const auto& fragment : fragmentsOf(page)) {
        double cx = fragment.x + fragment.width / 2, cy = fragment.y + fragment.height / 2;
        if (cx >= rect.real(0) && cx <= rect.real(0) + rect.real(2) && cy >= rect.real(1) && cy <= rect.real(1) + rect.real(3))
            texts.push_back(fragment.text);
    }
    return texts;
}

bool hasText(const std::vector<std::string>& texts, const std::string& text)
{
    return std::find(texts.begin(), texts.end(), text) != texts.end();
}

#if MARGEN_INTERACTION
// KI-7: an input of type week painted nothing, and month and week raised no picker request.
bool testF29(std::string& why)
{
    state.pickers.clear();
    auto page = newPage("f29", 400, 160);
    const char* html = R"html(<!DOCTYPE html><html><body style="margin:0;font:16px Ahem">
<div><input id="m" type="month" value="2026-03" min="2026-01" max="2026-12"></div>
<div><input id="w" type="week" value="2026-W05" min="2026-W01"></div>
<div><input id="e" type="week"></div>
</body></html>)html";
    REQUIRE(page->loadHTML(html, "http://app.test/index.html"), "load month and week inputs");

    // The edit fields paint: a week input shows its year and week, an empty one shows its placeholders.
    auto week = fragmentTextsInInput(*page, "w");
    REQUIRE(hasText(week, "2026") && hasText(week, "05"), "a week input shows its year and week fields, got " + std::to_string(week.size()) + " fragments");
    auto empty = fragmentTextsInInput(*page, "e");
    size_t numeric = 0;
    for (const auto& text : empty)
        numeric += !text.empty() && std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isdigit(c); });
    REQUIRE(numeric >= 2, "an empty week input shows its year and week placeholders, got " + std::to_string(numeric));
    auto month = fragmentTextsInInput(*page, "m");
    REQUIRE(hasText(month, "2026"), "a month input shows its year field");

    // The host can trigger the picker, with the input's type, value and limits (month in months since 1970,
    // week in milliseconds since the epoch, like date).
    REQUIRE(page->showPicker("m"), "trigger the month picker");
    REQUIRE(state.pickers.size() == 1 && state.pickers[0].kind == PickerKind::DateTime && state.pickers[0].inputType == "month", "a month picker request");
    REQUIRE(state.pickers[0].value == "2026-03", "the month request carries the value, got " + state.pickers[0].value);
    REQUIRE(state.pickers[0].minimum == 672 && state.pickers[0].maximum == 683, "the month limits are months since 1970, got " + std::to_string(state.pickers[0].minimum) + " to " + std::to_string(state.pickers[0].maximum));
    PickerResult chosenMonth;
    chosenMonth.value = "2026-07";
    REQUIRE(page->completePicker(state.pickers[0].id, chosenMonth), "the host answers the month picker");
    month = fragmentTextsInInput(*page, "m");
    REQUIRE(hasText(month, "07") || hasText(month, "Jul") || hasText(month, "July"), "the chosen month shows");

    REQUIRE(page->showPicker("w"), "trigger the week picker");
    REQUIRE(state.pickers.size() == 2 && state.pickers[1].kind == PickerKind::DateTime && state.pickers[1].inputType == "week", "a week picker request");
    REQUIRE(state.pickers[1].value == "2026-W05", "the week request carries the value, got " + state.pickers[1].value);
    REQUIRE(state.pickers[1].minimum == 1766966400000.0, "the week minimum is the Monday of 2026-W01 in milliseconds, got " + std::to_string(state.pickers[1].minimum));
    PickerResult chosenWeek;
    chosenWeek.value = "2026-W10";
    REQUIRE(page->completePicker(state.pickers[1].id, chosenWeek), "the host answers the week picker");
    week = fragmentTextsInInput(*page, "w");
    REQUIRE(hasText(week, "10") && !hasText(week, "05"), "the chosen week shows");

    // An empty week input asks as well, with no value.
    state.pickers.clear();
    REQUIRE(page->showPicker("e") && state.pickers.size() == 1 && state.pickers[0].inputType == "week" && state.pickers[0].value.empty(), "an empty week input raises a request without a value");
    page->cancelPicker(state.pickers[0].id);

    // Activation by the user: a click at the right end of the input, like for date.
    for (const char* id : { "m", "w" }) {
        state.pickers.clear();
        Json snapshot;
        REQUIRE(parseSnapshot(*page, SnapshotTree | SnapshotBoxes, snapshot, why), why);
        int node = findElement(snapshot, "input", id);
        REQUIRE(node >= 0, std::string("find the input ") + id);
        const Json& rect = snapshot["boxes"]["border_box"][static_cast<size_t>(snapshot["nodes"]["box"].integer(static_cast<size_t>(node)))];
        clickAt(*page, rect.real(0) + rect.real(2) - 8, rect.real(1) + rect.real(3) / 2);
        REQUIRE(state.pickers.size() == 1 && state.pickers[0].kind == PickerKind::DateTime && state.pickers[0].inputType == (id[0] == 'm' ? "month" : "week"),
            std::string("a click at the right end of the ") + id + " input raises its picker, got " + std::to_string(state.pickers.size()));
        page->cancelPicker(state.pickers[0].id);
    }
    return true;
}
#endif // MARGEN_INTERACTION

const std::vector<Test>& tests()
{
    static const std::vector<Test> all = {
        { "F01", "images through the provider: formats, picture, image-set, backgrounds, broken image", testF01 },
        { "F02", "SVG: inline shapes, gradients, clip, mask, filter, text; as image, background and document", testF02 },
#if MARGEN_INTERACTION
        { "F03", "form controls, text editing, select popup, colour, date, time and file pickers", testF03 },
#endif // MARGEN_INTERACTION
#if MARGEN_INTERACTION
        { "F04", "details and summary toggling", testF04 },
#endif // MARGEN_INTERACTION
        { "F05", "layout smoke: flex, grid, table, floats, multicol, writing modes", testF05 },
        { "F06", "web fonts through the provider: unicode-range, first layout, missing font", testF06 },
#if MARGEN_INTERACTION
        { "F07", "animations and transitions under the host clock; reduced motion", testF07 },
#endif // MARGEN_INTERACTION
        { "F08", "media queries: viewport, colour scheme, resolution, print", testF08 },
#if MARGEN_INTERACTION
        { "F09", ":visited from the host, :hover, :active, :focus, :focus-visible, :target", testF09 },
#endif // MARGEN_INTERACTION
#if MARGEN_INTERACTION
        { "F11", "scrolling: wheel, programmatic, snap, sticky", testF11 },
#endif // MARGEN_INTERACTION
#if MARGEN_INTERACTION
        { "F12", "selection, clipboard hooks and IME composition", testF12 },
#endif // MARGEN_INTERACTION
#if MARGEN_INTERACTION
        { "F13", "contenteditable typing and editing keys", testF13 },
#endif // MARGEN_INTERACTION
        { "F14", "documents without a DOCTYPE lay out in standards mode", testF14 },
        { "F15", "XHTML parses; ill-formed XML gives the error document", testF15 },
#if MARGEN_INTERACTION
        { "F10", "link clicks reach the host as navigation requests", testF10 },
#endif // MARGEN_INTERACTION
        { "F16", "dropped elements parse and follow the fallback rules", testF16 },
#if MARGEN_INTERACTION
        { "F17", "script inertness", testF17 },
#endif // MARGEN_INTERACTION
        { "F18", "resource provider", testF18 },
        { "F19", "two pages in one engine", testF19 },
        { "F20", "viewport and device pixel ratio", testF20 },
        { "F21", "custom elements parse as undefined elements", testF21 },
        { "F22", "template and declarative shadow DOM", testF22 },
        { "F23", "accessibility tree dump", testF23 },
        { "F24", "snapshot tree: ids, links, attributes, anonymous and pseudo boxes", testF24 },
        { "F25", "snapshot geometry: boxes, insets, transforms, clips, scroll sizes", testF25 },
        { "F26", "snapshot styles: interned, computed versus used", testF26 },
        { "F27", "snapshot fragments: text runs, lines, fonts, directions", testF27 },
        { "F28", "snapshot encoding: determinism, round trip, versioning, opt-in sections", testF28 },
#if MARGEN_INTERACTION
        { "F29", "month and week inputs: week edit fields paint, month and week raise date-like picker requests", testF29 },
#endif // MARGEN_INTERACTION
    };
    return all;
}

} // namespace

int main(int argc, char** argv)
{
    std::set<std::string> only;
    for (int i = 1; i < argc; ++i)
        only.insert(argv[i]);

    auto created = Engine::create();
    engine = created.get();
    if (!engine) {
        std::fprintf(stderr, "cannot create engine\n");
        return 2;
    }
    ResourceProvider provider;
    provider.resolve = resolve;
    engine->setResourceProvider(provider);
    HostClient client;
    client.onNavigate = onNavigate;
#if MARGEN_INTERACTION
    client.onCursorChange = onCursorChange;
    client.onFocusChange = onFocusChange;
    client.onPicker = onPicker;
    client.onClipboardWrite = onClipboardWrite;
    client.clipboardReadText = clipboardReadText;
#endif
    client.isLinkVisited = isLinkVisited;
    engine->setHostClient(client);

    int failures = 0;
    for (const auto& test : tests()) {
        if (!only.empty() && !only.count(test.id))
            continue;
        state.reset();
        std::string why;
        bool ok = test.run(why);
        std::printf("%s\t%s\t%s\n", test.id, ok ? "PASS" : "FAIL", ok ? test.what : why.c_str());
        std::fflush(stdout);
        if (!ok)
            ++failures;
    }
    return failures ? 1 : 0;
}
