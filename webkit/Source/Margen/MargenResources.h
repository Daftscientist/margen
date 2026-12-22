// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#pragma once

#include "margen/margen.h"
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace Margen {

// Internal form of the resource provider (the public form is ResourceProvider in margen.h).
struct ResourceRequestInfo {
    std::string url;
    ResourceKind kind { ResourceKind::Other };
};

struct ResourceResponseData {
    std::vector<uint8_t> data;
    // The Content-Type value: a media type, optionally with parameters ("text/css; charset=utf-8").
    std::string mimeType;
    int status { 200 };
    // Further response headers (for example X-Content-Type-Options). Content-Type comes from mimeType.
    std::vector<std::pair<std::string, std::string>> headers;
};

using ResourceProviderFunction = std::function<bool(const ResourceRequestInfo&, ResourceResponseData&)>;

// Installs the function the loader strategy calls for every subresource. URLs are opaque strings:
// nothing is fetched from a network. Called on the engine thread.
void setResourceProvider(ResourceProviderFunction);

} // namespace Margen
