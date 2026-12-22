// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// Pre-P4 geometry oracle: build/p4-baseline-bin tools captured at the extraction
// baseline, viewport 400x300. See fixtures/g4-p4/README.md for provenance.
#include "config.h"
#include "margen/margen.h"
#include "ContainerNodeInlines.h"
#include "Document.h"
#include "Element.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "Page.h"
#include "RenderBox.h"
#include "RenderObjectInlines.h"
#include <WebCore/G4AnchorGeometry.h>
#include <algorithm>
#include <array>
#include <initializer_list>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

using namespace WebCore;
static unsigned failures;
static void check(bool result, const std::string& message)
{
    if (!result) {
        std::fprintf(stderr, "FAIL %s\n", message.c_str());
        ++failures;
    }
}
static Document& documentForURL(const std::string& url)
{
    Document* result = nullptr;
    Page::forEachPage([&](Page& page) {
        if (auto* frame = page.localMainFrame(); frame && frame->document() && frame->document()->url().string() == String::fromUTF8(url))
            result = frame->document();
    });
    if (!result)
        std::abort();
    return *result;
}
static RenderBox& box(Document& document, const char* id)
{
    RefPtr element = document.getElementById(AtomString(String::fromUTF8(id)));
    auto* renderer = element ? dynamicDowncast<RenderBox>(element->renderer()) : nullptr;
    if (!renderer)
        std::abort();
    return *renderer;
}
struct ExpectedBox { const char* id; int x; int y; int width; int height; };
static void geometry(Document& document, const ExpectedBox& expected, const std::string& label)
{
    auto actual = box(document, expected.id).absoluteBoundingBoxRect(true);
    check(actual == IntRect(expected.x, expected.y, expected.width, expected.height), label + " #" + expected.id + " geometry");
    if (actual != IntRect(expected.x, expected.y, expected.width, expected.height))
        std::fprintf(stderr, "  got [%d,%d,%d,%d], expected [%d,%d,%d,%d]\n", actual.x(), actual.y(), actual.width(), actual.height(), expected.x, expected.y, expected.width, expected.height);
}
static void pixel(Margen::Page& page, int x, int y, std::array<unsigned char, 4> expected, const std::string& label)
{
    Margen::Bitmap bitmap;
    if (!page.paint(bitmap))
        std::abort();
    size_t index = (static_cast<size_t>(y) * bitmap.width + x) * 4;
    check(std::equal(expected.begin(), expected.end(), bitmap.rgba.begin() + index), label + " painted pixel");
}
struct Fixture { const char* name; std::initializer_list<ExpectedBox> boxes; };
int main()
{
    auto engine = Margen::Engine::create();
    if (!engine)
        return 1;
    const Fixture fixtures[] = {
        { "basic", {{"a",20,20,80,40},{"b",100,20,80,40}} },
        { "chained", {{"b",100,20,30,25},{"c",130,45,20,20}} },
        { "cyclic-missing", {{"a",13,20,40,20},{"b",53,50,30,20},{"c",19,80,23,20}} },
        { "rtl-vertical", {{"a",300,240,80,40},{"b",360,200,20,40}} },
        { "scoped-pseudo", {{"a",20,20,60,30},{"b",10,70,40,20},{"c",50,70,20,20}} },
        { "sticky-clip", {{"a",20,20,80,40},{"b",100,20,30,20}} },
        { "transformed", {{"a",14,3,106,72},{"b",119,74,106,25}} },
        { "try-order", {{"a",350,200,40,30},{"b",260,200,90,60}} },
        { "clipped", {{"a",0,140,40,20},{"b",40,150,30,20}} },
        { "scrolled-transform", {{"a",25,75,40,20},{"b",65,75,30,20}} },
    };
    for (const auto& fixture : fixtures) {
        unsigned before = failures;
        std::string name = fixture.name;
        std::ifstream input(std::string(MARGEN_G4_P4_FIXTURES) + "/" + name + ".html");
        if (!input)
            return 2;
        std::string html((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        std::string url = "http://app.test/g4-p4/" + name;
        auto page = engine->createPage(name, 400, 300);
        if (!page || !page->loadHTML(html, url))
            return 2;
        page->layout();
        auto& document = documentForURL(url);
        for (const auto& expected : fixture.boxes)
            geometry(document, expected, name);
        Margen::Bitmap painted;
        check(page->paint(painted), name + " render");
        if (name == "try-order") {
            // At 800px the primary option fits; at 400px flip-inline is selected.
            auto wide = engine->createPage(name + "-wide", 800, 600);
            if (!wide || !wide->loadHTML(html, url + "/wide"))
                return 2;
            wide->layout();
            geometry(documentForURL(url + "/wide"), {"b",390,200,90,60}, name + " primary");
        }
        if (name == "clipped") {
            check(G4AnchorGeometry::isDefaultAnchorInvisibleOrClippedByInterveningBoxes(box(document, "b")), name + " clip walk");
            pixel(*page, 45, 155, {255,255,255,255}, name + " hidden");
            // Control: the engine defaults to anchors-visible, so explicitly use always.
            auto offset = html.find("position-visibility:anchors-visible");
            html.replace(offset, std::string("position-visibility:anchors-visible").size(), "position-visibility:always");
            auto visible = engine->createPage(name + "-visible", 400, 300);
            if (!visible || !visible->loadHTML(html, url + "/visible"))
                return 2;
            visible->layout();
            geometry(documentForURL(url + "/visible"), {"b",40,150,30,20}, name + " visible control");
            pixel(*visible, 45, 155, {0,0,255,255}, name + " visible control");
        }
        if (name == "scrolled-transform" || name == "sticky-clip") {
            bool sticky = name == "sticky-clip";
            const char* scroller = sticky ? "wrap" : "scroller";
            int distance = sticky ? 60 : 40;
            int px = sticky ? 105 : 70;
            int py = sticky ? 5 : 40;
            pixel(*page, px, py, {255,255,255,255}, name + " before scroll");
            check(page->scrollElementTo(scroller, 0, distance), name + " scroll request");
            page->layout();
            double x = 0, y = 0;
            check(page->elementScrollPosition(scroller, x, y) && y == distance, name + " actual scroll offset");
            geometry(document, sticky ? ExpectedBox{"a",20,0,80,40} : ExpectedBox{"a",25,35,40,20}, name + " scrolled anchor");
            pixel(*page, px, py, {0,0,255,255}, name + " scrolled follower");
            check(page->scrollElementTo(scroller, 0, 0), name + " reverse scroll");
            page->layout();
            for (const auto& expected : fixture.boxes)
                geometry(document, expected, name + " restored");
            pixel(*page, px, py, {255,255,255,255}, name + " restored");
        }
        std::printf("%s: %s\n", fixture.name, failures == before ? "PASS" : "FAIL");
    }
    std::printf("G4 P4 anchor plumbing: %u failures\n", failures);
    return failures ? 1 : 0;
}
