/*
 * Copyright (C) 2026 Apple Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * Margen: derived from Tools/TestWebKitAPI/Tests/WebCore/TestPlatformStrategies.cpp in WebKit
 * (WebKitGTK 2.54.3). Modified for Margen on 2026-11-19: renamed, and intended to become the
 * embedding layer's platform strategies (loader strategy = resource provider, pasteboard
 * strategy = clipboard hook). The loader strategy now lives in MargenLoaderStrategy.cpp and the pasteboard
 * strategy in MargenPasteboardStrategy.cpp (both Margen-authored, LGPL-2.1-or-later). The original licence above applies to this file.
 */


#include "config.h"
#include "MargenPlatformStrategies.h"

#include "MargenLoaderStrategy.h"
#include "margen/margen.h"
#if MARGEN_INTERACTION
#include "MargenClipboard.h"
#endif

#include <WebCore/BlobRegistry.h>
#include <WebCore/Color.h>
#include <WebCore/LoaderStrategy.h>
#include <WebCore/PasteboardItemInfo.h>
#include <WebCore/PasteboardStrategy.h>
#include <WebCore/PlatformStrategies.h>
#include <WebCore/ResourceError.h>
#include <WebCore/SharedBuffer.h>
#include <WebCore/SkiaFontBackend.h>
#include <WebCore/SkiaPaintBackend.h>
#include <mutex>
#include <wtf/URL.h>
#include <wtf/text/WTFString.h>

namespace Margen {

using namespace WebCore;

namespace {

class MargenBlobRegistry final : public BlobRegistry {
public:
    void registerInternalFileBlobURL(const URL&, Ref<BlobDataFileReference>&&, const String&, const String&) final { }
    void registerInternalBlobURL(const URL&, Vector<BlobPart>&&, const String&) final { }
    void registerBlobURL(const URL&, const URL&, const PolicyContainer&, const std::optional<SecurityOriginData>&) final { }
    void registerInternalBlobURLOptionallyFileBacked(const URL&, const URL&, RefPtr<BlobDataFileReference>&&, const String&) final { }
    void registerInternalBlobURLForSlice(const URL&, const URL&, long long, long long, const String&) final { }
    void unregisterBlobURL(const URL&, const std::optional<SecurityOriginData>&) final { }
    void registerBlobURLHandle(const URL&, const std::optional<SecurityOriginData>&) final { }
    void unregisterBlobURLHandle(const URL&, const std::optional<SecurityOriginData>&) final { }
    String blobType(const URL&) final { return emptyString(); }
    unsigned long long blobSize(const URL&) final { return 0; }
    void writeBlobsToTemporaryFilesForIndexedDB(const Vector<String>&, CompletionHandler<void(Vector<String>&&)>&&) final { }
};

class MargenPlatformStrategies final : public PlatformStrategies {
private:
    LoaderStrategy* createLoaderStrategy() final { return Margen::createLoaderStrategy(); }
#if MARGEN_INTERACTION
    PasteboardStrategy* createPasteboardStrategy() final { return Margen::createPasteboardStrategy(); }
#else
    PasteboardStrategy* createPasteboardStrategy() final { return nullptr; } // core: no clipboard
#endif
    BlobRegistry* createBlobRegistry() final { return new MargenBlobRegistry; }
#if ENABLE(DECLARATIVE_WEB_PUSH)
    PushStrategy* createPushStrategy() final { return nullptr; }
#endif
};

} // anonymous namespace

void ensurePlatformStrategiesInstalled()
{
    static std::once_flag onceFlag;
    std::call_once(onceFlag, [] {
        setPlatformStrategies(new MargenPlatformStrategies);
        // G6 O5: process-wide paint backend, before the first ImageBuffer, Path or Gradient. The static
        // initializer in SkiaPaintBackend.cpp installs the same backend; G7's composition root takes this call over.
        installSkiaPaintBackend();
        // The font backend (fontcore's FontBackend.h) on Skia, HarfBuzz and fontconfig, before the first font is made:
        // without it every font is an empty face.
        installSkiaFontBackend();
    });
}

} // namespace Margen
