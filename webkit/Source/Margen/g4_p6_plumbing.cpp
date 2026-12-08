// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// G4 P6 contract checks: computed-style storage, pure used-value helpers and the process-wide style theme.
//
// One executable, several processes. The theme is a process-wide pointer that aborts on a different
// reinstall, so each theme scenario needs a fresh process. Run without arguments, the binary checks the
// integrated (legacy) theme in-process and then re-executes itself for the scenarios below:
//
//   stub            a stub StyleTheme with distinctive values is installed through setDefaultStyleTheme
//                   BEFORE any other install; every computed default and no-argument outline getter must
//                   return the stub's values and must have gone through the accessor (call counters)
//   uninstalled     access before install must abort (SIGABRT), without a generic fallback
//   different       installing a different theme over the integrated one must abort
//   services-after-stub
//                   bootstrapping the G4 services over an already installed stub must abort
#include "config.h"
#include "G4StyleServices.h"
#include "InlineTextBoxStyle.h"
#include "PlatformRenderTheme.h"
#include "RenderTheme.h"
#include "StyleAccentColor.h"
#include "StyleColorImage.h"
#include "StyleComputedStyle+ConstructionInlines.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleCounterIncrement.h"
#include "CounterDirectives.h"
#include "StyleDifference.h"
#include "StyleGridTemplateList.h"
#include "StyleOutlineOffset.h"
#include "StyleTheme.h"
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <wtf/MainThread.h>

using namespace WebCore;

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

namespace {

// Values no real theme returns, so a getter that still reaches RenderTheme directly cannot pass.
constexpr float stubFocusRingWidth = 13.f;
WebCore::Color stubCanvasColor() { return WebCore::Color { SRGBA<uint8_t> { 0xFF, 0x00, 0xFF, 0xFF } }; }
WebCore::Color stubOtherSystemColor() { return WebCore::Color { SRGBA<uint8_t> { 0x12, 0x34, 0x56, 0xFF } }; }
WebCore::Color stubTapHighlightColor() { return WebCore::Color { SRGBA<uint8_t> { 0x0A, 0xBC, 0xDE, 0xFF } }; }

}

namespace WebCore::Style {

// Returns stub values for what computed style reads and counts every read, so the checks prove routing.
class StubStyleTheme final : public StyleTheme {
public:
    mutable unsigned systemColorCalls { 0 };
    mutable unsigned focusRingWidthCalls { 0 };
    mutable unsigned tapHighlightCalls { 0 };

    WebCore::Color systemColor(CSSValueID id, OptionSet<StyleColorOptions>) const override
    {
        ++systemColorCalls;
        return id == CSSValueCanvas ? stubCanvasColor() : stubOtherSystemColor();
    }
    WebCore::Color focusRingColor(OptionSet<StyleColorOptions>) const override { return stubOtherSystemColor(); }
    WebCore::Color activeSelectionBackgroundColor(OptionSet<StyleColorOptions>) const override { return stubOtherSystemColor(); }
    WebCore::Color inactiveSelectionBackgroundColor(OptionSet<StyleColorOptions>) const override { return stubOtherSystemColor(); }
    WebCore::Color activeSelectionForegroundColor(OptionSet<StyleColorOptions>) const override { return stubOtherSystemColor(); }
    WebCore::Color inactiveSelectionForegroundColor(OptionSet<StyleColorOptions>) const override { return stubOtherSystemColor(); }
    WebCore::Color activeListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions>) const override { return stubOtherSystemColor(); }
    WebCore::Color inactiveListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions>) const override { return stubOtherSystemColor(); }
    WebCore::Color activeListBoxSelectionForegroundColor(OptionSet<StyleColorOptions>) const override { return stubOtherSystemColor(); }
    WebCore::Color inactiveListBoxSelectionForegroundColor(OptionSet<StyleColorOptions>) const override { return stubOtherSystemColor(); }
    WebCore::Color textSearchHighlightColor(OptionSet<StyleColorOptions>) const override { return stubOtherSystemColor(); }
    WebCore::Color annotationHighlightBackgroundColor(OptionSet<StyleColorOptions>) const override { return stubOtherSystemColor(); }
    WebCore::Color annotationHighlightForegroundColor(OptionSet<StyleColorOptions>) const override { return stubOtherSystemColor(); }
    WebCore::Color defaultButtonTextColor(OptionSet<StyleColorOptions>) const override { return stubOtherSystemColor(); }
#if ENABLE(CSS_TAP_HIGHLIGHT_COLOR)
    WebCore::Color tapHighlightColor() const override { ++tapHighlightCalls; return stubTapHighlightColor(); }
#endif
    float platformFocusRingWidth() const override { ++focusRingWidthCalls; return stubFocusRingWidth; }
    int minimumMenuListSize(const ComputedStyle&) const override { return 0; }
    WTF::String extraDefaultStyleSheet() const override { return { }; }
#if ENABLE(ATTACHMENT_ELEMENT)
    WTF::String attachmentStyleSheet() const override { return { }; }
#endif
    void adjustStyle(ComputedStyle&, const ComputedStyle&, const WebCore::Element*) override { }
    bool hasAppearanceForElementTypeFromUAStyle(const WebCore::Element&) const override { return false; }
    void adjustSliderThumbSize(ComputedStyle&, const WebCore::Element*) const override { }
    void adjustTextControlInnerContainerStyle(ComputedStyle&, const ComputedStyle&, const WebCore::Element*) const override { }
    void adjustTextControlInnerPlaceholderStyle(ComputedStyle&, const ComputedStyle&, const WebCore::Element*) const override { }
    void adjustTextControlInnerTextStyle(ComputedStyle&, const ComputedStyle&, const WebCore::Element*) const override { }
    bool isControlStyled(const ComputedStyle&) const override { return false; }
    bool supportsBoxShadow(const ComputedStyle&) const override { return false; }
    bool supportsHover() const override { return false; }
    bool supportsMeter(StyleAppearance) const override { return false; }
    bool mayNeedBleedAvoidance(const ComputedStyle&) const override { return false; }
    void platformColorsDidChange() override { }
    void purgeCaches() override { }
};

// A second, different theme: installing it over the integrated theme must abort.
class DifferentStyleTheme final : public StyleTheme {
public:
    WebCore::Color systemColor(CSSValueID, OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WebCore::Color focusRingColor(OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WebCore::Color activeSelectionBackgroundColor(OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WebCore::Color inactiveSelectionBackgroundColor(OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WebCore::Color activeSelectionForegroundColor(OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WebCore::Color inactiveSelectionForegroundColor(OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WebCore::Color activeListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WebCore::Color inactiveListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WebCore::Color activeListBoxSelectionForegroundColor(OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WebCore::Color inactiveListBoxSelectionForegroundColor(OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WebCore::Color textSearchHighlightColor(OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WebCore::Color annotationHighlightBackgroundColor(OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WebCore::Color annotationHighlightForegroundColor(OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WebCore::Color defaultButtonTextColor(OptionSet<StyleColorOptions>) const override { RELEASE_ASSERT_NOT_REACHED(); }
#if ENABLE(CSS_TAP_HIGHLIGHT_COLOR)
    WebCore::Color tapHighlightColor() const override { RELEASE_ASSERT_NOT_REACHED(); }
#endif
    float platformFocusRingWidth() const override { RELEASE_ASSERT_NOT_REACHED(); }
    int minimumMenuListSize(const ComputedStyle&) const override { RELEASE_ASSERT_NOT_REACHED(); }
    WTF::String extraDefaultStyleSheet() const override { RELEASE_ASSERT_NOT_REACHED(); }
#if ENABLE(ATTACHMENT_ELEMENT)
    WTF::String attachmentStyleSheet() const override { RELEASE_ASSERT_NOT_REACHED(); }
#endif
    void adjustStyle(ComputedStyle&, const ComputedStyle&, const WebCore::Element*) override { RELEASE_ASSERT_NOT_REACHED(); }
    bool hasAppearanceForElementTypeFromUAStyle(const WebCore::Element&) const override { RELEASE_ASSERT_NOT_REACHED(); }
    void adjustSliderThumbSize(ComputedStyle&, const WebCore::Element*) const override { RELEASE_ASSERT_NOT_REACHED(); }
    void adjustTextControlInnerContainerStyle(ComputedStyle&, const ComputedStyle&, const WebCore::Element*) const override { RELEASE_ASSERT_NOT_REACHED(); }
    void adjustTextControlInnerPlaceholderStyle(ComputedStyle&, const ComputedStyle&, const WebCore::Element*) const override { RELEASE_ASSERT_NOT_REACHED(); }
    void adjustTextControlInnerTextStyle(ComputedStyle&, const ComputedStyle&, const WebCore::Element*) const override { RELEASE_ASSERT_NOT_REACHED(); }
    bool isControlStyled(const ComputedStyle&) const override { RELEASE_ASSERT_NOT_REACHED(); }
    bool supportsBoxShadow(const ComputedStyle&) const override { RELEASE_ASSERT_NOT_REACHED(); }
    bool supportsHover() const override { RELEASE_ASSERT_NOT_REACHED(); }
    bool supportsMeter(StyleAppearance) const override { RELEASE_ASSERT_NOT_REACHED(); }
    bool mayNeedBleedAvoidance(const ComputedStyle&) const override { RELEASE_ASSERT_NOT_REACHED(); }
    void platformColorsDidChange() override { RELEASE_ASSERT_NOT_REACHED(); }
    void purgeCaches() override { RELEASE_ASSERT_NOT_REACHED(); }
};

}

// Every computed default and no-argument outline getter that reads the theme, against the stub.
static int runStubChecks()
{
    static Style::StubStyleTheme stub;
    Style::setDefaultStyleTheme(stub);
    CHECK(&Style::defaultStyleTheme() == &stub);

    // Constructing a style evaluates the computed defaults (initialTapHighlightColor) through the accessor.
    auto style = Style::ComputedStyle::create();
#if ENABLE(CSS_TAP_HIGHLIGHT_COLOR)
    CHECK(stub.tapHighlightCalls > 0);
    CHECK(style.tapHighlightColor() == Style::Color { stubTapHighlightColor() });
    CHECK(Style::ComputedStyleProperties::initialTapHighlightColor() == Style::Color { stubTapHighlightColor() });
#endif

    // Outline width: none is zero, solid is the author value, auto is the theme's focus-ring width.
    unsigned widthCalls = stub.focusRingWidthCalls;
    CHECK(style.outlineStyle() == OutlineStyle::None);
    CHECK(style.usedOutlineWidth().isZero());
    style.setOutlineStyle(OutlineStyle::Solid);
    style.setOutlineWidth(Style::LineWidth { 7.f });
    CHECK(style.usedOutlineWidth().unresolvedValue() == 7.f);
    CHECK(stub.focusRingWidthCalls == widthCalls);
    style.setOutlineStyle(OutlineStyle::Auto);
    CHECK(style.usedOutlineWidth().unresolvedValue() == stubFocusRingWidth);
    CHECK(stub.focusRingWidthCalls > widthCalls);
    CHECK(style.usedOutlineWidth().unresolvedValue() != RenderTheme::singleton().platformFocusRingWidth());

    // Offset: inset follows the used outline width; the size is width + offset.
    style.setOutlineOffset(Style::OutlineOffset { CSS::Keyword::Inset { } });
    CHECK(style.usedOutlineOffset() == Style::Length<CSS::AllUnzoomed> { -stubFocusRingWidth });
    CHECK(style.usedOutlineSize(style.usedZoomForLength(), style.deviceScaleFactor()) == 0.f);
    style.setOutlineOffset(Style::OutlineOffset { Style::Length<CSS::AllUnzoomed> { 2.f } });
    CHECK(style.usedOutlineSize(style.usedZoomForLength(), style.deviceScaleFactor()) == stubFocusRingWidth + 2.f);
    CHECK(style.hasOutline());
    CHECK(style.hasOutlineInVisualOverflow());

    // Accent color: a non-opaque accent blends over the theme's canvas color; an opaque one never asks.
    unsigned colorCalls = stub.systemColorCalls;
    style.setAccentColor(Style::AccentColor { Style::Color { WebCore::Color::red } });
    CHECK(style.usedAccentColor({ }) == WebCore::Color::red);
    CHECK(stub.systemColorCalls == colorCalls);
    style.setAccentColor(Style::AccentColor { Style::Color { WebCore::Color::transparentBlack } });
    CHECK(style.usedAccentColor({ }) == stubCanvasColor());
    CHECK(stub.systemColorCalls > colorCalls);
    CHECK(style.usedAccentColor({ }) != RenderTheme::singleton().systemColor(CSSValueCanvas, { }));

    std::puts("P6 plumbing: stub theme reaches every computed default and no-argument outline getter PASS");
    return 0;
}

// The integrated theme, float/clear used values, clone/COW/equality/difference and decoration geometry.
static int runIntegratedChecks()
{
    StyleCompose::initializeG4StyleServices();
    CHECK(StyleCompose::g4StyleServicesInitialized());
    auto& theme = Style::defaultStyleTheme();
    Style::setDefaultStyleTheme(theme);
    StyleCompose::initializeG4StyleServices();
    CHECK(&Style::defaultStyleTheme() == &theme);

    unsigned checks = 0;
    for (auto mode : { StyleWritingMode::HorizontalTb, StyleWritingMode::HorizontalBt, StyleWritingMode::VerticalLr, StyleWritingMode::VerticalRl, StyleWritingMode::SidewaysLr, StyleWritingMode::SidewaysRl }) {
        for (auto direction : { TextDirection::LTR, TextDirection::RTL }) {
            WritingMode writingMode(mode, direction, TextOrientation::Mixed);
            bool lineLeft = mode != StyleWritingMode::SidewaysLr;
            bool inlineStart = (direction == TextDirection::LTR) == lineLeft;
            CHECK(Style::ComputedStyle::usedFloat(Float::None, writingMode) == UsedFloat::None);
            CHECK(Style::ComputedStyle::usedFloat(Float::Left, writingMode) == (lineLeft ? UsedFloat::Left : UsedFloat::Right));
            CHECK(Style::ComputedStyle::usedFloat(Float::Right, writingMode) == (lineLeft ? UsedFloat::Right : UsedFloat::Left));
            CHECK(Style::ComputedStyle::usedFloat(Float::InlineStart, writingMode) == (inlineStart ? UsedFloat::Left : UsedFloat::Right));
            CHECK(Style::ComputedStyle::usedFloat(Float::InlineEnd, writingMode) == (inlineStart ? UsedFloat::Right : UsedFloat::Left));
            CHECK(Style::ComputedStyle::usedClear(Clear::None, writingMode) == UsedClear::None);
            CHECK(Style::ComputedStyle::usedClear(Clear::Both, writingMode) == UsedClear::Both);
            CHECK(Style::ComputedStyle::usedClear(Clear::Left, writingMode) == (lineLeft ? UsedClear::Left : UsedClear::Right));
            CHECK(Style::ComputedStyle::usedClear(Clear::Right, writingMode) == (lineLeft ? UsedClear::Right : UsedClear::Left));
            CHECK(Style::ComputedStyle::usedClear(Clear::InlineStart, writingMode) == (inlineStart ? UsedClear::Left : UsedClear::Right));
            CHECK(Style::ComputedStyle::usedClear(Clear::InlineEnd, writingMode) == (inlineStart ? UsedClear::Right : UsedClear::Left));
            checks += 11;
        }
    }

    auto style = Style::ComputedStyle::create();
    auto copy = Style::ComputedStyle::clone(style);
    CHECK(copy == style);
    CHECK(Style::difference(style, copy) == Style::DifferenceResult::Equal);
    auto painted = Style::ComputedStyle::clone(copy);
    CHECK(&painted.backgroundLayers() == &copy.backgroundLayers());
    painted.setBackgroundColor(Style::Color { WebCore::Color::red });
    CHECK(Style::difference(copy, painted) == Style::DifferenceResult::Repaint);
    CHECK(Style::differenceRequiresLayerRepaint(copy, painted, false));
    CHECK(!Style::differenceRequiresLayerRepaint(copy, copy, false));
    CHECK(&painted.backgroundLayers() != &copy.backgroundLayers());
    std::puts("P6 plumbing: repaint decision and COW data identity PASS");

    // The integrated theme is the renderer-free Adwaita theme: compare with its fixed platform
    // values (Adwaita focus line width 2, light Canvas = semantic white), not with RenderTheme,
    // which forwards to the same object and could not fail.
    style.setOutlineStyle(OutlineStyle::Auto);
    CHECK(style.usedOutlineWidth().unresolvedValue() == 2.f);
    CHECK(theme.platformFocusRingWidth() == 2.f);
    CHECK(theme.systemColor(CSSValueCanvas, { }) == WebCore::Color(WebCore::Color::white, WebCore::Color::Flags::Semantic));
    style.setOutlineOffset(Style::OutlineOffset { CSS::Keyword::Inset { } });
    CHECK(style.usedOutlineOffset() == Style::Length<CSS::AllUnzoomed> { -theme.platformFocusRingWidth() });
    auto autoCopy = Style::ComputedStyle::clone(style);
    CHECK(Style::difference(style, autoCopy) == Style::DifferenceResult::Equal);
    CHECK(copy.outlineStyle() == OutlineStyle::None);
    CHECK(copy.usedOutlineWidth().isZero());
    CHECK(Style::difference(style, copy) != Style::DifferenceResult::Equal);
    style.setOutlineStyle(OutlineStyle::Solid);
    style.setOutlineWidth(Style::LineWidth { 7.f });
    CHECK(style.usedOutlineWidth().unresolvedValue() == 7.f);
    CHECK(autoCopy.usedOutlineWidth().unresolvedValue() == 2.f);
    {
        auto rich = Style::ComputedStyle::create();
        rich.setGridTemplateColumns(Style::GridTemplateList { Style::GridTrackList { Style::GridTrackEntrySubgrid { } } });
        rich.setCounterIncrement(Style::CounterIncrement { Style::CounterIncrementList {
            Style::CounterIncrementValue { Style::CustomIdent { AtomString { "sample"_s } }, Style::Integer<> { 2 } }
        } });
        rich.setListStyleImage(Style::ImageOrNone { Style::ImageWrapper { Style::ColorImage::create(Style::Color { WebCore::Color::red }) } });
        auto richCopy = Style::ComputedStyle::clone(rich);
        CHECK(richCopy == rich);
        CHECK(&richCopy.backgroundLayers() == &rich.backgroundLayers());
        CHECK(Style::difference(rich, richCopy) == Style::DifferenceResult::Equal);
        CHECK(richCopy.usedCounterDirectives().map.get(AtomString { "sample"_s }).incrementValue == 2);
        CHECK(richCopy.listStyleImage().isImage());
        CHECK(!richCopy.gridTemplateColumns().isNone());
        rich.setGridTemplateColumns(Style::GridTemplateList { CSS::Keyword::None { } });
        rich.setCounterIncrement(Style::CounterIncrement { CSS::Keyword::None { } });
        rich.setListStyleImage(Style::ImageOrNone { CSS::Keyword::None { } });
        CHECK(richCopy.listStyleImage().isImage());
        CHECK(!richCopy.gridTemplateColumns().isNone());
        CHECK(richCopy.usedCounterDirectives().map.get(AtomString { "sample"_s }).incrementValue == 2);
        CHECK(Style::difference(rich, richCopy) != Style::DifferenceResult::Equal);
    }
    std::puts("P6 plumbing: grid/counter/image clone, COW mutation and drop PASS");
    style.setAccentColor(Style::AccentColor { Style::Color { WebCore::Color::transparentBlack } });
    CHECK(style.usedAccentColor({ }) == theme.systemColor(CSSValueCanvas, { }));
    style.setAccentColor(Style::AccentColor { Style::Color { WebCore::Color::red } });
    CHECK(style.usedAccentColor({ }) == WebCore::Color::red);
    std::puts("P6 plumbing: transparent/opaque accent and automatic inset outline PASS");
    auto wave = wavyStrokeParameters(18.f);
    CHECK(wave.controlPointDistance == 18.f * 1.5 / 16);
    CHECK(wave.step == 18.f / 4.5);
    std::printf("P6 plumbing: %u float/clear cases, integrated theme identity/metrics/colors, clone/COW/equality/difference and wavy geometry PASS\n", checks);
    return 0;
}

enum class Expect { Success, Abort };

// Re-executes this binary in a fresh process (the theme is process-wide) and checks how it ends.
static int runChild(const char* mode, Expect expect)
{
    pid_t pid = fork();
    if (pid < 0)
        return 1;
    if (!pid) {
        if (expect == Expect::Abort) {
            // Release Assertions.h erases the message text; the abort signal is the evidence.
            int devNull = open("/dev/null", O_WRONLY);
            if (devNull >= 0)
                dup2(devNull, STDERR_FILENO);
        }
        char* const args[] = { const_cast<char*>("g4_p6_plumbing"), const_cast<char*>(mode), nullptr };
        execv("/proc/self/exe", args);
        _exit(127);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) != pid)
        return 1;
    if (expect == Expect::Success)
        CHECK(WIFEXITED(status) && !WEXITSTATUS(status));
    else
        CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    return 0;
}

int main(int argc, char** argv)
{
    WTF::initializeMainThread();
    const char* mode = argc > 1 ? argv[1] : "";
    if (!std::strcmp(mode, "stub"))
        return runStubChecks();
    if (!std::strcmp(mode, "uninstalled")) {
        Style::defaultStyleTheme();
        return 2;
    }
    if (!std::strcmp(mode, "different")) {
        StyleCompose::initializeG4StyleServices();
        static Style::DifferentStyleTheme different;
        Style::setDefaultStyleTheme(different);
        return 2;
    }
    if (!std::strcmp(mode, "services-after-stub")) {
        static Style::StubStyleTheme stub;
        Style::setDefaultStyleTheme(stub);
        StyleCompose::initializeG4StyleServices();
        return 2;
    }
    if (*mode)
        return 3;

    if (runIntegratedChecks())
        return 1;
    if (runChild("stub", Expect::Success))
        return 1;
    std::puts("P6 plumbing: stub-theme process PASS");
    if (runChild("uninstalled", Expect::Abort))
        return 1;
    std::puts("P6 plumbing: pre-install access fails closed with SIGABRT PASS");
    if (runChild("different", Expect::Abort))
        return 1;
    std::puts("P6 plumbing: replacement by different theme fails closed with SIGABRT PASS");
    if (runChild("services-after-stub", Expect::Abort))
        return 1;
    std::puts("P6 plumbing: G4 service bootstrap over an installed stub fails closed with SIGABRT PASS");
    std::puts("G4 P6 plumbing: 0 failures");
    return 0;
}
