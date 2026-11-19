// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// M1 smoke test: proves WebCore, WTF, PAL, JavaScriptCore and Skia link into one executable
// and that a real WebCore function runs. Exit 0 means the toolchain and port wiring work.

#include "config.h"

#include <WebCore/MIMETypeRegistry.h>
#include <cstdio>
#include <wtf/MainThread.h>
#include <wtf/text/WTFString.h>

int main()
{
    WTF::initializeMainThread();

    bool png = WebCore::MIMETypeRegistry::isSupportedImageMIMEType("image/png"_s);
    bool jpeg = WebCore::MIMETypeRegistry::isSupportedImageMIMEType("image/jpeg"_s);
    std::printf("margen_smoke: image/png supported=%d image/jpeg supported=%d\n", png, jpeg);
    return (png && jpeg) ? 0 : 1;
}
