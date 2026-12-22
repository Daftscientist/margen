// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/DisplayList.h>
#include <WebCore/FloatSize.h>
#include <WebCore/PlatformExportMacros.h>
#include <cstdint>
#include <optional>
#include <wtf/Expected.h>
#include <wtf/Ref.h>

namespace WebCore {

// Forward declarations only: the DOM is a layer above the drawing vocabulary, and nothing here looks inside it.
class EventTarget;
class GraphicsContext;

// Recording a page: record(window_or_element) of the public API (docs/BINDINGS.md, "The public API").
//
// This layer holds the display list and the recorder, but it cannot walk a laid-out page: that is painting, the work
// of a layer above (paintcompose: WebKit's painters over the render tree). So the page painter is an interface
// declared here and implemented there, as the paint backend is (PaintBackend.h). A program that links the painters
// installs it once; recordPage() then gives the display list of a window or of one element. Without it, recordPage()
// says that the painter is missing, which the bindings report as the engine that has to be added.
class PagePainter {
public:
    virtual ~PagePainter() = default;

    // The size, in CSS pixels, of the picture of `target`: the viewport for a window; for an element, the rectangle
    // of its box joined with the boxes of its positioned descendants. What an element or its descendants draw outside
    // that rectangle (a shadow, an outline) is not in the picture. Brings style and layout up to date first. Nothing
    // when `target` is neither a window nor an element, or has no box to paint (a document without a view,
    // display: none).
    virtual std::optional<FloatSize> pictureSize(EventTarget&) = 0;

    // Draws the picture of `target` into `context`, with the picture's top left corner at the context's origin.
    // Called after pictureSize() answered for the same target.
    virtual void paint(EventTarget&, GraphicsContext&) = 0;
};

// The painter lives as long as the process. Installing the same object again is allowed; a second painter is not.
WEBCORE_EXPORT void installPagePainter(PagePainter&);
WEBCORE_EXPORT bool hasPagePainter();

// A page or an element as a display list, and the size of the surface it was recorded for.
struct PageRecording {
    Ref<const DisplayList::DisplayList> list;
    FloatSize size;
};

enum class PageRecordingError : uint8_t {
    // No page painter is installed: the program has the display list but not the painters.
    NoPagePainter,
    // The target is not a window or an element, or it has nothing to paint.
    NotPaintable,
};

// Records `target`, a window or an element, with the installed page painter.
WEBCORE_EXPORT Expected<PageRecording, PageRecordingError> recordPage(EventTarget&);

} // namespace WebCore
