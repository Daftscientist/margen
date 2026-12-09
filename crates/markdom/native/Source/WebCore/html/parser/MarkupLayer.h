// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/DOMMarkupLayer.h>

namespace WebCore {

// G3 D13 (package MD): the markup layer of the integrated engine. The DOM creates its parsers and parses
// fragments through DOMLayerRegistry::markup(); this is the implementation that runs today's HTML, XML and text
// parsers. registerMarkupLayer() (called from registerEngineDOMLayers()) installs it.
class MarkupLayer final : public DOMMarkupLayer {
public:
    Ref<DocumentParser> createXMLParser(Document&, OptionSet<ParserContentPolicy>) final;
    Ref<DocumentParser> createHTMLParser(HTMLDocument&, OptionSet<ParserContentPolicy>) final;
    Ref<DocumentParser> createTextParser(HTMLDocument&) final;
    bool tryFastParsingHTMLFragment(StringView source, Document& document, ContainerNode& container, Element& context, OptionSet<ParserContentPolicy> policy) final;
    unsigned maxCachedSetInnerHTMLStringSize() final;
    bool supportsXMLVersion(const String&) final;

    void parseHTMLFragment(const String&, DocumentFragment&, Element& contextElement, OptionSet<ParserContentPolicy>, CustomElementRegistry*) final;
    bool parseXMLFragment(const String&, DocumentFragment&, Element* contextElement, OptionSet<ParserContentPolicy>) final;

    ExceptionOr<Ref<DocumentFragment>> createFragmentForInnerOuterHTML(Element&, const String& markup, OptionSet<ParserContentPolicy>, CustomElementRegistry*, Element::CustomElementRegistryKind) final;
    ExceptionOr<Ref<DocumentFragment>> createContextualFragment(Element&, const String& markup, OptionSet<ParserContentPolicy>) final;

    bool isOnStackOfOpenElements(const Document&, Element&) final;
    std::optional<HashMap<String, String>> parseProcessingInstructionAttributes(ResourceRequester&, const String&) final;
};

} // namespace WebCore
