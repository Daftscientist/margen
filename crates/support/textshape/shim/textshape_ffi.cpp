// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI of the Skia font backend: installing it (src/lib.rs, textshape::install). The fonts themselves are used
// through fontcore's API.
#include "config.h"
#include "SkiaFontBackend.h"
#include <margen/textshape.h>

// Every C function defined here is declared in margen/textshape.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

extern "C" {

void margen_textshape_install()
{
    WebCore::installSkiaFontBackend();
}

} // extern "C"
