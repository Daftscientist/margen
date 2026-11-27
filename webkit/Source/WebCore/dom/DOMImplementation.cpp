/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2001 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2004, 2005, 2006, 2007, 2008 Apple Inc. All rights reserved.
 * Copyright (C) 2006 Samuel Weinig (sam@webkit.org)
 * Copyright (C) 2008, 2009 Torch Mobile Inc. All rights reserved. (http://www.torchmobile.com/)
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "config.h"
#include "DOMImplementation.h"
#include "DocumentServicesProvider.h"

#include "CSSStyleSheet.h"
#include "ContentType.h"
#include "DeprecatedGlobalSettings.h"
#include "DocumentType.h"
#include "Element.h"
#include "HTMLBodyElement.h"
#include "HTMLDocument.h"
#include "HTMLHeadElement.h"
#include "HTMLHtmlElement.h"
#include "HTMLTitleElement.h"
#include "Image.h"
#include "ImageDocument.h"
#include "MIMETypeRegistry.h"
#include "MediaQueryParser.h"
#include "NameValidation.h"
#include "ParserContentPolicy.h"
#include "SVGDocument.h"
#include "SVGNames.h"
#include "SecurityOrigin.h"
#include "SecurityOriginPolicy.h"
#include "Settings.h"
#include "StyleSheetContents.h"
#include "Text.h"
#include "TextDocument.h"
#include "XMLDocument.h"
#include <wtf/StdLibExtras.h>
#include <wtf/TZoneMallocInlines.h>

#if ENABLE(MODEL_ELEMENT)
#include "ModelDocument.h"
#endif
#if ENABLE(VIDEO)
#include "MediaDocument.h"
#endif

namespace WebCore {

using namespace HTMLNames;

WTF_MAKE_TZONE_ALLOCATED_IMPL(DOMImplementation);

DOMImplementation::DOMImplementation(Document& document)
    : m_document(document)
{
}

ExceptionOr<Ref<DocumentType>> DOMImplementation::createDocumentType(const AtomString& qualifiedName, const String& publicId, const String& systemId)
{
    if (!NameValidation::isValidDoctypeName(qualifiedName))
        return Exception { ExceptionCode::InvalidCharacterError, makeString("Invalid doctype name: '"_s, qualifiedName, '\'') };
    return DocumentType::create(protect(document()), qualifiedName, publicId, systemId);
}

static inline Ref<XMLDocument> createXMLDocument(const String& namespaceURI, const Settings& settings)
{
    RefPtr<XMLDocument> document;
    if (namespaceURI == SVGNames::svgNamespaceURI)
        document = SVGDocument::create(nullptr, settings, URL());
    else if (namespaceURI == HTMLNames::xhtmlNamespaceURI)
        document = XMLDocument::createXHTML(XMLDocument::HostConstruction { }, nullptr, settings, URL());
    else
        document = XMLDocument::create(XMLDocument::HostConstruction { }, nullptr, settings, URL());
    document->setParserContentPolicy({ ParserContentPolicy::AllowScriptingContent });
    return document.releaseNonNull();
}

ExceptionOr<Ref<XMLDocument>> DOMImplementation::createDocument(const AtomString& namespaceURI, const AtomString& qualifiedName, DocumentType* documentType)
{
    Ref thisDocument = m_document.get();
    Ref document = createXMLDocument(namespaceURI, thisDocument->settings());
    document->setParserContentPolicy({ ParserContentPolicy::AllowScriptingContent });
    document->setContextDocument(thisDocument->contextDocument());
    document->setSecurityOriginPolicy(thisDocument->securityOriginPolicy());

    RefPtr<Element> documentElement;
    if (!qualifiedName.isEmpty()) {
        ASSERT(!document->windowServices()); // If domWindow is not null, createElementNS could find CustomElementRegistry and arbitrary scripts.
        auto result = document->createElementNS(namespaceURI, qualifiedName);
        if (result.hasException())
            return result.releaseException();
        documentElement = result.releaseReturnValue();
    }

    if (documentType)
        document->appendChild(*documentType);
    if (documentElement)
        document->appendChild(*documentElement);

    return document;
}

Ref<CSSStyleSheet> DOMImplementation::createCSSStyleSheet(const String&, const String& media)
{
    // FIXME: Title should be set.
    // FIXME: Media could have wrong syntax, in which case we should generate an exception.
    auto sheet = CSSStyleSheet::create(StyleSheetContents::create());
    sheet->setMediaQueries(MQ::MediaQueryParser::parse(media, strictCSSParserContext()));
    return sheet;
}

Ref<HTMLDocument> DOMImplementation::createHTMLDocument(String&& title)
{
    Ref thisDocument = m_document.get();
    Ref document = HTMLDocument::create(nullptr, thisDocument->settings(), URL(), { });
    document->setParserContentPolicy({ ParserContentPolicy::AllowScriptingContent });

    Ref htmlElement = HTMLHtmlElement::create(document);
    Ref headElement = HTMLHeadElement::create(document);
    htmlElement->appendChild(headElement);

    if (!title.isNull()) {
        Ref titleElement = HTMLTitleElement::create(titleTag, document);
        titleElement->appendChild(document->createTextNode(WTF::move(title)));
        headElement->appendChild(titleElement);
    }

    htmlElement->appendChild(HTMLBodyElement::create(document));

    document->appendChild(DocumentType::create(document, "html"_s, emptyString(), emptyString()));
    document->appendChild(htmlElement);

    document->setContextDocument(thisDocument->contextDocument());
    document->setSecurityOriginPolicy(thisDocument->securityOriginPolicy());
    return document;
}

Ref<Document> DOMImplementation::createDocument(const String& contentType, LocalFrame* frame, const Settings& settings, const URL& url, std::optional<ScriptExecutionContextIdentifier> identifier)
{
    return createDocument(XMLDocument::HostConstruction { }, contentType, DocumentServicesProvider::current().hostForFrame(frame), settings, url, identifier);
}

static DocumentKind documentKindForMIMEType(const String& contentType, DocumentHost* host, const Settings& settings)
{
    if (equalLettersIgnoringASCIICase(contentType, "text/html"_s))
        return DocumentKind::HTML;
    if (equalLettersIgnoringASCIICase(contentType, "application/xhtml+xml"_s))
        return DocumentKind::XHTML;
    if (equalLettersIgnoringASCIICase(contentType, "text/plain"_s))
        return DocumentKind::Text;
#if ENABLE(PDFJS)
    if (host && settings.pdfJSViewerEnabled() && MIMETypeRegistry::isPDFMIMEType(contentType))
        return DocumentKind::PDFJS;
#endif
    bool isImage = MIMETypeRegistry::isSupportedImageMIMEType(contentType);
    if (host && isImage && !MIMETypeRegistry::isPDFMIMEType(contentType))
        return DocumentKind::Image;
    if (host && !host->isMainFrame() && MIMETypeRegistry::isPDFMIMEType(contentType) && settings.useImageDocumentForSubframePDF())
        return DocumentKind::Image;
#if ENABLE(VIDEO)
    if (MIMETypeRegistry::isSupportedMediaMIMEType(contentType))
        return DocumentKind::Media;
#endif
#if ENABLE(MODEL_ELEMENT)
    if (MIMETypeRegistry::isUSDMIMEType(contentType) && DeprecatedGlobalSettings::modelDocumentEnabled())
        return DocumentKind::Model;
#endif
    if (host && isImage)
        return DocumentKind::Image;
    if (MIMETypeRegistry::isTextMIMEType(contentType))
        return DocumentKind::Text;
    if (equalLettersIgnoringASCIICase(contentType, "image/svg+xml"_s))
        return DocumentKind::SVG;
    if (MIMETypeRegistry::isXMLMIMEType(contentType))
        return DocumentKind::XML;
    return DocumentKind::HTML;
}

Ref<Document> DOMImplementation::createDocument(XMLDocument::HostConstruction tag, const String& contentType, DocumentHost* host, const Settings& settings, const URL& url, std::optional<ScriptExecutionContextIdentifier> documentIdentifier)
{
    auto kind = documentKindForMIMEType(contentType, host, settings);
    if (host)
        return host->createDocumentForMIMEType(kind, contentType, settings, url, documentIdentifier);

    switch (kind) {
    case DocumentKind::HTML:
        return HTMLDocument::create(nullptr, settings, url, documentIdentifier);
    case DocumentKind::XHTML:
        return XMLDocument::createXHTML(tag, nullptr, settings, url);
    case DocumentKind::Text:
        return TextDocument::create(nullptr, settings, url, documentIdentifier);
#if ENABLE(VIDEO)
    case DocumentKind::Media:
        return MediaDocument::create(nullptr, settings, url);
#endif
#if ENABLE(MODEL_ELEMENT)
    case DocumentKind::Model:
        return ModelDocument::create(nullptr, settings, url);
#endif
    case DocumentKind::SVG:
        return SVGDocument::create(nullptr, settings, url);
    case DocumentKind::XML: {
        auto document = XMLDocument::create(tag, nullptr, settings, url);
        document->overrideMIMEType(contentType);
        return document;
    }
    default:
        RELEASE_ASSERT_NOT_REACHED();
    }
}

}
