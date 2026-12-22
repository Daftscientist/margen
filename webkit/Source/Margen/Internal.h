// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#pragma once

#include "margen/margen.h"
#include <map>
#include <string>

namespace Margen {

// Engine-wide state shared by every page.
struct Engine::Impl {
    ResourceProvider provider;
    HostClient client;
    PageId nextPageId { 1 };
    std::map<std::string, Page*> pages;
};

} // namespace Margen
