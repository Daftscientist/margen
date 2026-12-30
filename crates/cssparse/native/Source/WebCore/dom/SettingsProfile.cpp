// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The one list of the settings in which Margen differs from WebCore's own defaults (webkit/Source/WebCore/page/Settings.yaml
// and webkit/Source/WTF/Scripts/Preferences/UnifiedWebPreferences.yaml, "defaultValue: WebCore"). A document needs nothing
// around it to have these features: no script engine, no network and no browser window. What needs one of those is off here,
// and a host that supplies it turns it on for its pages (Engine.cpp in webkit/Source/Margen does, for the whole engine).
//
// The rules, and the reason for each setting that is off, are in docs/DECISIONS.md, "One settings profile". What a feature
// that is on still lacks in layout or painting is in docs/STUBS.md, "CSS feature flags".

#include "config.h"
#include "SettingsProfile.h"

#include "Settings.h"

namespace WebCore {

// What a WebKit browser has on. WebCore's defaults leave these off, because each browser sets them itself.
static void applyBrowserDefaults(SettingsValues& settings)
{
    // Form controls.
    settings.dateTimeInputsEditableComponentsEnabled = true;
    settings.directoryUploadEnabled = true;
    settings.inputTypeColorEnabled = true;
    settings.inputTypeDateEnabled = true;
    settings.inputTypeDateTimeLocalEnabled = true;
    settings.inputTypeMonthEnabled = true;
    settings.inputTypeTimeEnabled = true;
    settings.inputTypeWeekEnabled = true;
    settings.interactiveFormValidationEnabled = true;
    settings.textAreasAreResizable = true;

    // DataTransfer.items.
    settings.dataTransferItemsEnabled = true;

    // Images and links.
    settings.downloadAttributeEnabled = true;
    settings.lazyIframeLoadingEnabled = true;
    settings.lazyImageLoadingEnabled = true;
    settings.loadsImagesAutomatically = true;

    // Text and MathML.
    settings.coreMathMLEnabled = true;
    settings.cssFontVariantEmojiEnabled = true;
    settings.cssTextTransformMathAutoEnabled = true;

    // The font families that `cursive` and `fantasy` stand for. When they are not installed, or not in the program's font set,
    // the font backend chooses. The other generic families are always the font backend's choice.
    settings.fontGenericFamilies.setCursiveFontFamily("Comic Sans MS"_s, USCRIPT_COMMON);
    settings.fontGenericFamilies.setFantasyFontFamily("Impact"_s, USCRIPT_COMMON);
}

// Features of the HTML, DOM and SVG standards that WebKit has, and turns on for some systems only or not yet.
static void applyMarkupFeatures(SettingsValues& settings)
{
    // Element.currentCSSZoom (CSSOM View).
    settings.enableElementCurrentCSSZoom = true;
    settings.enterKeyHintEnabled = true;
    // <input type=color> takes any CSS colour as its value, and has the attributes `alpha` and `colorspace`.
    settings.inputTypeColorEnhancementsEnabled = true;
    settings.moveBeforeEnabled = true;
    // Without it, popover="hint" is a manual popover.
    settings.popoverHintEnabled = true;
    settings.selectShowPickerEnabled = true;
    // Filters, paint servers, markers and clip paths in another SVG file or a data: address.
    settings.svgExternalResourcesEnabled = true;
}

// CSS that WebKit ships switched off. A feature is on when its parser and its computed value are complete for what it accepts.
static void applyCSSFeatures(SettingsValues& settings)
{
    // Text (CSS Text 4, CSS Fonts 4, CSS Ruby).
    settings.cssFontFaceMetricOverrideDescriptorsEnabled = true; // ascent-override, descent-override, line-gap-override
    settings.cssFontSynthesisStyleObliqueOnlyEnabled = true;
    settings.cssRubyDisplayTypesInAuthorStylesEnabled = true; // display: ruby, ruby-base, ruby-text and the two-keyword forms
    settings.cssTextGroupAlignEnabled = true;
    settings.cssTextJustifyEnabled = true;
    settings.cssTextSpacingTrimEnabled = true;
    settings.cssWordBreakAutoPhraseEnabled = true;

    // Boxes and lines (CSS Overflow 4, CSS Inline 3, CSS Rhythmic Sizing, CSS Borders 4, CSS Scrollbars).
    settings.cssBaselineSourceEnabled = true;
    settings.cssCornerShapeEnabled = true;
    settings.cssLineClampEnabled = true; // line-clamp, max-lines, block-ellipsis and continue
    settings.cssOverflowClipMarginEnabled = true;
    settings.cssRhythmicSizingEnabled = true; // block-step and its longhands
    settings.cssScrollbarColorEnabled = true;

    // Images, colours and paths (CSS Images 5, CSS Color HDR, CSS Counter Styles 3, SVG 2).
    settings.cssColorLayersEnabled = true;
    settings.cssCounterStyleAtRuleImageSymbolsEnabled = true;
    settings.cssConstrainedDynamicRangeLimitEnabled = true;
    settings.cssDPropertyEnabled = true; // the property d of an SVG <path>
    settings.cssDynamicRangeLimitMixEnabled = true;
    settings.cssObjectViewBoxEnabled = true;
    settings.supportHDRDisplayEnabled = true; // dynamic-range-limit

    // Functions of values (CSS Values 5).
    settings.cssIdentFunctionEnabled = true;
    settings.cssRandomItemFunctionEnabled = true;
    settings.cssURLIntegrityModifierEnabled = true;

    // The rest.
    settings.animationTriggersEnabled = true;
    settings.cssInputSecurityEnabled = true;
    settings.cssLineFitEdgeEnabled = true;
    settings.cssScrollStateContainerQueriesEnabled = true;
    // A child of a preserve-3d element with backface-visibility: hidden has its own plane (CSS Transforms 2).
    settings.css3DTransformBackfaceVisibilityInteroperabilityEnabled = true;
}

void applySettingsProfile(SettingsValues& settings)
{
    applyBrowserDefaults(settings);
    applyMarkupFeatures(settings);
    applyCSSFeatures(settings);
}

} // namespace WebCore
