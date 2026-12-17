// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "IntSize.h"
#include "StyleEnvironment.h"
#include <wtf/TZoneMalloc.h>

namespace WebCore {

class Document;

namespace Style {

// The viewport of a document that no frame shows (one without a host, such as a document a program builds to resolve
// style without a renderer): the size, in CSS pixels, that viewport units and the viewport media features (width,
// height, aspect-ratio, orientation, device-width...) measure. A document with a host takes its viewport from the host
// and never has one of these.
struct StandaloneViewport {
    IntSize size;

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

// What a document without a host answers once it has a standalone viewport: the viewport's size as the layout size of
// media queries, the screen and every kind of viewport-percentage unit; otherwise an ordinary unzoomed screen device
// with no pointer, as the environment of a document without a host (DocumentServicesProvider) answers.
class StandaloneStyleEnvironment final : public StyleEnvironment {
    WTF_MAKE_TZONE_ALLOCATED(StandaloneStyleEnvironment);
public:
    explicit StandaloneStyleEnvironment(const StandaloneViewport& viewport)
        : m_viewport(viewport)
    {
    }

    const StandaloneViewport& viewport() const { return m_viewport; }

    float pageZoomFactor() const final { return 1; }
    float textZoomFactor() const final { return 1; }
    float frameScaleFactor() const final { return 1; }
    float deviceScaleFactor() const final { return 1; }
    float initialScaleIgnoringContentSize() const final { return 1; }
    bool useDarkAppearance() const final { return false; }
    bool useElevatedUserInterfaceLevel() const final { return false; }
    bool ownerElementAncestorsUseDarkAppearance() const final { return false; }
    OptionSet<StyleColorOptions> styleColorOptions() const final { return { }; }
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
    std::optional<PointerCharacteristics> primaryPointingDevice() const final { return std::nullopt; }
    OptionSet<PointerCharacteristics> allPointingDevices() const final { return { }; }
    bool hoverSupportedByPrimaryPointingDevice() const final { return false; }
    bool hoverSupportedByAnyAvailablePointingDevice() const final { return false; }
    Headroom displayEDRHeadroom() const final { return Headroom::None; }
    bool isPrinting() const final { return false; }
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
    FloatSize size() const { return FloatSize { m_viewport.size }; }

    StandaloneViewport m_viewport;
};

} // namespace Style
} // namespace WebCore
