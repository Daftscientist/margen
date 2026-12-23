// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// margen_wpt: runs web-platform-tests cases that need no JavaScript engine, against the integrated engine.
//
// The engine has no JavaScript, so a testharness.js test cannot run as written. scripts/verify/wpt-cases.py reads the
// tests' data instead (the html5lib .dat files, the selector lists of selectors.js, the literal arguments of the CSS
// parsing helpers) and writes one case per line; this program performs each case with the engine's own DOM and CSSOM,
// the way the test's helper function does in a browser, and prints the verdict. tests/wpt/README.md has the details.
//
// Input (stdin): one JSON object per line, {"id": ..., "kind": ..., ...}. The kinds and their fields:
//   tree              input, expected                parse input as a document; compare the html5lib tree dump
//   fragment          context, input, expected       set innerHTML of a context element; compare the dump
//   qsa               page, scope, selector, expect  querySelectorAll and querySelector in one of the four scopes of
//                                                    dom/nodes/ParentNode-querySelector-All.html (document, element,
//                                                    detached, fragment; empty for a new element, used by the
//                                                    invalid selectors); expect lists the ids in tree order
//   qsa-invalid       page, scope, selector          both methods throw SyntaxError
//   valid             page, property, value, expected[]   test_valid_value of css/support/parsing-testcommon.js
//   invalid           page, property, value              test_invalid_value
//   computed          page, property, specified, expected[]  test_computed_value of css/support/computed-testcommon.js
//                     (valid, invalid and computed may have fonts[]: the fonts the page loads with document.fonts.load()
//                     before it checks anything)
//   selector-valid    page, selector, expected[], forgiving  test_valid_selector
//   selector-invalid  page, selector                     test_invalid_selector
//   program           page, steps[]          web-animations tests: perform the steps in order on the loaded page, as the test's
//                                                    script does (see wpt_animation_cases.py); the first step whose
//                                                    check or exception differs from the test's is the failure. Steps:
//                                                      element {var, tag}                  createElement(): an HTML element in the body
//                                                      style {element, property, value}    element.style[property] = value
//                                                      animate {var, element, keyframes, timing, composite}
//                                                                                          element.animate(): plays
//                                                      effect {var, element, keyframes, timing, composite}
//                                                                                          new KeyframeEffect()
//                                                      update-timing {var, timing}         effect.updateTiming()
//                                                      set-time {animation, time}          animation.currentTime = time
//                                                      set-rate {animation, rate}          animation.playbackRate = rate
//                                                      call {animation, method}            play, pause, finish, cancel, reverse
//                                                      check {what, ..., expected, negate, tolerance, any_order, lowercase}
//                                                                                          a value read from the engine:
//                                                        what "style": the computed value of property `field` of `element`,
//                                                        "timing" and "computed": member `field` of effect `var`'s
//                                                        getTiming() or getComputedTiming(), "animation": member `field`
//                                                        of animation `var`
//                                                    A step with "throws" must throw that exception (TypeError, RangeError
//                                                    or a DOMException name), and a step without it must not. keyframes are
//                                                    [{offset?, easing?, composite?, properties: [[name, value], ...]}].
//                                                    The page's clock is not used: the test sets the current time of the
//                                                    animation it examines, and the page, which never returns to its event
//                                                    loop during a case, keeps that time.
// An empty expected[] means "the value itself", as the helpers default. page is a path below --root, loaded at the WPT
// origin http://web-platform.test/ (its scripts do not run).
// Output (stdout, flushed per case): id <TAB> PASS|FAIL|ERROR <TAB> detail (tabs and newlines escaped as \t and \n).
// A driver that sees the process die knows the first case without a result line was the culprit.
//
// Usage: margen_wpt --root DIR

#include "config.h"
#include "FileProvider.h"
#include "MargenResources.h"
#include "RenderPage.h"
#include "margen/margen.h"

#include "Attribute.h"
#include "CSSComputedStyleDeclaration.h"
#include "CSSFontSelector.h"
#include "CSSPropertyNames.h"
#include "CSSPropertyParser.h"
#include "CSSRuleList.h"
#include "CSSStyleDeclaration.h"
#include "CSSStyleProperties.h"
#include "CSSStyleRule.h"
#include "CSSStyleSheet.h"
#include "CSSNumericValue.h"
#include "DOMException.h"
#include "EffectTiming.h"
#include "ContainerNodeInlines.h"
#include "DOMCSSNamespace.h"
#include "Document.h"
#include "DocumentFragment.h"
#include "DocumentType.h"
#include "ElementInlines.h"
#include "ExceptionCode.h"
#include "FontFaceSet.h"
#include "HTMLBodyElement.h"
#include "HTMLHeadElement.h"
#include "HTMLNames.h"
#include "HTMLStyleElement.h"
#include "HTMLTemplateElement.h"
#include "KeyframeEffect.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "NodeList.h"
#include "OptionalEffectTiming.h"
#include "Page.h"
#include "ProcessingInstruction.h"
#include "StyledElement.h"
#include "WebAnimation.h"
#include "WebAnimationTime.h"
#include "WebAnimationTimePrecision.h"
#include <wtf/JSONValues.h>
#include <wtf/text/StringBuilder.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <string>

using namespace WebCore;

namespace {

constexpr const char* origin = "http://web-platform.test/";

std::string root;
unsigned loadCounter = 0;

std::string utf8(const String& string)
{
    auto data = string.utf8();
    return std::string(data.data(), data.length());
}

struct Verdict {
    bool pass { false };
    std::string detail;
};

Verdict pass() { return { true, { } }; }
Verdict fail(const std::string& detail) { return { false, detail }; }

// The WebCore document a Margen page shows, found by its URL (unique per load).
RefPtr<Document> documentWithURL(const String& url)
{
    RefPtr<Document> found;
    WebCore::Page::forEachPage([&](WebCore::Page& page) {
        auto* frame = page.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == url)
            found = frame->document();
    });
    return found;
}

// One loaded page. The tests of one file run against the same document, in order, as the helpers do in a browser.
struct LoadedPage {
    std::unique_ptr<Margen::Page> page;
    RefPtr<Document> document;
    std::string path;
};

bool readFile(const std::string& path, std::string& content)
{
    std::ifstream file(root + "/" + path, std::ios::binary);
    if (!file)
        return false;
    content.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    return true;
}

// Loads content as a new document at the WPT origin; path names it (and its URL) for relative references.
bool load(LoadedPage& loaded, const std::string& path, const std::string& content, std::string& error)
{
    loaded.document = nullptr;
    loaded.path = path;
    if (!loaded.page) {
        loaded.page = Margen::toolEngine().createPage("wpt-" + std::to_string(loadCounter), 800, 600, 1.0f);
        if (!loaded.page) {
            error = "cannot create a page";
            return false;
        }
        // The tests expect the engine's own quirks handling, as the reftest tools do (RenderPage.cpp).
        loaded.page->setForceStandardsMode(false);
        loaded.page->setOverlayScrollbarsHidden(true);
    }
    // A unique URL per load, so the document can be found among the engine's pages.
    std::string url = origin + path + (path.find('?') == std::string::npos ? "?" : "&") + "margen-load=" + std::to_string(++loadCounter);
    if (!loaded.page->loadHTML(content, url, Margen::mimeTypeForPath(path))) {
        error = "cannot load " + path;
        return false;
    }
    loaded.document = documentWithURL(String::fromUTF8(url.c_str()));
    if (!loaded.document) {
        error = "no document after loading " + path;
        return false;
    }
    return true;
}

// ---- html5lib tree dump (html/syntax/parsing/resources/test.js, serializeTree) ----

const char* prefixFor(const AtomString& namespaceURI)
{
    if (namespaceURI == HTMLNames::xhtmlNamespaceURI)
        return "html";
    if (namespaceURI == "http://www.w3.org/1998/Math/MathML"_s)
        return "math";
    if (namespaceURI == "http://www.w3.org/2000/svg"_s)
        return "svg";
    if (namespaceURI == "http://www.w3.org/1999/xlink"_s)
        return "xlink";
    if (namespaceURI == "http://www.w3.org/XML/1998/namespace"_s)
        return "xml";
    if (namespaceURI == "http://www.w3.org/2000/xmlns/"_s)
        return "xmlns";
    return "undefined";
}

String spaces(unsigned count)
{
    StringBuilder builder;
    for (unsigned i = 0; i < count; ++i)
        builder.append(' ');
    return builder.toString();
}

// "|" plus 2 * depth - 1 spaces before a node of the given depth (the document itself has no line of its own), and
// two more for its attributes and template contents.
void dumpNode(Node& node, unsigned depth, StringBuilder& out)
{
    String pad = depth > 0 ? spaces(2 * depth - 1) : emptyString();
    String innerPad = spaces(2 * depth + 1);
    auto line = [&](const String& text) {
        if (!out.isEmpty())
            out.append('\n');
        out.append(text);
    };
    switch (node.nodeType()) {
    case NodeType::DocumentType: {
        auto& doctype = downcast<DocumentType>(node);
        if (!doctype.name().isEmpty()) {
            if (!doctype.publicId().isEmpty() || !doctype.systemId().isEmpty())
                line(makeString('|', pad, "<!DOCTYPE "_s, doctype.name(), " \""_s, doctype.publicId(), "\" \""_s, doctype.systemId(), "\">"_s));
            else
                line(makeString('|', pad, "<!DOCTYPE "_s, doctype.name(), '>'));
        } else
            line(makeString('|', pad, "<!DOCTYPE >"_s));
        break;
    }
    case NodeType::Document:
        line("#document"_s);
        break;
    case NodeType::DocumentFragment:
        line("#document-fragment"_s);
        break;
    case NodeType::Comment:
        line(makeString('|', pad, "<!-- "_s, node.nodeValue(), " -->"_s));
        break;
    case NodeType::ProcessingInstruction: {
        auto& instruction = downcast<ProcessingInstruction>(node);
        line(makeString('|', pad, "<?"_s, instruction.target(), ' ', instruction.data(), "?>"_s));
        break;
    }
    case NodeType::Text:
    case NodeType::CDATASection:
        line(makeString('|', pad, '"', node.nodeValue(), '"'));
        break;
    case NodeType::Element: {
        auto& element = downcast<Element>(node);
        if (element.hasAttribute(AtomString("data-skip"_s)))
            return;
        const auto& namespaceURI = element.namespaceURI();
        if (!namespaceURI.isEmpty() && namespaceURI != HTMLNames::xhtmlNamespaceURI)
            line(makeString('|', pad, '<', String::fromLatin1(prefixFor(namespaceURI)), ' ', element.localName(), '>'));
        else
            line(makeString('|', pad, '<', element.localName(), '>'));
        Vector<std::pair<String, String>> attributes;
        // attributes() reads the element data, which an element without attributes may not have.
        for (auto& attribute : element.hasAttributes() ? element.attributes() : std::span<const Attribute> { }) {
            const auto& name = attribute.name();
            String display = name.namespaceURI().isEmpty() ? name.localName().string()
                : makeString(String::fromLatin1(prefixFor(name.namespaceURI())), ' ', name.localName());
            attributes.append({ display, attribute.value() });
        }
        std::sort(attributes.begin(), attributes.end(), [](auto& a, auto& b) { return codePointCompareLessThan(a.first, b.first); });
        for (auto& [name, value] : attributes)
            line(makeString('|', innerPad, name, "=\""_s, value, '"'));
        if (auto* tmpl = dynamicDowncast<HTMLTemplateElement>(element)) {
            line(makeString('|', innerPad, "content"_s));
            for (RefPtr child = tmpl->content().firstChild(); child; child = child->nextSibling())
                dumpNode(*child, depth + 2, out);
        }
        break;
    }
    default:
        break;
    }
    for (RefPtr child = node.firstChild(); child; child = child->nextSibling())
        dumpNode(*child, depth + 1, out);
}

String dumpTree(Node& rootNode)
{
    rootNode.normalize();
    StringBuilder out;
    dumpNode(rootNode, 0, out);
    return out.toString();
}

Verdict compareTree(const String& actual, const String& expected)
{
    if (actual == expected)
        return pass();
    return fail("got:\n" + utf8(actual) + "\nexpected:\n" + utf8(expected));
}

Verdict runTree(LoadedPage& loaded, JSON::Object& testCase)
{
    std::string error;
    if (!load(loaded, "html/syntax/parsing/html5lib_url.html", utf8(testCase.getString("input"_s)), error))
        return { false, "ERROR " + error };
    return compareTree(dumpTree(*loaded.document), testCase.getString("expected"_s));
}

Verdict runFragment(LoadedPage& loaded, JSON::Object& testCase)
{
    std::string error;
    // innerHTML tests run in the wrapper page, a standards-mode HTML document.
    if (!load(loaded, "html/syntax/parsing/html5lib_url.html", "<!DOCTYPE html><html><head></head><body></body></html>", error))
        return { false, "ERROR " + error };
    auto& document = *loaded.document;
    String context = testCase.getString("context"_s);
    RefPtr<Element> container;
    if (auto space = context.find(' '); space != notFound) {
        String prefix = context.left(space);
        AtomString namespaceURI = prefix == "svg"_s ? AtomString("http://www.w3.org/2000/svg"_s) : AtomString("http://www.w3.org/1998/Math/MathML"_s);
        auto created = document.createElementNS(namespaceURI, AtomString(makeString(prefix, ':', context.substring(space + 1))));
        if (created.hasException())
            return { false, "ERROR cannot create the context element " + utf8(context) };
        container = created.releaseReturnValue();
    } else {
        auto created = document.createElementForBindings(AtomString(context));
        if (created.hasException())
            return { false, "ERROR cannot create the context element " + utf8(context) };
        container = created.releaseReturnValue();
    }
    auto result = container->setInnerHTML(testCase.getString("input"_s));
    if (result.hasException())
        return fail("innerHTML threw");
    RefPtr<Node> treeRoot = container;
    if (auto* tmpl = dynamicDowncast<HTMLTemplateElement>(*container))
        treeRoot = &tmpl->content();
    String actual = dumpTree(*treeRoot);
    // serializeTree starts with the root's own line; the .dat format names it #document.
    auto newline = actual.find('\n');
    actual = makeString("#document"_s, newline == notFound ? emptyString() : actual.substring(newline));
    return compareTree(actual, testCase.getString("expected"_s));
}

// ---- Selectors API (dom/nodes/ParentNode-querySelector-All.html) ----

// The page's fixture: the content document after setupSpecialElements, and the scopes the test queries.
struct QueryFixture {
    std::string path;
    RefPtr<Element> element;
    RefPtr<Element> detached;
    RefPtr<DocumentFragment> fragment;
    RefPtr<Element> outOfScope;
    bool outOfScopeAppended { false };
};
QueryFixture queryFixture;

void markClones(Element& element)
{
    element.setAttribute(AtomString("data-clone"_s), emptyAtom());
    for (RefPtr child = element.firstElementChild(); child; child = child->nextElementSibling())
        markClones(*child);
}

bool setUpQueryFixture(LoadedPage& loaded, const std::string& path, std::string& error)
{
    std::string content;
    if (!readFile(path, content)) {
        error = "cannot read " + path;
        return false;
    }
    // The test loads the content page as ...-content.html#target, so :target matches #target.
    if (!load(loaded, path, content, error))
        return false;
    loaded.page->scrollToFragment("target");
    auto& document = *loaded.document;
    queryFixture = { };
    queryFixture.path = path;
    queryFixture.element = document.getElementById(AtomString("root"_s));
    if (!queryFixture.element) {
        error = "no #root in " + path;
        return false;
    }
    auto& parent = *queryFixture.element;
    // setupSpecialElements of ParentNode-querySelector-All.js.
    parent.appendChild(document.createElementForBindings(AtomString("null"_s)).releaseReturnValue());
    parent.appendChild(document.createElementForBindings(AtomString("undefined"_s)).releaseReturnValue());
    auto namespaced = [&](ASCIILiteral id, ASCIILiteral prefix) {
        AtomString div("div"_s);
        auto holder = document.createElementForBindings(div).releaseReturnValue();
        holder->setAttribute(AtomString("id"_s), AtomString(id));
        Ref<Element> divs[] = {
            document.createElementForBindings(div).releaseReturnValue(),
            document.createElementNS(HTMLNames::xhtmlNamespaceURI, div).releaseReturnValue(),
            document.createElementNS(emptyAtom(), div).releaseReturnValue(),
            document.createElementNS(AtomString("http://www.example.org/ns"_s), div).releaseReturnValue(),
        };
        for (unsigned i = 0; i < 4; ++i) {
            divs[i]->setAttribute(AtomString("id"_s), AtomString(makeString(prefix, "-div"_s, i + 1)));
            holder->appendChild(divs[i]);
        }
        parent.appendChild(holder);
    };
    namespaced("any-namespace"_s, "any-namespace"_s);
    namespaced("no-namespace"_s, "no-namespace"_s);
    if (RefPtr span = document.getElementById(AtomString("attr-presence-i1"_s)))
        span->setAttributeNS(AtomString("http://www.example.org/ns"_s), AtomString("title"_s), emptyAtom());

    queryFixture.outOfScope = downcast<Element>(parent.cloneNode(true));
    markClones(*queryFixture.outOfScope);
    queryFixture.detached = downcast<Element>(parent.cloneNode(true));
    queryFixture.fragment = document.createDocumentFragment();
    queryFixture.fragment->appendChild(parent.cloneNode(true));
    return true;
}

Verdict runQuery(LoadedPage& loaded, JSON::Object& testCase, bool expectValid)
{
    std::string path = utf8(testCase.getString("page"_s));
    String scope = testCase.getString("scope"_s);
    std::string error;
    // The document, detached and fragment scopes run before outOfScope is appended to the body, the element scope after;
    // a document case after an element case starts from a fresh fixture.
    bool needsFresh = queryFixture.path != path || loaded.path != path || !loaded.document
        || (queryFixture.outOfScopeAppended && (scope != "element"_s || !expectValid));
    if (needsFresh && !setUpQueryFixture(loaded, path, error))
        return { false, "ERROR " + error };
    RefPtr<ContainerNode> container;
    if (scope == "document"_s)
        container = loaded.document;
    else if (scope == "detached"_s)
        container = queryFixture.detached;
    else if (scope == "fragment"_s)
        container = queryFixture.fragment;
    else if (scope == "empty"_s)
        container = loaded.document->createElementForBindings(AtomString("div"_s)).releaseReturnValue();
    else if (scope == "element"_s) {
        // Only the valid-selector tests run with the out-of-scope copy in the body; the invalid ones run before it.
        if (expectValid && !queryFixture.outOfScopeAppended) {
            loaded.document->body()->appendChild(*queryFixture.outOfScope);
            queryFixture.outOfScopeAppended = true;
        }
        container = queryFixture.element;
    } else
        return { false, "ERROR unknown scope " + utf8(scope) };

    String selector = testCase.getString("selector"_s);
    auto all = container->querySelectorAll(selector);
    auto one = container->querySelector(selector);
    if (!expectValid) {
        bool allThrew = all.hasException() && all.exception().code() == ExceptionCode::SyntaxError;
        bool oneThrew = one.hasException() && one.exception().code() == ExceptionCode::SyntaxError;
        if (allThrew && oneThrew)
            return pass();
        return fail(std::string(allThrew ? "" : "querySelectorAll did not throw SyntaxError; ") + (oneThrew ? "" : "querySelector did not throw SyntaxError"));
    }
    if (all.hasException() || one.hasException())
        return fail("threw " + utf8(all.hasException() ? all.exception().message() : one.exception().message()));
    auto expect = testCase.getArray("expect"_s);
    Ref list = all.releaseReturnValue();
    std::string got;
    for (unsigned i = 0; i < list->length(); ++i) {
        auto* element = dynamicDowncast<Element>(list->item(i));
        got += (i ? " " : "") + (element ? utf8(element->getAttribute(HTMLNames::idAttr)) : std::string("?"));
        if (element && element->hasAttribute(AtomString("data-clone"_s)))
            got += "(clone)";
    }
    std::string want;
    for (unsigned i = 0; expect && i < expect->length(); ++i)
        want += (i ? " " : "") + utf8(expect->get(i)->asString());
    if (got != want)
        return fail("querySelectorAll gave [" + got + "], expected [" + want + "]");
    Element* first = one.releaseReturnValue();
    if (list->length() ? first != list->item(0) : first != nullptr)
        return fail("querySelector is not the first result of querySelectorAll");
    return pass();
}

// ---- CSS parsing and computed values (css/support/parsing-testcommon.js, computed-testcommon.js) ----

// Loads the page of a test, or keeps it if it is the one already shown. The fonts of the case are those the test's script
// waits for with document.fonts.load() before its first check, so they are loaded here, once per page.
bool loadTestPage(LoadedPage& loaded, JSON::Object& testCase, std::string& error)
{
    std::string path = utf8(testCase.getString("page"_s));
    if (loaded.path == path && loaded.document)
        return true;
    std::string content;
    if (!readFile(path, content)) {
        error = "cannot read " + path;
        return false;
    }
    if (!load(loaded, path, content, error))
        return false;
    auto fonts = testCase.getArray("fonts"_s);
    if (!fonts)
        return true;
    Ref document = *loaded.document;
    Ref fontFaceSet = downcast<CSSFontSelector>(*document->fontSelector()).fontFaceSet();
    for (unsigned i = 0; i < fonts->length(); ++i) {
        // A space is the text document.fonts.load() uses when the page gives none.
        if (fontFaceSet->load(document, fonts->get(i)->asString(), " "_s).hasException()) {
            error = "document.fonts.load() threw for " + utf8(fonts->get(i)->asString());
            return false;
        }
    }
    // Waits for the loads: the promise of document.fonts.load() settles when they are done.
    loaded.page->layout();
    return true;
}

Vector<String> expectedValues(JSON::Object& testCase, const String& fallback)
{
    Vector<String> values;
    if (auto array = testCase.getArray("expected"_s)) {
        for (unsigned i = 0; i < array->length(); ++i)
            values.append(array->get(i)->asString());
    }
    if (values.isEmpty())
        values.append(fallback);
    return values;
}

std::string describe(const Vector<String>& values)
{
    std::string text;
    for (auto& value : values)
        text += (text.empty() ? "\"" : " or \"") + utf8(value) + "\"";
    return text;
}

// document.getElementById('target') || document.createElement('div'), kept for the page's later cases.
RefPtr<StyledElement> styleTarget(Document& document, bool createIfMissing)
{
    if (auto target = dynamicDowncast<StyledElement>(document.getElementById(AtomString("target"_s))))
        return target;
    if (!createIfMissing)
        return nullptr;
    static RefPtr<StyledElement> created;
    static RefPtr<Document> createdFor;
    if (createdFor != &document) {
        created = downcast<StyledElement>(document.createElementForBindings(AtomString("div"_s)).releaseReturnValue());
        createdFor = &document;
    }
    return created;
}

Verdict runValue(LoadedPage& loaded, JSON::Object& testCase, bool expectValid)
{
    std::string error;
    if (!loadTestPage(loaded, testCase, error))
        return { false, "ERROR " + error };
    auto target = styleTarget(*loaded.document, true);
    CSSStyleDeclaration& style = target->cssomStyle();
    String property = testCase.getString("property"_s);
    String value = testCase.getString("value"_s);
    (void)style.setProperty(property, emptyString(), emptyString());
    (void)style.setProperty(property, value, emptyString());
    String read = style.getPropertyValue(property);
    if (!expectValid) {
        if (read.isEmpty())
            return pass();
        return fail("set to \"" + utf8(read) + "\", expected no value");
    }
    if (read.isEmpty())
        return fail("property not set");
    auto expected = expectedValues(testCase, value);
    if (!expected.contains(read))
        return fail("serialized as \"" + utf8(read) + "\", expected " + describe(expected));
    (void)style.setProperty(property, read, emptyString());
    String again = style.getPropertyValue(property);
    if (again != read)
        return fail("does not round-trip: \"" + utf8(read) + "\" then \"" + utf8(again) + "\"");
    return pass();
}

// getComputedStyle(element)[property]. The CSSOM functions are private to the class, so call them through the base.
String computedValue(Element& element, const String& property)
{
    Ref computed = CSSComputedStyleDeclaration::create(element, CSSComputedStyleDeclaration::AllowVisited::No);
    CSSStyleDeclaration& declaration = computed.get();
    return declaration.getPropertyValue(property);
}

Verdict runComputed(LoadedPage& loaded, JSON::Object& testCase)
{
    std::string error;
    if (!loadTestPage(loaded, testCase, error))
        return { false, "ERROR " + error };
    auto target = styleTarget(*loaded.document, false);
    if (!target)
        return { false, "ERROR the page has no #target" };
    String property = testCase.getString("property"_s);
    String specified = testCase.getString("specified"_s);
    if (!property.startsWith("--"_s) && cssPropertyID(property) == CSSPropertyInvalid)
        return fail("property not supported in the computed style");
    if (!DOMCSSNamespace::supports(*loaded.document, property, specified))
        return fail("CSS.supports is false for this value");
    CSSStyleDeclaration& style = target->cssomStyle();
    (void)style.setProperty(property, emptyString(), emptyString());
    (void)style.setProperty(property, specified, emptyString());
    String read = computedValue(*target, property);
    auto expected = expectedValues(testCase, specified);
    if (!expected.contains(read))
        return fail("computed \"" + utf8(read) + "\", expected " + describe(expected));
    if (read != specified) {
        (void)style.setProperty(property, emptyString(), emptyString());
        (void)style.setProperty(property, read, emptyString());
        String again = computedValue(*target, property);
        if (again != read)
            return fail("computed value does not round-trip: \"" + utf8(read) + "\" then \"" + utf8(again) + "\"");
    }
    return pass();
}

// ---- Web Animations (web-animations/) ----

// The page is a real engine page, so its document has a window and its timeline runs on the window's clock. The cases
// do not wait for it: as the tests do, they set the current time of the animation under test, and the animation holds
// that time (the page's clock does not move during the case, which never returns to the event loop). A case that
// needs a stepped clock instead uses Page::seekAnimations (the engine's animation clock, margen.h).

// A number as the cases write it: a JSON number, or "Infinity", "-Infinity" or "NaN" (JSON has no such numbers).
std::optional<double> numberOf(const RefPtr<JSON::Value>& value)
{
    if (!value)
        return std::nullopt;
    if (auto number = value->asDouble())
        return *number;
    String text = value->asString();
    if (text == "Infinity"_s)
        return std::numeric_limits<double>::infinity();
    if (text == "-Infinity"_s)
        return -std::numeric_limits<double>::infinity();
    if (text == "NaN"_s)
        return std::numeric_limits<double>::quiet_NaN();
    return std::nullopt;
}

// A keyframe's composite member: absent (empty) is auto, as on the web; a name that is not one of the four of the
// CompositeOperationOrAuto enumeration is a TypeError, which the web's generated bindings throw when they convert it.
ExceptionOr<CompositeOperationOrAuto> compositeOrAuto(const String& name)
{
    if (name.isEmpty() || name == "auto"_s)
        return CompositeOperationOrAuto::Auto;
    if (name == "replace"_s)
        return CompositeOperationOrAuto::Replace;
    if (name == "add"_s)
        return CompositeOperationOrAuto::Add;
    if (name == "accumulate"_s)
        return CompositeOperationOrAuto::Accumulate;
    return Exception { ExceptionCode::TypeError, makeString("\""_s, name, "\" is not a composite operation"_s) };
}

// The keyframes of a step: [{offset?, easing?, composite?, properties: [[name, value], ...]}, ...], which is what
// "process a keyframes argument" makes of a keyframes argument, taken apart by scripts/verify/wpt_animation_cases.py.
// A TypeError for a composite name that does not exist; the other checks are the engine's (setKeyframesFromHost).
ExceptionOr<Vector<KeyframeEffect::HostKeyframe>> hostKeyframes(JSON::Array* keyframes)
{
    Vector<KeyframeEffect::HostKeyframe> result;
    for (unsigned i = 0; keyframes && i < keyframes->length(); ++i) {
        auto keyframe = keyframes->get(i)->asObject();
        if (!keyframe)
            continue;
        KeyframeEffect::HostKeyframe host;
        if (auto offset = numberOf(keyframe->getValue("offset"_s)))
            host.offset = *offset;
        host.easing = keyframe->getString("easing"_s);
        auto composite = compositeOrAuto(keyframe->getString("composite"_s));
        if (composite.hasException())
            return composite.releaseException();
        host.composite = composite.releaseReturnValue();
        if (auto properties = keyframe->getArray("properties"_s)) {
            for (unsigned j = 0; j < properties->length(); ++j) {
                auto pair = properties->get(j)->asArray();
                if (pair && pair->length() == 2)
                    host.properties.append({ pair->get(0)->asString(), pair->get(1)->asString() });
            }
        }
        result.append(WTF::move(host));
    }
    return result;
}

// The Web IDL conversion of the timing members delay, endDelay and iterationStart (plain doubles) throws a TypeError for NaN
// and the infinities. The engine's bindingsUpdateTiming refuses the infinities; a NaN it cannot see, because OptionalEffectTiming
// holds these three in a Markable<double> and NaN is how that type says "not given". So the runner, which converts the
// numbers of the case as a binding would, refuses a NaN there itself: the exception to throw, if any.
std::optional<ExceptionCode> nanTimingMember(JSON::Object* timing)
{
    if (!timing)
        return std::nullopt;
    for (auto member : { "delay"_s, "endDelay"_s, "iterationStart"_s }) {
        auto number = numberOf(timing->getValue(member));
        if (number && std::isnan(*number))
            return ExceptionCode::TypeError;
    }
    return std::nullopt;
}

// The timing members a step gives: delay, endDelay, fill, iterationStart, iterations, duration (a number or "auto"),
// direction and easing (the effect's composite is read separately).
OptionalEffectTiming effectTiming(JSON::Object* timing)
{
    OptionalEffectTiming result;
    if (!timing)
        return result;
    if (auto delay = numberOf(timing->getValue("delay"_s)))
        result.delay = *delay;
    if (auto endDelay = numberOf(timing->getValue("endDelay"_s)))
        result.endDelay = *endDelay;
    if (auto iterationStart = numberOf(timing->getValue("iterationStart"_s)))
        result.iterationStart = *iterationStart;
    if (auto iterations = numberOf(timing->getValue("iterations"_s)))
        result.iterations = *iterations;
    if (auto duration = timing->getValue("duration"_s)) {
        if (auto number = numberOf(duration))
            result.duration = Variant<double, String> { *number };
        else
            result.duration = Variant<double, String> { duration->asString() };
    }
    String fill = timing->getString("fill"_s);
    if (fill == "none"_s)
        result.fill = FillMode::None;
    else if (fill == "forwards"_s)
        result.fill = FillMode::Forwards;
    else if (fill == "backwards"_s)
        result.fill = FillMode::Backwards;
    else if (fill == "both"_s)
        result.fill = FillMode::Both;
    else if (fill == "auto"_s)
        result.fill = FillMode::Auto;
    String direction = timing->getString("direction"_s);
    if (direction == "normal"_s)
        result.direction = PlaybackDirection::Normal;
    else if (direction == "reverse"_s)
        result.direction = PlaybackDirection::Reverse;
    else if (direction == "alternate"_s)
        result.direction = PlaybackDirection::Alternate;
    else if (direction == "alternate-reverse"_s)
        result.direction = PlaybackDirection::AlternateReverse;
    result.easing = timing->getString("easing"_s);
    return result;
}

// The comma-separated items of a list value, sorted (toOrderedArray of property-list.js).
Vector<String> sortedItems(const String& list)
{
    Vector<String> items;
    for (auto item : list.splitAllowingEmptyEntries(','))
        items.append(item.trim(isASCIIWhitespace));
    std::sort(items.begin(), items.end(), [](auto& a, auto& b) { return codePointCompareLessThan(a, b); });
    return items;
}

// The web's name for an exception, as the tests assert it.
String exceptionName(ExceptionCode code)
{
    if (code == ExceptionCode::TypeError)
        return "TypeError"_s;
    if (code == ExceptionCode::RangeError)
        return "RangeError"_s;
    auto name = DOMException::name(code);
    return name.characters() ? String::fromLatin1(name.characters()) : "Error"_s;
}

// A value a check reads: what the script would see (undefined, null, a number, a string or a boolean).
struct ReadValue {
    enum class Kind { Undefined, Null, Number, String, Boolean } kind { Kind::Undefined };
    double number { 0 };
    String string;
    bool boolean { false };

    static ReadValue ofNumber(double value) { ReadValue v; v.kind = Kind::Number; v.number = value; return v; }
    static ReadValue ofString(const String& value) { ReadValue v; v.kind = Kind::String; v.string = value; return v; }
    static ReadValue ofBoolean(bool value) { ReadValue v; v.kind = Kind::Boolean; v.boolean = value; return v; }
    static ReadValue null() { ReadValue v; v.kind = Kind::Null; return v; }
    static ReadValue ofMilliseconds(const WebAnimationTime& time)
    {
        if (!time.time())
            return null();
        return ofNumber(secondsToWebAnimationsAPITime(*time.time()));
    }

    std::string describe() const
    {
        switch (kind) {
        case Kind::Undefined:
            return "undefined";
        case Kind::Null:
            return "null";
        case Kind::Number:
            return std::to_string(number);
        case Kind::String:
            return "\"" + utf8(string) + "\"";
        case Kind::Boolean:
            return boolean ? "true" : "false";
        }
        return "?";
    }
};

// The expected value of a check: a JSON number, string, boolean or null, or {"number": "Infinity"} for a number JSON
// cannot write, or {"undefined": true}.
ReadValue expectedValue(JSON::Object& step)
{
    auto value = step.getValue("expected"_s);
    if (!value)
        return { };
    switch (value->type()) {
    case JSON::Value::Type::Null:
        return ReadValue::null();
    case JSON::Value::Type::Boolean:
        return ReadValue::ofBoolean(value->asBoolean().value_or(false));
    case JSON::Value::Type::Double:
    case JSON::Value::Type::Integer:
        return ReadValue::ofNumber(value->asDouble().value_or(0));
    case JSON::Value::Type::String:
        return ReadValue::ofString(value->asString());
    case JSON::Value::Type::Object: {
        auto object = value->asObject();
        if (auto number = numberOf(object->getValue("number"_s)))
            return ReadValue::ofNumber(*number);
        return { };
    }
    default:
        return { };
    }
}

const char* fillName(FillMode mode)
{
    switch (mode) {
    case FillMode::Auto:
        return "auto";
    case FillMode::None:
        return "none";
    case FillMode::Forwards:
        return "forwards";
    case FillMode::Backwards:
        return "backwards";
    case FillMode::Both:
        return "both";
    }
    return "auto";
}

const char* directionName(PlaybackDirection direction)
{
    switch (direction) {
    case PlaybackDirection::Normal:
        return "normal";
    case PlaybackDirection::Reverse:
        return "reverse";
    case PlaybackDirection::Alternate:
        return "alternate";
    case PlaybackDirection::AlternateReverse:
        return "alternate-reverse";
    }
    return "normal";
}

// effect.getTiming() or effect.getComputedTiming(): one member of it.
ReadValue timingMember(KeyframeEffect& effect, bool computed, const String& field)
{
    auto read = [&](const EffectTiming& timing) -> ReadValue {
        if (field == "delay"_s)
            return ReadValue::ofNumber(timing.delay);
        if (field == "endDelay"_s)
            return ReadValue::ofNumber(timing.endDelay);
        if (field == "fill"_s)
            return ReadValue::ofString(String::fromLatin1(fillName(timing.fill)));
        if (field == "iterationStart"_s)
            return ReadValue::ofNumber(timing.iterationStart);
        if (field == "iterations"_s)
            return ReadValue::ofNumber(timing.iterations);
        if (field == "duration"_s) {
            return WTF::switchOn(timing.duration,
                [](double duration) { return ReadValue::ofNumber(duration); },
                [](const Ref<CSSNumericValue>&) { return ReadValue { }; },
                [](const String& text) { return ReadValue::ofString(text); });
        }
        if (field == "direction"_s)
            return ReadValue::ofString(String::fromLatin1(directionName(timing.direction)));
        if (field == "easing"_s)
            return ReadValue::ofString(timing.easing);
        return { };
    };
    if (!computed)
        return read(effect.getBindingsTiming());
    auto timing = effect.getBindingsComputedTiming();
    if (field == "startTime"_s)
        return ReadValue::ofMilliseconds(timing.startTime);
    if (field == "endTime"_s)
        return ReadValue::ofMilliseconds(timing.endTime);
    if (field == "activeDuration"_s)
        return ReadValue::ofMilliseconds(timing.activeDuration);
    if (field == "localTime"_s)
        return timing.localTime ? ReadValue::ofMilliseconds(*timing.localTime) : ReadValue::null();
    if (field == "progress"_s)
        return timing.progress ? ReadValue::ofNumber(*timing.progress) : ReadValue::null();
    if (field == "currentIteration"_s)
        return timing.currentIteration ? ReadValue::ofNumber(*timing.currentIteration) : ReadValue::null();
    return read(timing);
}

ReadValue animationMember(WebAnimation& animation, const String& field)
{
    if (field == "currentTime"_s) {
        auto time = animation.bindingsCurrentTime();
        return time ? ReadValue::ofMilliseconds(*time) : ReadValue::null();
    }
    if (field == "pending"_s)
        return ReadValue::ofBoolean(animation.bindingsPending());
    if (field == "playbackRate"_s)
        return ReadValue::ofNumber(animation.playbackRate());
    if (field == "playState"_s) {
        switch (animation.bindingsPlayState()) {
        case WebAnimation::PlayState::Idle:
            return ReadValue::ofString("idle"_s);
        case WebAnimation::PlayState::Running:
            return ReadValue::ofString("running"_s);
        case WebAnimation::PlayState::Paused:
            return ReadValue::ofString("paused"_s);
        case WebAnimation::PlayState::Finished:
            return ReadValue::ofString("finished"_s);
        }
    }
    return { };
}

// The state of one program: the objects its variables name. The elements are removed from the body when it ends.
struct Program {
    LoadedPage& loaded;
    std::map<std::string, RefPtr<Element>> elements;
    std::map<std::string, RefPtr<KeyframeEffect>> effects;
    std::map<std::string, RefPtr<WebAnimation>> animations;
    Vector<RefPtr<Element>> attached;

    explicit Program(LoadedPage& loaded) : loaded(loaded) { }
    ~Program()
    {
        for (auto& element : attached)
            (void)element->remove();
    }
};

// The effect of an animation or effect step, with the keyframes and timing of the step; the exception it throws, if any.
std::optional<ExceptionCode> makeEffect(Element& element, JSON::Object& step, RefPtr<KeyframeEffect>& effect)
{
    Ref document = element.document();
    Ref made = KeyframeEffect::create(element, std::nullopt);
    effect = made.copyRef();
    auto keyframes = hostKeyframes(step.getArray("keyframes"_s).get());
    if (keyframes.hasException())
        return keyframes.exception().code();
    if (auto result = made->setKeyframesFromHost(document, keyframes.releaseReturnValue()); result.hasException())
        return result.exception().code();
    if (auto refused = nanTimingMember(step.getObject("timing"_s).get()))
        return refused;
    if (auto result = made->bindingsUpdateTiming(document, effectTiming(step.getObject("timing"_s).get())); result.hasException())
        return result.exception().code();
    String composite = step.getString("composite"_s);
    if (composite == "add"_s)
        made->setBindingsComposite(CompositeOperation::Add);
    else if (composite == "accumulate"_s)
        made->setBindingsComposite(CompositeOperation::Accumulate);
    return std::nullopt;
}

// Performs one step; the exception it throws, if any. `error` is set for a step that cannot be performed at all.
std::optional<ExceptionCode> perform(Program& program, const String& op, JSON::Object& step, std::string& error)
{
    Document& document = *program.loaded.document;
    auto variable = [&](const char* key) { return utf8(step.getString(String::fromLatin1(key))); };
    auto element = [&](const char* key) -> RefPtr<Element> {
        auto found = program.elements.find(variable(key));
        return found == program.elements.end() ? nullptr : found->second;
    };
    auto animation = [&]() -> RefPtr<WebAnimation> {
        auto found = program.animations.find(variable("animation"));
        return found == program.animations.end() ? nullptr : found->second;
    };

    if (op == "element"_s) {
        String tag = step.getString("tag"_s);
        // document.createElement() in an HTML document: always an HTML element, an HTMLUnknownElement for "rect" or "path".
        // (The web-animations tests that name those tags, stroke-linejoin and path-length, rely on that. An SVG element outside
        // an <svg> root does not take part in animations in this engine, see docs/STUBS.md.)
        auto created = document.createElementForBindings(AtomString(tag));
        if (created.hasException()) {
            error = "cannot create <" + utf8(tag) + ">";
            return std::nullopt;
        }
        RefPtr<Element> made = created.releaseReturnValue();
        if (document.body()->appendChild(*made).hasException()) {
            error = "cannot append <" + utf8(tag) + "> to the body";
            return std::nullopt;
        }
        program.attached.append(made);
        program.elements[variable("var")] = made;
        return std::nullopt;
    }
    if (op == "style"_s) {
        RefPtr<Element> base = element("element");
        auto* target = dynamicDowncast<StyledElement>(base.get());
        if (!target) {
            error = "no styled element " + variable("element");
            return std::nullopt;
        }
        (void)target->cssomStyle().setProperty(step.getString("property"_s), step.getString("value"_s), emptyString());
        return std::nullopt;
    }
    if (op == "animate"_s || op == "effect"_s) {
        auto target = element("element");
        if (!target) {
            error = "no element " + variable("element");
            return std::nullopt;
        }
        RefPtr<KeyframeEffect> effect;
        if (auto thrown = makeEffect(*target, step, effect))
            return thrown;
        program.effects[variable("var")] = effect;
        if (op == "effect"_s)
            return std::nullopt;
        Ref made = WebAnimation::create(document, effect.get());
        // The document's timeline is the window's: the animation is pending until the page's next frame, and holds the
        // time a step sets in the meantime.
        if (auto result = made->play(); result.hasException())
            return result.exception().code();
        program.animations[variable("var")] = made.ptr();
        return std::nullopt;
    }
    if (op == "update-timing"_s) {
        auto found = program.effects.find(variable("var"));
        if (found == program.effects.end()) {
            error = "no effect " + variable("var");
            return std::nullopt;
        }
        if (auto refused = nanTimingMember(step.getObject("timing"_s).get()))
            return refused;
        if (auto result = found->second->bindingsUpdateTiming(document, effectTiming(step.getObject("timing"_s).get())); result.hasException())
            return result.exception().code();
        return std::nullopt;
    }
    if (op == "set-time"_s || op == "set-rate"_s || op == "call"_s) {
        auto target = animation();
        if (!target) {
            error = "no animation " + variable("animation");
            return std::nullopt;
        }
        if (op == "set-time"_s) {
            double time = numberOf(step.getValue("time"_s)).value_or(0);
            if (auto result = target->setBindingsCurrentTime(WebAnimationTime::fromMilliseconds(time)); result.hasException())
                return result.exception().code();
        } else if (op == "set-rate"_s)
            target->setPlaybackRate(numberOf(step.getValue("rate"_s)).value_or(1));
        else {
            String method = step.getString("method"_s);
            if (method == "play"_s) {
                if (auto result = target->bindingsPlay(); result.hasException())
                    return result.exception().code();
            } else if (method == "pause"_s) {
                if (auto result = target->bindingsPause(); result.hasException())
                    return result.exception().code();
            } else if (method == "finish"_s) {
                if (auto result = target->finish(); result.hasException())
                    return result.exception().code();
            } else if (method == "cancel"_s)
                target->cancel();
            else if (method == "reverse"_s) {
                if (auto result = target->bindingsReverse(); result.hasException())
                    return result.exception().code();
            } else
                error = "unknown method " + utf8(method);
        }
        return std::nullopt;
    }
    error = "unknown step " + utf8(op);
    return std::nullopt;
}

// A check step: reads the value and compares it with the expected one.
Verdict check(Program& program, JSON::Object& step)
{
    String what = step.getString("what"_s);
    String field = step.getString("field"_s);
    ReadValue actual;
    if (what == "style"_s) {
        auto found = program.elements.find(utf8(step.getString("element"_s)));
        if (found == program.elements.end())
            return { false, "ERROR no element for the check" };
        String value = computedValue(*found->second, field);
        bool lowercase = false;
        step.getBoolean("lowercase"_s, lowercase);
        actual = ReadValue::ofString(lowercase ? value.convertToASCIILowercase() : value);
    } else if (what == "timing"_s || what == "computed"_s) {
        auto found = program.effects.find(utf8(step.getString("var"_s)));
        if (found == program.effects.end())
            return { false, "ERROR no effect for the check" };
        actual = timingMember(*found->second, what == "computed"_s, field);
    } else if (what == "animation"_s) {
        auto found = program.animations.find(utf8(step.getString("var"_s)));
        if (found == program.animations.end())
            return { false, "ERROR no animation for the check" };
        actual = animationMember(*found->second, field);
    } else
        return { false, "ERROR unknown check " + utf8(what) };

    ReadValue expected = expectedValue(step);
    bool negate = false;
    step.getBoolean("negate"_s, negate);
    bool anyOrder = false;
    step.getBoolean("any_order"_s, anyOrder);
    double tolerance = step.getDouble("tolerance"_s).value_or(0);

    bool equal = actual.kind == expected.kind;
    if (equal) {
        switch (actual.kind) {
        case ReadValue::Kind::Undefined:
        case ReadValue::Kind::Null:
            break;
        case ReadValue::Kind::Number:
            equal = actual.number == expected.number || (std::isnan(actual.number) && std::isnan(expected.number))
                || (tolerance > 0 && std::abs(actual.number - expected.number) <= tolerance);
            break;
        case ReadValue::Kind::String:
            equal = anyOrder ? sortedItems(actual.string) == sortedItems(expected.string) : actual.string == expected.string;
            break;
        case ReadValue::Kind::Boolean:
            equal = actual.boolean == expected.boolean;
            break;
        }
    }
    if (equal != negate)
        return pass();
    std::string subject = what == "style"_s ? utf8(field) + " of the element" : utf8(what) + " " + utf8(field);
    return fail(subject + " is " + actual.describe() + (negate ? ", expected anything else" : ", expected " + expected.describe()));
}

Verdict runProgram(LoadedPage& loaded, JSON::Object& testCase)
{
    std::string error;
    if (!loadTestPage(loaded, testCase, error))
        return { false, "ERROR " + error };
    if (!loaded.document->body())
        return { false, "ERROR the page has no body" };
    Program program(loaded);
    auto steps = testCase.getArray("steps"_s);
    for (unsigned i = 0; steps && i < steps->length(); ++i) {
        auto step = steps->get(i)->asObject();
        if (!step)
            continue;
        String op = step->getString("op"_s);
        if (op == "check"_s) {
            if (auto verdict = check(program, *step); !verdict.pass)
                return verdict;
            continue;
        }
        auto thrown = perform(program, op, *step, error);
        if (!error.empty())
            return { false, "ERROR " + error };
        String expectedError = step->getString("throws"_s);
        String thrownName = thrown ? exceptionName(*thrown) : String();
        if (thrownName != expectedError) {
            if (expectedError.isEmpty())
                return fail("the " + utf8(op) + " step threw " + utf8(thrownName));
            return fail("the " + utf8(op) + " step " + (thrown ? "threw " + utf8(thrownName) : std::string("did not throw")) + ", expected " + utf8(expectedError));
        }
    }
    return pass();
}

// A style sheet of a <style> element that was appended to the head and removed again, as the helpers make it.
RefPtr<CSSStyleSheet> detachedSheet(Document& document)
{
    auto style = document.createElementForBindings(AtomString("style"_s)).releaseReturnValue();
    RefPtr head = document.head();
    if (!head)
        return nullptr;
    head->appendChild(style);
    RefPtr<CSSStyleSheet> sheet = downcast<HTMLStyleElement>(style.get()).sheet();
    head->removeChild(style);
    return sheet;
}

String firstSelectorText(CSSStyleSheet& sheet)
{
    auto rules = sheet.cssRules();
    if (!rules || rules->length() != 1)
        return { };
    auto* rule = dynamicDowncast<CSSStyleRule>(rules->item(0));
    return rule ? rule->selectorText() : String();
}

Verdict runSelector(LoadedPage& loaded, JSON::Object& testCase, bool expectValid)
{
    std::string error;
    if (!loadTestPage(loaded, testCase, error))
        return { false, "ERROR " + error };
    auto& document = *loaded.document;
    String selector = testCase.getString("selector"_s);
    auto query = document.querySelector(selector);
    auto sheet = detachedSheet(document);
    if (!sheet)
        return { false, "ERROR no style sheet" };
    if (!expectValid) {
        if (!query.hasException() || query.exception().code() != ExceptionCode::SyntaxError)
            return fail("querySelector did not throw SyntaxError");
        auto inserted = sheet->insertRule(makeString(selector, "{}"_s), 0);
        if (!inserted.hasException() || inserted.exception().code() != ExceptionCode::SyntaxError)
            return fail("insertRule did not throw SyntaxError");
        return pass();
    }
    if (query.hasException())
        return fail("querySelector threw");
    if (sheet->insertRule(makeString(selector, "{}"_s), 0).hasException())
        return fail("insertRule threw");
    String read = firstSelectorText(*sheet);
    auto expected = expectedValues(testCase, selector);
    if (!expected.contains(read))
        return fail("serialized as \"" + utf8(read) + "\", expected " + describe(expected));
    (void)sheet->deleteRule(0);
    if (sheet->insertRule(makeString(read, "{}"_s), 0).hasException() || firstSelectorText(*sheet) != read)
        return fail("serialization does not round-trip");
    bool forgiving = false;
    testCase.getBoolean("forgiving"_s, forgiving);
    bool supported = DOMCSSNamespace::supports(document, makeString("selector("_s, selector, ')'));
    if (supported == forgiving)
        return fail(std::string("CSS.supports(selector(...)) is ") + (supported ? "true" : "false"));
    return pass();
}

Verdict run(LoadedPage& loaded, JSON::Object& testCase)
{
    String kind = testCase.getString("kind"_s);
    if (kind == "tree"_s)
        return runTree(loaded, testCase);
    if (kind == "fragment"_s)
        return runFragment(loaded, testCase);
    if (kind == "qsa"_s)
        return runQuery(loaded, testCase, true);
    if (kind == "qsa-invalid"_s)
        return runQuery(loaded, testCase, false);
    if (kind == "valid"_s)
        return runValue(loaded, testCase, true);
    if (kind == "invalid"_s)
        return runValue(loaded, testCase, false);
    if (kind == "computed"_s)
        return runComputed(loaded, testCase);
    if (kind == "selector-valid"_s)
        return runSelector(loaded, testCase, true);
    if (kind == "selector-invalid"_s)
        return runSelector(loaded, testCase, false);
    if (kind == "program"_s)
        return runProgram(loaded, testCase);
    return { false, "ERROR unknown kind " + utf8(kind) };
}

std::string escape(const std::string& text)
{
    std::string out;
    for (char c : text) {
        if (c == '\n')
            out += "\\n";
        else if (c == '\t')
            out += "\\t";
        else if (c == '\r')
            out += "\\r";
        else
            out += c;
    }
    return out;
}

} // namespace

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--root") && i + 1 < argc)
            root = argv[++i];
    }
    if (root.empty()) {
        std::fprintf(stderr, "usage: margen_wpt --root DIR < cases.jsonl\n");
        return 2;
    }
    Margen::setResourceProvider(Margen::makeFileProvider(root, "http://web-platform.test"));
    Margen::toolEngine();

    LoadedPage loaded;
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty())
            continue;
        auto value = JSON::Value::parseJSON(String::fromUTF8(line.c_str()));
        auto testCase = value ? value->asObject() : nullptr;
        if (!testCase) {
            std::printf("?\tERROR\tunreadable case\n");
            std::fflush(stdout);
            continue;
        }
        std::string id = utf8(testCase->getString("id"_s));
        Verdict verdict = run(loaded, *testCase);
        const char* status = verdict.pass ? "PASS" : "FAIL";
        std::string detail = verdict.detail;
        if (!verdict.pass && detail.rfind("ERROR ", 0) == 0) {
            status = "ERROR";
            detail = detail.substr(6);
        }
        std::printf("%s\t%s\t%s\n", escape(id).c_str(), status, escape(detail).c_str());
        std::fflush(stdout);
    }
    return 0;
}
