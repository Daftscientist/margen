// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

namespace WebCore {
class LoaderStrategy;
}

namespace Margen {

// Creates the loader strategy that serves every subresource from the resource provider
// (MargenResources.h). Ownership passes to WebCore's PlatformStrategies.
WebCore::LoaderStrategy* createLoaderStrategy();
// True while any subresource load started through the strategy (by any document, including SVG image documents) has not finished.
bool hasPendingSubresourceLoads();

} // namespace Margen
