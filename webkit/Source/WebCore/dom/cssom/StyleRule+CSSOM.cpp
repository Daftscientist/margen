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

#include "config.h"
#include "StyleRule.h"
#include "StyleRuleVisitDerived.h"

#include "CSSContainerRule.h"
#include "CSSCounterStyleRule.h"
#include "CSSFontFaceRule.h"
#include "CSSFontFeatureValuesRule.h"
#include "CSSFontPaletteValuesRule.h"
#include "CSSFunctionDeclarations.h"
#include "CSSFunctionRule.h"
#include "CSSGroupingRule.h"
#include "CSSImportRule.h"
#include "CSSKeyframeRule.h"
#include "CSSKeyframesRule.h"
#include "CSSLayerBlockRule.h"
#include "CSSLayerStatementRule.h"
#include "CSSMediaRule.h"
#include "CSSNamespaceRule.h"
#include "CSSNestedDeclarations.h"
#include "CSSPageRule.h"
#include "CSSPositionTryRule.h"
#include "CSSPropertyRule.h"
#include "CSSScopeRule.h"
#include "CSSSerializationContext.h"
#include "CSSStartingStyleRule.h"
#include "CSSStyleRule.h"
#include "CSSStyleSheet.h"
#include "CSSSupportsRule.h"
#include "CSSViewTransitionRule.h"
#include "MediaList.h"
#include "MutableStyleProperties.h"
#include "StyleProperties.h"
#include "StylePropertiesInlines.h"
#include "StyleRuleFunction.h"
#include "StyleRuleImport.h"
#include "StyleSheetContents.h"

namespace WebCore {

Ref<CSSRule> StyleRuleBase::createCSSOMWrapper(CSSStyleSheet* parentSheet, CSSRule* parentRule) const
{
    // FIXME: const_cast is required here because a wrapper for a style rule can be used to *modify* the style rule's selector; use of const in the style system is thus inaccurate.
    auto wrapper = const_cast<StyleRuleBase&>(*this).visitDerived(WTF::makeVisitor(
        [&](StyleRule& rule) -> Ref<CSSRule> {
            return CSSStyleRule::create(rule, parentSheet);
        },
        [&](StyleRuleWithNesting& rule) -> Ref<CSSRule> {
            return CSSStyleRule::create(rule, parentSheet);
        },
        [&](StyleRuleNestedDeclarations& rule) -> Ref<CSSRule> {
            return CSSNestedDeclarations::create(rule, parentSheet);
        },
        [&](StyleRulePage& rule) -> Ref<CSSRule> {
            return CSSPageRule::create(rule, parentSheet);
        },
        [&](StyleRuleFontFace& rule) -> Ref<CSSRule> {
            return CSSFontFaceRule::create(rule, parentSheet);
        },
        [&](StyleRuleFontFeatureValues& rule) -> Ref<CSSRule> {
            return CSSFontFeatureValuesRule::create(rule, parentSheet);
        },
        [&](StyleRuleFontFeatureValuesBlock& rule) -> Ref<CSSRule> {
            return CSSFontFeatureValuesBlockRule::create(rule, parentSheet);
        },
        [&](StyleRuleFontPaletteValues& rule) -> Ref<CSSRule> {
            return CSSFontPaletteValuesRule::create(rule, parentSheet);
        },
        [&](StyleRuleMedia& rule) -> Ref<CSSRule> {
            return CSSMediaRule::create(rule, parentSheet);
        },
        [&](StyleRuleSupports& rule) -> Ref<CSSRule> {
            return CSSSupportsRule::create(rule, parentSheet);
        },
        [&](StyleRuleImport& rule) -> Ref<CSSRule> {
            return CSSImportRule::create(rule, parentSheet);
        },
        [&](StyleRuleKeyframes& rule) -> Ref<CSSRule> {
            return CSSKeyframesRule::create(rule, parentSheet);
        },
        [&](StyleRuleNamespace& rule) -> Ref<CSSRule> {
            return CSSNamespaceRule::create(rule, parentSheet);
        },
        [&](StyleRuleCounterStyle& rule) -> Ref<CSSRule> {
            return CSSCounterStyleRule::create(rule, parentSheet);
        },
        [&](StyleRuleLayer& rule) -> Ref<CSSRule> {
            if (rule.isStatement())
                return CSSLayerStatementRule::create(rule, parentSheet);
            return CSSLayerBlockRule::create(rule, parentSheet);
        },
        [&](StyleRuleContainer& rule) -> Ref<CSSRule> {
            return CSSContainerRule::create(rule, parentSheet);
        },
        [&](StyleRuleProperty& rule) -> Ref<CSSRule> {
            return CSSPropertyRule::create(rule, parentSheet);
        },
        [&](StyleRuleScope& rule) -> Ref<CSSRule> {
            return CSSScopeRule::create(rule, parentSheet);
        },
        [&](StyleRuleStartingStyle& rule) -> Ref<CSSRule> {
            return CSSStartingStyleRule::create(rule, parentSheet);
        },
        [&](StyleRuleViewTransition& rule) -> Ref<CSSRule> {
            return CSSViewTransitionRule::create(rule, parentSheet);
        },
        [&](StyleRulePositionTry& rule) -> Ref<CSSRule> {
            return CSSPositionTryRule::create(rule, parentSheet);
        },
        [&](StyleRuleFunction& rule) -> Ref<CSSRule> {
            return CSSFunctionRule::create(rule, parentSheet);
        },
        [&](StyleRuleFunctionDeclarations& rule) -> Ref<CSSRule> {
            return CSSFunctionDeclarations::create(rule, parentSheet);
        },
        [](StyleRuleCharset&) -> Ref<CSSRule> {
            RELEASE_ASSERT_NOT_REACHED();
        },
        [](StyleRuleKeyframe&) -> Ref<CSSRule> {
            RELEASE_ASSERT_NOT_REACHED();
        }
    ));
    if (parentRule)
        wrapper->setParentRule(parentRule);
    return wrapper;
}

Ref<CSSRule> StyleRuleBase::createCSSOMWrapper(CSSStyleSheet& parentSheet) const
{
    return createCSSOMWrapper(&parentSheet, nullptr);
}

Ref<CSSRule> StyleRuleBase::createCSSOMWrapper() const
{
    return createCSSOMWrapper(nullptr, nullptr);
}

Ref<CSSRule> StyleRuleBase::createCSSOMWrapper(CSSGroupingRule& parentRule) const
{
    return createCSSOMWrapper(nullptr, &parentRule);
}

Ref<CSSRule> StyleRuleBase::createCSSOMWrapper(CSSStyleRule& parentRule) const
{
    return createCSSOMWrapper(nullptr, &parentRule);
}


void StyleRuleBase::operator delete(StyleRuleBase* rule, std::destroying_delete_t)
{
    rule->visitDerived([]<typename RuleType> (RuleType& rule) {
        std::destroy_at(&rule);
        RuleType::freeAfterDestruction(&rule);
    });
}

Ref<StyleRuleBase> StyleRuleBase::copy() const
{
    return visitDerived([]<typename RuleType> (RuleType& rule) -> Ref<StyleRuleBase> {
        // Check at compile time for a mistake where this function would call itself, leading to infinite recursion.
        // We can do this with the types of pointers to member functions because they includes the type of the class.
        static_assert(!std::is_same_v<decltype(&RuleType::copy), decltype(&StyleRuleBase::copy)>);
        return rule.copy();
    });
}

String StyleRuleBase::debugDescription() const
{
    return visitDerived([]<typename RuleType> (const RuleType& rule) -> String {
        // FIXME: implement debugDescription() for all classes which inherit StyleRuleBase.
        if constexpr (std::is_same_v<decltype(&RuleType::debugDescription), decltype(&StyleRuleBase::debugDescription)>)
            return "StyleRuleBase"_s;
        return rule.debugDescription();
    });
}

void StyleRuleBase::invalidateResolvedSelectorListRecursively()
{
    visitDerived(WTF::makeVisitor(
        [](StyleRuleWithNesting& rule) {
            rule.adoptSelectorList({ });
            for (auto& child : rule.nestedRules())
                child->invalidateResolvedSelectorListRecursively();
        },
        [&](StyleRuleNestedDeclarations& rule) {
            rule.adoptSelectorList({ });
        },
        [&](StyleRuleScope& rule) {
            rule.setScopeStart({ });
            rule.setScopeEnd({ });
            for (auto& child : rule.childRules())
                child->invalidateResolvedSelectorListRecursively();
        },
        [&](const auto& rule) {
            using ItemType = std::decay_t<decltype(rule)>;
            if constexpr (std::is_base_of_v<StyleRuleGroup, ItemType>) {
                for (auto& child : rule.childRules())
                    child->invalidateResolvedSelectorListRecursively();
            }
        }
        ));
}

} // namespace WebCore
