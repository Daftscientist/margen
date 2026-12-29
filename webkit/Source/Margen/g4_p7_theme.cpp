// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// Exercises the real lower theme before any engine/Page/renderer is constructed.
#include "config.h"
#include "Adwaita.h"
#include "CSSValueKeywords.h"
#include "ColorBlending.h"
#include "StyleThemeAdwaita.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleColorResolver.h"
#include "StyleKeywordColor.h"
#include "UserAgentStyleSheets.h"
#include <cstdio>
#include <cstdlib>
#include <wtf/MainThread.h>
#if MARGEN_P7_INTEGRATED
#include "margen/margen.h"
#include "Document.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "Page.h"
#include "PlatformRenderTheme.h"
#include "ThemeAdwaita.h"
#endif

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); std::exit(1); } } while (false)
using namespace WebCore;
using namespace CSS::Literals;

#if !MARGEN_P7_INTEGRATED
static unsigned notifierCalls;
static void countingNotifier() { ++notifierCalls; }
#endif

static void checkStyleTheme()
{
    initializeDefaultStyleTheme();
    auto& theme = Style::defaultStyleTheme();
    auto& platform = StyleThemeAdwaita::singleton();
    CHECK(&theme == &platform);
    initializeDefaultStyleTheme(); // Same instance is an idempotent install.

    for (bool dark : { false, true }) {
        OptionSet<StyleColorOptions> options;
        if (dark)
            options.add(StyleColorOptions::UseDarkAppearance);
        CHECK(theme.platformFocusRingWidth() == 2);
        CHECK(theme.systemColor(CSSValueCanvas, options) == (dark ? Color(SRGBA<uint8_t> { 30, 30, 30 }, Color::Flags::Semantic) : Color(Color::white, Color::Flags::Semantic)));
        CHECK(theme.systemColor(CSSValueCanvastext, options) == Color(dark ? Color::white : Color::black, Color::Flags::Semantic));
        CHECK(theme.systemColor(CSSValueField, options) == (dark ? Color(Adwaita::textFieldBackgroundColorDark, Color::Flags::Semantic) : Color(Adwaita::textFieldBackgroundColorLight, Color::Flags::Semantic)));
        CHECK(theme.systemColor(CSSValueButtontext, options) == (dark ? Color(Adwaita::buttonTextColorDark, Color::Flags::Semantic) : Color(Adwaita::buttonTextColorLight, Color::Flags::Semantic)));
        CHECK(theme.systemColor(CSSValueHighlight, options) == (dark ? Color(SRGBA<uint8_t> { 26, 95, 180 }, Color::Flags::Semantic) : Color(SRGBA<uint8_t> { 52, 132, 228 }, Color::Flags::Semantic)));
        CHECK(theme.systemColor(CSSValueHighlighttext, options) == Color(Color::white, Color::Flags::Semantic));
        CHECK(theme.systemColor(CSSValueWebkitLink, options) == (dark ? Color(SRGBA<uint8_t> { 158, 158, 255 }) : Color(SRGBA<uint8_t> { 0, 0, 238 })));
        auto visited = options;
        visited.add(StyleColorOptions::ForVisitedLink);
        CHECK(theme.systemColor(CSSValueWebkitLink, visited) == (dark ? Color(SRGBA<uint8_t> { 208, 173, 240 }) : Color(SRGBA<uint8_t> { 85, 26, 139 })));
        CHECK(&platform.colorCache(options) == &platform.colorCache(visited));
        CHECK(!theme.activeSelectionForegroundColor(options).isValid());
        CHECK(!theme.inactiveSelectionForegroundColor(options).isValid());
        CHECK(theme.activeListBoxSelectionForegroundColor(options) == (dark ? Color::white : Color::black));
        CHECK(theme.activeListBoxSelectionBackgroundColor(options) == theme.activeListBoxSelectionForegroundColor(options).colorWithAlpha(0.15));
        CHECK(theme.inactiveListBoxSelectionForegroundColor(options) == theme.activeListBoxSelectionForegroundColor(options));
        CHECK(theme.inactiveSelectionBackgroundColor(options) == blendWithWhite(dark ? Color(SRGBA<uint8_t> { 255, 255, 255, 25 }) : Color(SRGBA<uint8_t> { 0, 0, 0, 25 })));
        CHECK(theme.systemColor(CSSValueActivecaption, options) == theme.systemColor(CSSValueCanvastext, options));
        CHECK(theme.systemColor(CSSValueBackground, options) == theme.systemColor(CSSValueCanvas, options));
        CHECK(theme.systemColor(CSSValueWindowtext, options) == theme.systemColor(CSSValueCanvastext, options));
        CHECK(theme.systemColor(CSSValueCaptiontext, options) == theme.systemColor(CSSValueCanvastext, options));
        CHECK(theme.textSearchHighlightColor(options) == Color::yellow);
        CHECK(theme.annotationHighlightBackgroundColor(options).isValid());
        CHECK(theme.annotationHighlightForegroundColor(options).isValid());
        CHECK(theme.defaultButtonTextColor(options) == theme.systemColor(CSSValueActivebuttontext, options));
        CHECK(theme.focusRingColor(options) == Adwaita::focusColor(platform.accentColor()));
        auto originalAccent = platform.accentColor();
        auto originalSelection = theme.activeSelectionBackgroundColor(options);
        platform.setAccentColor(Color::red);
        CHECK(theme.focusRingColor(options) == Adwaita::focusColor(Color::red));
        CHECK(theme.activeSelectionBackgroundColor(options) == blendWithWhite(Color(Color::red).colorWithAlphaMultipliedBy(0.3)));
        CHECK(theme.activeSelectionBackgroundColor(options) != originalSelection);
        theme.purgeCaches();
        CHECK(theme.focusRingColor(options) == Adwaita::focusColor(Color::red));
        platform.setAccentColor(originalAccent);
        CHECK(theme.activeSelectionBackgroundColor(options) == originalSelection);
        theme.platformColorsDidChange();
        CHECK(theme.focusRingColor(options) == Adwaita::focusColor(originalAccent));

        auto focus = theme.focusRingColor(options);
        platform.colorCache(options).systemFocusRingColor = Color::red;
        CHECK(theme.focusRingColor(options) == Color::red);
        theme.purgeCaches();
        CHECK(theme.focusRingColor(options) == focus);
        platform.colorCache(options).systemFocusRingColor = Color::red;
        CHECK(theme.focusRingColor(options) == Color::red);
        theme.platformColorsDidChange();
        CHECK(theme.focusRingColor(options) == focus);
    }
#if !MARGEN_P7_INTEGRATED
    {
        // Isolated cssstyle: no notifier is registered, so the invalidation only clears the cache.
        auto originalAccent = platform.accentColor();
        platform.colorCache({ }).systemFocusRingColor = Color::red;
        theme.platformColorsDidChange();
        CHECK(theme.focusRingColor({ }) == Adwaita::focusColor(originalAccent));
        CHECK(!notifierCalls);

        Style::setPlatformColorsDidChangeNotifier(countingNotifier);
        Style::setPlatformColorsDidChangeNotifier(countingNotifier); // Idempotent.
        theme.purgeCaches();
        CHECK(!notifierCalls); // purgeCaches never restyles.
        platform.colorCache({ }).systemFocusRingColor = Color::red;
        theme.platformColorsDidChange();
        CHECK(notifierCalls == 1);
        CHECK(theme.focusRingColor({ }) == Adwaita::focusColor(originalAccent)); // Cleared before the notifier ran.

        platform.setAccentColor(Color::green);
        CHECK(notifierCalls == 2);
        platform.setAccentColor(Color::green); // Unchanged accent: no invalidation, no notification.
        CHECK(notifierCalls == 2);
        // One clear per accent change: the warmed entry survives the next lookup.
        CHECK(theme.focusRingColor({ }) == Adwaita::focusColor(Color::green));
        platform.colorCache({ }).systemFocusRingColor = Color::red;
        CHECK(theme.focusRingColor({ }) == Color::red);
        platform.setAccentColor(originalAccent);
        CHECK(notifierCalls == 3);
        CHECK(theme.focusRingColor({ }) == Adwaita::focusColor(originalAccent));
    }
#endif
    CHECK(theme.extraDefaultStyleSheet() == StringImpl::createWithoutCopying(themeAdwaitaUserAgentStyleSheet));
    CHECK(theme.supportsHover());
    CHECK(!theme.supportsMeter(StyleAppearance::Meter));
#if ENABLE(CSS_TAP_HIGHLIGHT_COLOR)
    CHECK(theme.tapHighlightColor().isValid());
#endif
    auto style = Style::ComputedStyle::create();
    auto parent = Style::ComputedStyle::create();
    style.setUsedAppearance(StyleAppearance::Button);
    theme.adjustStyle(style, parent, nullptr);
    CHECK(style.usedAppearance() == StyleAppearance::None);
    for (auto appearance : { StyleAppearance::SliderThumbHorizontal, StyleAppearance::SliderThumbVertical }) {
        style.setUsedAppearance(appearance);
        theme.adjustSliderThumbSize(style, nullptr);
        CHECK(style.width() == Style::PreferredSize(20_css_px));
        CHECK(style.height() == Style::PreferredSize(20_css_px));
    }
    style.setUsedAppearance(StyleAppearance::TextField);
    platform.adjustTextFieldStyle(style, nullptr);
    CHECK(style.borderTopLeftRadius() == (Style::BorderRadiusValue { 5_css_px, 5_css_px }));
    style.setUsedAppearance(StyleAppearance::ListButton);
    platform.adjustListButtonStyle(style, nullptr);
    CHECK(style.logicalWidth() == Style::PreferredSize(16_css_px));
    std::puts("G4 P7 lower theme PASS: explicit isolated default, light/dark/system/visited/selection/accent colors, shared cache invalidation, UA CSS, focus ring, control metrics");
}

#if MARGEN_P7_INTEGRATED
// Resolved outline-color of an element styled with -webkit-focus-ring-color.
static Color computedFocusRingOutline(Document& document)
{
    auto element = document.getElementById(AtomString { "target"_s });
    CHECK(element);
    auto* style = element->renderOrDisplayContentsStyle();
    CHECK(style);
    return Style::ColorResolver { *style }.colorResolvingCurrentColor(style->outlineColor());
}
#endif

int main()
{
    WTF::initializeMainThread();
    checkStyleTheme();
#if MARGEN_P7_INTEGRATED
    auto engine = Margen::Engine::create();
    CHECK(engine);
    auto page = engine->createPage("theme", 400, 200);
    CHECK(page);
    CHECK(page->loadHTML("<!doctype html><p id='target' style='outline:solid 2px; outline-color:-webkit-focus-ring-color'>Theme invalidation</p>", "https://theme.test/"));
    page->layout();
    Document* document = nullptr;
    WebCore::Page::forEachPage([&](WebCore::Page& candidate) {
        auto* frame = candidate.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == "https://theme.test/"_s)
            document = frame->document();
    });
    CHECK(document);
    auto& lower = StyleThemeAdwaita::singleton();
    CHECK(&Style::defaultStyleTheme() == &lower); // The renderer-bound theme is the installed default.
    auto& render = RenderTheme::singleton();
    auto& paint = static_cast<ThemeAdwaita&>(Theme::singleton());
    auto original = paint.accentColor();
    CHECK(lower.focusRingColor({ }) == Adwaita::focusColor(original));
    CHECK(computedFocusRingOutline(*document) == Adwaita::focusColor(original));
    paint.setAccentColor(Color::blue);
    CHECK(lower.accentColor() == Color::blue);
    CHECK(lower.focusRingColor({ }) == Adwaita::focusColor(Color::blue));
    CHECK(render.focusRingColor({ }) == Adwaita::focusColor(Color::blue));
    page->layout();
    // A paint-side accent change alone clears the cache but restyles nothing.
    CHECK(computedFocusRingOutline(*document) == Adwaita::focusColor(original));
    // The D5 entry point has the full old effect: cache clear AND restyle of every page. This
    // observation fails when the installer does not register the platform-colors notifier.
    Style::defaultStyleTheme().platformColorsDidChange();
    page->layout();
    CHECK(computedFocusRingOutline(*document) == Adwaita::focusColor(Color::blue));
    // So does the public accent setter of the lower theme.
    lower.setAccentColor(Color::red);
    page->layout();
    CHECK(computedFocusRingOutline(*document) == Adwaita::focusColor(Color::red));
    CHECK(render.activeSelectionBackgroundColor({ }) == blendWithWhite(Color(Color::red).colorWithAlphaMultipliedBy(0.3)));
    lower.setAccentColor(Color::blue);
    page->layout();
    CHECK(computedFocusRingOutline(*document) == Adwaita::focusColor(Color::blue));
    auto styleRecalcCount = document->styleRecalcCount();
    render.platformColorsDidChange();
    page->layout();
    CHECK(document->styleRecalcCount() > styleRecalcCount);
    CHECK(render.activeSelectionBackgroundColor({ }) == blendWithWhite(Color(Color::blue).colorWithAlphaMultipliedBy(0.3)));
    lower.setAccentColor(original);
    page->layout();
    CHECK(computedFocusRingOutline(*document) == Adwaita::focusColor(original));
    std::puts("G4 P7 integrated theme PASS: one lower cache and accent source, paint-to-style invalidation and live page style rebuild");
#endif
    return 0;
}
