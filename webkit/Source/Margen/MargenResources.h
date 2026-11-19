// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Margen {

// What kind of resource the engine is asking for.
enum class ResourceKind { Document, Stylesheet, Image, Font, Other };

struct ResourceRequestInfo {
    std::string url;
    ResourceKind kind { ResourceKind::Other };
};

struct ResourceResponseData {
    std::vector<uint8_t> data;
    std::string mimeType;
    int status { 200 };
};

// The resource provider: the only way subresources (images, stylesheets, fonts, url() and @import
// targets) reach the engine. URLs are opaque strings: nothing is fetched from a network. Return false
// when the resource does not exist. Called on the engine thread, always for a URL the document asked for.
using ResourceProvider = std::function<bool(const ResourceRequestInfo&, ResourceResponseData&)>;

void setResourceProvider(ResourceProvider);

} // namespace Margen
