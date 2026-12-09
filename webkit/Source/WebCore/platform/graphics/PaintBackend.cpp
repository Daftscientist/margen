// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "PaintBackend.h"
#include <wtf/NeverDestroyed.h>
namespace WebCore {
static std::unique_ptr<PaintBackend>& installedBackend()
{
    static NeverDestroyed<std::unique_ptr<PaintBackend>> backend;
    return backend.get();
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
}
static PaintBackend& (*&fallbackProvider())()
{
    static PaintBackend& (*provider)() = nullptr;
    return provider;
}
void registerFallbackPaintBackend(PaintBackend& (*provider)())
{
    fallbackProvider() = provider;
}
PaintBackend& paintBackend()
{
    if (auto& backend = installedBackend())
        return *backend;
    ASSERT_NOT_REACHED();
    auto provider = fallbackProvider();
    RELEASE_ASSERT(provider);
    return provider();
}
}
