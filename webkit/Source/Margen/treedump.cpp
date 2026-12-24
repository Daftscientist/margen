// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// margen_treedump: prints WebKit's render tree dump of pages, for the render tree dump tests of WebKit's LayoutTests
// (scripts/verify/layouttest_dumps.py, tests/layouttests/dumps/README.md).
//
// The dump is the engine's own externalRepresentation() (RenderTreeAsText.cpp), the function WebKit's test runner calls.
// A page is loaded as that runner loads it: an 800 by 600 view (480 by 360 for the W3C SVG tests), device pixel ratio 1, quirks mode when the page asks for
// it, ISO-8859-1 for a page that does not name its encoding, that runner's fonts, text without hinting and 15-pixel
// scrollbars. No script runs. This program judges nothing: the script compares the dump with WebKit's expected result.
//
// Input (stdin), one page per line:  id <TAB> path below --root
// Output (stdout, flushed per page): id <TAB> DUMP <TAB> the dump, with \ and newline escaped as \\ and \n
//                                    id <TAB> ERROR <TAB> why there is no dump
//   and with --changes yes also      id <TAB> narrow|wide|resized|grown|shrunk <TAB> the dump after a change to the page
// A driver that sees the process die knows that the first page without a result line was the culprit.
//
// Usage: margen_treedump --root DIR [--text test|screen] [--changes yes]
//   --text test    glyph advances are whole pixels, as in WebKit's expected results (the default)
//   --text screen  glyph advances are what a page on a screen gets, as in the tests of crates/boxlayout
//   --changes yes  also change the page and dump it again (changePage())

#include "config.h"
#include "FileProvider.h"
#include "RenderPage.h"
#include "margen/margen.h"

#include "Document.h"
#include "DocumentView.h"
#include "Element.h"
#include "FontRenderOptions.h"
#include "HTMLBodyElement.h"
#include "HTMLDivElement.h"
#include "HTMLNames.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "LocalFrameView.h"
#include "Page.h"
#include "RenderTreeAsText.h"
#include "Settings.h"
#include "SystemSettings.h"
#include "TextResourceDecoder.h"
#include "TypedElementDescendantIteratorInlines.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <span>
#include <string>
#include <vector>
#include <wtf/text/Base64.h>
#include <wtf/text/MakeString.h>

namespace {

constexpr const char* origin = "http://layouttests.test";

bool readFile(const std::string& path, std::string& content)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
        return false;
    content.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    return true;
}

std::string mimeTypeOfPage(const std::string& path)
{
    return path.ends_with(".xml") ? "application/xml" : Margen::mimeTypeForPath(path);
}

std::string toUTF8(const WTF::String& string)
{
    auto utf8 = string.utf8();
    return std::string(utf8.data(), utf8.length());
}

struct DecodedPage {
    std::string html; // UTF-8
    bool isVisuallyOrdered { false }; // The encoding stores Hebrew in the order it is seen (ISO-8859-8).
};

// Page::loadHTML takes HTML as UTF-8 text, so the page's bytes are decoded first, as a load from a file decodes them: by
// the byte order mark, else the encoding the page names in a <meta>, else ISO-8859-1. XML is given to the parser as bytes.
DecodedPage decodePage(const std::string& bytes)
{
    auto decoder = WebCore::TextResourceDecoder::create("text/html"_s, "ISO-8859-1"_s);
    auto html = toUTF8(decoder->decodeAndFlush(std::span(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size())));
    return { WTF::move(html), decoder->encoding().usesVisualOrdering() };
}

RefPtr<WebCore::LocalFrame> frameWithURL(const std::string& url)
{
    RefPtr<WebCore::LocalFrame> found;
    WebCore::Page::forEachPage([&](WebCore::Page& page) {
        RefPtr frame = page.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8(url.c_str()))
            found = frame;
    });
    return found;
}

// The page settings of WebKit's test runner that this engine can follow (TestOptions::defaults() in
// Tools/WebKitTestRunner/TestOptions.cpp): the font families behind the generic names, and scrollbars.
//
// That runner turns on mock scrollbars, which take 15 pixels of the box they scroll. The engine has no mock scrollbar
// theme, and its own scrollbars lie over the content and take no space, so every page that scrolls would be laid out 15
// pixels wider than in the expected results. A user style sheet asks for scrollbars of that size instead. The page is
// loaded by then, so the scrollbars it has are taken away until the style sheet applies, and the tree is built again.
void layoutWithTestSettings(Margen::Page& page, WebCore::LocalFrame& frame)
{
    RefPtr view = frame.view();
    view->setCanHaveScrollbars(false);
    auto& settings = frame.settings();
    settings.setStandardFontFamily("Times"_s);
    settings.setSerifFontFamily("Times"_s);
    settings.setSansSerifFontFamily("Helvetica"_s);
    settings.setFixedFontFamily("Courier"_s);
    settings.setCursiveFontFamily("Apple Chancery"_s);
    settings.setFantasyFontFamily("Papyrus"_s);
    settings.setPictographFontFamily("Apple Color Emoji"_s);
    auto css = "::-webkit-scrollbar { width: 15px; height: 15px }"_s;
    settings.setUserStyleSheetLocation(URL { makeString("data:text/css;charset=utf-8;base64,"_s, base64Encoded(css.span8())) });
    page.layout();
    view->setCanHaveScrollbars(true);
    if (RefPtr root = frame.document()->documentElement())
        root->invalidateStyleAndRenderersForSubtree();
    page.layout();
}

// The desktop font of WebKit's test runner, which form controls use: "Liberation Sans 12" at 96 dots per inch, that is 16
// pixels (Tools/WebKitTestRunner/gtk/main.cpp).
void useTestSystemFont()
{
    WebCore::SystemSettings::State state;
    state.fontName = "Liberation Sans 12"_s;
    state.fontFamily = "Liberation Sans"_s;
    state.fontSize = 16;
    state.fontWeight = 400;
    WebCore::SystemSettings::singleton().updateSettings(state);
}

struct Dump {
    const char* kind; // DUMP for the page as it was loaded, else the change that was made to it.
    std::string text;
};

// Makes the changes of the update test of crates/boxlayout (tests/render_trees.rs) one after the other, and dumps the render
// tree after each: the view shrinks and grows back, the last element with a style attribute gets a size, a box comes before
// the content of the body, and goes.
void changePage(Margen::Page& page, WebCore::LocalFrame& frame, std::vector<Dump>& dumps)
{
    auto dumpAfter = [&](const char* change) {
        page.layout();
        dumps.push_back({ change, toUTF8(WebCore::externalRepresentation(&frame)) });
    };

    RefPtr view = frame.view();
    auto size = view->size();
    view->resize(WebCore::IntSize(500, 400));
    dumpAfter("narrow");
    view->resize(size);
    dumpAfter("wide");

    using namespace WebCore::HTMLNames;
    Ref document = *frame.document();
    RefPtr<WebCore::Element> last;
    for (auto& element : WebCore::descendantsOfType<WebCore::Element>(document.get())) {
        if (element.hasAttribute(styleAttr))
            last = &element;
    }
    if (last)
        last->setAttribute(styleAttr, "width: 37px; height: 23px"_s);
    dumpAfter("resized");

    RefPtr body = document->body();
    if (!body)
        return;
    Ref box = WebCore::HTMLDivElement::create(document.get());
    box->setAttribute(styleAttr, "height: 11px"_s);
    RefPtr first = body->firstChild();
    body->insertBefore(box, WTF::move(first));
    dumpAfter("grown");
    body->removeChild(box);
    dumpAfter("shrunk");
}

// Loads the page and dumps its render tree; false with the reason in `problem` when there is none.
bool dumpPage(const std::string& root, const std::string& path, bool withChanges, std::vector<Dump>& dumps, std::string& problem)
{
    std::string content;
    if (!readFile(root + "/" + path, content)) {
        problem = "cannot read the page";
        return false;
    }
    auto mimeType = mimeTypeOfPage(path);
    bool isVisuallyOrdered = false;
    if (mimeType == "text/html") {
        auto decoded = decodePage(content);
        content = WTF::move(decoded.html);
        isVisuallyOrdered = decoded.isVisuallyOrdered;
    }

    // The W3C SVG 1.1 tests are 480 by 360 pictures, and that runner opens them in a window of that size
    // (overrideViewWidthAndHeightForTest() in Tools/TestRunnerShared/TestFeatures.cpp).
    bool isW3CSVGTest = path.find("svg/W3C-SVG-1.1") != std::string::npos;
    auto page = Margen::toolEngine().createPage(path, isW3CSVGTest ? 480 : 800, isW3CSVGTest ? 360 : 600, 1.0f);
    if (!page) {
        problem = "cannot create a page";
        return false;
    }
    page->setForceStandardsMode(false);
    auto url = std::string(origin) + "/" + path;
    if (!page->loadHTML(content, url, mimeType)) {
        problem = "cannot load the page";
        return false;
    }
    auto frame = frameWithURL(url);
    if (!frame) {
        problem = "the page has no document";
        return false;
    }
    if (isVisuallyOrdered)
        frame->document()->setVisuallyOrdered(); // As DocumentWriter does when it decodes the page itself.
    layoutWithTestSettings(*page, *frame);
    dumps.push_back({ "DUMP", toUTF8(WebCore::externalRepresentation(frame.get())) });
    if (withChanges)
        changePage(*page, *frame, dumps);
    return true;
}

std::string escaped(const std::string& text)
{
    std::string out;
    out.reserve(text.size() + text.size() / 16);
    for (char c : text) {
        if (c == '\\')
            out += "\\\\";
        else if (c == '\n')
            out += "\\n";
        else
            out += c;
    }
    return out;
}

} // namespace

int main(int argc, char** argv)
{
    std::string root;
    std::string text = "test";
    bool withChanges = false;
    for (int i = 1; i + 1 < argc; i += 2) {
        if (!std::strcmp(argv[i], "--root"))
            root = argv[i + 1];
        else if (!std::strcmp(argv[i], "--text"))
            text = argv[i + 1];
        else if (!std::strcmp(argv[i], "--changes"))
            withChanges = !std::strcmp(argv[i + 1], "yes");
    }
    if (root.empty() || (text != "test" && text != "screen")) {
        std::fprintf(stderr, "usage: margen_treedump --root DIR [--text test|screen] [--changes yes]\n");
        return 2;
    }
    // WebKitTestRunner's DisableFontHintingForTesting: glyph advances are whole pixels, as in the expected results. Must
    // come before the first font. With --text screen they are what a page on a screen gets (fractions of a pixel).
    if (text == "test")
        WebCore::FontRenderOptions::singleton().disableHintingForTesting();
    useTestSystemFont();
    Margen::setResourceProvider(Margen::makeFileProvider(root, origin));
    Margen::toolEngine();

    for (std::string line; std::getline(std::cin, line);) {
        auto tab = line.find('\t');
        if (tab == std::string::npos)
            continue;
        std::vector<Dump> dumps;
        std::string problem;
        if (!dumpPage(root, line.substr(tab + 1), withChanges, dumps, problem))
            dumps = { { "ERROR", problem } };
        for (auto& dump : dumps)
            std::printf("%s\t%s\t%s\n", line.substr(0, tab).c_str(), dump.kind, escaped(dump.text).c_str());
        std::fflush(stdout);
    }
    return 0;
}
