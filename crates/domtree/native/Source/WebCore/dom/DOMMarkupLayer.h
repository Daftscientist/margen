// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/Element.h>
#include <WebCore/ExceptionOr.h>
#include <WebCore/ParserContentPolicy.h>
#include <wtf/Forward.h>
#include <wtf/HashMap.h>
#include <wtf/OptionSet.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

class CustomElementRegistry;
class Document;
class DocumentFragment;
class DocumentParser;
class HTMLDocument;
class ResourceRequester;

// G3 D13: the parsers as the DOM sees them (MD implements it in html/parser/MarkupLayer.cpp). Signatures are
// those of the parser functions dom and html call today. Serialization (markup.cpp, MarkupAccumulator) does
// not depend on a parser and stays in domtree. Without a markup layer, created parsers ignore their input
// and fragment parsing produces nothing.
class DOMMarkupLayer {
public:
    virtual ~DOMMarkupLayer() = default;

    // Document::createParser, HTMLDocument::createParser, TextDocument::createParser.
    virtual Ref<DocumentParser> createXMLParser(Document&, OptionSet<ParserContentPolicy>) = 0;
    virtual Ref<DocumentParser> createHTMLParser(HTMLDocument&, OptionSet<ParserContentPolicy>) = 0;
    virtual Ref<DocumentParser> createTextParser(HTMLDocument&) = 0;
    // XMLDocumentParser::supportsXMLVersion (Document::setXMLVersion).
    virtual bool tryFastParsingHTMLFragment(StringView source, Document& document, ContainerNode& container, Element& context, OptionSet<ParserContentPolicy> policy) = 0;
    virtual unsigned maxCachedSetInnerHTMLStringSize() = 0;
    virtual bool supportsXMLVersion(const String&) = 0;

    // DocumentFragment::parseHTML / parseXML.
    virtual void parseHTMLFragment(const String&, DocumentFragment&, Element& contextElement, OptionSet<ParserContentPolicy>, CustomElementRegistry*) = 0;
    virtual bool parseXMLFragment(const String&, DocumentFragment&, Element* contextElement, OptionSet<ParserContentPolicy>) = 0;

    // markup.cpp's fragment-parsing entry points (Element::setInnerHTML/setOuterHTML/insertAdjacentHTML,
    // ShadowRoot::setInnerHTML, Range::createContextualFragment).
    virtual ExceptionOr<Ref<DocumentFragment>> createFragmentForInnerOuterHTML(Element&, const String& markup, OptionSet<ParserContentPolicy>, CustomElementRegistry*, Element::CustomElementRegistryKind) = 0;
    virtual ExceptionOr<Ref<DocumentFragment>> createContextualFragment(Element&, const String& markup, OptionSet<ParserContentPolicy>) = 0;

    // HTMLLinkElement::processInternalResourceLink: is the element on the stack of open elements of the
    // document's HTML parser?
    virtual bool isOnStackOfOpenElements(const Document&, Element&) = 0;

    // P0b (D3): ProcessingInstruction::checkStyleSheet parses the pseudo-attributes of an xml-stylesheet instruction with
    // the XML parser (parseAttributes of xml/parser). Null: no result, as for malformed data.
    virtual std::optional<HashMap<String, String>> parseProcessingInstructionAttributes(ResourceRequester&, const String&) = 0;
};

} // namespace WebCore
