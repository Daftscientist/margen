// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "PaintBackend.h"
#include "FilterEffectApplier.h"
#include "PathBackend.h"
#include "PathImpl.h"
#include <wtf/NeverDestroyed.h>
namespace WebCore {
static std::unique_ptr<PaintBackend>& installedBackend()
{
    static NeverDestroyed<std::unique_ptr<PaintBackend>> backend;
    return backend.get();
}
// The installed backend's paths, for Path (gfxtypes), which asks through PathBackend.h and names no paint backend.
static Ref<PathImpl> createInstalledBackendPathImpl()
{
    return installedBackend()->createPlatformPathImpl();
}
static Ref<PathImpl> createInstalledBackendPathImplFromStream(const PathStream& stream)
{
    return installedBackend()->createPlatformPathImpl(stream);
}
void installPaintBackend(std::unique_ptr<PaintBackend>&& backend)
{
    RELEASE_ASSERT(backend);
    auto& installed = installedBackend();
    if (installed) {
        RELEASE_ASSERT(installed.get() == backend.get());
        backend.release(); // The installed slot already owns this same object.
        return;
    }
    installed = WTF::move(backend);
    installPlatformPathFactory({ createInstalledBackendPathImpl, createInstalledBackendPathImplFromStream });
}
std::unique_ptr<FilterEffectApplier> createBackendFilterEffectApplier(const FilterEffect& effect, FilterRenderingMode mode)
{
    if (auto& backend = installedBackend())
        return backend->createFilterEffectApplier(effect, mode);
    return nullptr;
}
bool convertImagePixelsWithBackend(const ConstPixelBufferConversionView& source, const PixelBufferConversionView& destination, const IntSize& size)
{
    if (auto& backend = installedBackend())
        return backend->convertImagePixels(source, destination, size);
    return false;
}
void releaseBackendMemory(WTF::Critical critical)
{
    if (auto& backend = installedBackend())
        backend->releaseMemory(critical);
}
std::unique_ptr<PaintBackend> uninstallPaintBackendForTesting()
{
    installPlatformPathFactory({ });
    return std::exchange(installedBackend(), nullptr);
}
bool hasPaintBackend()
{
    return !!installedBackend();
}

PaintBackend& paintBackend()
{
    if (auto& backend = installedBackend())
        return *backend;
    // P0b (G3 Z2): no fallback. PaintBackend.cpp is reached by every caller of paintBackend() (Path, the filter effects); a null backend named
    // here would drag NullPaintBackend, and through its vtable GraphicsContext and ImageBuffer, into the closure of every such caller (a
    // registration from NullPaintBackend.cpp is folded into a constant initialiser when both are in one unified source, with the same
    // effect). The Skia backend installs itself at startup; a consumer that wants the null backend calls installNullPaintBackend(). Path and the filter
    // effects do not come through here (createBackendPathImpl, createBackendFilterEffectApplier answer without a backend), so a crate that links only those needs none.
    RELEASE_ASSERT_NOT_REACHED();
}
}
