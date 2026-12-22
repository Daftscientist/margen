// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <wtf/Ref.h>

namespace WebCore {

class PathImpl;
class PathStream;

// Where a Path's platform implementation comes from. A Path keeps its geometry as segments or a PathStream, which need
// no rasteriser; the queries that need one (stroke bounds, hit tests on the outline) run on a platform implementation,
// for Skia an SkPath. The paint backend makes it: paintlist's installPaintBackend() installs the backend's factory here.
// Without one a path stays a PathStream, whose platform queries answer from the stream or false (what the null paint
// backend answers), so code that only builds and measures paths, such as the CSS shape and path values, needs no paint
// backend and no drawing code.
struct PlatformPathFactory {
    Ref<PathImpl> (*create)();
    Ref<PathImpl> (*createFromStream)(const PathStream&);
};

// Installs `factory` (both functions set), or removes the installed one when both are null.
WEBCORE_EXPORT void installPlatformPathFactory(PlatformPathFactory);

// The installed factory's implementation, or a PathStream when none is installed.
WEBCORE_EXPORT Ref<PathImpl> createBackendPathImpl();
WEBCORE_EXPORT Ref<PathImpl> createBackendPathImpl(const PathStream&);

} // namespace WebCore
