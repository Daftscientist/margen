// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// The painters' own check on the whole engine: a window or one element is painted into a display list
// (record(window_or_element) of the public API), and the list is the picture.
//
// Three things are checked:
//
// 1. The list is what the engine paints. Every page here is painted twice: by the engine into its own bitmap, and
//    recorded into a display list that is then drawn into a bitmap of the same size. The two must be equal pixel
//    for pixel.
// 2. The picture is right. Pixels whose colour follows from the page's CSS by arithmetic are checked, for each
//    family the painters cover (backgrounds, borders, shadows, gradients, images, transforms, clipping, opacity,
//    blending, masks, filters, backdrops, SVG, text decoration, outlines) and for the reference pages of the first painter, boxpaint
//    (examples/html-to-png/tests/pages, with the checks of examples/html-to-png/tests/pages.rs). Text is set in
//    Ahem, a test font whose letters are solid squares, so text has exact edges too.
// 3. The list holds the drawing a family is made of, in painting order: a transparency layer around a see-through
//    box, a clip before what it cuts, a gradient fill, an image, a transform.
//
// Every failed check is printed; the program exits with 1 if there was one. The item names of each recorded list
// are printed as well, so a failure can be read from the log.
// Build and run margen_paintcompose_plumbing from the repository root (the font is read from tests/samples).
#include "config.h"
#include "margen/margen.h"
#include "ContainerNodeInlines.h"
#include "DOMTokenList.h"
#include "DestinationColorSpace.h"
#include "DisplayList.h"
#include "DisplayListItems.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "ElementInlines.h"
#include "ExceptionOr.h"
#include "FloatSize.h"
#include "GraphicsContext.h"
#include "ImageBuffer.h"
#include "IntRect.h"
#include "LocalDOMWindow.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "LocalFrameViewBase.h"
#include "Page.h"
#include "PagePainter.h"
#include "PixelBuffer.h"
#include "PixelBufferFormat.h"
#include "RenderView.h"
#include "RenderViewOf.h"
#include "Text.h"
#include <WebCore/PageRecorder.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>
#include <wtf/text/CString.h>

using namespace WebCore;

// A condition the rest of the program depends on: stop at once.
#define REQUIRE(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); std::exit(1); } } while (false)

static int failures;
static std::string currentPage;

static void fail(const std::string& message)
{
    ++failures;
    std::fprintf(stderr, "FAIL %s: %s\n", currentPage.c_str(), message.c_str());
}

static void expect(bool condition, const std::string& what)
{
    if (!condition)
        fail(what);
}

// ---- Pictures ------------------------------------------------------------------------------------------------

using Colour = std::array<uint8_t, 4>;

static constexpr Colour rgb(uint8_t red, uint8_t green, uint8_t blue)
{
    return { red, green, blue, 255 };
}

static constexpr Colour white = rgb(255, 255, 255);
static constexpr Colour nothing = { 0, 0, 0, 0 };

static std::string describe(Colour colour)
{
    char text[40];
    std::snprintf(text, sizeof(text), "rgba(%d, %d, %d, %d)", colour[0], colour[1], colour[2], colour[3]);
    return text;
}

// Unpremultiplied RGBA, rows from the top: what Margen::Page::paint() gives.
using Picture = Margen::Bitmap;

static Colour pixel(const Picture& picture, int x, int y)
{
    REQUIRE(x >= 0 && y >= 0 && x < picture.width && y < picture.height);
    const uint8_t* at = &picture.rgba[(static_cast<size_t>(y) * picture.width + x) * 4];
    return { at[0], at[1], at[2], at[3] };
}

// Every pixel of the rectangle from (left, top) to (right, bottom), the last two excluded, has `colour`.
static void expectArea(const Picture& picture, int left, int top, int right, int bottom, Colour colour, const char* what)
{
    for (int y = top; y < bottom; ++y) {
        for (int x = left; x < right; ++x) {
            if (pixel(picture, x, y) != colour) {
                fail(std::string(what) + ": pixel (" + std::to_string(x) + ", " + std::to_string(y) + ") is " + describe(pixel(picture, x, y)) + ", expected " + describe(colour));
                return;
            }
        }
    }
}

// The same within `tolerance` in each channel: for colours that come from blending, where rounding may differ by a
// step.
static void expectAreaNear(const Picture& picture, int left, int top, int right, int bottom, Colour colour, int tolerance, const char* what)
{
    for (int y = top; y < bottom; ++y) {
        for (int x = left; x < right; ++x) {
            auto actual = pixel(picture, x, y);
            for (int channel = 0; channel < 4; ++channel) {
                if (std::abs(actual[channel] - colour[channel]) > tolerance) {
                    fail(std::string(what) + ": pixel (" + std::to_string(x) + ", " + std::to_string(y) + ") is " + describe(actual) + ", expected about " + describe(colour));
                    return;
                }
            }
        }
    }
}

// The number of pixels of the rectangle that have exactly `colour`.
static int count(const Picture& picture, int left, int top, int right, int bottom, Colour colour)
{
    int found = 0;
    for (int y = top; y < bottom; ++y) {
        for (int x = left; x < right; ++x)
            found += pixel(picture, x, y) == colour;
    }
    return found;
}

// ---- Recording -----------------------------------------------------------------------------------------------

static std::vector<std::string> itemNames(const DisplayList::DisplayList& list)
{
    std::vector<std::string> names;
    for (auto& item : list.items())
        names.push_back(WTF::visit([](const auto& item) -> const char* { return std::remove_cvref_t<decltype(item)>::name; }, item));
    return names;
}

static void printItems(const char* what, const std::vector<std::string>& names)
{
    std::printf("%s: %s, %zu items:", currentPage.c_str(), what, names.size());
    for (auto& name : names)
        std::printf(" %s", name.c_str());
    std::printf("\n");
}

static int countOf(const std::vector<std::string>& names, const char* name)
{
    return static_cast<int>(std::count(names.begin(), names.end(), name));
}

// The position of the first item called `name` at or after `from`, or -1.
static int find(const std::vector<std::string>& names, const char* name, int from = 0)
{
    for (size_t index = std::max(from, 0); index < names.size(); ++index) {
        if (names[index] == name)
            return static_cast<int>(index);
    }
    return -1;
}

// A box's background colour is a filled rectangle; which of the rectangle items depends on how the colour is laid
// over what is under it.
static const std::initializer_list<const char*> rectangleItems = { "fill-rect", "fill-rect-with-color", "fill-composited-rect" };

// Text is drawn as glyphs. A run that is drawn more than once is kept as a small display list of its own (WebKit's
// glyph display list cache) and drawn from there.
static const std::initializer_list<const char*> glyphItems = { "draw-glyphs", "draw-prepared-glyph-run", "draw-display-list" };

// The first item whose name is one of `wanted`, or -1.
static int findAny(const std::vector<std::string>& names, std::initializer_list<const char*> wanted, int from = 0)
{
    int first = -1;
    for (auto* name : wanted) {
        int at = find(names, name, from);
        if (at >= 0 && (first < 0 || at < first))
            first = at;
    }
    return first;
}

// Draws a display list into a bitmap of `size` CSS pixels, `scale` device pixels each: what pixpaint does with a
// list (rasterize(display_list, scale)).
static Picture rasterize(const DisplayList::DisplayList& list, FloatSize size, float scale = 1)
{
    auto buffer = ImageBuffer::create(size, RenderingMode::Unaccelerated, RenderingPurpose::Unspecified, scale, DestinationColorSpace::SRGB(), PixelFormat::BGRA8);
    REQUIRE(buffer);
    buffer->context().drawDisplayList(list);
    // The rectangle is in CSS pixels; the pixels that come back are device pixels.
    IntRect all { 0, 0, static_cast<int>(std::ceil(size.width())), static_cast<int>(std::ceil(size.height())) };
    PixelBufferFormat format { AlphaPremultiplication::Unpremultiplied, PixelFormat::RGBA8, DestinationColorSpace::SRGB() };
    RefPtr pixels = buffer->getPixelBuffer(format, all);
    REQUIRE(pixels);
    Picture picture;
    picture.width = pixels->size().width();
    picture.height = pixels->size().height();
    REQUIRE(picture.width == static_cast<int>(std::ceil(all.width() * scale)) && picture.height == static_cast<int>(std::ceil(all.height() * scale)));
    auto bytes = pixels->bytes();
    picture.rgba.assign(bytes.begin(), bytes.begin() + static_cast<size_t>(picture.width) * picture.height * 4);
    return picture;
}

// ---- Pages ---------------------------------------------------------------------------------------------------

static Margen::Engine* engine;
static std::string ahemFont;

// Serves the one file the pages ask for: the test font.
static bool resolve(void*, const char* url, Margen::ResourceKind, Margen::ResourceResult* result)
{
    std::string wanted = url;
    static const std::string name = "/Ahem.ttf";
    if (wanted.size() < name.size() || wanted.compare(wanted.size() - name.size(), name.size(), name))
        return false;
    result->data = reinterpret_cast<const uint8_t*>(ahemFont.data());
    result->size = ahemFont.size();
    result->mimeType = "font/ttf";
    result->status = 200;
    return true;
}

static Document* documentForURL(const std::string& url)
{
    Document* result = nullptr;
    Page::forEachPage([&](Page& page) {
        auto* frame = page.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8(url.c_str()))
            result = frame->document();
    });
    return result;
}

// A loaded page: the engine's page, its document and its window.
struct Loaded {
    std::unique_ptr<Margen::Page> page;
    RefPtr<Document> document;
    int width;
    int height;

    EventTarget& window() const
    {
        REQUIRE(document->window());
        return *document->window();
    }

    Ref<Element> element(const char* id) const
    {
        RefPtr found = document->getElementById(AtomString(WTF::String::fromUTF8(id)));
        if (!found) {
            std::fprintf(stderr, "FAIL %s: no element with id %s\n", currentPage.c_str(), id);
            std::exit(1);
        }
        return found.releaseNonNull();
    }
};

// Loads `html` in a viewport of `width` x `height` CSS pixels. Ahem is made known to the page as a web font, since
// the machine that runs the test has no such font installed.
static Loaded load(const char* name, const std::string& html, int width, int height)
{
    currentPage = name;
    static const std::string doctype = "<!DOCTYPE html>";
    REQUIRE(!html.compare(0, doctype.size(), doctype));
    std::string withFont = doctype + "<style>@font-face { font-family: Ahem; src: url(Ahem.ttf) }</style>" + html.substr(doctype.size());
    std::string url = std::string("http://app.test/") + name + "/index.html";
    Loaded loaded;
    loaded.page = engine->createPage(std::string("paintcompose-") + name, width, height);
    REQUIRE(loaded.page);
    // The engine's own picture of a window that scrolls has the window's scrollbars on it; a display list never has.
    loaded.page->setOverlayScrollbarsHidden(true);
    REQUIRE(loaded.page->loadHTML(withFont, url));
    loaded.page->layout();
    loaded.document = documentForURL(url);
    REQUIRE(loaded.document);
    loaded.width = width;
    loaded.height = height;
    return loaded;
}

// A window or an element as a display list and the size of its picture.
static PageRecording record(EventTarget& target)
{
    auto recording = recordPage(target);
    if (!recording) {
        std::fprintf(stderr, "FAIL %s: nothing recorded (%s)\n", currentPage.c_str(), recording.error() == PageRecordingError::NoPagePainter ? "no page painter" : "not paintable");
        std::exit(1);
    }
    return WTF::move(recording.value());
}

// Records the window, checks that the list drawn into a bitmap is the engine's own picture pixel for pixel, and
// returns the picture. `names` receives the names of the list's items.
static Picture recordWindow(const Loaded& loaded, std::vector<std::string>* names = nullptr)
{
    Picture painted;
    REQUIRE(loaded.page->paint(painted));
    REQUIRE(painted.width == loaded.width && painted.height == loaded.height);

    auto recording = record(loaded.window());
    expect(recording.size == FloatSize(loaded.width, loaded.height), "the picture of a window has the size of its viewport");
    auto recordedNames = itemNames(recording.list.get());
    printItems("window", recordedNames);
    if (names)
        *names = recordedNames;
    // The list as text, before it is drawn: drawing a path gives it the rasteriser's form, which is printed
    // differently (as its segments, where the recorded path says "rect" or "rounded rect").
    auto recordedText = recording.list->asText({ });

    // The engine paints the window's own scrollbars after the page; a display list holds the page only. They are
    // hidden here, but a window that scrolls still gets one pixel from that step, at the origin, in the engine's
    // picture (not in the list's). That pixel is left out of the comparison; the checks of each page say what
    // colour the list gives it.
    auto& frameView = renderViewOf(*loaded.document)->frameView();
    bool windowScrolls = frameView.contentsHeight() > frameView.visibleHeight() || frameView.contentsWidth() > frameView.visibleWidth();

    auto picture = rasterize(recording.list.get(), recording.size);
    REQUIRE(picture.width == painted.width && picture.height == painted.height);
    if (picture.rgba != painted.rgba) {
        int differing = 0;
        int firstX = -1;
        int firstY = -1;
        for (int y = 0; y < picture.height; ++y) {
            for (int x = 0; x < picture.width; ++x) {
                if (windowScrolls && !x && !y)
                    continue;
                if (pixel(picture, x, y) != pixel(painted, x, y)) {
                    if (!differing) {
                        firstX = x;
                        firstY = y;
                    }
                    ++differing;
                }
            }
        }
        if (differing)
            fail("the display list is not the picture the engine paints: " + std::to_string(differing) + " pixels differ, the first at (" + std::to_string(firstX) + ", " + std::to_string(firstY) + "): the list gives " + describe(pixel(picture, firstX, firstY)) + ", the engine " + describe(pixel(painted, firstX, firstY)));
    }

    // Recording is repeatable: the same page gives the same list.
    auto again = record(loaded.window());
    expect(recordedText == again.list->asText({ }), "recording the same window twice gives the same list");
    return picture;
}

// Records one element and returns its picture. `names` receives the names of the list's items.
static Picture recordElement(const Loaded& loaded, const char* id, int width, int height, std::vector<std::string>* names = nullptr)
{
    auto recording = record(loaded.element(id).get());
    auto recordedNames = itemNames(recording.list.get());
    printItems(id, recordedNames);
    if (names)
        *names = recordedNames;
    if (recording.size != FloatSize(width, height)) {
        fail(std::string("the picture of #") + id + " is " + std::to_string(recording.size.width()) + " x " + std::to_string(recording.size.height()) + ", expected " + std::to_string(width) + " x " + std::to_string(height));
        std::exit(1);
    }
    return rasterize(recording.list.get(), recording.size);
}

static void expectNotPaintable(EventTarget& target, const char* what)
{
    auto recording = recordPage(target);
    expect(!recording && recording.error() == PageRecordingError::NotPaintable, std::string(what) + " has no picture");
}

// ---- The reference pages of boxpaint ---------------------------------------------------------------------------
//
// The six pages of examples/html-to-png/tests/pages that are set in Ahem, character for character
// (crates/paintcompose/tests/boundary.rs checks that they are the same), and the checks that
// examples/html-to-png/tests/pages.rs makes on boxpaint's pictures of them. The comments count letters: each is a
// square of the font size (10px unless said otherwise), so "x 10..50" is four letters from the left margin.

static constexpr int pageWidth = 400;

static const char* const textPage = R"HTML(<!DOCTYPE html>
<title>Headings and paragraphs</title>
<style>
  /* Ahem is a font made for tests: every letter is a solid square one em wide, so text is blocks of colour with
     exact edges. Its "p" is the exception: only the part below the baseline, to show where the baseline is. */
  body { margin: 10px; font: 10px/16px Ahem; color: #222 }
  h1 { font-size: 20px; line-height: 30px; margin: 0 0 10px; color: #06c }
  h2 { font-size: 15px; line-height: 21px; margin: 15px 0 5px; color: teal }
  p { margin: 0 0 10px }
  .note { color: #a00; margin-left: 40px }
</style>
<h1>Margen</h1>
<p>HTML and CSS as a native software primitive: any language, any renderer.</p>
<h2>The parts</h2>
<p>Parsing, style, layout and painting are libraries you link.</p>
<p class="note">Take only the pieces you need.</p>
)HTML";

static const char* const boxesPage = R"HTML(<!DOCTYPE html>
<title>Colours, borders, margins and padding</title>
<style>
  html { background: #eef }
  body { margin: 10px; font: 10px/10px Ahem }
  .row { height: 40px; margin-bottom: 10px }
  /* Every sample is 60 x 40 on the outside, whatever its border. */
  .row div { float: left; box-sizing: border-box; width: 60px; height: 40px; margin-right: 10px; background: #fd0 }
  .solid { border: 5px solid #c00 }
  .double { border: 9px double #060 }
  .dashed { border: 4px dashed #00c }
  .dotted { border: 6px dotted #808 }
  .mixed { border-style: solid; border-width: 10px 5px; border-color: #c00 #060 #00c #f80 }
  .groove { border: 6px groove #999 }
  .ridge { border: 6px ridge #999 }
  .inset { border: 6px inset #999 }
  .outset { border: 6px outset #999 }
  /* The background stops at the content: the page shows through the padding and the see-through border. */
  .row .clip { border: 5px solid rgba(0, 0, 0, 0.25); padding: 5px; background-clip: content-box }
  .nested { margin: 0 20px; padding: 10px; background: #088 }
  .nested div { height: 20px; margin: 15px 0; background: #fff }
  .nested div + div { margin-top: 5px; border-left: 20px solid #f80 }
</style>
<div class="row">
  <div class="solid"></div><div class="double"></div><div class="dashed"></div><div class="dotted"></div><div class="mixed"></div>
</div>
<div class="row">
  <div class="groove"></div><div class="ridge"></div><div class="inset"></div><div class="outset"></div><div class="clip"></div>
</div>
<div class="nested"><div></div><div></div></div>
)HTML";

static const char* const floatsPage = R"HTML(<!DOCTYPE html>
<title>Floats</title>
<style>
  body { margin: 10px; font: 10px/20px Ahem; color: #333 }
  .left { float: left; width: 80px; height: 50px; margin-right: 10px; background: #c00 }
  .right { float: right; width: 60px; height: 70px; margin-left: 10px; background: #00c }
  p { margin: 0 0 10px; background: #dfd }
  .clear { clear: both; background: #ffd }
  /* A float that hangs out of its paragraph into the next: it covers that paragraph's background, not its text. */
  .hang { float: left; width: 30px; height: 60px; background: rgba(128, 0, 128, 0.5) }
</style>
<div class="left"></div>
<div class="right"></div>
<p>Text flows between the two floats and then under them when it gets past.</p>
<p class="clear"><span class="hang"></span>Cleared.</p>
<p>The float covers this background.</p>
)HTML";

static const char* const stackingPage = R"HTML(<!DOCTYPE html>
<title>Stacking order</title>
<style>
  body { margin: 0; font: 10px/10px Ahem; background: #fff }
  div { width: 100px; height: 100px }
  .card { position: absolute }
  #a { left: 20px; top: 20px; background: #c00; z-index: 3 }
  #b { left: 60px; top: 60px; background: #060; z-index: 2 }
  #c { left: 100px; top: 100px; background: #00c; z-index: 1 }
  /* No z-index: painted above the flow, in document order, below the three above. */
  #d { left: 140px; top: 140px; background: #fd0 }
  /* Negative: below the flow, so the plain box covers it. */
  #under { left: 230px; top: 20px; background: #808; z-index: -1 }
  #flow { margin: 60px 0 0 260px; background: #0aa; color: #fff }
  /* A stacking context keeps its children: the child's z-index of 9 only counts inside it. */
  #group { position: relative; z-index: 0; margin: 10px 0 0 240px; background: #999 }
  #group div { position: absolute; left: 30px; top: 30px; z-index: 9; background: #000 }
  #over { position: absolute; left: 300px; top: 230px; width: 60px; height: 40px; z-index: 1; background: #f80 }
</style>
<div class="card" id="a"></div>
<div class="card" id="b"></div>
<div class="card" id="c"></div>
<div class="card" id="d"></div>
<div class="card" id="under"></div>
<div id="flow">flow</div>
<div id="group"><div></div></div>
<div id="over"></div>
)HTML";

static const char* const inlinePage = R"HTML(<!DOCTYPE html>
<title>Inline boxes and text decoration</title>
<style>
  body { margin: 10px; font: 10px/20px Ahem; color: #333 }
  p { width: 200px; margin: 0 0 20px }
  .mark { background: #fd0 }
  .frame { border: 2px solid #c00; padding: 0 4px; background: #fee }
  a { color: #00c }
  del { color: #888 }
  .over { text-decoration: overline #060 }
  .badge { display: inline-block; width: 30px; height: 14px; margin: 0 5px; background: #060; vertical-align: middle }
  .big { font-size: 20px; text-decoration: underline; color: #a0a }
</style>
<p>Plain <span class="mark">marked words that wrap onto a second line</span> plain.</p>
<p>Some <span class="frame">framed words broken over lines</span> end.</p>
<p><a href="#">link it</a> and <del>is gone</del> <span class="over">up top</span> <span class="badge"></span> x</p>
<p><span class="big">Big <span style="color: #088">teal</span></span></p>
)HTML";

static const char* const overflowPage = R"HTML(<!DOCTYPE html>
<title>Clipping</title>
<style>
  body { margin: 10px; font: 10px/20px Ahem; color: #333 }
  .window { width: 120px; height: 60px; border: 5px solid #333; overflow: hidden; background: #eee; margin-bottom: 20px }
  .wide { width: 300px; height: 30px; background: #c00 }
  .tall { width: 40px; height: 200px; margin-left: 60px; background: #00c }
  /* Positioned inside a clipping box that is not its containing block: not clipped. */
  .escape { position: absolute; left: 180px; top: 20px; width: 60px; height: 30px; background: #060 }
  /* The clipping box is its containing block: clipped. */
  .held { position: relative; white-space: nowrap }
  .held .inside { position: absolute; left: 90px; top: 30px; width: 60px; height: 60px; background: #f80 }
</style>
<div class="window"><div class="wide"></div><div class="tall"></div><div class="escape"></div></div>
<div class="window held">Clipped text runs out of the box<div class="inside"></div></div>
)HTML";

static void headingsAndParagraphs()
{
    auto loaded = load("text", textPage, pageWidth, 220);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    auto ink = rgb(34, 34, 34);
    auto blue = rgb(0, 102, 204);
    auto teal = rgb(0, 128, 128);
    auto red = rgb(170, 0, 0);

    // <h1>: 20px letters centred in a 30px line that starts under the body's 10px margin.
    expectArea(picture, 10, 15, 130, 35, blue, "the heading's six letters");
    expectArea(picture, 0, 0, pageWidth, 15, white, "above the heading");
    expectArea(picture, 130, 15, pageWidth, 35, white, "right of the heading");
    expectArea(picture, 0, 35, pageWidth, 53, white, "the heading's bottom margin");

    // First paragraph, 10px under the heading: 38 letters fit in a line, so it breaks before "primitive:".
    expectArea(picture, 10, 53, 50, 63, ink, "HTML");
    expectArea(picture, 50, 53, 60, 63, white, "the space after HTML");
    expectArea(picture, 60, 53, 90, 63, ink, "and");
    expectArea(picture, 260, 53, 340, 63, ink, "software, the last word of the first line");
    expectArea(picture, 340, 53, pageWidth, 63, white, "the rest of the first line");
    // Ahem's "p" only has the part under the baseline, 2px of a 10px letter.
    expectArea(picture, 10, 69, 20, 77, white, "the p of primitive, above the baseline");
    expectArea(picture, 10, 77, 20, 79, ink, "the p of primitive, below the baseline");
    expectArea(picture, 20, 69, 110, 79, ink, "rimitive:");
    expectArea(picture, 310, 69, 390, 79, ink, "renderer, which ends at the right margin");
    expectArea(picture, 390, 53, pageWidth, 79, white, "the right margin");

    // <h2>: its 15px top margin swallows the paragraph's 10px (margins collapse); 15px letters in a 21px line.
    expectArea(picture, 0, 79, pageWidth, 100, white, "between the paragraph and the second heading");
    expectArea(picture, 10, 100, 55, 115, teal, "The");
    expectArea(picture, 55, 100, 70, 115, white, "the space after The");
    expectArea(picture, 70, 112, 85, 115, teal, "the p of parts");
    expectArea(picture, 85, 100, 145, 115, teal, "arts");

    // Two more paragraphs; the last is red and indented by its 40px left margin.
    expectArea(picture, 10, 126, 90, 136, ink, "Parsing, (a capital P is a full square)");
    expectArea(picture, 280, 134, 290, 136, ink, "the p of painting");
    expectArea(picture, 280, 126, 290, 134, white, "the p of painting, above the baseline");
    expectArea(picture, 10, 142, 40, 152, ink, "are, the first word of the second line");
    expectArea(picture, 0, 165, 50, 181, white, "the indent of the last paragraph");
    expectArea(picture, 50, 168, 90, 178, red, "Take");
    expectArea(picture, 0, 181, pageWidth, 220, white, "below the last paragraph");

    expect(findAny(names, glyphItems) >= 0, "text is recorded as glyphs");
}

static void coloursBordersMarginsAndPadding()
{
    auto loaded = load("boxes", boxesPage, pageWidth, 220);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    auto page = rgb(238, 238, 255);
    auto yellow = rgb(255, 221, 0);
    auto red = rgb(204, 0, 0);
    auto green = rgb(0, 102, 0);
    auto blue = rgb(0, 0, 204);
    auto orange = rgb(255, 136, 0);

    // The root element's background covers the whole picture, not only the root's box.
    expectArea(picture, 0, 0, pageWidth, 10, page, "above the body");
    expectArea(picture, 350, 0, pageWidth, 110, page, "right of the boxes");
    expectArea(picture, 370, 110, pageWidth, 220, page, "right of the block");

    // Solid: a 5px ring around the background.
    expectArea(picture, 10, 10, 70, 15, red, "solid, top");
    expectArea(picture, 10, 45, 70, 50, red, "solid, bottom");
    expectArea(picture, 10, 10, 15, 50, red, "solid, left");
    expectArea(picture, 65, 10, 70, 50, red, "solid, right");
    expectArea(picture, 15, 15, 65, 45, yellow, "solid, inside");
    expectArea(picture, 70, 10, 80, 50, page, "the margin between the first two boxes");

    // Double: 9px split into line, gap, line of 3px each; the background shows in the gap.
    expectArea(picture, 80, 10, 140, 13, green, "double, outer line");
    expectArea(picture, 83, 13, 137, 16, yellow, "double, gap");
    expectArea(picture, 86, 16, 134, 19, green, "double, inner line");
    expectArea(picture, 89, 19, 131, 41, yellow, "double, inside");

    // Dashed and dotted: the corners are painted, and the background shows between the dashes somewhere along
    // each side. Where exactly is the reference picture's business.
    expectArea(picture, 150, 10, 154, 14, blue, "dashed, top left corner");
    expectArea(picture, 206, 46, 210, 50, blue, "dashed, bottom right corner");
    expect(count(picture, 150, 10, 210, 14, yellow) > 0, "dashed: gaps along the top");
    expect(count(picture, 150, 10, 154, 50, yellow) > 0, "dashed: gaps along the left");
    expect(count(picture, 220, 10, 280, 16, rgb(136, 0, 136)) > 0, "dotted: dots along the top");
    expect(count(picture, 220, 10, 280, 16, yellow) > 0, "dotted: gaps along the top");
    expectArea(picture, 226, 16, 274, 44, yellow, "dotted, inside");

    // Four sides of different widths and colours meet in diagonal joins.
    expectArea(picture, 295, 10, 345, 20, red, "mixed, top");
    expectArea(picture, 295, 40, 345, 50, blue, "mixed, bottom");
    expectArea(picture, 290, 20, 295, 40, orange, "mixed, left");
    expectArea(picture, 345, 20, 350, 40, green, "mixed, right");
    expectArea(picture, 294, 11, 295, 12, red, "mixed: above the join in the top left corner");
    expectArea(picture, 291, 18, 292, 19, orange, "mixed: below the join in the top left corner");
    expectArea(picture, 345, 11, 346, 12, red, "mixed: above the join in the top right corner");
    expectArea(picture, 348, 18, 349, 19, green, "mixed: below the join in the top right corner");

    // The 3D styles: a lighter and a darker shade of the colour, lit from the top left. Which side gets which is
    // what boxpaint's checks say. The shades are WebKit's: a third of the range (0.33) is added to the colour or
    // taken from it, so #999 (0.6) becomes 0.93 and 0.27. boxpaint paints the colour itself and two thirds of it,
    // as other browsers do; this is the one place where its reference pictures and WebKit's painters differ.
    auto light = rgb(237, 237, 237);
    auto dark = rgb(69, 69, 69);
    expectArea(picture, 16, 60, 64, 63, dark, "groove, top, outer half");
    expectArea(picture, 16, 63, 64, 66, light, "groove, top, inner half");
    expectArea(picture, 16, 97, 64, 100, light, "groove, bottom, outer half");
    expectArea(picture, 86, 60, 134, 63, light, "ridge, top, outer half");
    expectArea(picture, 86, 63, 134, 66, dark, "ridge, top, inner half");
    expectArea(picture, 156, 60, 204, 66, dark, "inset, top");
    expectArea(picture, 150, 66, 156, 94, dark, "inset, left");
    expectArea(picture, 156, 94, 204, 100, light, "inset, bottom");
    expectArea(picture, 226, 60, 274, 66, light, "outset, top");
    expectArea(picture, 226, 94, 274, 100, dark, "outset, bottom");
    expectArea(picture, 274, 66, 280, 94, dark, "outset, right");

    // background-clip: content-box. The border is a quarter black over the page's colour, the padding shows the
    // page, and the yellow is only behind the content.
    expectAreaNear(picture, 290, 60, 350, 65, rgb(178, 178, 191), 2, "see-through border over the page");
    expectArea(picture, 295, 65, 345, 70, page, "padding, top");
    expectArea(picture, 295, 70, 300, 90, page, "padding, left");
    expectArea(picture, 300, 70, 340, 90, yellow, "content");

    // Nested blocks: padding, then margins that collapse between the two children (15px, not 15 + 5).
    auto teal = rgb(0, 136, 136);
    expectArea(picture, 0, 100, pageWidth, 110, page, "between the rows and the block");
    expectArea(picture, 30, 110, 370, 135, teal, "padding and the first child's margin");
    expectArea(picture, 40, 135, 360, 155, white, "first child");
    expectArea(picture, 40, 155, 360, 170, teal, "the collapsed margin between the children");
    expectArea(picture, 40, 170, 60, 190, orange, "second child's left border");
    expectArea(picture, 60, 170, 360, 190, white, "second child");
    expectArea(picture, 30, 190, 370, 215, teal, "the last margin and padding");
    expectArea(picture, 0, 215, pageWidth, 220, page, "below the block");

    // The list is drawing, not pixels: at twice the scale everything is twice as large and as sharp
    // (examples/html-to-png/tests/pages.rs, scale_makes_a_larger_picture_of_the_same_page).
    auto recording = record(loaded.window());
    auto large = rasterize(recording.list.get(), recording.size, 2);
    expect(large.width == 800 && large.height == 440, "at scale 2 the picture is 800 x 440");
    expectArea(large, 20, 20, 140, 30, rgb(204, 0, 0), "scale 2: solid border, top, 10 device pixels");
    expectArea(large, 30, 30, 130, 90, rgb(255, 221, 0), "scale 2: inside the solid border");
    expectArea(large, 80, 270, 720, 310, white, "scale 2: the first nested child");
}

static void floats()
{
    auto loaded = load("floats", floatsPage, pageWidth, 220);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    auto ink = rgb(51, 51, 51);
    auto green = rgb(221, 255, 221);
    auto cream = rgb(255, 255, 221);

    // Floats are painted over the backgrounds of the blocks they are in, and text keeps clear of them.
    expectArea(picture, 10, 10, 90, 60, rgb(204, 0, 0), "left float");
    expectArea(picture, 330, 10, 390, 80, rgb(0, 0, 204), "right float");
    expectArea(picture, 90, 10, 100, 60, green, "the paragraph's background in the float's margin");
    expectArea(picture, 100, 15, 140, 25, ink, "Text, right of the left float");
    expectArea(picture, 140, 15, 150, 25, green, "the space after Text");
    expectArea(picture, 290, 15, 320, 25, ink, "the, the last word that fits between the floats");
    expectArea(picture, 320, 10, 330, 80, green, "the right float's margin");
    expectArea(picture, 100, 55, 150, 65, ink, "under: the third line still starts beside the left float");
    // The fourth line is below the left float, so it starts at the margin.
    expectArea(picture, 10, 75, 50, 85, ink, "gets");
    expectArea(picture, 60, 83, 70, 85, ink, "the p of past");
    expectArea(picture, 10, 86, 390, 90, green, "the paragraph's background under its last line");
    expectArea(picture, 0, 90, pageWidth, 100, white, "between the paragraphs");

    // A see-through float that starts in the second paragraph and hangs through the third: half purple over
    // whatever is under it, which shows what was painted before the float.
    expectAreaNear(picture, 10, 100, 40, 120, rgb(191, 127, 174), 2, "float over its own paragraph's background");
    expectArea(picture, 40, 105, 120, 115, ink, "Cleared.");
    expectArea(picture, 120, 100, 390, 120, cream, "the rest of the second paragraph");
    expectAreaNear(picture, 10, 120, 40, 130, rgb(191, 127, 191), 2, "float over the gap between the paragraphs");
    expectAreaNear(picture, 10, 130, 40, 150, rgb(174, 127, 174), 2, "float over the next paragraph's background");
    expectArea(picture, 40, 135, 70, 145, ink, "The: text of the next paragraph moves out of the float's way");
    expectAreaNear(picture, 10, 150, 40, 160, rgb(191, 127, 191), 2, "float below the last paragraph");
    expectArea(picture, 0, 160, pageWidth, 220, white, "below everything");
}

static void stackingOrder()
{
    auto loaded = load("stacking", stackingPage, pageWidth, 300);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    auto red = rgb(204, 0, 0);
    auto green = rgb(0, 102, 0);
    auto blue = rgb(0, 0, 204);
    auto yellow = rgb(255, 221, 0);

    // z-index 3, 2, 1 in document order: the first box is on top although it comes first.
    expectArea(picture, 20, 20, 120, 120, red, "z-index 3, whole");
    expectArea(picture, 120, 60, 160, 160, green, "z-index 2, right of the box above it");
    expectArea(picture, 60, 120, 120, 160, green, "z-index 2, below the box above it");
    expectArea(picture, 160, 100, 200, 200, blue, "z-index 1, right");
    expectArea(picture, 100, 160, 160, 200, blue, "z-index 1, below");
    // A positioned box without z-index is above the page's flow but below every positive z-index.
    expectArea(picture, 200, 140, 240, 240, yellow, "no z-index, right");
    expectArea(picture, 140, 200, 200, 240, yellow, "no z-index, below");

    // A negative z-index is below the flow: the plain block and its text cover it.
    auto purple = rgb(136, 0, 136);
    auto teal = rgb(0, 170, 170);
    expectArea(picture, 230, 20, 330, 60, purple, "z-index -1, above the block");
    expectArea(picture, 230, 60, 260, 120, purple, "z-index -1, left of the block");
    expectArea(picture, 260, 60, 300, 70, white, "the block's text");
    expectArea(picture, 300, 60, 360, 70, teal, "the block, right of its text");
    expectArea(picture, 260, 70, 360, 160, teal, "the block, over the box with z-index -1");

    // A stacking context keeps its children together: the child's z-index of 9 is counted inside its parent's
    // z-index of 0, so a sibling of the parent with z-index 1 covers it.
    auto grey = rgb(153, 153, 153);
    auto black = rgb(0, 0, 0);
    auto orange = rgb(255, 136, 0);
    expectArea(picture, 240, 170, 340, 200, grey, "the context's own box, above its child");
    expectArea(picture, 240, 200, 270, 270, grey, "the context's own box, left of its child");
    expectArea(picture, 270, 200, 300, 300, black, "the child, left of the box that covers it");
    expectArea(picture, 300, 200, 370, 230, black, "the child, above the box that covers it");
    expectArea(picture, 360, 230, 370, 300, black, "the child, right of the box that covers it");
    expectArea(picture, 300, 270, 370, 300, black, "the child, below the box that covers it");
    expectArea(picture, 300, 230, 360, 270, orange, "z-index 1 over the child with z-index 9");
}

static void inlineBoxesAndTextDecoration()
{
    auto loaded = load("inline", inlinePage, pageWidth, 260);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    auto ink = rgb(51, 51, 51);

    // A background on an inline box: one piece per line, as tall as the letters, visible in the spaces.
    auto yellow = rgb(255, 221, 0);
    expectArea(picture, 10, 15, 60, 25, ink, "Plain");
    expectArea(picture, 60, 15, 70, 25, white, "the space before the marked words");
    expectArea(picture, 70, 15, 130, 25, ink, "marked");
    expectArea(picture, 130, 15, 140, 25, yellow, "the space after marked");
    expectArea(picture, 190, 10, pageWidth, 30, white, "after the first line: the space the line broke at has no background");
    expectArea(picture, 50, 35, 60, 45, yellow, "second line, the space after that");
    expectArea(picture, 90, 35, 100, 43, yellow, "the p of wrap, above the baseline");
    expectArea(picture, 90, 43, 100, 45, ink, "the p of wrap, below the baseline");
    expectArea(picture, 10, 30, 170, 35, white, "above the second line's letters: the background is not as tall as the line");
    expectArea(picture, 70, 55, 80, 65, yellow, "third line, the space after second");
    expectArea(picture, 120, 55, 130, 65, white, "the space after the marked words");

    // A border on an inline box that breaks: open where the box continues on the next line.
    auto red = rgb(204, 0, 0);
    auto pink = rgb(255, 238, 238);
    expectArea(picture, 60, 93, 186, 95, red, "first piece, top border");
    expectArea(picture, 60, 105, 186, 107, red, "first piece, bottom border");
    expectArea(picture, 60, 93, 62, 107, red, "first piece, left border");
    expectArea(picture, 62, 95, 66, 105, pink, "first piece, left padding");
    expectArea(picture, 66, 95, 126, 105, ink, "framed");
    expectArea(picture, 126, 95, 136, 105, pink, "the space after framed");
    expectArea(picture, 186, 90, pageWidth, 110, white, "right of the first piece: no border where it breaks");
    expectArea(picture, 10, 113, 186, 115, red, "second piece, top border");
    expectArea(picture, 10, 115, 70, 125, ink, "broken, at the left edge: no border or padding where the box continues");
    expectArea(picture, 180, 115, 184, 125, pink, "second piece, right padding");
    expectArea(picture, 184, 113, 186, 127, red, "second piece, right border");
    expectArea(picture, 10, 135, 50, 145, ink, "end. on a line of its own");

    // Decoration lines, visible in the spaces between the words they decorate.
    auto blue = rgb(0, 0, 204);
    auto grey = rgb(136, 136, 136);
    auto green = rgb(0, 102, 0);
    expectArea(picture, 10, 175, 50, 185, blue, "link");
    expectArea(picture, 50, 175, 60, 184, white, "the space in the link, above the underline");
    // WebKit keeps a decoration line clear of the letters it would touch (text-decoration-skip-ink: auto, the
    // default): the line is drawn in the space and stops short of the letters on both sides, by its own thickness.
    // boxpaint draws the line straight through, so its check here is the whole space, x 50..60.
    expectArea(picture, 51, 184, 59, 185, blue, "the underline, 1px under the baseline");
    expectArea(picture, 50, 184, 51, 185, white, "the underline stops 1px after the letter before the space");
    expectArea(picture, 59, 184, 60, 185, white, "the underline stops 1px before the letter after the space");
    expectArea(picture, 90, 175, 120, 185, ink, "and: not underlined");
    expectArea(picture, 80, 175, 90, 185, white, "the space after the link: not underlined");
    expect(count(picture, 150, 175, 160, 185, grey) == 10, "the line through the space of the deleted words: one row");
    expect(count(picture, 150, 178, 160, 182, grey) == 10, "the line through is in the middle of the letters");
    // The overline runs over the p (which has nothing above the baseline) and the space, and stops short of the
    // full letters on both sides. boxpaint's check is the space, x 30..40.
    expectArea(picture, 21, 195, 39, 196, green, "the overline, at the top of the letters");
    expectArea(picture, 39, 195, 40, 196, white, "the overline stops 1px before the next letter");
    expectArea(picture, 30, 196, 40, 205, white, "the space under the overline");

    // An inline-block is placed in the line as one box: 30 x 14, centred on the middle of the small letters.
    expectArea(picture, 85, 192, 115, 206, green, "the inline-block");
    expectArea(picture, 70, 190, 85, 210, white, "left of the inline-block: a space and its margin");
    expectArea(picture, 130, 195, 140, 205, ink, "x after the inline-block");

    // Larger letters make the line taller. The underline belongs to the outer box: it keeps that box's colour
    // and position under the inner box's teal letters.
    auto purple = rgb(170, 0, 170);
    auto teal = rgb(0, 136, 136);
    expectArea(picture, 10, 230, 70, 250, purple, "Big");
    // 2px thick at this size, so it stops 2px after the letter before the space. The teal letters are a box of
    // their own, which this line does not skip. boxpaint's check is the whole space, x 70..90.
    expectArea(picture, 72, 247, 90, 249, purple, "the underline in the space");
    expectArea(picture, 70, 247, 72, 249, white, "the underline stops 2px after the letter before the space");
    expectArea(picture, 70, 230, 90, 247, white, "the space above the underline");
    expectArea(picture, 90, 230, 170, 250, teal, "teal");

    expect(findAny(names, { "draw-lines-for-text", "draw-line", "stroke-path" }) >= 0, "decoration lines are recorded as lines");
}

static void overflowClipping()
{
    auto loaded = load("overflow", overflowPage, pageWidth, 200);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    auto frame = rgb(51, 51, 51);
    auto inside = rgb(238, 238, 238);

    // overflow: hidden cuts the content at the inner edge of the border.
    expectArea(picture, 15, 15, 135, 45, rgb(204, 0, 0), "the wide child, cut at the right");
    expectArea(picture, 135, 10, 140, 80, frame, "the right border, not painted over");
    expectArea(picture, 140, 10, 180, 80, white, "right of the box: nothing of the wide child");
    expectArea(picture, 75, 45, 115, 75, rgb(0, 0, 204), "the tall child, cut at the bottom");
    expectArea(picture, 15, 45, 75, 75, inside, "the box's own background");
    expectArea(picture, 10, 75, 140, 80, frame, "the bottom border, not painted over");
    expectArea(picture, 10, 80, 140, 100, white, "below the box: nothing of the tall child");
    // A positioned child whose containing block is outside the clipping box is not cut by it.
    expectArea(picture, 180, 20, 240, 50, rgb(0, 102, 0), "the positioned child that escapes");

    // Text that does not wrap is cut too, and so is a positioned child when the clipping box contains it.
    expectArea(picture, 15, 110, 45, 120, frame, "Cli");
    expectArea(picture, 45, 110, 65, 118, inside, "pp, above the baseline");
    expectArea(picture, 65, 110, 85, 120, frame, "ed");
    expectArea(picture, 95, 110, 135, 120, frame, "text");
    expectArea(picture, 140, 100, pageWidth, 200, white, "right of the second box: the rest of the line is cut");
    expectArea(picture, 105, 135, 135, 165, rgb(255, 136, 0), "the positioned child, cut at the right and bottom");
    expectArea(picture, 10, 165, 140, 170, frame, "the second box's bottom border");
    expectArea(picture, 0, 170, pageWidth, 200, white, "below the second box");

    expect(find(names, "clip") >= 0, "overflow: hidden is recorded as a clip");
}

// A page with one clipped line of text: the order of the items is the order of painting.
static void theListIsInPaintingOrder()
{
    auto loaded = load("order", "<!DOCTYPE html><body style='margin: 0; font: 10px Ahem'><div style='background: green; overflow: hidden'>text</div>", 100, 50);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    expectArea(picture, 0, 0, 40, 10, rgb(0, 0, 0), "the four letters");
    expectArea(picture, 40, 0, 100, 10, rgb(0, 128, 0), "the block's background");
    expectArea(picture, 0, 10, 100, 50, white, "below the block");

    // The block's background is a rectangle; the text is a run of glyphs inside the block's clip, and the clip is
    // undone after it.
    int background = findAny(names, rectangleItems);
    int clip = find(names, "clip", background);
    int glyphs = findAny(names, glyphItems, clip);
    expect(background >= 0, "a rectangle is filled");
    expect(clip > background, "the clip comes after the background");
    expect(glyphs > clip, "the text is drawn inside the clip");
    expect(find(names, "restore", glyphs) > glyphs, "the clip is undone after the text");
    expect(countOf(names, "save") == countOf(names, "restore"), "every save is restored");
}

// ---- The families --------------------------------------------------------------------------------------------
//
// One page for each family of painting. Boxes are placed with position: absolute, so every edge is where the
// style sheet says. The page's own colour shows wherever nothing is painted.

static constexpr Colour paper = rgb(238, 238, 255);

static const char* const backgroundsPage = R"HTML(<!DOCTYPE html>
<style>
  html { background: rgb(238, 238, 255) }
  body { margin: 0 }
  div { position: absolute; top: 10px }
  #solid { left: 10px; width: 60px; height: 40px; background: rgb(0, 128, 0) }
  /* The colour stops at the content box: the page shows through the 10px of padding. */
  #content { left: 90px; width: 40px; height: 20px; padding: 10px; background: rgb(204, 0, 0); background-clip: content-box }
  /* Two layers: an image (a gradient of one colour, 30px wide, not repeated) over a colour. */
  #layers { left: 170px; width: 60px; height: 40px; background: linear-gradient(rgb(0, 0, 204), rgb(0, 0, 204)) no-repeat 0 0 / 30px 40px, rgb(255, 221, 0) }
</style>
<div id="solid"></div><div id="content"></div><div id="layers"></div>)HTML";

static void backgrounds()
{
    auto loaded = load("backgrounds", backgroundsPage, 300, 100);
    auto picture = recordWindow(loaded);
    expectArea(picture, 0, 0, 300, 10, paper, "the root's background, above the boxes");
    expectArea(picture, 0, 50, 300, 100, paper, "the root's background, below the boxes");
    expectArea(picture, 10, 10, 70, 50, rgb(0, 128, 0), "a colour");
    expectArea(picture, 70, 10, 90, 50, paper, "between the first two boxes");
    expectArea(picture, 90, 10, 150, 20, paper, "content-box: the top padding is not painted");
    expectArea(picture, 90, 20, 100, 40, paper, "content-box: the left padding is not painted");
    expectArea(picture, 100, 20, 140, 40, rgb(204, 0, 0), "content-box: the content is");
    expectArea(picture, 170, 10, 200, 50, rgb(0, 0, 204), "the image layer, on top");
    expectArea(picture, 200, 10, 230, 50, rgb(255, 221, 0), "the colour, where the image layer ends");

    // One element: its box, and nothing of the page behind it.
    auto solid = recordElement(loaded, "solid", 60, 40);
    expectArea(solid, 0, 0, 60, 40, rgb(0, 128, 0), "the picture of #solid");
    auto content = recordElement(loaded, "content", 60, 40);
    expectArea(content, 0, 0, 60, 10, nothing, "the picture of #content: its padding is clear, not the page's colour");
    expectArea(content, 10, 10, 50, 30, rgb(204, 0, 0), "the picture of #content: the content");
}

static const char* const bordersPage = R"HTML(<!DOCTYPE html>
<style>
  html { background: rgb(238, 238, 255) }
  body { margin: 0 }
  div { position: absolute; top: 10px }
  #ring { left: 10px; width: 60px; height: 40px; border: 10px solid rgb(0, 0, 204); background: rgb(255, 221, 0) }
  /* A circle: the corners of its box are not painted. */
  #round { left: 110px; width: 60px; height: 60px; border-radius: 30px; background: rgb(204, 0, 0) }
  /* A rounded frame: the border follows the outer radius of 20px, the background the inner one of 10px. */
  #frame { left: 190px; width: 40px; height: 40px; border: 10px solid rgb(0, 102, 0); border-radius: 20px; background: rgb(255, 255, 255) }
</style>
<div id="ring"></div><div id="round"></div><div id="frame"></div>)HTML";

static void borders()
{
    auto loaded = load("borders", bordersPage, 300, 100);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    auto blue = rgb(0, 0, 204);
    expectArea(picture, 10, 10, 90, 20, blue, "ring, top");
    expectArea(picture, 10, 60, 90, 70, blue, "ring, bottom");
    expectArea(picture, 10, 20, 20, 60, blue, "ring, left");
    expectArea(picture, 80, 20, 90, 60, blue, "ring, right");
    expectArea(picture, 20, 20, 80, 60, rgb(255, 221, 0), "ring, inside");

    expectArea(picture, 125, 25, 155, 55, rgb(204, 0, 0), "the circle");
    expectArea(picture, 110, 10, 115, 15, paper, "the circle's box, top left corner");
    expectArea(picture, 165, 65, 170, 70, paper, "the circle's box, bottom right corner");

    expectArea(picture, 215, 10, 225, 20, rgb(0, 102, 0), "frame, the middle of the top border");
    expectArea(picture, 190, 35, 200, 45, rgb(0, 102, 0), "frame, the middle of the left border");
    expectArea(picture, 205, 25, 235, 55, white, "frame, inside");
    expectArea(picture, 190, 10, 193, 13, paper, "frame, outside the rounded corner");
    expect(findAny(names, { "fill-rounded-rect", "fill-path", "fill-rect-with-rounded-hole", "clip-rounded-rect" }) >= 0, "rounded shapes are drawn as rounded shapes");

    auto ring = recordElement(loaded, "ring", 80, 60);
    expectArea(ring, 0, 0, 80, 10, blue, "the picture of #ring starts at the border's corner");
    expectArea(ring, 10, 10, 70, 50, rgb(255, 221, 0), "the picture of #ring: inside");
    auto round = recordElement(loaded, "round", 60, 60);
    expectArea(round, 0, 0, 5, 5, nothing, "the picture of #round: nothing in the corner");
    expectArea(round, 15, 15, 45, 45, rgb(204, 0, 0), "the picture of #round: the circle");
}

static const char* const shadowsPage = R"HTML(<!DOCTYPE html>
<style>
  body { margin: 0; background: rgb(255, 255, 255) }
  div { position: absolute; width: 40px; height: 40px; background: rgb(255, 221, 0) }
  /* No blur: the shadow is the shape of the box, 20px to the right and 10px down, under the box. */
  #drop { left: 20px; top: 20px; box-shadow: 20px 10px 0 rgb(51, 51, 51) }
  /* Spread: the shadow is 5px larger than the box on every side. */
  #spread { left: 120px; top: 20px; box-shadow: 0 0 0 5px rgb(204, 0, 0) }
  /* Inset: a ring of 5px inside the box, over its background. */
  #inset { left: 200px; top: 20px; box-shadow: inset 0 0 0 5px rgb(0, 0, 204) }
  /* Blurred: dark at the box's edge, fading out. */
  #blurred { left: 20px; top: 110px; background: rgb(255, 255, 255); box-shadow: 0 0 10px rgb(0, 0, 0) }
</style>
<div id="drop"></div><div id="spread"></div><div id="inset"></div><div id="blurred"></div>)HTML";

static void shadows()
{
    auto loaded = load("shadows", shadowsPage, 300, 200);
    auto picture = recordWindow(loaded);
    auto yellow = rgb(255, 221, 0);
    auto dark = rgb(51, 51, 51);
    expectArea(picture, 20, 20, 60, 60, yellow, "the box, over its shadow");
    expectArea(picture, 60, 30, 80, 70, dark, "the shadow, right of the box");
    expectArea(picture, 40, 60, 80, 70, dark, "the shadow, below the box");
    expectArea(picture, 20, 60, 40, 70, white, "below the box, left of the shadow");
    expectArea(picture, 80, 20, 110, 80, white, "right of the shadow");

    expectArea(picture, 115, 15, 165, 20, rgb(204, 0, 0), "spread, above the box");
    expectArea(picture, 115, 60, 165, 65, rgb(204, 0, 0), "spread, below the box");
    expectArea(picture, 115, 20, 120, 60, rgb(204, 0, 0), "spread, left of the box");
    expectArea(picture, 120, 20, 160, 60, yellow, "spread, the box");
    expectArea(picture, 105, 10, 115, 70, white, "left of the spread");

    expectArea(picture, 200, 20, 240, 25, rgb(0, 0, 204), "inset, top");
    expectArea(picture, 200, 25, 205, 55, rgb(0, 0, 204), "inset, left");
    expectArea(picture, 205, 25, 235, 55, yellow, "inset, the middle of the box");

    expectArea(picture, 20, 110, 60, 150, white, "blurred, the box");
    auto near = pixel(picture, 61, 130);
    auto further = pixel(picture, 66, 130);
    expect(near[0] < 200 && near[0] == near[1] && near[1] == near[2], "blurred: a grey shadow at the box's edge, got " + describe(near));
    expect(further[0] > near[0], "blurred: the shadow fades with distance: " + describe(near) + " then " + describe(further));
    expectArea(picture, 100, 110, 120, 150, white, "blurred: nothing far from the box");

    // The picture of an element is its box: what it draws outside (its shadow) is cut at the edge.
    auto drop = recordElement(loaded, "drop", 40, 40);
    expectArea(drop, 0, 0, 40, 40, yellow, "the picture of #drop");
}

static const char* const gradientsPage = R"HTML(<!DOCTYPE html>
<style>
  body { margin: 0; background: rgb(255, 255, 255) }
  div { position: absolute }
  #linear { left: 10px; top: 10px; width: 200px; height: 30px; background: linear-gradient(to right, rgb(255, 0, 0), rgb(0, 0, 255)) }
  /* Hard stops: two plain colours that meet in the middle. */
  #stops { left: 10px; top: 50px; width: 200px; height: 30px; background: linear-gradient(to right, rgb(0, 128, 0) 50%, rgb(255, 221, 0) 50%) }
  #down { left: 230px; top: 10px; width: 30px; height: 100px; background: linear-gradient(rgb(255, 255, 255), rgb(0, 0, 0)) }
  /* A red disc of radius 20 in the middle of a blue box of 80 x 80. */
  #radial { left: 10px; top: 100px; width: 80px; height: 80px; background: radial-gradient(circle closest-side, rgb(204, 0, 0) 50%, rgb(0, 0, 204) 50%) }
</style>
<div id="linear"></div><div id="stops"></div><div id="down"></div><div id="radial"></div>)HTML";

static void gradients()
{
    auto loaded = load("gradients", gradientsPage, 300, 200);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    expectAreaNear(picture, 10, 10, 11, 40, rgb(255, 0, 0), 3, "linear: red at the left edge");
    expectAreaNear(picture, 209, 10, 210, 40, rgb(0, 0, 255), 3, "linear: blue at the right edge");
    expectAreaNear(picture, 109, 10, 111, 40, rgb(128, 0, 128), 3, "linear: half of each in the middle");
    expect(pixel(picture, 60, 20)[0] > pixel(picture, 160, 20)[0], "linear: less red to the right");

    expectArea(picture, 10, 50, 105, 80, rgb(0, 128, 0), "hard stop: the first colour up to the middle");
    expectArea(picture, 115, 50, 210, 80, rgb(255, 221, 0), "hard stop: the second colour after it");

    expectAreaNear(picture, 230, 10, 260, 11, white, 4, "downwards: white at the top");
    expectAreaNear(picture, 230, 109, 260, 110, rgb(0, 0, 0), 4, "downwards: black at the bottom");
    expectAreaNear(picture, 230, 59, 260, 61, rgb(128, 128, 128), 4, "downwards: grey in the middle");

    expectArea(picture, 40, 130, 60, 150, rgb(204, 0, 0), "radial: the disc");
    expectArea(picture, 45, 108, 55, 114, rgb(0, 0, 204), "radial: outside the disc");
    expectArea(picture, 12, 102, 16, 106, rgb(0, 0, 204), "radial: the corner, past the end of the gradient");
    expect(findAny(names, { "fill-rect-with-gradient", "fill-rect-with-gradient-and-space-transform" }) >= 0, "a gradient is recorded as a gradient, not as pixels");
}

// A picture of 2 x 2 pixels: red, green in the first row, blue, yellow in the second.
#define FOUR_PIXELS "data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAIAAAD91JpzAAAAFUlEQVR42mP4z8DA0ADEDP//32UAABo0BFtpq5AxAAAAAElFTkSuQmCC"

static const char* const imagesPage = R"HTML(<!DOCTYPE html>
<style>
  html { background: rgb(238, 238, 255) }
  body { margin: 0 }
  img, div { position: absolute; top: 10px; image-rendering: pixelated }
  /* Drawn 40 x 40: each pixel of the picture becomes a square of 20px. */
  #image { left: 10px; width: 40px; height: 40px }
  /* As a background, 20 x 20 and repeated: squares of 10px, four tiles across and two down. */
  #tiled { left: 70px; width: 80px; height: 40px; background: url()HTML" FOUR_PIXELS R"HTML() 0 0 / 20px 20px }
  /* object-fit: the picture keeps its shape in a wide box and is centred; the rest of the box is not painted. */
  #fitted { left: 170px; width: 80px; height: 40px; object-fit: contain }
</style>
<img id="image" src=")HTML" FOUR_PIXELS R"HTML("><div id="tiled"></div><img id="fitted" src=")HTML" FOUR_PIXELS R"HTML(">)HTML";

static void images()
{
    auto loaded = load("images", imagesPage, 300, 100);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    auto red = rgb(255, 0, 0);
    auto green = rgb(0, 128, 0);
    auto blue = rgb(0, 0, 255);
    auto yellow = rgb(255, 221, 0);
    expectArea(picture, 11, 11, 29, 29, red, "image, first pixel");
    expectArea(picture, 31, 11, 49, 29, green, "image, second pixel");
    expectArea(picture, 11, 31, 29, 49, blue, "image, third pixel");
    expectArea(picture, 31, 31, 49, 49, yellow, "image, fourth pixel");

    expectArea(picture, 71, 11, 79, 19, red, "tile 1, first pixel");
    expectArea(picture, 81, 11, 89, 19, green, "tile 1, second pixel");
    expectArea(picture, 71, 21, 79, 29, blue, "tile 1, third pixel");
    expectArea(picture, 81, 21, 89, 29, yellow, "tile 1, fourth pixel");
    expectArea(picture, 91, 11, 99, 19, red, "tile 2 starts again");
    expectArea(picture, 131, 31, 139, 39, red, "the last tile of the second row");

    expectArea(picture, 191, 11, 209, 29, red, "fitted: the picture is 40 x 40 in the middle of the box");
    expectArea(picture, 211, 31, 229, 49, yellow, "fitted, fourth pixel");
    expectArea(picture, 170, 10, 188, 50, paper, "fitted: nothing left of the picture");
    expectArea(picture, 232, 10, 250, 50, paper, "fitted: nothing right of the picture");
    expect(findAny(names, { "draw-native-image", "draw-pattern-nativeimage" }) >= 0, "an image is recorded as an image");

    auto image = recordElement(loaded, "image", 40, 40);
    expectArea(image, 1, 1, 19, 19, red, "the picture of #image, first pixel");
    expectArea(image, 21, 21, 39, 39, yellow, "the picture of #image, fourth pixel");
}

// A JPEG file of 64 x 48 pixels whose Exif data says that a viewer turns it a quarter clockwise (orientation 6). Seen that
// way it is 48 x 64: a frame 16px wide around a purple middle, with grey corners, a top that is red in its left half and
// black in its right half, a green right side, a blue bottom and a yellow left side. In the file, which is what
// `image-orientation: none` shows, the green side is at the top.
#define ROTATED_PHOTO "data:image/jpeg;base64," \
    "/9j/4AAQSkZJRgABAQAAAQABAAD/4QAiRXhpZgAATU0AKgAAAAgAAQESAAMAAAABAAYAAAAAAAD/2wBDAAMCAgMCAgMDAwMEAwME" \
    "BQgFBQQEBQoHBwYIDAoMDAsKCwsNDhIQDQ4RDgsLEBYQERMUFRUVDA8XGBYUGBIUFRT/2wBDAQMEBAUEBQkFBQkUDQsNFBQUFBQU" \
    "FBQUFBQUFBQUFBQUFBQUFBQUFBQUFBQUFBQUFBQUFBQUFBQUFBQUFBQUFBT/wAARCAAwAEADAREAAhEBAxEB/8QAGAABAQEBAQAA" \
    "AAAAAAAAAAAAAAgHCQb/xAAUEAEAAAAAAAAAAAAAAAAAAAAA/8QAGAEBAQEBAQAAAAAAAAAAAAAAAAgHCQb/xAAUEQEAAAAAAAAA" \
    "AAAAAAAAAAAA/9oADAMBAAIRAxEAPwAACcmHpvAAAUa3BSAAACcmHpvAAAUa3BSADlUACjW4KQAAAZ+uNG4DfXDl2LAeCXGjwAAB" \
    "n640bgOhDlY9wAtBzKa6AAAi901ZEAAAtBzKa6AAAi901ZEA/9k="

static const char* const borderImageOrientationPage = R"HTML(<!DOCTYPE html>
<style>
  body { margin: 0; background: rgb(255, 255, 255) }
  /* The slices are drawn at their own size: a side is made of tiles of 16px along the top and bottom, and 32px along the
     left and right. */
  div { position: absolute; top: 10px; width: 64px; height: 64px; border: 16px solid; border-image: url(")HTML" ROTATED_PHOTO R"HTML(") 16 }
  #round { left: 10px; border-image-slice: 16 fill; border-image-repeat: round }
  /* The middle tile is centred, so the row starts with half a tile. */
  #repeat { left: 120px; border-image-repeat: repeat }
  /* Two tiles across and one down, with gaps of 4px around them. */
  #space { left: 230px; width: 44px; height: 40px; border-image-repeat: space }
  #none { left: 320px; border-image-repeat: round; image-orientation: none }
</style>
<div id="round"></div><div id="repeat"></div><div id="space"></div><div id="none"></div>)HTML";

// The tiled sides of a border image are turned as its corners are: by the Exif data, unless the page asks for the file as
// it is stored.
static void borderImageOrientation()
{
    auto loaded = load("border-image-orientation", borderImageOrientationPage, 430, 120);
    auto picture = recordWindow(loaded);
    auto red = rgb(255, 0, 0);
    auto black = rgb(0, 0, 0);
    auto green = rgb(0, 128, 0);
    auto blue = rgb(0, 0, 255);
    auto yellow = rgb(255, 221, 0);
    auto grey = rgb(128, 128, 128);
    auto purple = rgb(128, 0, 128);
    // A JPEG file does not keep every colour exactly.
    auto expectColour = [&](int left, int top, int right, int bottom, Colour colour, const char* what) {
        expectAreaNear(picture, left, top, right, bottom, colour, 3, what);
    };

    expectColour(11, 11, 25, 25, grey, "round: a corner");
    expectColour(27, 11, 33, 25, red, "round: the top, first half of the first tile");
    expectColour(35, 11, 41, 25, black, "round: the top, second half of the first tile");
    expectColour(75, 11, 81, 25, red, "round: the top, first half of the last tile");
    expectColour(11, 27, 25, 89, yellow, "round: the left side");
    expectColour(91, 27, 105, 89, green, "round: the right side");
    expectColour(27, 91, 89, 105, blue, "round: the bottom");
    expectColour(27, 27, 89, 89, purple, "round: the middle");

    expectColour(137, 11, 143, 25, black, "repeat: the top starts with the second half of a tile");
    expectColour(145, 11, 151, 25, red, "repeat: then the first half of the next");
    expectColour(121, 27, 135, 89, yellow, "repeat: the left side");
    expectColour(201, 27, 215, 89, green, "repeat: the right side");
    expectColour(137, 91, 199, 105, blue, "repeat: the bottom");

    expectColour(251, 11, 257, 25, red, "space: the top, first half of the first tile");
    expectColour(259, 11, 265, 25, black, "space: the top, second half of the first tile");
    expectColour(267, 11, 269, 25, white, "space: the gap between the tiles");
    expectColour(271, 11, 277, 25, red, "space: the top, first half of the second tile");
    expectColour(231, 31, 245, 61, yellow, "space: the left side");
    expectColour(291, 31, 305, 61, green, "space: the right side");

    expectColour(337, 11, 399, 25, green, "none: the top is the side the file has at the top");
    expectColour(321, 27, 335, 33, black, "none: the left side, first half of the first tile");
    expectColour(321, 35, 335, 41, red, "none: the left side, second half of the first tile");
    expectColour(401, 27, 415, 89, blue, "none: the right side");
    expectColour(337, 91, 399, 105, yellow, "none: the bottom");
}

static const char* const transformsPage = R"HTML(<!DOCTYPE html>
<style>
  body { margin: 0; background: rgb(255, 255, 255) }
  div { position: absolute; background: rgb(0, 128, 0) }
  #moved { left: 10px; top: 10px; width: 40px; height: 20px; transform: translate(20px, 30px) }
  /* A quarter turn about the centre (120, 40): the box of 60 x 20 stands upright, 20 x 60. */
  #turned { left: 90px; top: 30px; width: 60px; height: 20px; transform: rotate(90deg) }
  /* Twice the size about the centre (215, 35): 10 x 10 becomes 20 x 20. */
  #scaled { left: 210px; top: 30px; width: 10px; height: 10px; transform: scale(2) }
  /* From the top left corner: the box grows to the right and down only. */
  #corner { left: 10px; top: 100px; width: 20px; height: 10px; transform-origin: 0 0; transform: scale(3, 2) }
  /* A transform inside a transform: 100px by the parent, then 50px by the child. */
  #outer { left: 0; top: 150px; width: 0; height: 0; background: none; transform: translateX(100px) }
  #inner { left: 0; top: 0; width: 30px; height: 20px; transform: translateX(50px) }
</style>
<div id="moved"></div><div id="turned"></div><div id="scaled"></div><div id="corner"></div><div id="outer"><div id="inner"></div></div>)HTML";

static void transforms()
{
    auto loaded = load("transforms", transformsPage, 300, 200);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    auto green = rgb(0, 128, 0);
    expectArea(picture, 30, 40, 70, 60, green, "moved: where the transform puts it");
    expectArea(picture, 10, 10, 50, 30, white, "moved: nothing where layout put it");

    expectArea(picture, 112, 12, 128, 68, green, "turned: upright");
    expectArea(picture, 90, 30, 108, 50, white, "turned: nothing left of the upright box");
    expectArea(picture, 132, 30, 150, 50, white, "turned: nothing right of it");

    expectArea(picture, 206, 26, 224, 44, green, "scaled: twice the size about the centre");
    expectArea(picture, 196, 16, 204, 54, white, "scaled: nothing left of it");

    expectArea(picture, 11, 101, 69, 119, green, "scaled from the corner");
    expectArea(picture, 72, 100, 90, 122, white, "scaled from the corner: nothing right of it");

    expectArea(picture, 151, 151, 179, 169, green, "nested: both transforms apply");
    expectArea(picture, 100, 150, 148, 170, white, "nested: nothing where one transform alone would put it");
    expect(findAny(names, { "concatenate-ctm", "set-ctm", "translate", "rotate", "scale" }) >= 0, "a transform is recorded as a transform");

    // The picture of a transformed element is the element as transformed.
    auto moved = recordElement(loaded, "moved", 40, 20);
    expectArea(moved, 0, 0, 40, 20, green, "the picture of #moved");
    auto turned = recordElement(loaded, "turned", 20, 60);
    expectArea(turned, 2, 2, 18, 58, green, "the picture of #turned is upright");
    auto scaled = recordElement(loaded, "scaled", 20, 20);
    expectArea(scaled, 1, 1, 19, 19, green, "the picture of #scaled has the scaled size");
}

static const char* const spacePage = R"HTML(<!DOCTYPE html>
<style>
  body { margin: 0; background: rgb(255, 255, 255) }
  div { position: absolute }
  .scene { top: 20px; width: 60px; height: 60px; transform-style: preserve-3d }
  .plane { left: 0; top: 0; width: 60px; height: 60px }
  /* Two planes that cross in the vertical line x = 50, each seen half as wide: 30px, and 5px of shadow on each side. The
     left half of one and the right half of the other are in front. One paints as part of the scene, one as a flat child. */
  #crossed { left: 20px }
  #crossed .left { background: rgb(0, 0, 204); box-shadow: 0 0 0 10px rgb(0, 204, 204); transform: rotateY(60deg); transform-style: preserve-3d }
  #crossed .right { background: rgb(204, 0, 0); box-shadow: 0 0 0 10px rgb(255, 136, 0); transform: rotateY(-60deg) }
  /* Two planes that cross in the horizontal line y = 50, with a shadow to the right only, in a writing mode whose
     blocks go from right to left. */
  #vertical { left: 120px }
  #vertical .plane { writing-mode: vertical-rl; transform-style: preserve-3d }
  #vertical .bottom { background: rgb(0, 0, 204); box-shadow: 20px 0 0 rgb(0, 204, 204); transform: rotateX(60deg) }
  #vertical .top { background: rgb(204, 0, 0); box-shadow: 20px 0 0 rgb(255, 136, 0); transform: rotateX(-60deg) }
  /* A box with depth in it and a reflection below: the child is in the box and, upside down, in the reflection. */
  #reflected { left: 230px; top: 10px; width: 40px; height: 40px; background: rgb(0, 128, 0); transform-style: preserve-3d; -webkit-box-reflect: below }
  #reflected div { left: 0; top: 0; width: 20px; height: 10px; background: rgb(255, 221, 0); transform: translateZ(10px) }
</style>
<div class="scene" id="crossed"><div class="plane left"><div></div></div><div class="plane right"></div></div>
<div class="scene" id="vertical"><div class="plane bottom"></div><div class="plane top"></div></div>
<div id="reflected"><div></div></div>)HTML";

// Layers in space: what each shows outside its box (a shadow) is cut and ordered with it.
static void layersInSpace()
{
    auto loaded = load("space", spacePage, 300, 110);
    auto picture = recordWindow(loaded);
    auto red = rgb(204, 0, 0);
    auto orange = rgb(255, 136, 0);
    auto blue = rgb(0, 0, 204);
    auto cyan = rgb(0, 204, 204);
    expectArea(picture, 36, 22, 49, 78, blue, "crossed: the left half of the one plane is in front");
    expectArea(picture, 51, 22, 64, 78, red, "crossed: the right half of the other is in front");
    expectArea(picture, 31, 12, 49, 19, cyan, "crossed: the shadow above the left half");
    expectArea(picture, 51, 12, 69, 19, orange, "crossed: the shadow above the right half");
    expectArea(picture, 31, 22, 34, 78, cyan, "crossed: the shadow left of the left half");
    expectArea(picture, 66, 22, 69, 78, orange, "crossed: the shadow right of the right half");
    expectArea(picture, 51, 82, 69, 88, orange, "crossed: the shadow below the right half");

    expectArea(picture, 121, 51, 179, 64, blue, "vertical: the lower half of the one plane is in front");
    expectArea(picture, 121, 36, 179, 49, red, "vertical: the upper half of the other is in front");
    expectArea(picture, 182, 51, 199, 64, cyan, "vertical: the shadow right of the lower half");
    expectArea(picture, 182, 36, 199, 49, orange, "vertical: the shadow right of the upper half");
    expectArea(picture, 100, 30, 119, 70, white, "vertical: no shadow on the left");

    auto green = rgb(0, 128, 0);
    auto yellow = rgb(255, 221, 0);
    expectArea(picture, 230, 10, 250, 20, yellow, "reflected: the child");
    expectArea(picture, 230, 20, 270, 50, green, "reflected: the box");
    expectArea(picture, 230, 50, 270, 80, green, "reflected: the box in the reflection");
    expectArea(picture, 230, 80, 250, 90, yellow, "reflected: the child in the reflection");
    expectArea(picture, 250, 80, 270, 90, green, "reflected: the box beside the child in the reflection");
}

static const char* const clippingPage = R"HTML(<!DOCTYPE html>
<style>
  body { margin: 0; background: rgb(255, 255, 255) }
  .box { position: absolute; width: 60px; height: 60px }
  /* clip-path: 10px are cut from the top and bottom, 20px from the left and right. */
  #inset { left: 10px; top: 10px; background: rgb(204, 0, 0); clip-path: inset(10px 20px) }
  /* A disc cut out of a square. */
  #circle { left: 90px; top: 10px; background: rgb(0, 0, 204); clip-path: circle(30px at 30px 30px) }
  /* Rounded corners cut the content of a box that hides its overflow. */
  #rounded { left: 170px; top: 10px; border-radius: 30px; overflow: hidden }
  #rounded div { width: 60px; height: 60px; background: rgb(0, 102, 0) }
  /* A box that is clipped in one direction has no corners to round. */
  #oneway { left: 170px; top: 100px; border-radius: 30px; overflow-x: clip }
  #oneway div { width: 80px; height: 60px; background: rgb(0, 102, 0) }
  /* The clip property of CSS 2: rect(top, right, bottom, left), measured from the box's top left corner. */
  #rect { left: 10px; top: 100px; background: rgb(255, 136, 0); clip: rect(10px, 50px, 30px, 20px) }
</style>
<div class="box" id="inset"></div><div class="box" id="circle"></div><div class="box" id="rounded"><div></div></div><div class="box" id="oneway"><div></div></div><div class="box" id="rect"></div>)HTML";

static void clipping()
{
    auto loaded = load("clipping", clippingPage, 300, 200);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    expectArea(picture, 30, 20, 50, 60, rgb(204, 0, 0), "inset: the middle");
    expectArea(picture, 10, 10, 30, 70, white, "inset: 20px cut on the left");
    expectArea(picture, 50, 10, 70, 70, white, "inset: 20px cut on the right");
    expectArea(picture, 30, 10, 50, 20, white, "inset: 10px cut at the top");
    expectArea(picture, 30, 60, 50, 70, white, "inset: 10px cut at the bottom");

    expectArea(picture, 105, 25, 135, 55, rgb(0, 0, 204), "circle: the disc");
    expectArea(picture, 90, 10, 95, 15, white, "circle: the corner is cut");
    expectArea(picture, 145, 65, 150, 70, white, "circle: the opposite corner is cut");

    expectArea(picture, 185, 25, 215, 55, rgb(0, 102, 0), "rounded: the child, inside");
    expectArea(picture, 170, 10, 175, 15, white, "rounded: the child is cut at the corner");
    expectArea(picture, 225, 65, 230, 70, white, "rounded: and at the opposite corner");

    expectArea(picture, 170, 100, 230, 160, rgb(0, 102, 0), "clipped in one direction: the child, corners included");
    expectArea(picture, 230, 100, 260, 160, white, "clipped in one direction: cut on the right");

    expectArea(picture, 30, 110, 60, 130, rgb(255, 136, 0), "clip: rect(), inside");
    expectArea(picture, 10, 100, 30, 160, white, "clip: rect(), cut on the left");
    expectArea(picture, 10, 130, 70, 160, white, "clip: rect(), cut at the bottom");
    expect(find(names, "clip") >= 0, "a rectangle clip is recorded");
    expect(findAny(names, { "clip-path", "clip-rounded-rect", "clip-to-image-buffer" }) >= 0, "a clip that is not a rectangle is recorded");
}

static const char* const opacityPage = R"HTML(<!DOCTYPE html>
<style>
  body { margin: 0; background: rgb(255, 255, 255) }
  div { position: absolute }
  /* Half see-through black over white: mid grey. */
  #half { left: 10px; top: 10px; width: 40px; height: 40px; background: rgb(0, 0, 0); opacity: 0.5 }
  /* A box and its child are drawn together and made see-through as one: the child does not show in its parent. */
  #group { left: 70px; top: 10px; width: 60px; height: 40px; background: rgb(0, 0, 0); opacity: 0.5 }
  #group div { left: 20px; top: 10px; width: 20px; height: 20px; background: rgb(0, 0, 0) }
  /* Multiply: red over green leaves black; over white it stays red. */
  #under { left: 150px; top: 10px; width: 60px; height: 40px; background: rgb(0, 255, 0) }
  #blend { left: 170px; top: 20px; width: 60px; height: 40px; background: rgb(255, 0, 0); mix-blend-mode: multiply }
  /* A see-through colour. */
  #alpha { left: 10px; top: 70px; width: 40px; height: 40px; background: rgba(0, 0, 204, 0.5) }
</style>
<div id="half"></div><div id="group"><div></div></div><div id="under"></div><div id="blend"></div><div id="alpha"></div>)HTML";

static void opacityAndBlending()
{
    auto loaded = load("opacity", opacityPage, 300, 150);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    expectAreaNear(picture, 10, 10, 50, 50, rgb(128, 128, 128), 2, "opacity: half black over white");
    expectAreaNear(picture, 70, 10, 130, 50, rgb(128, 128, 128), 2, "opacity: the group is one flat grey, child included");
    expect(pixel(picture, 100, 30) == pixel(picture, 75, 15), "opacity: the child is the same grey as its parent");
    expectArea(picture, 150, 10, 170, 50, rgb(0, 255, 0), "blending: the green box alone");
    expectArea(picture, 170, 20, 210, 50, rgb(0, 0, 0), "blending: red multiplied with green");
    expectArea(picture, 210, 20, 230, 60, rgb(255, 0, 0), "blending: red multiplied with white");
    expectArea(picture, 170, 50, 230, 60, rgb(255, 0, 0), "blending: red multiplied with white, below the green box");
    expectAreaNear(picture, 10, 70, 50, 110, rgb(128, 128, 230), 2, "a half see-through blue over white");

    // A see-through box is painted into a layer of its own, which is then laid over the page.
    int begin = findAny(names, { "begin-transparency-layer", "begin-transparency-layer-with-composite-mode" });
    int fill = findAny(names, rectangleItems, begin);
    int end = find(names, "end-transparency-layer", fill);
    expect(begin >= 0 && fill > begin && end > fill, "opacity: a layer begins, the box is filled, the layer ends");
    expect(countOf(names, "begin-transparency-layer") + countOf(names, "begin-transparency-layer-with-composite-mode") == countOf(names, "end-transparency-layer"), "every layer that begins ends");

    // The picture of a see-through element is see-through.
    auto half = recordElement(loaded, "half", 40, 40);
    expectAreaNear(half, 0, 0, 40, 40, { 0, 0, 0, 128 }, 1, "the picture of #half");
}

static const char* const masksPage = R"HTML(<!DOCTYPE html>
<style>
  body { margin: 0; background: rgb(255, 255, 255) }
  div { position: absolute; top: 10px; width: 40px; height: 40px }
  /* The mask lets the left half through: a mask image of one colour, 20px wide, not repeated. */
  #masked { left: 10px; background: rgb(204, 0, 0); mask: linear-gradient(rgb(0, 0, 0), rgb(0, 0, 0)) no-repeat 0 0 / 20px 40px }
  /* A mask that fades: the box is whole at the top and gone at the bottom. */
  #fading { left: 70px; background: rgb(0, 0, 204); mask: linear-gradient(rgb(0, 0, 0), transparent) }
</style>
<div id="masked"></div><div id="fading"></div>)HTML";

static void masks()
{
    auto loaded = load("masks", masksPage, 200, 100);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    expectArea(picture, 10, 10, 30, 50, rgb(204, 0, 0), "masked: the half the mask covers");
    expectArea(picture, 30, 10, 50, 50, white, "masked: the half it does not");
    expectAreaNear(picture, 70, 10, 110, 11, rgb(3, 3, 205), 6, "fading: nearly whole at the top");
    expectAreaNear(picture, 70, 29, 110, 31, rgb(128, 128, 230), 6, "fading: half gone in the middle");
    expectAreaNear(picture, 70, 49, 110, 50, white, 8, "fading: nearly gone at the bottom");
    expect(countOf(names, "begin-transparency-layer") + countOf(names, "begin-transparency-layer-with-composite-mode") >= 2, "a mask is laid over its box in a layer");
}

static const char* const filtersPage = R"HTML(<!DOCTYPE html>
<style>
  body { margin: 0; background: rgb(255, 255, 255) }
  div { position: absolute; width: 40px; height: 40px }
  #inverted { left: 10px; top: 10px; background: rgb(255, 0, 0); filter: invert(1) }
  #faded { left: 70px; top: 10px; background: rgb(0, 0, 0); filter: opacity(0.5) }
  /* A shadow of the box's shape, 20px to the right, without blur. */
  #shadowed { left: 130px; top: 10px; background: rgb(255, 221, 0); filter: drop-shadow(20px 0 0 rgb(51, 51, 51)) }
  #blurred { left: 20px; top: 80px; background: rgb(0, 0, 0); filter: blur(4px) }
</style>
<div id="inverted"></div><div id="faded"></div><div id="shadowed"></div><div id="blurred"></div>)HTML";

static void filters()
{
    auto loaded = load("filters", filtersPage, 300, 150);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    expectAreaNear(picture, 10, 10, 50, 50, rgb(0, 255, 255), 1, "invert: red becomes its opposite");
    expectAreaNear(picture, 70, 10, 110, 50, rgb(128, 128, 128), 2, "opacity(): half black over white");
    expectArea(picture, 130, 10, 170, 50, rgb(255, 221, 0), "drop-shadow: the box");
    expectAreaNear(picture, 170, 10, 190, 50, rgb(51, 51, 51), 2, "drop-shadow: the shadow right of the box");
    expectArea(picture, 195, 10, 220, 50, white, "drop-shadow: nothing right of the shadow");
    expectAreaNear(picture, 38, 98, 42, 102, rgb(0, 0, 0), 8, "blur: still black in the middle");
    expect(pixel(picture, 18, 100) != white, "blur: the box spreads past its edge");
    auto edge = pixel(picture, 20, 100);
    expect(edge[0] > 60 && edge[0] < 200, "blur: about half as dark at the edge, got " + describe(edge));
    expectArea(picture, 80, 80, 100, 120, white, "blur: nothing far from the box");
    expect(findAny(names, { "draw-filtered-image-buffer", "draw-image-buffer" }) >= 0, "a filtered box is drawn from a picture of it");
}

// An SVG filter paints for an element that has nothing of its own to show.
static const char* const filtersWithoutContentPage = R"HTML(<!DOCTYPE html>
<style>body { margin: 0; background: rgb(255, 255, 255) } svg { display: block }</style>
<svg width="200" height="100">
  <filter id="flood" filterUnits="userSpaceOnUse" x="0" y="0" width="40" height="40"><feFlood flood-color="rgb(0, 128, 0)"/></filter>
  <g transform="translate(10 10)"><rect width="60" height="60" fill="rgb(204, 0, 0)" visibility="hidden" filter="url(#flood)"/></g>
  <g transform="translate(110 10)"><foreignObject width="20" height="20" filter="url(#flood)"></foreignObject></g>
</svg>)HTML";

static void filtersWithoutContent()
{
    auto loaded = load("filters-without-content", filtersWithoutContentPage, 200, 100);
    auto picture = recordWindow(loaded);
    auto green = rgb(0, 128, 0);
    expectArea(picture, 10, 10, 50, 50, green, "a hidden rect: the flood");
    expectArea(picture, 50, 10, 110, 80, white, "a hidden rect: nothing outside the filter region, and not the rect");
    expectArea(picture, 110, 10, 150, 50, green, "a foreignObject without content: the flood, also outside of its box");
}

static const char* const backdropsPage = R"HTML(<!DOCTYPE html>
<style>
  body { margin: 0; background: rgb(0, 0, 204) }
  div { position: absolute }
  .glass { width: 40px; height: 40px }
  #inverted { left: 10px; top: 10px; backdrop-filter: invert(1) }
  /* The box's own background is painted over its backdrop. */
  #painted { left: 70px; top: 10px; backdrop-filter: invert(1); background: linear-gradient(rgb(0, 128, 0), rgb(0, 128, 0)) no-repeat 0 0 / 40px 20px }
  #round { left: 130px; top: 10px; border-radius: 20px; backdrop-filter: invert(1) }
  /* A blur takes nothing from outside the box: the red frame around it does not show. */
  #frame { left: 190px; top: 10px; width: 20px; height: 20px; border: 10px solid rgb(204, 0, 0) }
  #blurred { left: 200px; top: 20px; width: 20px; height: 20px; backdrop-filter: blur(4px) }
  /* Opacity on an ancestor gives it a picture of its own, and the backdrop in it is what that picture has: here, nothing. */
  #group { left: 10px; top: 70px; opacity: 0.5 }
  #group div { left: 0; top: 0; backdrop-filter: invert(1) }
  /* What is painted later is not in the backdrop. */
  #early { left: 70px; top: 70px; backdrop-filter: invert(1) }
  #late { left: 90px; top: 70px; background: rgb(0, 128, 0) }
</style>
<div class="glass" id="inverted"></div><div class="glass" id="painted"></div><div class="glass" id="round"></div>
<div id="frame"></div><div id="blurred"></div>
<div id="group"><div class="glass"></div></div>
<div class="glass" id="early"></div><div class="glass" id="late"></div>)HTML";

static void backdrops()
{
    auto loaded = load("backdrops", backdropsPage, 300, 130);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    auto blue = rgb(0, 0, 204);
    auto inverted = rgb(255, 255, 51);
    auto green = rgb(0, 128, 0);
    expectAreaNear(picture, 10, 10, 50, 50, inverted, 1, "invert: what is behind the box");
    expectArea(picture, 50, 10, 70, 50, blue, "invert: nothing right of the box");
    expectArea(picture, 70, 10, 110, 30, green, "the box's own background");
    expectAreaNear(picture, 70, 30, 110, 50, inverted, 1, "the backdrop where the box has no background");
    expectAreaNear(picture, 140, 20, 160, 40, inverted, 1, "rounded: the middle");
    expectArea(picture, 130, 10, 134, 14, blue, "rounded: the corner is not filtered");
    expectAreaNear(picture, 200, 20, 220, 40, blue, 1, "blur: the inside of the frame, without the frame's colour");
    expectArea(picture, 190, 10, 230, 20, rgb(204, 0, 0), "blur: the frame itself");
    expectArea(picture, 10, 70, 50, 110, blue, "in a group with opacity: nothing to filter");
    expectAreaNear(picture, 70, 70, 90, 110, inverted, 1, "early: the backdrop");
    expectArea(picture, 90, 70, 130, 110, green, "late: painted over it");
    auto capture = find(names, "capture-backdrop");
    expect(capture >= 0 && find(names, "draw-backdrop", capture) > capture, "a backdrop is captured and then drawn");
}

static const char* const outlinesPage = R"HTML(<!DOCTYPE html>
<style>
  body { margin: 0; background: rgb(255, 255, 255) }
  div { position: absolute; top: 20px; width: 40px; height: 40px; outline: 5px solid rgb(0, 128, 0) }
  #outside { left: 20px; outline-offset: 5px }
  #inside { left: 90px; outline-offset: -15px }
  /* An outline cannot be smaller than twice its width. */
  #smallest { left: 150px; outline-offset: -100px }
  svg { position: absolute; left: 200px; top: 10px }
</style>
<div id="outside"></div><div id="inside"></div><div id="smallest"></div>
<svg width="60" height="60"><g style="outline: 5px solid rgb(0, 0, 204)"><rect x="10" y="10" width="40" height="40" fill="rgb(255, 221, 0)"/></g></svg>)HTML";

static void outlines()
{
    auto loaded = load("outlines", outlinesPage, 280, 80);
    auto picture = recordWindow(loaded);
    auto green = rgb(0, 128, 0);
    expectArea(picture, 10, 10, 70, 15, green, "outside: the top");
    expectArea(picture, 15, 15, 65, 65, white, "outside: the gap and the box");
    expectArea(picture, 100, 30, 120, 35, green, "inside: the top");
    expectArea(picture, 100, 45, 120, 50, green, "inside: the bottom");
    expectArea(picture, 105, 35, 115, 45, white, "inside: the middle");
    expectArea(picture, 90, 20, 130, 30, white, "inside: nothing at the edge of the box");
    expectArea(picture, 165, 35, 175, 45, green, "smallest: a square of the outline alone");
    expectArea(picture, 150, 20, 190, 35, white, "smallest: nothing around it");
    expectArea(picture, 205, 15, 255, 20, rgb(0, 0, 204), "around a group in SVG");
    expectArea(picture, 210, 20, 250, 60, rgb(255, 221, 0), "the content of the group");
}

// A drawing whose edges all lie on whole pixels, so that every colour in it follows from its markup. The same markup is
// used twice: inside an HTML page, and as an SVG document of its own.
static const std::string svgDrawing = R"SVG(<svg id="drawing" xmlns="http://www.w3.org/2000/svg" width="300" height="100" viewBox="0 0 150 50">
  <style>@font-face { font-family: Ahem; src: url(Ahem.ttf) } text { font: 10px Ahem }</style>
  <defs>
    <clipPath id="left"><rect width="10" height="50"/></clipPath>
    <mask id="none"><rect width="10" height="50" fill="white"/></mask>
    <linearGradient id="steps"><stop offset="0.5" stop-color="rgb(0, 102, 0)"/><stop offset="0.5" stop-color="rgb(255, 221, 0)"/></linearGradient>
    <rect id="square" width="20" height="20"/>
  </defs>
  <rect id="shape" x="5" y="5" width="20" height="20" fill="rgb(204, 0, 0)"/>
  <path d="M30 5H50V25H30Z" fill="none" stroke="rgb(0, 0, 204)" stroke-width="2"/>
  <use href="#square" transform="translate(55 5)" fill="url(#steps)"/>
  <g transform="translate(80 5)" clip-path="url(#left)"><use href="#square" fill="rgb(0, 0, 0)"/></g>
  <g transform="translate(105 5)" mask="url(#none)"><use href="#square" fill="rgb(136, 0, 136)"/></g>
  <g opacity="0.5"><rect x="130" y="5" width="10" height="20"/><rect x="130" y="5" width="15" height="10"/></g>
  <text x="5" y="43" fill="rgb(0, 136, 136)">XX X</text>
</svg>)SVG";

// The colours of the drawing at two pixels to the user unit (300 x 100 for a view box of 150 x 50). `background` is
// what shows where it draws nothing.
static void expectSVGDrawing(const Picture& picture, Colour background, const std::string& where)
{
    auto area = [&](int left, int top, int right, int bottom, Colour colour, const char* what) {
        expectArea(picture, left, top, right, bottom, colour, (where + ": " + what).c_str());
    };
    area(0, 0, 300, 8, background, "nothing above the shapes");
    area(10, 10, 50, 50, rgb(204, 0, 0), "a rect");
    area(58, 8, 102, 12, rgb(0, 0, 204), "the stroke of a path, half outside it");
    area(62, 12, 98, 48, background, "the path has no fill");
    area(110, 10, 129, 50, rgb(0, 102, 0), "a used rect, first half of its gradient");
    area(131, 10, 150, 50, rgb(255, 221, 0), "a used rect, second half of its gradient");
    area(160, 10, 180, 50, rgb(0, 0, 0), "what the clip path keeps");
    area(180, 10, 200, 50, background, "what the clip path cuts");
    area(210, 10, 230, 50, rgb(136, 0, 136), "what the mask keeps");
    area(230, 10, 250, 50, background, "what the mask hides");
    expect(pixel(picture, 265, 15) == pixel(picture, 285, 15) && pixel(picture, 265, 15) == pixel(picture, 265, 45), where + ": a see-through group is one flat colour where its shapes overlap");
    // Ahem's letters are squares of the font size, 0.8 of it above the baseline: from y 35 to 45 in user units.
    area(10, 70, 50, 90, rgb(0, 136, 136), "two letters");
    area(50, 70, 70, 90, background, "a space");
    area(70, 70, 90, 90, rgb(0, 136, 136), "one letter");
}

static void svg()
{
    auto inlined = load("svg-inline", "<!DOCTYPE html><style>body { margin: 0; background: rgb(255, 255, 255) } svg { display: block }</style>" + svgDrawing, 300, 100);
    std::vector<std::string> names;
    auto picture = recordWindow(inlined, &names);
    expectSVGDrawing(picture, white, "an svg element in a page");
    expectAreaNear(picture, 260, 10, 280, 50, rgb(128, 128, 128), 2, "svg: a half see-through group");
    expect(find(names, "clip-path") >= 0, "svg: the clip path is a path, not a picture");
    expect(findAny(names, glyphItems) >= 0, "svg: the text is drawn as glyphs, not as a picture");
    // The mask is the one part that the list holds as pixels; everything else stays shapes and glyphs.
    expect(countOf(names, "clip-to-image-buffer") == 1 && findAny(names, { "draw-image-buffer", "draw-filtered-image-buffer", "draw-native-image" }) < 0, "svg: only the mask is a picture");
    // An svg element has a picture of its own, with nothing of the page behind it.
    expectSVGDrawing(recordElement(inlined, "drawing", 300, 100), nothing, "the picture of an svg element");

    currentPage = "svg-document";
    std::string url = "http://app.test/svg-document/drawing.svg";
    Loaded document;
    document.page = engine->createPage("paintcompose-svg-document", 300, 100);
    REQUIRE(document.page && document.page->loadHTML(svgDrawing, url, "image/svg+xml"));
    document.page->layout();
    document.document = documentForURL(url);
    REQUIRE(document.document);
    document.width = 300;
    document.height = 100;
    expectSVGDrawing(recordWindow(document), white, "an SVG document");

    // The drawing follows a change made through the DOM.
    REQUIRE(!document.element("shape")->setAttribute(AtomString("fill"_s), AtomString("rgb(0, 0, 0)"_s)).hasException());
    expectArea(recordWindow(document), 10, 10, 50, 50, rgb(0, 0, 0), "an SVG document: the rect has its new fill");
}

static const char* const decorationPage = R"HTML(<!DOCTYPE html>
<style>
  /* 20px letters in lines of 30px: each line's letters start 5px under its top, and the baseline is 16px lower. */
  body { margin: 10px; font: 20px/30px Ahem; color: rgb(51, 51, 51); background: rgb(255, 255, 255) }
  p { margin: 0; text-decoration-skip-ink: none }
  #under { text-decoration: underline rgb(204, 0, 0); text-decoration-thickness: 4px }
  #through { text-decoration: line-through rgb(0, 0, 204); text-decoration-thickness: 2px }
  #both { text-decoration: underline overline rgb(0, 102, 0); text-decoration-thickness: 2px }
  /* A shadow of the letters, three letters to the right, without blur. */
  #shadow { text-shadow: 60px 0 0 rgb(204, 0, 0) }
</style>
<p id="under">XX XX</p><p id="through">XX XX</p><p id="both">XX XX</p><p id="shadow">XX</p>)HTML";

static void textDecoration()
{
    auto loaded = load("decoration", decorationPage, 400, 150);
    std::vector<std::string> names;
    auto picture = recordWindow(loaded, &names);
    auto ink = rgb(51, 51, 51);

    // The lines show in the space between the two words (x 50..70), in their own colour and thickness.
    expectArea(picture, 10, 15, 50, 31, ink, "underlined: the first word, down to the baseline");
    expect(count(picture, 50, 10, 70, 40, rgb(204, 0, 0)) == 4 * 20, "underline: 4px thick in the space, got " + std::to_string(count(picture, 50, 10, 70, 40, rgb(204, 0, 0))) + " pixels");
    expect(count(picture, 50, 31, 70, 40, rgb(204, 0, 0)) == 4 * 20, "underline: all of it is below the baseline");
    expectArea(picture, 50, 15, 70, 31, white, "underline: the space above the baseline is clear");

    expect(count(picture, 50, 40, 70, 70, rgb(0, 0, 204)) == 2 * 20, "line-through: 2px thick in the space, got " + std::to_string(count(picture, 50, 40, 70, 70, rgb(0, 0, 204))) + " pixels");
    expect(count(picture, 50, 45, 70, 65, rgb(0, 0, 204)) == 2 * 20, "line-through: at the height of the letters");
    expect(count(picture, 10, 45, 50, 65, rgb(0, 0, 204)) == 2 * 40, "line-through: drawn over the letters");

    expect(count(picture, 50, 70, 70, 100, rgb(0, 102, 0)) == 2 * 2 * 20, "underline and overline: two lines of 2px in the space, got " + std::to_string(count(picture, 50, 70, 70, 100, rgb(0, 102, 0))) + " pixels");
    expect(count(picture, 50, 70, 70, 80, rgb(0, 102, 0)) == 2 * 20, "overline: at the top of the letters");

    expectArea(picture, 10, 105, 50, 125, ink, "shadowed: the letters");
    expectArea(picture, 70, 105, 110, 125, rgb(204, 0, 0), "shadowed: the shadow, three letters to the right");
    expectArea(picture, 50, 100, 70, 130, white, "shadowed: nothing between the letters and their shadow");

    expect(findAny(names, glyphItems) >= 0, "text is recorded as glyphs");
    expect(findAny(names, { "draw-lines-for-text", "draw-line", "stroke-path" }) >= 0, "decoration lines are recorded as lines");

    // A line of text as an element: the paragraph's box, 380 x 30.
    auto under = recordElement(loaded, "under", 380, 30);
    expectArea(under, 0, 5, 40, 21, ink, "the picture of #under: the first word");
    expect(count(under, 40, 0, 60, 30, rgb(204, 0, 0)) == 4 * 20, "the picture of #under: its underline");
}

// ---- One element -----------------------------------------------------------------------------------------------

static const char* const elementsPage = R"HTML(<!DOCTYPE html>
<style>
  html { background: rgb(238, 238, 255) }
  body { margin: 0; font: 10px/20px Ahem; color: rgb(0, 0, 0) }
  .box { position: absolute }
  #card { left: 40px; top: 30px; width: 100px; height: 60px; background: rgb(255, 255, 255); border: 5px solid rgb(0, 0, 204) }
  #dot { left: 10px; top: 10px; width: 20px; height: 20px; background: rgb(204, 0, 0) }
  /* A child that is placed outside its parent: the parent's picture reaches as far as the child. */
  #parent { left: 200px; top: 30px; width: 20px; height: 20px; background: rgb(0, 102, 0) }
  #out { left: 50px; top: 0; width: 20px; height: 20px; background: rgb(255, 136, 0) }
  #hidden { display: none }
  /* A block in the flow. */
  #plain { margin: 120px 0 0 10px; width: 50px; height: 20px; background: rgb(0, 136, 136) }
  p { margin: 0 0 0 10px }
  #word { background: rgb(255, 221, 0) }
</style>
<div class="box" id="card"><div class="box" id="dot"></div></div>
<div class="box" id="parent"><div class="box" id="out"></div></div>
<div id="hidden">hidden</div>
<div id="plain"></div>
<p id="line">ab <span id="word">c d</span></p>)HTML";

static void oneElement()
{
    auto loaded = load("elements", elementsPage, 300, 200);
    auto behaviorBefore = renderViewOf(*loaded.document)->frameView().paintBehavior();
    auto picture = recordWindow(loaded);
    expectArea(picture, 45, 35, 145, 45, white, "the card on the page");
    expectArea(picture, 10, 120, 60, 140, rgb(0, 136, 136), "the block in the flow");

    auto blue = rgb(0, 0, 204);
    std::vector<std::string> names;
    auto card = recordElement(loaded, "card", 110, 70, &names);
    expectArea(card, 0, 0, 110, 5, blue, "card: top border, from the picture's first row");
    expectArea(card, 0, 65, 110, 70, blue, "card: bottom border");
    expectArea(card, 0, 5, 5, 65, blue, "card: left border");
    expectArea(card, 105, 5, 110, 65, blue, "card: right border");
    expectArea(card, 15, 15, 35, 35, rgb(204, 0, 0), "card: its child");
    expectArea(card, 35, 5, 105, 65, white, "card: its background");
    expectArea(card, 5, 35, 105, 65, white, "card: its background, below the child");

    auto parent = recordElement(loaded, "parent", 70, 20);
    expectArea(parent, 0, 0, 20, 20, rgb(0, 102, 0), "parent: its own box");
    expectArea(parent, 20, 0, 50, 20, nothing, "parent: between it and its child, neither the page nor anything else");
    expectArea(parent, 50, 0, 70, 20, rgb(255, 136, 0), "parent: the child outside it");

    auto plain = recordElement(loaded, "plain", 50, 20);
    expectArea(plain, 0, 0, 50, 20, rgb(0, 136, 136), "a block in the flow");

    // An inline box: three letters wide and as tall as the letters; the space shows its background. The picture
    // of an inline box is the whole pixels its line boxes touch, which WebKit measures in fractions of a pixel: it
    // may be one pixel wider than the letters, and that column, before the first letter, is clear.
    auto wordRecording = record(loaded.element("word").get());
    printItems("word", itemNames(wordRecording.list.get()));
    int lead = static_cast<int>(wordRecording.size.width()) - 30;
    expect(wordRecording.size.height() == 10 && (!lead || lead == 1), "the picture of #word is three letters wide and one high, got " + std::to_string(wordRecording.size.width()) + " x " + std::to_string(wordRecording.size.height()));
    if (wordRecording.size.height() == 10 && (!lead || lead == 1)) {
        auto word = rasterize(wordRecording.list.get(), wordRecording.size);
        expectArea(word, 0, 0, lead, 10, nothing, "word: before the first letter");
        expectArea(word, lead, 0, lead + 10, 10, rgb(0, 0, 0), "word: c");
        expectArea(word, lead + 10, 0, lead + 20, 10, rgb(255, 221, 0), "word: the space");
        expectArea(word, lead + 20, 0, lead + 30, 10, rgb(0, 0, 0), "word: d");
    }

    // What has no box has no picture, and only a window or an element is a target.
    expectNotPaintable(loaded.element("hidden").get(), "an element with display: none");
    REQUIRE(loaded.element("line")->firstChild());
    expectNotPaintable(*loaded.element("line")->firstChild(), "a text node");
    expectNotPaintable(*loaded.document, "a document");
    auto created = loaded.document->createElementForBindings(AtomString("div"_s));
    REQUIRE(!created.hasException());
    Ref detached = created.releaseReturnValue();
    expectNotPaintable(detached.get(), "an element that is not in the document");

    // The page stays live: a change made through the DOM is in the next recording, with no call in between.
    Ref cardElement = loaded.element("card");
    REQUIRE(!cardElement->setAttribute(AtomString("style"_s), AtomString("background: rgb(0, 0, 0); width: 50px"_s)).hasException());
    auto changed = recordElement(loaded, "card", 60, 70);
    expectArea(changed, 35, 5, 55, 65, rgb(0, 0, 0), "card: the new background");
    expectArea(changed, 15, 15, 35, 35, rgb(204, 0, 0), "card: its child is still there");
    REQUIRE(!loaded.element("hidden")->setAttribute(AtomString("style"_s), AtomString("display: block; width: 30px; height: 20px; background: rgb(136, 0, 136)"_s)).hasException());
    auto shown = recordElement(loaded, "hidden", 30, 20);
    expectArea(shown, 0, 0, 30, 5, rgb(136, 0, 136), "an element that got a box has a picture");
    expectArea(shown, 0, 5, 30, 15, rgb(0, 0, 0), "and its text: the first three letters of its word");
    auto after = recordWindow(loaded);
    expectArea(after, 45, 35, 95, 45, rgb(0, 0, 0), "the changed card on the page");
    expectArea(after, 100, 30, 150, 100, paper, "where the card was wider");

    // Recording an element leaves the view as it was.
    expect(renderViewOf(*loaded.document)->frameView().paintBehavior() == behaviorBefore, "the view's paint behaviour is as before");
}

static const char* const scrolledPage = R"HTML(<!DOCTYPE html>
<style>
  html { background: rgb(255, 255, 255) }
  body { margin: 0; height: 1000px }
  #marker { position: absolute; left: 20px; top: 300px; width: 100px; height: 40px; background: rgb(204, 0, 0) }
</style>
<div id="marker"></div>)HTML";

static void aScrolledWindow()
{
    auto loaded = load("scrolled", scrolledPage, 200, 100);
    auto top = recordWindow(loaded);
    expectArea(top, 0, 0, 180, 100, white, "at the top, the marker is below the viewport");

    // The picture of a window is what the window shows.
    loaded.page->scrollTo(0, 250);
    auto scrolled = recordWindow(loaded);
    expectArea(scrolled, 20, 50, 120, 90, rgb(204, 0, 0), "scrolled by 250px, the marker is 50px from the top");
    expectArea(scrolled, 0, 0, 180, 50, white, "above the marker");

    // The picture of an element does not depend on where the window is scrolled to.
    auto marker = recordElement(loaded, "marker", 100, 40);
    expectArea(marker, 0, 0, 100, 40, rgb(204, 0, 0), "the picture of #marker");
}

int main()
{
    auto created = Margen::Engine::create();
    REQUIRE(created);
    engine = created.get();

    const char* fontPath = std::getenv("MARGEN_AHEM");
    std::ifstream font(fontPath ? fontPath : "tests/samples/resources/Ahem.ttf", std::ios::binary);
    std::ostringstream fontBytes;
    fontBytes << font.rdbuf();
    ahemFont = fontBytes.str();
    if (ahemFont.empty()) {
        std::fprintf(stderr, "FAIL: cannot read the test font tests/samples/resources/Ahem.ttf: run from the repository root, or set MARGEN_AHEM\n");
        return 1;
    }
    Margen::ResourceProvider provider;
    provider.resolve = resolve;
    engine->setResourceProvider(provider);

    // The painters become the page painter of the drawing layer. Installing them again changes nothing.
    installPageRecorder();
    installPageRecorder();
    REQUIRE(hasPagePainter());

    theListIsInPaintingOrder();

    headingsAndParagraphs();
    coloursBordersMarginsAndPadding();
    floats();
    stackingOrder();
    inlineBoxesAndTextDecoration();
    overflowClipping();

    backgrounds();
    borders();
    shadows();
    gradients();
    images();
    borderImageOrientation();
    transforms();
    layersInSpace();
    clipping();
    opacityAndBlending();
    masks();
    filters();
    filtersWithoutContent();
    backdrops();
    svg();
    textDecoration();
    outlines();

    oneElement();
    aScrolledWindow();

    if (failures) {
        std::fprintf(stderr, "%d checks failed\n", failures);
        return 1;
    }
    std::printf("PASS: the display list of a window is the engine's picture; boxpaint's reference pages, the painting families and single elements are painted as their CSS says\n");
    return 0;
}
