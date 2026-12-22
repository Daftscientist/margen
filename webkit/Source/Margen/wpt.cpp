// SPDX-License-Identifier: LGPL-2.1-or-later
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
//   selector-valid    page, selector, expected[], forgiving  test_valid_selector
//   selector-invalid  page, selector                     test_invalid_selector
//   animate           page, element, inline[], animations[], samples[]
//                                                    web-animations/animation-model/animation-types: make the element,
//                                                    play each animation (Element.animate() with the keyframes and timing
//                                                    the test passes), then for each sample set the last animation's
//                                                    current time and compare the computed value of its property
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
#include "CSSPropertyNames.h"
#include "CSSPropertyParser.h"
#include "CSSRuleList.h"
#include "CSSStyleDeclaration.h"
#include "CSSStyleProperties.h"
#include "CSSStyleRule.h"
#include "CSSStyleSheet.h"
#include "DOMException.h"
#include "ContainerNodeInlines.h"
#include "DOMCSSNamespace.h"
#include "Document.h"
#include "DocumentAnimationExtension.h"
#include "DocumentFragment.h"
#include "DocumentType.h"
#include "ElementInlines.h"
#include "ExceptionCode.h"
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
#include <wtf/JSONValues.h>
#include <wtf/text/StringBuilder.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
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

bool loadTestPage(LoadedPage& loaded, const std::string& path, std::string& error)
{
    if (loaded.path == path && loaded.document)
        return true;
    std::string content;
    if (!readFile(path, content)) {
        error = "cannot read " + path;
        return false;
    }
    return load(loaded, path, content, error);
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
    if (!loadTestPage(loaded, utf8(testCase.getString("page"_s)), error))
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
    if (!loadTestPage(loaded, utf8(testCase.getString("page"_s)), error))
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

// ---- Web Animations (web-animations/animation-model/animation-types) ----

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

CompositeOperationOrAuto compositeOrAuto(const String& name)
{
    if (name == "replace"_s)
        return CompositeOperationOrAuto::Replace;
    if (name == "add"_s)
        return CompositeOperationOrAuto::Add;
    if (name == "accumulate"_s)
        return CompositeOperationOrAuto::Accumulate;
    return CompositeOperationOrAuto::Auto;
}

// The keyframes of a case: [{offset?, easing?, composite?, properties: [[name, value], ...]}, ...], which is what
// "process a keyframes argument" makes of a keyframes argument, taken apart by scripts/verify/wpt_animation_cases.py.
Vector<KeyframeEffect::HostKeyframe> hostKeyframes(JSON::Array& keyframes)
{
    Vector<KeyframeEffect::HostKeyframe> result;
    for (unsigned i = 0; i < keyframes.length(); ++i) {
        auto keyframe = keyframes.get(i)->asObject();
        if (!keyframe)
            continue;
        KeyframeEffect::HostKeyframe host;
        if (auto offset = numberOf(keyframe->getValue("offset"_s)))
            host.offset = *offset;
        host.easing = keyframe->getString("easing"_s);
        host.composite = compositeOrAuto(keyframe->getString("composite"_s));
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

// The timing members a case gives: delay, endDelay, fill, iterationStart, iterations, duration (a number or "auto"),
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
std::string exceptionName(ExceptionCode code)
{
    if (code == ExceptionCode::TypeError)
        return "TypeError";
    if (code == ExceptionCode::RangeError)
        return "RangeError";
    auto name = DOMException::name(code);
    return name.characters() ? name.characters() : "Error";
}

// element.animate(keyframes, options) for one animation of a case: {keyframes, timing, composite}.
// Returns the animation (playing), or the error text of the exception the call throws.
Ref<WebAnimation> animateElement(Element& element, JSON::Object& spec, std::string& error)
{
    Ref document = element.document();
    Ref effect = KeyframeEffect::create(element, std::nullopt);
    Ref animation = WebAnimation::create(document, effect.ptr());
    auto keyframes = spec.getArray("keyframes"_s);
    if (keyframes) {
        if (auto result = effect->setKeyframesFromHost(document, hostKeyframes(*keyframes)); result.hasException())
            error = "the keyframes threw " + exceptionName(result.exception().code());
    }
    if (error.empty()) {
        if (auto result = effect->bindingsUpdateTiming(document, effectTiming(spec.getObject("timing"_s).get())); result.hasException())
            error = "the timing threw " + exceptionName(result.exception().code());
    }
    String composite = spec.getString("composite"_s);
    if (composite == "add"_s)
        effect->setBindingsComposite(CompositeOperation::Add);
    else if (composite == "accumulate"_s)
        effect->setBindingsComposite(CompositeOperation::Accumulate);
    if (error.empty()) {
        // The document's timeline is the window's: the animation is pending until the page's next frame, and holds the
        // time the case sets in the meantime.
        if (auto result = animation->play(); result.hasException())
            error = "play() threw " + exceptionName(result.exception().code());
    }
    return animation;
}

// The test element of createElement(t, tagName): in the body (as the SVG tests use it, an SVG element for "path" or
// "rect"), removed when the case is done.
struct TestElement {
    RefPtr<Element> element;
    ~TestElement()
    {
        if (element)
            (void)element->remove();
    }
};

Verdict runAnimate(LoadedPage& loaded, JSON::Object& testCase)
{
    std::string error;
    if (!loadTestPage(loaded, utf8(testCase.getString("page"_s)), error))
        return { false, "ERROR " + error };
    Document& document = *loaded.document;
    if (!document.body())
        return { false, "ERROR the page has no body" };

    String tag = testCase.getString("element"_s);
    if (tag.isEmpty())
        tag = "div"_s;
    TestElement holder;
    auto created = (tag == "path"_s || tag == "rect"_s)
        ? document.createElementNS(AtomString("http://www.w3.org/2000/svg"_s), AtomString(tag))
        : document.createElementForBindings(AtomString(tag));
    if (created.hasException())
        return { false, "ERROR cannot create <" + utf8(tag) + ">" };
    holder.element = created.releaseReturnValue();
    if (document.body()->appendChild(*holder.element).hasException())
        return { false, "ERROR cannot append the test element" };
    auto& element = *holder.element;
    auto* styled = dynamicDowncast<StyledElement>(element);
    if (!styled)
        return { false, "ERROR the test element has no style" };

    // The style the test's setup() gives the element (inline-style pairs), then the value the test sets before animating.
    if (auto inlineStyle = testCase.getArray("inline"_s)) {
        for (unsigned i = 0; i < inlineStyle->length(); ++i) {
            auto pair = inlineStyle->get(i)->asArray();
            if (pair && pair->length() == 2)
                (void)styled->cssomStyle().setProperty(pair->get(0)->asString(), pair->get(1)->asString(), emptyString());
        }
    }

    RefPtr<WebAnimation> last;
    auto animations = testCase.getArray("animations"_s);
    for (unsigned i = 0; animations && i < animations->length(); ++i) {
        auto spec = animations->get(i)->asObject();
        if (!spec)
            continue;
        std::string animateError;
        last = animateElement(element, *spec, animateError);
        if (!animateError.empty())
            return fail(animateError);
    }
    if (!last)
        return { false, "ERROR the case makes no animation" };

    auto samples = testCase.getArray("samples"_s);
    for (unsigned i = 0; samples && i < samples->length(); ++i) {
        auto sample = samples->get(i)->asObject();
        if (!sample)
            continue;
        double time = numberOf(sample->getValue("time"_s)).value_or(0);
        if (auto result = last->setBindingsCurrentTime(WebAnimationTime::fromMilliseconds(time)); result.hasException())
            return fail("setting the current time threw " + exceptionName(result.exception().code()));
        String property = sample->getString("property"_s);
        String expected = sample->getString("expected"_s);
        String actual = computedValue(element, property).convertToASCIILowercase();
        // testAnimationSamplesWithAnyOrder: a list whose serialization does not fix the order of its items.
        bool anyOrder = false;
        testCase.getBoolean("any_order"_s, anyOrder);
        if (anyOrder ? sortedItems(actual) != sortedItems(expected) : actual != expected)
            return fail("at " + std::to_string(static_cast<long long>(time)) + "ms " + utf8(property) + " is \"" + utf8(actual) + "\", expected \"" + utf8(expected) + "\"");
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
    if (!loadTestPage(loaded, utf8(testCase.getString("page"_s)), error))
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
    if (kind == "animate"_s)
        return runAnimate(loaded, testCase);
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
