/*
 * (C) 1999-2003 Lars Knoll (knoll@kde.org)
 * (C) 2002-2003 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2002-2025 Apple Inc. All rights reserved.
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
#include "StyleRuleImport.h"

#include "MediaList.h"
#include "MediaQueryParserContext.h"
#include "StyleSheetContents.h"
#include <wtf/StdLibExtras.h>

namespace WebCore {
DEFINE_ALLOCATOR_WITH_HEAP_IDENTIFIER(StyleRuleImport);

Ref<StyleRuleImport> StyleRuleImport::create(const String& href, MQ::MediaQueryList&& mediaQueries, std::optional<CascadeLayerName>&& cascadeLayerName, SupportsCondition&& supportsCondition)
{
    return adoptRef(*new StyleRuleImport(href, WTF::move(mediaQueries), WTF::move(cascadeLayerName), WTF::move(supportsCondition)));
}

StyleRuleImport::StyleRuleImport(const String& href, MQ::MediaQueryList&& mediaQueries, std::optional<CascadeLayerName>&& cascadeLayerName, SupportsCondition&& supportsCondition)
    : StyleRuleBase(StyleRuleType::Import)
    , m_styleSheetClient(new ImportedStyleSheetClient(*this)) // makeUnique rejects types with ref()/deref()
    , m_strHref(href)
    , m_mediaQueries(WTF::move(mediaQueries))
    , m_cascadeLayerName(WTF::move(cascadeLayerName))
    , m_supportsCondition(WTF::move(supportsCondition))
{
}

void StyleRuleImport::cancelLoad()
{
    if (!isLoading())
        return;

    m_loading = false;
    if (m_parentStyleSheet)
        protect(m_parentStyleSheet)->checkLoaded();
}

StyleRuleImport::~StyleRuleImport()
{
    if (m_styleSheet)
        m_styleSheet->clearOwnerRule();
    if (m_fetch) {
        // Stop before the client member dies: the fetch's callback adapter holds a checked reference to it.
        m_fetch->stop();
        m_fetch = nullptr;
    }
}

void StyleRuleImport::importedSheetAvailable(const String& href, const URL& baseURL, ASCIILiteral charset, const CSSImportFetch& fetch)
{
    if (m_styleSheet)
        m_styleSheet->clearOwnerRule();

    CSSParserContext context = m_parentStyleSheet ? m_parentStyleSheet->parserContext() : HTMLStandardMode;
    context.charset = charset;
    if (!baseURL.isNull())
        context.baseURL = baseURL;

    m_styleSheet = StyleSheetContents::create(this, href, context);
    if ((m_parentStyleSheet && m_parentStyleSheet->loadedFromOpaqueSource() == LoadedFromOpaqueSource::Yes) || !fetch.isCORSSameOrigin())
        m_styleSheet->setAsLoadedFromOpaqueSource();

    bool sameOrigin = [&] {
        CheckedPtr client = m_parentStyleSheet ? m_parentStyleSheet->rootClient() : nullptr;
        return client && client->isSameOriginRequest(m_styleSheet->baseURL());
    }();
    bool parseSucceeded = protect(m_styleSheet)->parseAuthorStyleSheet(fetch, sameOrigin);

    m_loading = false;

    if (m_parentStyleSheet) {
        if (parseSucceeded)
            protect(m_parentStyleSheet)->notifyLoadedSheet(fetch);
        else
            m_parentStyleSheet->setLoadErrorOccured();
        protect(m_parentStyleSheet)->checkLoaded();
    }
}

bool StyleRuleImport::isLoading() const
{
    return m_loading || (m_styleSheet && m_styleSheet->isLoading());
}

void StyleRuleImport::requestStyleSheet()
{
    if (!m_parentStyleSheet)
        return;
    CheckedPtr client = m_parentStyleSheet->rootClient();
    if (!client)
        return;
    // Silent when the owner or its document host is gone, before URL resolution and the cycle check.
    if (!client->canRequestImports())
        return;

    URL absURL;
    if (!m_parentStyleSheet->baseURL().isNull())
        // use parent styleheet's URL as the base URL
        absURL = URL(m_parentStyleSheet->baseURL(), m_strHref);
    else
        absURL = client->completeURLForImport(m_strHref);

    // Check for a cycle in our import chain.  If we encounter a stylesheet
    // in our parent chain with the same URL, then just bail.
    RefPtr rootSheet = m_parentStyleSheet;
    for (RefPtr sheet = m_parentStyleSheet; sheet; sheet = sheet->parentStyleSheet()) {
        if (equalIgnoringFragmentIdentifier(absURL, sheet->baseURL())
            || equalIgnoringFragmentIdentifier(absURL, client->completeURLForImport(sheet->originalURL())))
            return;
        rootSheet = sheet;
    }

    // The previous fetch is stopped by the request, after it is constructed, where the old code removed its client.
    CSSImportRequest request { String(m_parentStyleSheet->charset()), m_parentStyleSheet->isUserStyleSheet(), m_parentStyleSheet->loadedFromOpaqueSource() };
    m_fetch = client->requestImport(WTF::move(absURL), request, *m_styleSheetClient, m_fetch.get());
    if (m_fetch) {
        // if the import rule is issued dynamically, the sheet may be
        // removed from the pending sheet count, so let the doc know
        // the sheet being imported is pending.
        if (m_parentStyleSheet && m_parentStyleSheet->loadCompleted() && rootSheet == m_parentStyleSheet)
            protect(m_parentStyleSheet)->startLoadingDynamicSheet();
        m_loading = true;
        // Registers the client; a cache hit calls importedSheetAvailable() right away.
        protect(m_fetch)->start();
    } else if (m_parentStyleSheet) {
        m_parentStyleSheet->setLoadErrorOccured();
        protect(m_parentStyleSheet)->checkLoaded();
    }
}

} // namespace WebCore
