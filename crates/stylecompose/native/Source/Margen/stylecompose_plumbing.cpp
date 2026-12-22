// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
// The style composer's own check on the whole engine: a page stays live. Every step changes the document the way a
// program does through the web's API (classList, setAttribute, textContent, appendChild, remove, insertRule) and then
// reads geometry with getBoundingClientRect(), which is all it takes: the read brings style, the render tree and
// layout up to date. The second half counts the work: a change restyles the elements it can affect and no others, and
// renderers the change does not touch stay the same objects.
//
// The composer's parts are checked one by one in g4_p3_plumbing.cpp (invalidation), g4_p5_plumbing.cpp (used values)
// and g4_p11_plumbing.cpp (the pipeline). This program checks what a user of a Window sees.
// Build and run margen_stylecompose_plumbing.
#include "config.h"
#include "margen/margen.h"
#include "CSSStyleSheet.h"
#include "ContainerNodeInlines.h"
#include "DOMRect.h"
#include "DOMTokenList.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "ElementInlines.h"
#include "ExceptionOr.h"
#include "HTMLNames.h"
#include "HTMLStyleElement.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "Page.h"
#include "RenderElement.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <wtf/Vector.h>
#include <wtf/text/MakeString.h>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); std::exit(1); } } while (false)
#define CHECK_EQ(actual, expected) do { auto a_ = (actual); auto e_ = (expected); if (a_ != e_) { std::fprintf(stderr, "FAIL line %d: %s == %s (%lld vs %lld)\n", __LINE__, #actual, #expected, static_cast<long long>(a_), static_cast<long long>(e_)); std::exit(1); } } while (false)
using namespace WebCore;

static Document* documentForURL(const char* url)
{
    Document* result = nullptr;
    Page::forEachPage([&](Page& page) {
        auto* frame = page.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8(url))
            result = frame->document();
    });
    return result;
}

static Ref<Element> element(Document& document, const char* id)
{
    RefPtr found = document.getElementById(AtomString(WTF::String::fromUTF8(id)));
    CHECK(found);
    return found.releaseNonNull();
}

static AtomString atom(const char* text)
{
    return AtomString(WTF::String::fromUTF8(text));
}

// The four numbers a program reads from getBoundingClientRect(), rounded: every length in these pages is a whole pixel.
struct Box {
    int x;
    int y;
    int width;
    int height;
};

static Box box(Element& element)
{
    Ref rect = element.getBoundingClientRect();
    return { static_cast<int>(rect->x()), static_cast<int>(rect->y()), static_cast<int>(rect->width()), static_cast<int>(rect->height()) };
}

// A change is only recorded when it is made; the next read of geometry does the work.
static void checkLiveGeometry(Document& document)
{
    Ref target = element(document, "box");
    Ref below = element(document, "below");
    CHECK_EQ(box(target).width, 100);
    CHECK_EQ(box(target).height, 20);
    CHECK_EQ(box(below).y, 20);

    // A class, through classList.
    CHECK(!target->classList().add(atom("wide")).hasException());
    CHECK(document.needsStyleRecalc());
    CHECK_EQ(box(target).width, 250);
    CHECK(!document.needsStyleRecalc());
    CHECK(!target->classList().remove(atom("wide")).hasException());
    CHECK_EQ(box(target).width, 100);

    // An attribute that a selector reads: the box grows and the box after it moves down.
    CHECK(!target->setAttribute(atom("data-state"), atom("open")).hasException());
    CHECK_EQ(box(target).height, 60);
    CHECK_EQ(box(below).y, 60);
    target->removeAttribute(atom("data-state"));
    CHECK_EQ(box(below).y, 20);

    // The style attribute.
    CHECK(!target->setAttribute(atom("style"), atom("margin-left: 30px")).hasException());
    CHECK_EQ(box(target).x, 30);
    target->removeAttribute(atom("style"));
    CHECK_EQ(box(target).x, 0);

    // Generated content arrives and leaves with a class.
    Ref generated = element(document, "generated");
    CHECK_EQ(box(generated).height, 0);
    CHECK(!generated->classList().add(atom("on")).hasException());
    CHECK_EQ(box(generated).height, 15);
    CHECK(!generated->classList().remove(atom("on")).hasException());
    CHECK_EQ(box(generated).height, 0);

    // Text: a shrink-to-fit box follows its text.
    Ref label = element(document, "label");
    int shortWidth = box(label).width;
    CHECK(shortWidth > 0);
    CHECK(!label->setTextContent("a much longer label than before"_s).hasException());
    CHECK(box(label).width > shortWidth);
    CHECK(!label->setTextContent("ab"_s).hasException());
    CHECK_EQ(box(label).width, shortWidth);

    // The tree: a new element gets a box where the style sheet puts it, and takes it along when it leaves.
    Ref list = element(document, "list");
    int belowBefore = box(below).y;
    auto created = document.createElementForBindings(atom("div"));
    CHECK(!created.hasException());
    Ref added = created.releaseReturnValue();
    CHECK(!added->setAttribute(atom("class"), atom("row")).hasException());
    CHECK(!added->renderer());
    CHECK(!list->appendChild(added).hasException());
    CHECK_EQ(box(added).height, 12);
    CHECK(added->renderer());
    CHECK_EQ(box(below).y, belowBefore);
    CHECK_EQ(box(list).height, 12);
    CHECK(!added->remove().hasException());
    CHECK_EQ(box(list).height, 0);
    CHECK(!added->renderer());

    // A style sheet edited through the CSSOM.
    Ref styleElement = downcast<HTMLStyleElement>(element(document, "sheet"));
    RefPtr sheet = styleElement->sheet();
    CHECK(sheet);
    auto inserted = sheet->insertRule("#box { width: 300px !important }"_s, 0);
    CHECK(!inserted.hasException());
    CHECK_EQ(box(target).width, 300);
    CHECK(!sheet->deleteRule(0).hasException());
    CHECK_EQ(box(target).width, 100);

    // The text of a <style> element.
    Ref extra = element(document, "extra");
    CHECK(!extra->setTextContent("#below { height: 44px }"_s).hasException());
    CHECK_EQ(box(below).height, 44);
    CHECK(!extra->setTextContent(String()).hasException());
    CHECK_EQ(box(below).height, 5);
    std::puts("stylecompose live geometry: GREEN (class, attribute, style attribute, generated content, text, tree, CSSOM, <style> text)");
}

// A change restyles what it can affect, and the renderers of everything else are left alone.
static void checkOnlyWhatChanged(Document& document)
{
    constexpr unsigned itemCount = 200;
    Ref items = element(document, "items");
    Vector<Ref<Element>> item;
    Vector<RenderObject*> renderer;
    for (unsigned i = 0; i < itemCount; ++i) {
        item.append(element(document, makeString("item"_s, i).utf8().data()));
        CHECK_EQ(box(item[i]).height, 2);
        renderer.append(item[i]->renderer());
        CHECK(renderer[i]);
    }
    auto sameRenderersExcept = [&](unsigned changed) {
        for (unsigned i = 0; i < itemCount; ++i) {
            if (i != changed)
                CHECK(item[i]->renderer() == renderer[i]);
        }
    };

    // One element of 200 changes: the style update holds that element alone, and it keeps its renderer, which is
    // restyled in place.
    auto recalcs = document.styleRecalcCount();
    CHECK(!item[70]->classList().add(atom("tall")).hasException());
    CHECK_EQ(box(item[70]).height, 9);
    CHECK_EQ(document.styleRecalcCount(), recalcs + 1);
    CHECK_EQ(document.lastStyleUpdateSizeForTesting(), 1u);
    CHECK(item[70]->renderer() == renderer[70]);
    sameRenderersExcept(70);
    // The boxes after it moved by layout alone: they were not restyled.
    CHECK_EQ(box(item[71]).y, box(item[70]).y + 9);

    // A class that no selector mentions changes nothing: no style pass runs at all.
    recalcs = document.styleRecalcCount();
    CHECK(!item[10]->classList().add(atom("unused-by-any-rule")).hasException());
    CHECK(!document.needsStyleRecalc());
    CHECK_EQ(box(item[10]).height, 2);
    CHECK_EQ(document.styleRecalcCount(), recalcs);

    // display: none removes one renderer; the others stay. Showing the element again builds a new one.
    CHECK(!item[20]->classList().add(atom("gone")).hasException());
    CHECK_EQ(box(item[20]).height, 0);
    CHECK(!item[20]->renderer());
    CHECK_EQ(document.lastStyleUpdateSizeForTesting(), 1u);
    sameRenderersExcept(20);
    CHECK(!item[20]->classList().remove(atom("gone")).hasException());
    CHECK_EQ(box(item[20]).height, 2);
    CHECK(item[20]->renderer());
    renderer[20] = item[20]->renderer();

    // A class on the container that a descendant selector reads: the container and the three marked descendants are
    // candidates, the 197 others are not.
    CHECK(!items->classList().add(atom("highlight")).hasException());
    CHECK_EQ(box(item[5]).height, 6);
    CHECK_EQ(box(item[105]).height, 6);
    CHECK_EQ(box(item[195]).height, 6);
    CHECK_EQ(box(item[6]).height, 2);
    CHECK(document.lastStyleUpdateSizeForTesting() >= 3u);
    CHECK(document.lastStyleUpdateSizeForTesting() <= 4u);
    sameRenderersExcept(itemCount);

    // An inherited property on the container reaches every descendant: this change does touch them all, and they
    // are restyled in place.
    CHECK(!items->setAttribute(atom("style"), atom("color: green")).hasException());
    CHECK_EQ(box(item[0]).height, 2);
    CHECK(document.lastStyleUpdateSizeForTesting() >= itemCount + 1);
    sameRenderersExcept(itemCount);
    std::puts("stylecompose only what changed: GREEN (one of 200, a class no rule reads, display none, descendant selector, inherited property)");
}

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);

    auto livePage = engine->createPage("stylecompose-live", 400, 300);
    CHECK(livePage);
    CHECK(livePage->loadHTML(R"HTML(<!doctype html><style id="sheet">
      body { margin: 0 }
      #box { width: 100px; height: 20px }
      #box.wide { width: 250px }
      #box[data-state=open] { height: 60px }
      #below { width: 10px; height: 5px }
      #generated.on::before { content: ''; display: block; height: 15px }
      #label { float: left; clear: both }
      .row { height: 12px }
    </style><style id="extra"></style>
    <div id="box"></div><div id="below"></div>
    <div id="generated"></div>
    <div id="label">ab</div>
    <div id="list" style="clear: both"></div>)HTML", "http://app.test/stylecompose-live"));
    livePage->layout();
    RefPtr liveDocument = documentForURL("http://app.test/stylecompose-live");
    CHECK(liveDocument);

    std::string items = R"HTML(<!doctype html><style>
      body { margin: 0 }
      .item { height: 2px }
      .item.tall { height: 9px }
      .item.gone { display: none }
      .highlight .marked { height: 6px }
    </style><div id="items">)HTML";
    for (unsigned i = 0; i < 200; ++i) {
        bool marked = i == 5 || i == 105 || i == 195;
        items += "<div class=\"item" + std::string(marked ? " marked" : "") + "\" id=\"item" + std::to_string(i) + "\"></div>";
    }
    items += "</div>";
    auto countingPage = engine->createPage("stylecompose-counting", 400, 300);
    CHECK(countingPage);
    CHECK(countingPage->loadHTML(items, "http://app.test/stylecompose-counting"));
    countingPage->layout();
    RefPtr countingDocument = documentForURL("http://app.test/stylecompose-counting");
    CHECK(countingDocument);

    checkLiveGeometry(*liveDocument);
    checkOnlyWhatChanged(*countingDocument);
    std::puts("stylecompose plumbing: GREEN");
    return 0;
}
