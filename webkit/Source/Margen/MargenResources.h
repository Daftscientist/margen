// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "margen/margen.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Margen {

// Internal form of the resource provider (the public form is ResourceProvider in margen.h).
struct ResourceRequestInfo {
    std::string url;
    ResourceKind kind { ResourceKind::Other };
};

struct ResourceResponseData {
    std::vector<uint8_t> data;
    std::string mimeType;
    int status { 200 };
};

using ResourceProviderFunction = std::function<bool(const ResourceRequestInfo&, ResourceResponseData&)>;

// Installs the function the loader strategy calls for every subresource. URLs are opaque strings:
// nothing is fetched from a network. Called on the engine thread.
void setResourceProvider(ResourceProviderFunction);

} // namespace Margen
