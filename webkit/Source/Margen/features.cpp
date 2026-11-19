// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// margen_features: feature tests (docs/PHASE1-GOAL.md, F01 to F28), written against the public API only.
// Output: one line per test, "ID<TAB>PASS|FAIL<TAB>detail". Exit code 0 when every test passes.
// Usage: margen_features [ID ...]   (no arguments runs everything)

#include "margen/margen.h"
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
