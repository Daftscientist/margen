// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "CachedImageContent.h"

#include <atomic>

namespace WebCore {

static std::atomic<CachedImageContentProvider*> installedProvider { nullptr };

void CachedImageContentProvider::install(CachedImageContentProvider* provider)
{
    installedProvider.store(provider, std::memory_order_release);
}

CachedImageContentProvider* CachedImageContentProvider::installed()
{
    return installedProvider.load(std::memory_order_acquire);
}

} // namespace WebCore
