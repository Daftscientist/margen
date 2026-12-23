// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "HTMLDocumentParserFastPath.h"
#include "MarkupLayer.h"

#include "ContainerNodeInlines.h"
#include "CustomElementRegistry.h"
#include "DOMLayerRegistry.h"
#include "Document.h"
#include "DocumentFragment.h"
#include "ElementChildIteratorInlines.h"
#include "HTMLBodyElement.h"
#include "HTMLDocument.h"
#include "HTMLDocumentParser.h"
#include "HTMLDocumentParserFastPath.h"
#include "HTMLHeadElement.h"
#include "HTMLHtmlElement.h"
#include "HTMLNames.h"
#include "HTMLTemplateElement.h"
#include "TextDocumentParser.h"
#include "TypedElementDescendantIteratorInlines.h"
#include "XMLDocumentParser.h"
#include "markup.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

using namespace HTMLNames;

Ref<DocumentParser> MarkupLayer::createXMLParser(Document& document, OptionSet<ParserContentPolicy> policy)
{
    return XMLDocumentParser::create(document, policy);
}

Ref<DocumentParser> MarkupLayer::createHTMLParser(HTMLDocument& document, OptionSet<ParserContentPolicy> policy)
{
    return HTMLDocumentParser::create(document, policy);
}

Ref<DocumentParser> MarkupLayer::createTextParser(HTMLDocument& document)
{
    return TextDocumentParser::create(document);
}

bool MarkupLayer::supportsXMLVersion(const String& version)
{
    return XMLDocumentParser::supportsXMLVersion(version);
}

// The body of DocumentFragment::parseHTML, unchanged.
void MarkupLayer::parseHTMLFragment(const String& source, DocumentFragment& fragment, Element& contextElement, OptionSet<ParserContentPolicy> parserContentPolicy, CustomElementRegistry* registry)
{
    Ref document = fragment.document();
    if (!registry && !fragment.usesNullCustomElementRegistry() && tryFastParsingHTMLFragment(source, document, fragment, contextElement, parserContentPolicy)) {
        fragment.setWasParsedWithFastPath();
#if ASSERT_ENABLED
        // As a sanity check for the fast-path, create another fragment using the full parser and compare the results.
        auto referenceFragment = DocumentFragment::create(document);
        HTMLDocumentParser::parseDocumentFragment(source, referenceFragment, contextElement, parserContentPolicy);
        ASSERT(serializeFragment(fragment, SerializedNodes::SubtreesOfChildren) == serializeFragment(referenceFragment, SerializedNodes::SubtreesOfChildren));
#endif
        return;
    }
    fragment.clearWasParsedWithFastPath();
    if (fragment.hasChildNodes())
        fragment.removeChildren();

    HTMLDocumentParser::parseDocumentFragment(source, fragment, contextElement, parserContentPolicy, registry);
}

bool MarkupLayer::parseXMLFragment(const String& source, DocumentFragment& fragment, Element* contextElement, OptionSet<ParserContentPolicy> parserContentPolicy)
{
    return XMLDocumentParser::parseDocumentFragment(source, fragment, contextElement, parserContentPolicy);
}

// Fragment parsing for innerHTML, outerHTML, insertAdjacentHTML and createContextualFragment: the bodies that
// editing/markup.cpp had, unchanged.
namespace {

enum class DocumentFragmentMode : bool { New, ReuseForInnerOuterHTML };

ALWAYS_INLINE ExceptionOr<Ref<DocumentFragment>> createFragmentForMarkup(Element& contextElement, const String& markup, DocumentFragmentMode mode, OptionSet<ParserContentPolicy> parserContentPolicy, CustomElementRegistry* registry = nullptr, Element::CustomElementRegistryKind registryKind = Element::CustomElementRegistryKind::Window)
{
    Ref document = contextElement.hasTagName(templateTag) ? protect(contextElement.document())->ensureTemplateDocument() : contextElement.document();
    bool parseAsHTML = document->isHTMLDocument() || parserContentPolicy.contains(ParserContentPolicy::AlwaysParseAsHTML);
    auto fragment = mode == DocumentFragmentMode::New
        || !parseAsHTML
        ? DocumentFragment::create(document.get()) : document->documentFragmentForInnerOuterHTML();
    ASSERT(!fragment->hasChildNodes());

    if (registryKind == Element::CustomElementRegistryKind::Null)
        fragment->setUsesNullCustomElementRegistry();
    else
        fragment->clearUsesNullCustomElementRegistry();

    if (parseAsHTML) {
        fragment->parseHTML(markup, contextElement, parserContentPolicy, registry);
        return fragment;
    }

    bool wasValid = fragment->parseXML(markup, &contextElement, parserContentPolicy);
    if (!wasValid)
        return Exception { ExceptionCode::SyntaxError };
    return fragment;
}

Vector<Ref<HTMLElement>> collectElementsToRemoveFromFragment(ContainerNode& container)
{
    Vector<Ref<HTMLElement>> toRemove;
    for (Ref element : childrenOfType<HTMLElement>(container)) {
        if (isAnyOf<HTMLHtmlElement, HTMLHeadElement, HTMLBodyElement>(element))
            toRemove.append(WTF::move(element));
    }
    return toRemove;
}

void removeElementFromFragmentPreservingChildren(DocumentFragment& fragment, HTMLElement& element)
{
    RefPtr<Node> nextChild;
    for (RefPtr child = element.firstChild(); child; child = nextChild) {
        nextChild = child->nextSibling();
        element.removeChild(*child);
        fragment.insertBefore(*child, &element);
    }
    fragment.removeChild(element);
}

} // namespace

ExceptionOr<Ref<DocumentFragment>> MarkupLayer::createFragmentForInnerOuterHTML(Element& contextElement, const String& markup, OptionSet<ParserContentPolicy> parserContentPolicy, CustomElementRegistry* registry, Element::CustomElementRegistryKind registryKind)
{
    return createFragmentForMarkup(contextElement, markup, DocumentFragmentMode::ReuseForInnerOuterHTML, parserContentPolicy, registry, registryKind);
}

ExceptionOr<Ref<DocumentFragment>> MarkupLayer::createContextualFragment(Element& element, const String& markup, OptionSet<ParserContentPolicy> parserContentPolicy)
{
    Ref registryContainer = [&] -> Ref<Node> {
        if (RefPtr templateElement = dynamicDowncast<HTMLTemplateElement>(element))
            return templateElement->content();
        return element;
    }();
    auto registryKind = registryContainer->usesNullCustomElementRegistry() ? Element::CustomElementRegistryKind::Null : Element::CustomElementRegistryKind::Window;
    auto result = createFragmentForMarkup(element, markup, DocumentFragmentMode::New, parserContentPolicy, protect(CustomElementRegistry::registryForNodeOrTreeScope(registryContainer, protect(registryContainer->treeScope()))), registryKind);
    if (result.hasException())
        return result.releaseException();

    auto fragment = result.releaseReturnValue();

    // We need to pop <html> and <body> elements and remove <head> to
    // accommodate folks passing complete HTML documents to make the
    // child of an element.
    // Popping an <html> element brings what it held to the top, which may be the next ones to pop.
    for (auto toRemove = collectElementsToRemoveFromFragment(fragment); !toRemove.isEmpty(); toRemove = collectElementsToRemoveFromFragment(fragment)) {
        for (auto& element : toRemove)
            removeElementFromFragmentPreservingChildren(fragment, element);
    }

    return fragment;
}

// HTMLLinkElement::processInternalResourceLink: "indicatedElement is on a stack of open elements of an HTML
// parser whose associated Document is doc".
bool MarkupLayer::isOnStackOfOpenElements(const Document& document, Element& element)
{
    RefPtr parser = document.htmlDocumentParser();
    return parser && parser->isOnStackOfOpenElements(element);
}

// ProcessingInstruction::checkStyleSheet: the XML parser's parseAttributes, unchanged.
std::optional<HashMap<String, String>> MarkupLayer::parseProcessingInstructionAttributes(ResourceRequester& resourceRequester, const String& data)
{
    return parseAttributes(resourceRequester, data);
}

// Called by registerEngineDOMLayers() (page/EngineDOMLayers.cpp); replaces the no-op of DOMLayerRegistry.cpp.
void registerMarkupLayer()
{
    static NeverDestroyed<MarkupLayer> layer;
    DOMLayerRegistry::registerMarkupLayer(layer.get());
}

} // namespace WebCore

namespace WebCore {
bool MarkupLayer::tryFastParsingHTMLFragment(StringView source, Document& document, ContainerNode& container, Element& context, OptionSet<ParserContentPolicy> policy)
{
    return WebCore::tryFastParsingHTMLFragment(source, document, container, context, policy);
}
}

namespace WebCore {
unsigned MarkupLayer::maxCachedSetInnerHTMLStringSize()
{
    return WebCore::maxCachedSetInnerHTMLStringSize();
}
}
