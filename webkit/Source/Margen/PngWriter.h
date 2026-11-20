// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <cstddef>
#include <cstdint>

namespace Margen {

// Writes unpremultiplied RGBA8 pixels as a PNG file. Returns false when the file cannot be written.
bool writePNG(const char* path, const uint8_t* rgba, int width, int height);

// FNV-1a over bytes: checkable evidence that two renders are byte-identical.
uint64_t fnv1a(const uint8_t* data, std::size_t size);

} // namespace Margen
