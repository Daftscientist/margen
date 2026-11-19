// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// margen_features: feature tests (docs/PHASE1-GOAL.md, F01 to F28), written against the public API only.
// Output: one line per test, "ID<TAB>PASS|FAIL<TAB>detail". Exit code 0 when every test passes.
// Usage: margen_features [ID ...]   (no arguments runs everything)

#include "margen/margen.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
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

struct State {
    std::map<std::string, Resource> files;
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

void onCursorChange(void*, PageId, int)
{
    state.cursorChanges++;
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

const std::vector<Test>& tests()
{
    static const std::vector<Test> all = {
        { "F10", "link clicks reach the host as navigation requests", testF10 },
        { "F17", "script inertness", testF17 },
        { "F18", "resource provider", testF18 },
        { "F19", "two pages in one engine", testF19 },
        { "F20", "viewport and device pixel ratio", testF20 },
        { "F21", "custom elements parse as undefined elements", testF21 },
        { "F22", "template and declarative shadow DOM", testF22 },
        { "F24", "snapshot tree: ids, links, attributes, anonymous and pseudo boxes", testF24 },
        { "F25", "snapshot geometry: boxes, insets, transforms, clips, scroll sizes", testF25 },
        { "F26", "snapshot styles: interned, computed versus used", testF26 },
        { "F27", "snapshot fragments: text runs, lines, fonts, directions", testF27 },
        { "F28", "snapshot encoding: determinism, round trip, versioning, opt-in sections", testF28 },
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
    client.onCursorChange = onCursorChange;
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
