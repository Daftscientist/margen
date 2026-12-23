// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// The accessibility tree's own check on the whole engine: the tree of a document that no page and no frame shows, with
// WebKit's real style, render tree and layout below it. It checks what assistive technology is told (roles, names,
// descriptions, values, states, bounds, order) and that the tree follows the document when that changes.
//
// The document gets what a program without a page gives it: a viewport (StyleStandaloneViewport.h), a frame view of its own
// (StandaloneFrameView.h) and a render tree made by the style composer. Trees of documents in pages are compared, page by
// page, through margen_drive's `ax` command.
// Build and run margen_axtree_plumbing.
#include "config.h"
#include "margen/margen.h"
#include "AXDocumentTree.h"
#include "AXObjectProperties.h"
#include "AXTreeDump.h"
#include "AXUtilities.h"
#include "AccessibilityObject.h"
#include "ContainerNodeInlines.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "DocumentPage.h"
#include "DocumentUpdateDriver.h"
#include "ElementInlines.h"
#include "ExceptionOr.h"
#include "HTMLDocument.h"
#include "HTMLInputElement.h"
#include "HTMLNames.h"
#include "ParserContentPolicy.h"
#include "RenderView.h"
#include "RenderViewOf.h"
#include "Settings.h"
#include "StandaloneFrameView.h"
#include "StyleStandaloneViewport.h"
#include "Text.h"
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <wtf/text/MakeString.h>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); std::exit(1); } } while (false)
// Compares text and goes on after a difference, so that one run shows them all; main() fails at the end.
#define CHECK_TEXT(actual, expected) checkText(__LINE__, #actual, actual, expected)
using namespace WebCore;

namespace {

unsigned differences;

void checkText(int line, const char* what, const String& actual, const char* expectedText)
{
    auto expected = String::fromUTF8(expectedText);
    if (actual == expected)
        return;
    std::fprintf(stderr, "FAIL line %d: %s\n--- expected\n%s\n--- actual\n%s\n", line, what, expectedText, actual.utf8().data());
    ++differences;
}

AtomString atom(const char* text)
{
    return AtomString(String::fromUTF8(text));
}

// A document of 800 by 600 pixels without a page or a frame, laid out by the engine.
class DetachedPage {
public:
    explicit DetachedPage(const char* html)
        : m_document(HTMLDocument::create(HTMLDocument::HostConstruction { }, nullptr, Settings::create(), URL { "http://app.test/axtree"_s }))
    {
        CHECK(Style::setStandaloneViewport(m_document, { .size = { 800, 600 } }));
        m_document->setMarkupUnsafe(String::fromUTF8(html), { });
        m_frameView = StandaloneFrameView::create(m_document);
        m_document->setHostlessFrameView(m_frameView.get());
        updateDriver().createRenderTree();
        layOut();
        CHECK(!m_document->hasFrame() && !m_document->page());
        CHECK(renderViewOf(m_document) && !renderViewOf(m_document)->needsLayout());
    }

    ~DetachedPage()
    {
        updateDriver().destroyRenderTree();
        m_document->setHostlessFrameView(nullptr);
    }

    Document& document() const { return m_document; }
    void layOut() { m_document->updateLayoutIgnorePendingStylesheets(); }

    Ref<Element> element(const char* id) const
    {
        RefPtr found = m_document->getElementById(atom(id));
        CHECK(found);
        return found.releaseNonNull();
    }

private:
    DocumentUpdateDriver& updateDriver() const { return DOMLayerRegistry::style().updateDriver(m_document); }

    const Ref<Document> m_document;
    RefPtr<StandaloneFrameView> m_frameView;
};

std::unique_ptr<AXDocumentTree> buildTree(DetachedPage& page)
{
    auto status = AXDocumentTree::Status::NoRenderTree;
    auto tree = AXDocumentTree::build(page.document(), status);
    CHECK(status == AXDocumentTree::Status::Ok);
    CHECK(tree);
    return tree;
}

Ref<AccessibilityObject> object(const AXDocumentTree& tree, Element& element)
{
    RefPtr found = tree.objectForNode(element);
    CHECK(found);
    return found.releaseNonNull();
}

String dump(const AXDocumentTree& tree)
{
    RefPtr root = tree.root();
    CHECK(root);
    return accessibilityTreeDump(*root);
}

String states(AccessibilityObject& object)
{
    // The states every object of a visible, enabled element has are left out.
    auto all = accessibleStates(object);
    StringBuilder out;
    auto add = [&](AXState state, ASCIILiteral name) {
        if (all.contains(state))
            out.append(out.isEmpty() ? ""_s : " "_s, name);
    };
    if (!all.contains(AXState::Enabled))
        out.append("disabled"_s);
    add(AXState::Focusable, "focusable"_s);
    add(AXState::Checkable, "checkable"_s);
    add(AXState::Checked, "checked"_s);
    add(AXState::Indeterminate, "indeterminate"_s);
    add(AXState::Pressed, "pressed"_s);
    add(AXState::Required, "required"_s);
    add(AXState::ReadOnly, "readonly"_s);
    add(AXState::Editable, "editable"_s);
    add(AXState::MultiLine, "multiline"_s);
    add(AXState::SingleLine, "singleline"_s);
    add(AXState::Selected, "selected"_s);
    add(AXState::Expandable, "expandable"_s);
    add(AXState::Expanded, "expanded"_s);
    add(AXState::HasPopup, "popup"_s);
    add(AXState::Busy, "busy"_s);
    add(AXState::InvalidEntry, "invalid"_s);
    return out.toString();
}

// Every object that the tree lists is in the tree.
void checkListedObjects(AccessibilityObject& parent)
{
    for (auto& child : AXDocumentTree::children(parent)) {
        CHECK(AXDocumentTree::contains(child));
        checkListedObjects(child);
    }
}

void checkRefusals()
{
    Ref bare = HTMLDocument::create(HTMLDocument::HostConstruction { }, nullptr, Settings::create(), URL { "http://app.test/bare"_s });
    auto status = AXDocumentTree::Status::Ok;
    CHECK(!AXDocumentTree::build(bare, status));
    CHECK(status == AXDocumentTree::Status::NoRenderTree);

    DetachedPage page("<p>One</p>");
    {
        auto tree = buildTree(page);
        CHECK(!AXDocumentTree::build(page.document(), status));
        CHECK(status == AXDocumentTree::Status::HasTree);
    }
    // The first tree is gone, so the document can have another.
    CHECK(buildTree(page));
    std::puts("axtree refusals: GREEN (no render tree, a second tree)");
}

void checkRolesAndNames()
{
    DetachedPage page(R"HTML(<!doctype html><title>Shop</title>
      <nav aria-label="Main"><a id="home" href="/">Home</a></nav>
      <main><h1 id="title">Fruit</h1><p id="text">Fresh <b>today</b></p>
      <ul id="list"><li>Apple</li><li>Pear</li></ul>
      <img id="picture" alt="A pear" width="10" height="10"><img alt="" width="10" height="10">
      <button id="buy" title="Puts it in the basket">Buy</button>
      <label for="count">Count</label><input id="count" type="number" value="3">
      <div id="hidden" hidden>Not shown</div><div id="silent" aria-hidden="true">Not said</div>
      <table id="table"><tr><th>Kind</th></tr><tr><td>Conference</td></tr></table></main>)HTML");
    auto tree = buildTree(page);

    auto role = [&](const char* id) { return object(*tree, page.element(id))->computedRoleString(); };
    CHECK_TEXT(role("home"), "link");
    CHECK_TEXT(role("title"), "heading");
    CHECK_TEXT(role("list"), "list");
    CHECK_TEXT(role("picture"), "image");
    CHECK_TEXT(role("buy"), "button");
    CHECK_TEXT(role("count"), "textbox"); // WebKit has no role of its own for a number field.
    CHECK_TEXT(role("table"), "table");
    CHECK(object(*tree, page.element("title"))->headingLevel() == 1);

    auto name = [&](const char* id) { return accessibleName(object(*tree, page.element(id))); };
    CHECK_TEXT(name("home"), "Home");
    CHECK_TEXT(name("title"), "Fruit");
    CHECK_TEXT(name("picture"), "A pear");
    CHECK_TEXT(name("buy"), "Buy");
    CHECK_TEXT(name("count"), "Count");
    CHECK_TEXT(accessibleDescription(object(*tree, page.element("buy"))), "Puts it in the basket");
    CHECK_TEXT(accessibleText(object(*tree, page.element("text"))), "Fresh today");
    CHECK_TEXT(accessibleText(object(*tree, page.element("count"))), "3");
    CHECK_TEXT(object(*tree, page.element("count"))->stringValue(), "3");

    // What is not displayed or is hidden from assistive technology has no object.
    CHECK(!tree->objectForNode(page.element("hidden")));
    CHECK(!tree->objectForNode(page.element("silent")));

    // The crate's own test (tests/tree.rs, the_tree_a_layout_gives) expects this tree of this page without a layout.
    CHECK_TEXT(dump(*tree), R"TREE(WebArea
  LandmarkNavigation "Main"
    Link "Home"
  LandmarkMain
    Heading "Fruit"
    Paragraph
    List
      ListItem "Apple"
        ListMarker "• "
      ListItem "Pear"
        ListMarker "• "
    TextGroup
      Image "A pear"
      Button "Buy"
      Label
      TextField "Count"
        SpinButtonPart
        SpinButtonPart
    Table
      Row
        Cell
      Row
        Cell
)TREE");
    checkListedObjects(*tree->root());
    std::puts("axtree roles and names: GREEN");
}

void checkStates()
{
    DetachedPage page(R"HTML(<!doctype html>
      <input id="on" type="checkbox" checked><input id="off" type="checkbox">
      <input id="fixed" readonly><input id="needed" required><input id="dead" disabled>
      <textarea id="area"></textarea>
      <div id="mixed" role="checkbox" aria-checked="mixed">m</div>
      <button id="toggle" aria-pressed="true">t</button>
      <button id="closed" aria-expanded="false">c</button><button id="open" aria-expanded="true">o</button>
      <button id="menu" aria-haspopup="menu">m</button>
      <div id="busy" role="region" aria-label="r" aria-busy="true">b</div>
      <input id="range" type="range" min="1" max="5" value="2">)HTML");
    auto tree = buildTree(page);
    auto of = [&](const char* id) { return states(object(*tree, page.element(id))); };
    CHECK_TEXT(of("on"), "focusable checkable checked");
    CHECK_TEXT(of("off"), "focusable checkable");
    CHECK_TEXT(of("fixed"), "focusable readonly singleline");
    CHECK_TEXT(of("needed"), "focusable required editable singleline invalid");
    CHECK_TEXT(of("dead"), "disabled editable singleline");
    CHECK_TEXT(of("area"), "focusable editable multiline");
    CHECK_TEXT(of("mixed"), "checkable indeterminate");
    CHECK_TEXT(of("toggle"), "focusable pressed");
    CHECK_TEXT(of("closed"), "focusable expandable");
    CHECK_TEXT(of("open"), "focusable expandable expanded");
    CHECK_TEXT(of("menu"), "focusable popup");
    CHECK_TEXT(of("busy"), "busy");

    Ref range = object(*tree, page.element("range"));
    CHECK(range->valueForRange() == 2 && range->minValueForRange() == 1 && range->maxValueForRange() == 5);
    std::puts("axtree states: GREEN");
}

// As "x y width height", or "none".
String text(std::optional<FloatRect> rect)
{
    return rect ? makeString(rect->x(), ' ', rect->y(), ' ', rect->width(), ' ', rect->height()) : "none"_str;
}

void checkBounds()
{
    // The font size is set, so that the text fits in its box whatever the system font is: bounds cover text that sticks out.
    DetachedPage page(R"HTML(<!doctype html><style>body { margin: 0 } #box { position: absolute; box-sizing: border-box; padding: 0; border: 0; font-size: 8px }</style>
      <button id="box" style="left: 30px; top: 40px; width: 120px; height: 50px">b</button>
      <p id="text" style="margin: 0">Some text</p>)HTML");
    auto tree = buildTree(page);
    Ref box = object(*tree, page.element("box"));
    CHECK_TEXT(text(AXDocumentTree::bounds(box)), "30 40 120 50");

    // The text of the paragraph has a place on its line.
    auto textBounds = AXDocumentTree::bounds(object(*tree, page.element("text")));
    CHECK(textBounds && textBounds->width() > 0 && textBounds->height() > 0);

    auto restyle = [&](const char* style) {
        CHECK(!page.element("box")->setAttribute(atom("style"), atom(style)).hasException());
        tree->update();
        return AXDocumentTree::bounds(box);
    };
    CHECK_TEXT(text(restyle("left: 0; top: 0; width: 10px; height: 20px")), "0 0 10 20");

    // Text that is larger than its box counts, as it does for the focus ring.
    auto overflowing = restyle("left: 100px; top: 100px; width: 10px; height: 20px; font-size: 40px");
    CHECK(overflowing && overflowing->contains(FloatRect(100, 100, 10, 20)) && overflowing->width() > 10 && overflowing->height() > 20);
    std::puts("axtree bounds: GREEN");
}

void checkChanges()
{
    DetachedPage page(R"HTML(<!doctype html><style>input, a { display: block }</style><main id="main"><h1 id="title">One</h1><p id="gone">Gone</p>
      <input id="box" type="checkbox"><div id="later" hidden role="note" aria-label="Later">x</div></main>)HTML");
    auto tree = buildTree(page);
    auto childRoles = [&] {
        StringBuilder out;
        for (auto& child : AXDocumentTree::children(object(*tree, page.element("main"))))
            out.append(out.isEmpty() ? ""_s : " "_s, roleToString(child->role()));
        return out.toString();
    };
    CHECK_TEXT(childRoles(), "Heading Paragraph Checkbox");
    Ref title = object(*tree, page.element("title"));
    Ref gone = object(*tree, page.element("gone"));
    CHECK_TEXT(accessibleName(title), "One");

    // Text, an attribute, a removed element, one that appears and a new one.
    page.element("title")->setTextContent("Two"_s);
    downcast<HTMLInputElement>(page.element("box"))->setChecked(true);
    CHECK(!page.element("gone")->remove().hasException());
    page.element("later")->removeAttribute(HTMLNames::hiddenAttr);
    Ref link = page.document().createElement(HTMLNames::aTag, false);
    link->setAttributeWithoutSynchronization(HTMLNames::hrefAttr, atom("/more"));
    link->setTextContent("More"_s);
    CHECK(!page.element("main")->appendChild(link).hasException());
    tree->update();

    CHECK_TEXT(childRoles(), "Heading Checkbox DocumentNote Link");
    CHECK(object(*tree, page.element("title")).ptr() == title.ptr());
    CHECK_TEXT(accessibleName(title), "Two");
    CHECK(gone->isDetached());
    CHECK(accessibleStates(object(*tree, page.element("box"))).contains(AXState::Checked));
    CHECK_TEXT(accessibleName(object(*tree, link)), "More");
    CHECK(AXDocumentTree::parent(object(*tree, link)).get() == object(*tree, page.element("main")).ptr());

    // Hidden from assistive technology: out of the tree, and back. The new text makes the layout out of date, so the
    // attribute's change is handled later than others, and one update must still bring both.
    link->setTextContent("Much more"_s);
    CHECK(!link->setAttribute(atom("aria-hidden"), atom("true")).hasException());
    tree->update();
    CHECK_TEXT(childRoles(), "Heading Checkbox DocumentNote");
    link->removeAttribute(HTMLNames::aria_hiddenAttr);
    CHECK(!link->setAttribute(atom("role"), atom("button")).hasException());
    tree->update();
    CHECK_TEXT(childRoles(), "Heading Checkbox DocumentNote Button");

    // The tree after the changes is the tree a new document of the same content gets.
    auto markup = page.document().documentElement()->outerHTML();
    DetachedPage fresh(makeString("<!doctype html>"_s, markup).utf8().data());
    downcast<HTMLInputElement>(fresh.element("box"))->setChecked(true);
    CHECK_TEXT(dump(*tree), dump(*buildTree(fresh)).utf8().data());

    // Objects outlive their tree, and say so.
    tree = nullptr;
    CHECK(title->isDetached());
    std::puts("axtree changes: GREEN");
}

} // namespace

int main()
{
    // The engine puts its layers together when it is created. No page is.
    auto engine = Margen::Engine::create();
    CHECK(engine);
    checkRefusals();
    checkRolesAndNames();
    checkStates();
    checkBounds();
    checkChanges();
    if (differences) {
        std::fprintf(stderr, "axtree plumbing: %u differences\n", differences);
        return 1;
    }
    std::puts("axtree plumbing: GREEN");
    return 0;
}
