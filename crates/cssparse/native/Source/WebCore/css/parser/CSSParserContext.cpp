/*
 * Copyright (C) 2018-2023 Apple Inc. All rights reserved.
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "CSSParserContext.h"

#include "CSSPropertyNames.h"
#include "CSSValuePool.h"
#include "Settings.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

const CSSParserContext& strictCSSParserContext()
{
    static MainThreadNeverDestroyed<CSSParserContext> strictContext(HTMLStandardMode);
    return strictContext;
}

CSSParserContext makeCSSParserContext(const Settings& settings)
{
    // The keyword, colour and small-number values the parser hands out live in the static value pool. A style sheet can be
    // parsed before anything else exists, and a released keyword value would be freed, so the pool is made here.
    StaticCSSValuePool::init();
    CSSParserContext result;
    result.mode = HTMLStandardMode;
    result.useSystemAppearance = settings.useSystemAppearance();
    result.counterStyleAtRuleImageSymbolsEnabled = settings.cssCounterStyleAtRuleImageSymbolsEnabled();
    result.springTimingFunctionEnabled = settings.springTimingFunctionEnabled();
#if HAVE(CORE_ANIMATION_SEPARATED_LAYERS)
    result.cssTransformStyleSeparatedEnabled = settings.cssTransformStyleSeparatedEnabled();
#endif
    result.gridLanesEnabled = settings.gridLanesEnabled();
    result.cssAppearanceBaseEnabled = settings.cssAppearanceBaseEnabled();
    result.cssPaintingAPIEnabled = settings.cssPaintingAPIEnabled();
    result.cssTextDecorationLineErrorValues = settings.cssTextDecorationLineErrorValues();
    result.cssWordBreakAutoPhraseEnabled = settings.cssWordBreakAutoPhraseEnabled();
    result.popoverAttributeEnabled = settings.popoverAttributeEnabled();
    result.cssTextWrapPrettyEnabled = settings.cssTextWrapPrettyEnabled();
#if ENABLE(SERVICE_CONTROLS)
    result.imageControlsEnabled = settings.imageControlsEnabled();
#endif
    result.colorLayersEnabled = settings.cssColorLayersEnabled();
    result.cssPickerPseudoElementEnabled = settings.cssPickerPseudoElementEnabled();
    result.targetTextPseudoElementEnabled = settings.targetTextPseudoElementEnabled();
    result.htmlEnhancedSelectEnabled = settings.htmlEnhancedSelectEnabled();
    result.cssRandomFunctionEnabled = settings.cssRandomFunctionEnabled();
    result.cssRandomItemFunctionEnabled = settings.cssRandomItemFunctionEnabled();
    result.cssRubyDisplayTypesEnabled = settings.cssRubyDisplayTypesInAuthorStylesEnabled();
    result.cssTreeCountingFunctionsEnabled = settings.cssTreeCountingFunctionsEnabled();
    result.cssURLModifiersEnabled = settings.cssURLModifiersEnabled();
    result.cssURLIntegrityModifierEnabled = settings.cssURLIntegrityModifierEnabled();
    result.cssAxisRelativePositionKeywordsEnabled = settings.cssAxisRelativePositionKeywordsEnabled();
    result.cssDynamicRangeLimitMixEnabled = settings.cssDynamicRangeLimitMixEnabled();
    result.cssConstrainedDynamicRangeLimitEnabled = settings.cssConstrainedDynamicRangeLimitEnabled();
    result.cssTextTransformMathAutoEnabled = settings.cssTextTransformMathAutoEnabled();
    result.cssFontSynthesisStyleObliqueOnlyEnabled = settings.cssFontSynthesisStyleObliqueOnlyEnabled();
    result.cssInternalAutoBaseParsingEnabled = settings.cssInternalAutoBaseParsingEnabled();
    result.cssMathDepthEnabled = settings.cssMathDepthEnabled();
    result.openPseudoClassEnabled = settings.openPseudoClassEnabled();
    result.cssAttrSubstitutionFunctionEnabled = settings.cssAttrSubstitutionFunctionEnabled();
    result.cssScrollStateContainerQueriesEnabled = settings.cssScrollStateContainerQueriesEnabled();
    result.cssCalcMixEnabled = settings.cssCalcMixEnabled();
    result.cssIdentFunctionEnabled = settings.cssIdentFunctionEnabled();
    result.cssIfFunctionEnabled = settings.cssIfFunctionEnabled();
    result.propertySettings = CSSPropertySettings { settings };
    return result;
}

// The context of CSS that belongs to no document, and what every other context without one starts from: a new Settings object
// holds Margen's settings (SettingsProfile.cpp), so that CSS means the same here as in a document.
static const CSSParserContext& contextWithoutDocument()
{
    static NeverDestroyed<const CSSParserContext> context { makeCSSParserContext(Settings::create()) };
    return context;
}

static void NODELETE applyUASheetBehaviorsToContext(CSSParserContext& context)
{
    // FIXME: We should turn all of the features on from their WebCore Settings defaults.
    context.cssAppearanceBaseEnabled = true;
    context.cssRubyDisplayTypesEnabled = true;
    context.cssTextTransformMathAutoEnabled = true;
    context.popoverAttributeEnabled = true;
    context.propertySettings.cssInputSecurityEnabled = true;
    context.propertySettings.supportHDRDisplayEnabled = true;
    context.propertySettings.cssFieldSizingEnabled = true;
    context.cssMathDepthEnabled = true;
    context.propertySettings.cssMathDepthEnabled = true;
#if HAVE(CORE_MATERIAL)
    context.propertySettings.useSystemAppearance = true;
#endif
    context.propertySettings.cssAnchorPositioningEnabled = true;
    context.cssInternalAutoBaseParsingEnabled = true;
    context.htmlEnhancedSelectEnabled = true;
}

CSSParserContext::CSSParserContext(CSSParserMode mode, const URL& baseURL)
    : CSSParserContext(contextWithoutDocument())
{
    this->baseURL = baseURL;
    this->mode = mode;
    if (isUASheetBehavior(mode))
        applyUASheetBehaviorsToContext(*this);
}

void add(Hasher& hasher, const CSSParserContext& context)
{
    auto bits = WTF::packBools(
        context.isHTMLDocument,
        context.hasDocumentSecurityOrigin,
        static_cast<bool>(context.loadedFromOpaqueSource),
        context.useSystemAppearance,
        context.shouldIgnoreImportRules,
        context.counterStyleAtRuleImageSymbolsEnabled,
        context.springTimingFunctionEnabled,
#if HAVE(CORE_ANIMATION_SEPARATED_LAYERS)
        context.cssTransformStyleSeparatedEnabled,
#endif
        context.gridLanesEnabled,
        context.cssAppearanceBaseEnabled,
        context.cssPaintingAPIEnabled,
        context.cssWordBreakAutoPhraseEnabled,
        context.popoverAttributeEnabled,
        context.cssTextWrapPrettyEnabled,
#if ENABLE(SERVICE_CONTROLS)
        context.imageControlsEnabled,
#endif
        context.colorLayersEnabled,
        context.cssPickerPseudoElementEnabled,
        context.targetTextPseudoElementEnabled,
        context.htmlEnhancedSelectEnabled,
        context.cssRandomFunctionEnabled,
        context.cssRandomItemFunctionEnabled,
        context.cssRubyDisplayTypesEnabled,
        context.cssTreeCountingFunctionsEnabled,
        context.cssURLModifiersEnabled,
        context.cssURLIntegrityModifierEnabled,
        context.cssAxisRelativePositionKeywordsEnabled,
        context.cssDynamicRangeLimitMixEnabled,
        context.cssConstrainedDynamicRangeLimitEnabled,
        context.cssTextDecorationLineErrorValues,
        context.cssTextTransformMathAutoEnabled,
        context.cssFontSynthesisStyleObliqueOnlyEnabled,
        context.cssInternalAutoBaseParsingEnabled,
        context.webkitMediaTextTrackDisplayQuirkEnabled,
        context.cssMathDepthEnabled,
        context.openPseudoClassEnabled,
        context.cssAttrSubstitutionFunctionEnabled,
        context.cssScrollStateContainerQueriesEnabled,
        context.cssCalcMixEnabled,
        context.cssIdentFunctionEnabled,
        context.cssIfFunctionEnabled,
        context.legacyFontFaceAttributeMode
    );
    add(hasher, context.baseURL, context.charset, context.propertySettings, context.mode, context.enclosingRuleType, bits);
}

void CSSParserContext::setUASheetMode()
{
    mode = UASheetMode;
    applyUASheetBehaviorsToContext(*this);
}

} // namespace WebCore
