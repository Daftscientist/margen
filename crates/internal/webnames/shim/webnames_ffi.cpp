// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's name tables: element and attribute names per namespace, qualified names, namespace URIs,
// tag names, event types and the generic font family names. Names cross the boundary as UTF-8; engine values
// cross as their numeric ids (WebCore::Namespace, NodeName, TagName and EventType are small integer enums), and
// strings come back in buffers allocated with malloc that the caller frees with margen_names_string_free().
//
// Every function except margen_names_is_event_handler_attribute and margen_names_adjust_svg_tag reads atom strings, which belong to the thread
// that created them; the Rust side calls them all on the process's engine thread (margen_wtf::engine).
#include "config.h"
#include "CommonAtomStrings.h"
#include "EventNames.h"
#include "HTMLNames.h"
#include "MathMLNames.h"
#include "Namespace.h"
#include "NodeName.h"
#include "QualifiedName.h"
#include "SVGNames.h"
#include "TagName.h"
#include "WebKitFontFamilyNames.h"
#include "XLinkNames.h"
#include "XMLNSNames.h"
#include "XMLNames.h"
#include <cstdlib>
#include <cstring>
#include <span>
#include <wtf/MainThread.h>
#include <wtf/text/AtomString.h>
#include <wtf/text/CString.h>
#include <wtf/text/StringView.h>
#include <wtf/text/WTFString.h>
#include <margen/webnames.h>

// Every C function defined here is declared in margen/webnames.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

namespace {

String fromUTF8(const char* utf8, size_t length)
{
    return String::fromUTF8(std::span { reinterpret_cast<const char8_t*>(utf8), length });
}

char* copyOut(const String& string, size_t* length)
{
    auto utf8 = string.utf8();
    auto* out = static_cast<char*>(std::malloc(utf8.length() + 1));
    RELEASE_ASSERT(out);
    std::memcpy(out, utf8.data(), utf8.length());
    out[utf8.length()] = 0;
    *length = utf8.length();
    return out;
}

} // namespace

extern "C" {

// Build the tables, in the order the engine does at startup (ProcessWarming::initializeNames). Called once, by the
// Rust side's NAME_TABLES initializer on the engine thread, which margen-wtf has made WebKit's main thread (the
// namespace URI atoms assert it) and on which it has built the common atom strings.
void margen_names_initialize()
{
    HTMLNames::init();
    QualifiedName::init();
    SVGNames::init();
    XLinkNames::init();
    MathMLNames::init();
    XMLNSNames::init();
    XMLNames::init();
    WebKitFontFamilyNames::init();
    initializeTagNameStrings();
}

void margen_names_string_free(char* string)
{
    std::free(string);
}

// The element named `local` in namespace `ns` (a WebCore::Namespace value), as a NodeName; 0 (Unknown) when the
// namespace has no such element. Only HTML, SVG and MathML have elements; matching is case-sensitive.
uint16_t margen_names_find_element(uint8_t ns, const char* local, size_t length)
{
    auto name = fromUTF8(local, length);
    switch (static_cast<Namespace>(ns)) {
    case Namespace::HTML:
        return static_cast<uint16_t>(findHTMLElementName(name));
    case Namespace::SVG:
        return static_cast<uint16_t>(findSVGElementName(name));
    case Namespace::MathML:
        return static_cast<uint16_t>(findMathMLElementName(name));
    default:
        return static_cast<uint16_t>(NodeName::Unknown);
    }
}

// The attribute named `local` in namespace `ns`, as a NodeName; 0 (Unknown) when there is none. HTML, SVG and
// MathML attributes are in no namespace (Namespace::None); xlink:, xml: and xmlns attributes are in their own.
uint16_t margen_names_find_attribute(uint8_t ns, const char* local, size_t length)
{
    switch (static_cast<Namespace>(ns)) {
    case Namespace::None:
    case Namespace::XLink:
    case Namespace::XML:
    case Namespace::XMLNS:
        return static_cast<uint16_t>(findNodeName(static_cast<Namespace>(ns), fromUTF8(local, length)));
    default:
        // The element namespaces hold no attributes; findNodeName would answer with an element.
        return static_cast<uint16_t>(NodeName::Unknown);
    }
}

// The parts of a known element's or attribute's qualified name. `part`: 0 prefix, 1 local name, 2 namespace URI.
// An absent prefix or namespace is returned as the empty string.
char* margen_names_qualified_name_part(uint16_t node, uint32_t part, size_t* length)
{
    auto& name = qualifiedNameForNodeName(static_cast<NodeName>(node));
    switch (part) {
    case 0:
        return copyOut(name.prefix(), length);
    case 1:
        return copyOut(name.localName(), length);
    default:
        return copyOut(name.namespaceURI(), length);
    }
}

// The namespace a known element or attribute is in.
uint8_t margen_names_node_namespace(uint16_t node)
{
    return static_cast<uint8_t>(qualifiedNameForNodeName(static_cast<NodeName>(node)).nodeNamespace());
}

// The Namespace for a namespace URI; 1 (None) for the empty string, 0 (Unknown) for any other unknown URI.
uint8_t margen_names_find_namespace(const char* uri, size_t length)
{
    return static_cast<uint8_t>(findNamespace(AtomString { fromUTF8(uri, length) }));
}

// The URI of a known namespace (HTML, MathML, SVG, XLink, XML or XMLNS), from the engine's own tables.
char* margen_names_namespace_uri(uint8_t ns, size_t* length)
{
    switch (static_cast<Namespace>(ns)) {
    case Namespace::HTML:
        return copyOut(HTMLNames::xhtmlNamespaceURI.get(), length);
    case Namespace::MathML:
        return copyOut(MathMLNames::mathmlNamespaceURI.get(), length);
    case Namespace::SVG:
        return copyOut(SVGNames::svgNamespaceURI.get(), length);
    case Namespace::XLink:
        return copyOut(XLinkNames::xlinkNamespaceURI.get(), length);
    case Namespace::XML:
        return copyOut(XMLNames::xmlNamespaceURI.get(), length);
    case Namespace::XMLNS:
        return copyOut(XMLNSNames::xmlnsNamespaceURI.get(), length);
    default:
        return copyOut(emptyString(), length);
    }
}

// The namespace-independent tag id (WebCore::TagName) the HTML tree builder switches on; 0 (Unknown) if none.
uint16_t margen_names_find_tag(const char* local, size_t length)
{
    // The tree builder looks tags up in its 16-bit token buffer, which is the only form findTagName takes.
    auto name = fromUTF8(local, length);
    auto characters = StringView { name }.upconvertedCharacters();
    return static_cast<uint16_t>(findTagName(characters.span()));
}

char* margen_names_tag_string(uint16_t tag, size_t* length)
{
    return copyOut(tagNameAsString(static_cast<TagName>(tag)), length);
}

// The SVG spelling of a lowercased SVG tag ("foreignobject" -> "foreignObject"), as the tree builder adjusts tags
// inside SVG content; any other tag unchanged. A switch over ids: safe on any thread.
uint16_t margen_names_adjust_svg_tag(uint16_t tag)
{
    return static_cast<uint16_t>(adjustSVGTagName(static_cast<TagName>(tag)));
}

// The EventType of a known event type name ("click"); 0 (custom) for a name the engine does not know.
uint16_t margen_names_find_event_type(const char* name, size_t length)
{
    return static_cast<uint16_t>(eventNames().typeInfoForEvent(AtomString { fromUTF8(name, length) }).type());
}

char* margen_names_event_type_name(uint16_t type, size_t* length)
{
    return copyOut(eventNames().eventNameFromEventType(static_cast<EventType>(type)), length);
}

// Whether `name` is an event handler content attribute such as "onclick". Thread-safe in the engine.
bool margen_names_is_event_handler_attribute(const char* name, size_t length)
{
    return isEventHandlerAttributeName(fromUTF8(name, length));
}

// The generic font family names the engine maps CSS generic families to ("-webkit-serif", ...), in table order.
size_t margen_names_font_family_count()
{
    return WebKitFontFamilyNames::familyNames->size();
}

char* margen_names_font_family(size_t index, size_t* length)
{
    // FamilyNamesList::at() takes a FamilyNamesIndex and hides Vector::at(size_t); index the vector directly.
    return copyOut(AtomString { WebKitFontFamilyNames::familyNames.get()[index] }, length);
}

} // extern "C"
