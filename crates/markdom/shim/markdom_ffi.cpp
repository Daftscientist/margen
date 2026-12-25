// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's HTML tree builder and XML parser, populating a DOM tree created by the domtree crate. Nodes are the raw
// `WebCore::Node*` handles of domtree's C ABI, and every function runs on the process's engine thread
// (margen_wtf::engine), after margen_mark_register_layer.
#include "config.h"
#include "DOMLayerRegistry.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "ExceptionOr.h"
#include "HTMLDocumentParser.h"
#include "ParserContentPolicy.h"
#include "Settings.h"
#include "TextResourceDecoder.h"
#include "XMLDocument.h"
#include "XMLDocumentParser.h"
#include <cstdint>
#include <pal/text/TextEncoding.h>
#include <wtf/RefPtr.h>
#include <wtf/text/WTFString.h>

// A node handle of margen/domtree.h is the engine's Node.
#define MARGEN_DOMTREE_HANDLE_TYPES
typedef WebCore::Node margen_dom_node;
#include <margen/markdom.h>

// Every C function defined here is declared in margen/markdom.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

namespace {

String fromUTF8(const char* data, size_t length)
{
    return String::fromUTF8(std::span<const char8_t> { reinterpret_cast<const char8_t*>(data), length });
}

} // namespace

namespace {

// The error code of a failed ExceptionOr, as domtree's C ABI reports it; 0 when it succeeded.
template<typename T> int code(const ExceptionOr<T>& result) { return result.hasException() ? margen_dom_error_code(static_cast<uint8_t>(result.exception().code())) : 0; }

} // namespace

// An XML document with the settings object that outlives it.
struct margen_mark_xml_document {
    Ref<Settings> settings;
    Ref<Document> document;
};

extern "C" {

// Registers this crate's markup layer with the DOM layer registry: the tree builders reach the DOM through it
// (Document::setMarkupUnsafe, Element::setInnerHTML and the document parsers ask DOMLayerRegistry::markup(), whose null
// layer parses nothing). Called once, by the Rust side's MARKUP_LAYER initializer on the engine thread, before any
// other function here (the integrated engine registers the same layer in registerEngineDOMLayers()).
void margen_mark_register_layer()
{
    registerMarkupLayer();
}

// Parses a complete HTML document into `node` (a Document): the tree builder runs the insertion modes from "initial" on.
int margen_mark_parse_html_document(Node* node, const char* markup, size_t length)
{
    auto* document = dynamicDowncast<Document>(*node);
    if (!document)
        return -1;
    document->setMarkupUnsafe(fromUTF8(markup, length), { ParserContentPolicy::AllowScriptingContent });
    return 0;
}

// The names of encodings are string literals of the engine's table.
const char* margen_mark_encoding_name(const char* label, size_t length)
{
    return PAL::TextEncoding { fromUTF8(label, length).trim(isASCIIWhitespace<char16_t>) }.name().characters();
}

int margen_mark_parse_html_bytes(Node* node, const uint8_t* bytes, size_t length, const char* label, size_t labelLength, const char** encoding)
{
    auto* document = dynamicDowncast<Document>(*node);
    if (!document)
        return -1;
    // A decoder for plain text looks for a byte order mark and nothing else: the caller has looked for a <meta charset>.
    Ref decoder = TextResourceDecoder::create(TextResourceDecoder::PlainText, PAL::TextEncoding { fromUTF8(label, labelLength).trim(isASCIIWhitespace<char16_t>) }, false);
    auto markup = decoder->decodeAndFlush(std::span { bytes, length });
    if (encoding)
        *encoding = decoder->encoding().name().characters();
    document->setDecoder(WTF::move(decoder));
    document->setMarkupUnsafe(markup, { ParserContentPolicy::AllowScriptingContent });
    return 0;
}

int margen_mark_set_inner_html(Node* node, const char* markup, size_t length)
{
    auto* element = dynamicDowncast<Element>(*node);
    if (!element)
        return -1;
    return code(element->setInnerHTML(fromUTF8(markup, length)));
}

margen_mark_xml_document* margen_mark_new_xml_document(const char* url, size_t length, int xhtml)
{
    Ref settings = Settings::create();
    URL documentURL { fromUTF8(url, length) };
    Ref<Document> document = xhtml ? Ref<Document> { XMLDocument::createXHTML(XMLDocument::HostConstruction { }, nullptr, settings.get(), documentURL) }
                                   : Ref<Document> { XMLDocument::create(XMLDocument::HostConstruction { }, nullptr, settings.get(), documentURL) };
    return new margen_mark_xml_document { WTF::move(settings), WTF::move(document) };
}

void margen_mark_release_xml_document(margen_mark_xml_document* owner)
{
    delete owner;
}

Node* margen_mark_xml_document_node(margen_mark_xml_document* owner)
{
    return &Ref<Node> { owner->document.get() }.leakRef();
}

int margen_mark_parse_xml_document(margen_mark_xml_document* owner, const char* markup, size_t length)
{
    auto& document = owner->document.get();
    document.setMarkupUnsafe(fromUTF8(markup, length), { ParserContentPolicy::AllowScriptingContent });
    return 0;
}

} // extern "C"
