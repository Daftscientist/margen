/*
 * (C) 1999-2003 Lars Knoll (knoll@kde.org)
 * (C) 2002-2003 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2002-2022 Apple Inc. All rights reserved.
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

#pragma once

#include <WebCore/MediaQuery.h>
#include <WebCore/StyleRule.h>
#include <WebCore/StyleSheetContentsClient.h>
#include <memory>
#include <wtf/CheckedPtr.h>
#include <wtf/TypeCasts.h>

namespace WebCore {

class StyleSheetContents;

DECLARE_ALLOCATOR_WITH_HEAP_IDENTIFIER(StyleRuleImport);
class StyleRuleImport final : public StyleRuleBase, public CanMakeWeakPtr<StyleRuleImport> {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED_WITH_HEAP_IDENTIFIER(StyleRuleImport, StyleRuleImport);
public:
    struct SupportsCondition {
        String text;
        bool conditionMatches { true };
    };

    static Ref<StyleRuleImport> NODELETE create(const String& href, MQ::MediaQueryList&&, std::optional<CascadeLayerName>&&, SupportsCondition&&);
    ~StyleRuleImport();

    Ref<StyleRuleImport> copy() const { RELEASE_ASSERT_NOT_REACHED(); }

    StyleSheetContents* parentStyleSheet() const { return m_parentStyleSheet; }
    void setParentStyleSheet(StyleSheetContents* sheet) { ASSERT(sheet); m_parentStyleSheet = sheet; }
    void clearParentStyleSheet() { m_parentStyleSheet = nullptr; }
    void cancelLoad();

    String href() const { return m_strHref; }
    StyleSheetContents* styleSheet() const { return m_styleSheet.get(); }

    bool NODELETE isLoading() const;
    
    const MQ::MediaQueryList& mediaQueries() const LIFETIME_BOUND { return m_mediaQueries; }
    void setMediaQueries(MQ::MediaQueryList&& queries) { m_mediaQueries = WTF::move(queries); }

    void requestStyleSheet();
    const CSSImportFetch* importFetch() const { return m_fetch.get(); }

    const std::optional<CascadeLayerName>& cascadeLayerName() const LIFETIME_BOUND { return m_cascadeLayerName; }
    const String& supportsText() const LIFETIME_BOUND { return m_supportsCondition.text; }
    bool supportsMatches() const { return m_supportsCondition.conditionMatches; }

private:
    // NOTE: The CSSImportFetchClient is a separately allocated member instead of a base class, to avoid adding a
    // vptr to StyleRuleImport and because a checked-pointer target must be fast-malloc allocated with its own delete.
    // StyleRuleBase frees its subclasses without calling their delete operators.
    class ImportedStyleSheetClient final : public CSSImportFetchClient, public CanMakeCheckedPtr<ImportedStyleSheetClient> {
        WTF_DEPRECATED_MAKE_FAST_ALLOCATED(ImportedStyleSheetClient);
        WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(ImportedStyleSheetClient);
    public:
        OVERRIDE_ABSTRACT_CAN_MAKE_CHECKEDPTR(CanMakeCheckedPtr<ImportedStyleSheetClient>);
        explicit ImportedStyleSheetClient(StyleRuleImport& ownerRule)
            : m_ownerRule(ownerRule)
        { }
        virtual ~ImportedStyleSheetClient() = default;
        void importedSheetAvailable(const String& href, const URL& baseURL, ASCIILiteral charset, const CSSImportFetch& fetch) final
        {
            m_ownerRule->importedSheetAvailable(href, baseURL, charset, fetch);
        }

        // AbstractRefCounted.
        void ref() const final { m_ownerRule->ref(); }
        void deref() const final { m_ownerRule->deref(); }

    private:
        WeakRef<StyleRuleImport> m_ownerRule;
    };

    void importedSheetAvailable(const String& href, const URL& baseURL, ASCIILiteral charset, const CSSImportFetch&);
    friend class ImportedStyleSheetClient;

    StyleRuleImport(const String& href, MQ::MediaQueryList&&, std::optional<CascadeLayerName>&&, SupportsCondition&&);

    StyleSheetContents* m_parentStyleSheet { nullptr };

    const std::unique_ptr<ImportedStyleSheetClient> m_styleSheetClient;
    String m_strHref;
    MQ::MediaQueryList m_mediaQueries;
    RefPtr<StyleSheetContents> m_styleSheet;
    std::optional<CascadeLayerName> m_cascadeLayerName;
    RefPtr<CSSImportFetch> m_fetch;
    bool m_loading { false };
    SupportsCondition m_supportsCondition;
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_BEGIN(WebCore::StyleRuleImport)
    static bool isType(const WebCore::StyleRuleBase& rule) { return rule.isImportRule(); }
SPECIALIZE_TYPE_TRAITS_END()
