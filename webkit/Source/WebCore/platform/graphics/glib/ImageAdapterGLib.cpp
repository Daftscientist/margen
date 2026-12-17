/*
 * Copyright (C) 2025 Igalia S.L
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "ImageAdapter.h"

#include "Image.h"
#include "SharedBuffer.h"
#include <cstring>

#include "PlatformResourcesData.h"

namespace WebCore {

// The platform images are embedded in the library (Scripts/embed-platform-resources.py). This file only serves their bytes to
// ImageAdapter::loadPlatformResource; decoding them is the decoders' job, so the decoders never see the generated table.
void installEmbeddedPlatformResources()
{
    ImageAdapter::setPlatformResourceProvider([](const char* name) -> RefPtr<SharedBuffer> {
        for (auto& entry : platformResourceTable) {
            if (!strcmp(entry.name, name))
                return SharedBuffer::create(std::span<const uint8_t> { entry.data, entry.size });
        }
        return nullptr;
    });
}

namespace {
// Installed at startup, so the integrated engine keeps its built-in images without an extra call.
const bool didInstallEmbeddedPlatformResources = [] { installEmbeddedPlatformResources(); return true; }();
}

} // namespace WebCore
