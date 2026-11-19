// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "MargenResources.h"
#include <string>

namespace Margen {

// A resource provider backed by the file system, for the tools and tests. URLs under virtualOrigin
// (for example "http://web-platform.test") map to files under root; file:// URLs map to themselves.
// URLs are only ever strings here: nothing is fetched from a network.
ResourceProviderFunction makeFileProvider(const std::string& root, const std::string& virtualOrigin);

// MIME type for a path, chosen by extension.
std::string mimeTypeForPath(const std::string& path);

} // namespace Margen
