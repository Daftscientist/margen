// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "FontBackend.h"

#include <wtf/NeverDestroyed.h>

namespace WebCore {

static std::unique_ptr<FontBackend>& installedBackend()
{
    static NeverDestroyed<std::unique_ptr<FontBackend>> backend;
    return backend.get();
}

void installFontBackend(std::unique_ptr<FontBackend>&& backend)
{
    RELEASE_ASSERT(backend);
    auto& installed = installedBackend();
    // One backend for the life of the process: fonts already made hold faces of the first one.
    RELEASE_ASSERT_WITH_MESSAGE(!installed, "a font backend is already installed");
    installed = WTF::move(backend);
}

FontBackend* fontBackend()
{
    return installedBackend().get();
}

} // namespace WebCore
