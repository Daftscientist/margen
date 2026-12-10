/*
 * Copyright (C) 2009-2024 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "XMLDocumentParserScope.h"

#include "Document.h"
#include "ResourceRequester.h"
#include <wtf/NeverDestroyed.h>
#include "XMLDocumentParser.h"

namespace WebCore {

WeakPtr<ResourceRequester>& XMLDocumentParserScope::currentResourceRequester()
{
    static NeverDestroyed<WeakPtr<ResourceRequester>> currentResourceRequester;
    return currentResourceRequester;
}

#if ENABLE(XSLT)
XMLDocumentParserScope::XMLDocumentParserScope(ResourceRequester* resourceRequester)
    : XMLDocumentParserScope(resourceRequester, xmlGenericError, xmlStructuredError, xmlGenericErrorContext, xmlStructuredErrorContext)
{
}
#else
XMLDocumentParserScope::XMLDocumentParserScope(ResourceRequester* resourceRequester)
    : m_oldResourceRequester(currentResourceRequester())
{
    initializeXMLParser();
    m_oldEntityLoader = xmlGetExternalEntityLoader();
    currentResourceRequester() = resourceRequester;
    xmlSetExternalEntityLoader(WebCore::externalEntityLoader);
}
#endif // ENABLE(XSLT)

#if ENABLE(XSLT)
XMLDocumentParserScope::XMLDocumentParserScope(ResourceRequester* resourceRequester, xmlGenericErrorFunc genericErrorFunc, xmlStructuredErrorFunc structuredErrorFunc, void* genericErrorContext, void* structuredErrorContext)
    : m_oldResourceRequester(currentResourceRequester())
    , m_oldGenericErrorFunc(xmlGenericError)
    , m_oldStructuredErrorFunc(xmlStructuredError)
    , m_oldGenericErrorContext(xmlGenericErrorContext)
    , m_oldStructuredErrorContext(xmlStructuredErrorContext)
{
    initializeXMLParser();
    m_oldEntityLoader = xmlGetExternalEntityLoader();
    currentResourceRequester() = resourceRequester;
    xmlSetExternalEntityLoader(WebCore::externalEntityLoader);
    if (genericErrorFunc)
        xmlSetGenericErrorFunc(genericErrorContext, genericErrorFunc);
    if (structuredErrorFunc)
        xmlSetStructuredErrorFunc(structuredErrorContext ?: genericErrorContext, structuredErrorFunc);
}
#endif

XMLDocumentParserScope::~XMLDocumentParserScope()
{
    currentResourceRequester() = m_oldResourceRequester;
    xmlSetExternalEntityLoader(m_oldEntityLoader);
#if ENABLE(XSLT)
    xmlSetGenericErrorFunc(m_oldGenericErrorContext, m_oldGenericErrorFunc);
    xmlSetStructuredErrorFunc(m_oldStructuredErrorContext, m_oldStructuredErrorFunc);
#endif
}

}
