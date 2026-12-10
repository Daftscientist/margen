// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's HTML tree builder and XML parser, populating a DOM tree created by the domtree crate. Nodes are the raw
// `WebCore::Node*` handles of domtree's C ABI.
#include "config.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "ExceptionOr.h"
#include "HTMLDocumentParser.h"
#include "ParserContentPolicy.h"
#include "Settings.h"
#include "XMLDocument.h"
#include "XMLDocumentParser.h"
#include <cstdint>
#include <wtf/RefPtr.h>
#include <wtf/text/WTFString.h>

using namespace WebCore;

namespace {

String fromUTF8(const char* data, size_t length)
{
    return String::fromUTF8(std::span<const char8_t> { reinterpret_cast<const char8_t*>(data), length });
}

template<typename T> int code(const ExceptionOr<T>& result) { return result.hasException() ? static_cast<int>(result.exception().code()) : 0; }

struct XMLDocumentOwner {
    Ref<Settings> settings;
    Ref<Document> document;
};

} // namespace

extern "C" {

// Parses a complete HTML document into `node` (a Document): the tree builder runs the insertion modes from "initial" on.
int margen_mark_parse_html_document(Node* node, const char* markup, size_t length)
{
    auto* document = dynamicDowncast<Document>(*node);
    if (!document)
        return -1;
    document->setMarkupUnsafe(fromUTF8(markup, length), { ParserContentPolicy::AllowScriptingContent });
    return 0;
}

int margen_mark_set_inner_html(Node* node, const char* markup, size_t length)
{
    auto* element = dynamicDowncast<Element>(*node);
    if (!element)
        return -1;
    return code(element->setInnerHTML(fromUTF8(markup, length)));
}

void* margen_mark_new_xml_document(const char* url, size_t length, int xhtml)
{
    Ref settings = Settings::create(nullptr);
    URL documentURL { fromUTF8(url, length) };
    Ref<Document> document = xhtml ? Ref<Document> { XMLDocument::createXHTML(XMLDocument::HostConstruction { }, nullptr, settings.get(), documentURL) }
                                   : Ref<Document> { XMLDocument::create(XMLDocument::HostConstruction { }, nullptr, settings.get(), documentURL) };
    return new XMLDocumentOwner { WTF::move(settings), WTF::move(document) };
}

void margen_mark_release_xml_document(void* owner)
{
    delete static_cast<XMLDocumentOwner*>(owner);
}

Node* margen_mark_xml_document_node(void* owner)
{
    return &Ref<Node> { static_cast<XMLDocumentOwner*>(owner)->document.get() }.leakRef();
}

int margen_mark_parse_xml_document(void* owner, const char* markup, size_t length)
{
    auto& document = static_cast<XMLDocumentOwner*>(owner)->document.get();
    document.setMarkupUnsafe(fromUTF8(markup, length), { ParserContentPolicy::AllowScriptingContent });
    return 0;
}

} // extern "C"
