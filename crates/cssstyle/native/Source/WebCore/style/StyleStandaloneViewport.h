// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "IntSize.h"
#include "PointerCharacteristics.h"
#include "StyleEnvironment.h"
#include <optional>
#include <wtf/TZoneMalloc.h>

namespace WebCore {

class Document;

namespace Style {

// The colour scheme a host prefers (the `prefers-color-scheme` media feature, and what `color-scheme: light dark` and
// `light-dark()` pick).
enum class StandaloneColorScheme : bool { Light, Dark };

// The media type a host measures style for: what `@media screen` and `@media print` match.
enum class StandaloneMediaType : bool { Screen, Print };

// The contrast a user asks for (`prefers-contrast`).
enum class StandaloneContrast : uint8_t { NoPreference, More, Less };

// A mouse, a touch screen or another device that points (`pointer`, `hover`, `any-pointer`, `any-hover`).
struct StandalonePointingDevice {
    PointerCharacteristics accuracy { PointerCharacteristics::Fine };
    // Whether it can rest over an element without pressing it, as a mouse can and a finger cannot.
    bool canHover { true };

    bool operator==(const StandalonePointingDevice&) const = default;
};

// The viewport and display of a document that no frame shows (one without a host, such as a document a program builds to
// resolve style without a renderer). A document with a host takes all of this from the host and never has one of these.
struct StandaloneViewport {
    // The size of the viewport before page zoom is applied: what a browser window measures in its own units. With page
    // zoom z the page sees a viewport of size / z CSS pixels (as in a browser, zooming in leaves less room).
    IntSize size;
    // The page zoom factor: 1 is 100%, 2 is 200%. It scales every length the page writes (`width: 100px` takes 200 device
    // independent pixels at 2) while the lengths a script reads (computed values) stay in CSS pixels.
    float pageZoomFactor { 1 };
    // Device pixels per device independent pixel of the screen (`resolution`, `-webkit-device-pixel-ratio`). It decides how
    // thin a border can get: a border is snapped to whole device pixels.
    float deviceScaleFactor { 1 };
    StandaloneColorScheme colorScheme { StandaloneColorScheme::Light };
    StandaloneMediaType mediaType { StandaloneMediaType::Screen };
    // What the user asked of the system. Media queries report it; it changes no style by itself.
    StandaloneContrast contrast { StandaloneContrast::NoPreference };
    bool prefersReducedMotion { false };
    bool forcedColors { false };
    // The device the user points with first, and one more that is there too (a laptop with a touch screen has both).
    std::optional<StandalonePointingDevice> primaryPointer { };
    std::optional<StandalonePointingDevice> secondPointer { };

    bool operator==(const StandaloneViewport&) const = default;
};

// Gives a document without a host a viewport, replacing an earlier one; the document's style is resolved again (its
// media queries are evaluated against the new size). Returns false, changing nothing, for a document with a host.
WEBCORE_EXPORT bool setStandaloneViewport(Document&, const StandaloneViewport&);

// The style environment the style code reads: the document host's, or, for a document without a host that has a
// standalone viewport, one that answers that viewport. Null when the document has neither.
const StyleEnvironment* styleEnvironmentFor(const Document&);

// Whether the document has a viewport to measure: the frame view it is shown in, or a standalone viewport.
bool hasViewport(const Document&);

// The page zoom a document without a host divides its viewport by in the viewport media features (`width`, `height`): the
// zoom of its standalone viewport, 1 while printing. 1 for a document with a host, whose render view's style says it.
float standaloneMediaQueryZoom(const Document&);

// The viewport a document without a host was given, or null.
const StandaloneViewport* standaloneViewportOf(const Document&);

// What a document without a host answers once it has a standalone viewport: its settings, the viewport's size as the
// layout size of media queries, the screen and every kind of viewport-percentage unit; otherwise an ordinary screen
// device, as the environment of a document without a host (DocumentServicesProvider) answers.
class StandaloneStyleEnvironment final : public StyleEnvironment {
    WTF_MAKE_TZONE_ALLOCATED(StandaloneStyleEnvironment);
public:
    explicit StandaloneStyleEnvironment(const StandaloneViewport& viewport)
        : m_viewport(viewport)
    {
    }

    const StandaloneViewport& viewport() const { return m_viewport; }

    float pageZoomFactor() const final { return m_viewport.pageZoomFactor; }
    float textZoomFactor() const final { return 1; }
    float frameScaleFactor() const final { return 1; }
    float deviceScaleFactor() const final { return m_viewport.deviceScaleFactor; }
    float initialScaleIgnoringContentSize() const final { return 1; }
    bool useDarkAppearance() const final { return dark(); }
    bool useElevatedUserInterfaceLevel() const final { return false; }
    bool ownerElementAncestorsUseDarkAppearance() const final { return dark(); }
    OptionSet<StyleColorOptions> styleColorOptions() const final { return dark() ? OptionSet<StyleColorOptions> { StyleColorOptions::UseDarkAppearance } : OptionSet<StyleColorOptions> { }; }
    AtomString mediaType() const final;
    IntSize layoutSizeForMediaQueries() const final { return m_viewport.size; }
    Widget* screenQueryWidget() const final { return nullptr; }
    std::optional<Widget*> localMainFrameScreenQueryWidget() const final { return std::nullopt; }
    FloatSize screenSize() const final { return size(); }
    FloatRect screenAvailableRect() const final { return { { }, size() }; }
    unsigned screenColorDepth() const final { return 24; }
    int screenDepthPerComponent(Widget*) const final { return 8; }
    bool screenIsMonochrome(Widget*) const final { return false; }
    bool screenSupportsExtendedColor(Widget*) const final { return false; }
    bool screenHasInvertedColors() const final { return false; }
    FloatRect visualViewportRect() const final { return { { }, size() }; }
    FloatRect layoutViewportRect() const final { return { { }, size() }; }
    double visualViewportScale() const final { return 1; }
    std::optional<PointerCharacteristics> primaryPointingDevice() const final;
    OptionSet<PointerCharacteristics> allPointingDevices() const final;
    bool hoverSupportedByPrimaryPointingDevice() const final { return m_viewport.primaryPointer && m_viewport.primaryPointer->canHover; }
    bool hoverSupportedByAnyAvailablePointingDevice() const final;
    Headroom displayEDRHeadroom() const final { return Headroom::None; }
    bool isPrinting() const final { return m_viewport.mediaType == StandaloneMediaType::Print; }
    FloatSize sizeForCSSSmallViewportUnits() const final { return size(); }
    FloatSize sizeForCSSLargeViewportUnits() const final { return size(); }
    FloatSize sizeForCSSDynamicViewportUnits() const final { return size(); }
    FloatSize sizeForCSSDefaultViewportUnits() const final { return size(); }
    const Pagination& viewPagination() const final;
    bool shouldBuildInteractionRegions() const final { return false; }
    std::optional<FramesPerSecond> displayNominalFramesPerSecond() const final { return std::nullopt; }
    std::optional<FramesPerSecond> preferredRenderingUpdateFramesPerSecond() const final { return std::nullopt; }
    std::optional<FramesPerSecond> preferredRenderingUpdateFramesPerSecond(OptionSet<PreferredRenderingUpdateOption>) const final { return std::nullopt; }
    Seconds preferredRenderingUpdateInterval() const final { return 1_s / 60; }
    bool imageAnimationEnabled() const final { return false; }

private:
    bool dark() const { return m_viewport.colorScheme == StandaloneColorScheme::Dark; }
    FloatSize size() const { return FloatSize { m_viewport.size }; }

    StandaloneViewport m_viewport;
};

} // namespace Style
} // namespace WebCore
