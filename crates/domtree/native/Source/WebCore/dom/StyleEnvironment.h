// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
#include <wtf/AbstractThreadSafeRefCountedAndCanMakeWeakPtr.h>
#include <wtf/CheckedPtr.h>
#include <wtf/Function.h>
#include <wtf/MonotonicTime.h>
#include <wtf/ReducedResolutionSeconds.h>
#include <wtf/Seconds.h>
#include <WebCore/FloatSize.h>
#include <WebCore/FloatRect.h>
#include <WebCore/IntSize.h>
#include <WebCore/ImageTypes.h>
#include <WebCore/PointerCharacteristics.h>
#include <WebCore/PreferredRenderingUpdateOption.h>
#include <WebCore/StyleColorOptions.h>

namespace WebCore {

struct Pagination; using FramesPerSecond = unsigned;
class Widget;
class StyleEnvironment {
public:
    virtual ~StyleEnvironment() = default;
    // zoom and scale
    virtual float pageZoomFactor() const = 0;
    virtual float textZoomFactor() const = 0;
    virtual float frameScaleFactor() const = 0;
    virtual float deviceScaleFactor() const = 0;
    virtual float initialScaleIgnoringContentSize() const = 0;
    // appearance
    virtual bool useDarkAppearance() const = 0;                        // Page::useDarkAppearance && settings
    virtual bool useElevatedUserInterfaceLevel() const = 0;
    virtual bool ownerElementAncestorsUseDarkAppearance() const = 0;   // walks the frame tree in the impl
    virtual OptionSet<StyleColorOptions> styleColorOptions() const = 0;
    // media queries
    virtual AtomString mediaType() const = 0;                          // LocalFrameView::mediaType
    virtual IntSize layoutSizeForMediaQueries() const = 0;             // view()->layoutWidth/layoutHeight
    virtual Widget* screenQueryWidget() const = 0;                     // main frame's view, for screenDepth()/screenSupportsExtendedColor()
    virtual std::optional<Widget*> localMainFrameScreenQueryWidget() const = 0;
    virtual FloatSize screenSize() const = 0;                          // LocalFrame::screenSize / Chrome::screenSize
    virtual FloatRect screenAvailableRect() const = 0;
    virtual unsigned screenColorDepth() const = 0;
    // The screen of a query widget (screenQueryWidget() or localMainFrameScreenQueryWidget()), for the color media
    // features; the platform's screen queries (PlatformScreen.h) in the impl.
    virtual int screenDepthPerComponent(Widget*) const = 0;
    virtual bool screenIsMonochrome(Widget*) const = 0;
    virtual bool screenSupportsExtendedColor(Widget*) const = 0;
    virtual bool screenHasInvertedColors() const = 0;
    virtual FloatRect visualViewportRect() const = 0;
    virtual FloatRect layoutViewportRect() const = 0;
    virtual double visualViewportScale() const = 0;
    virtual std::optional<PointerCharacteristics> primaryPointingDevice() const = 0;
    virtual OptionSet<PointerCharacteristics> allPointingDevices() const = 0;
    virtual bool hoverSupportedByPrimaryPointingDevice() const = 0;
    virtual bool hoverSupportedByAnyAvailablePointingDevice() const = 0;
    virtual Headroom displayEDRHeadroom() const = 0;
    virtual bool isPrinting() const = 0;
    // viewport units and pagination
    virtual FloatSize sizeForCSSSmallViewportUnits() const = 0;
    virtual FloatSize sizeForCSSLargeViewportUnits() const = 0;
    virtual FloatSize sizeForCSSDynamicViewportUnits() const = 0;
    virtual FloatSize sizeForCSSDefaultViewportUnits() const = 0;
    virtual const Pagination& viewPagination() const = 0;              // LocalFrameView::pagination
    virtual bool shouldBuildInteractionRegions() const = 0;
    // animation clock
    virtual std::optional<FramesPerSecond> displayNominalFramesPerSecond() const = 0;
    virtual std::optional<FramesPerSecond> preferredRenderingUpdateFramesPerSecond() const = 0;
    virtual std::optional<FramesPerSecond> preferredRenderingUpdateFramesPerSecond(OptionSet<PreferredRenderingUpdateOption>) const = 0;
    virtual Seconds preferredRenderingUpdateInterval() const = 0;
    virtual bool imageAnimationEnabled() const = 0;
};

} // namespace WebCore
