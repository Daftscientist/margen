// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// Allocator shim for WTF built on the system allocator. WTF's Threading.cpp names one bmalloc function; without
// bmalloc in this crate there is no Gigacage to set up.
#define USE_SYSTEM_MALLOC 1
#include <bmalloc/Gigacage.h>

namespace Gigacage {
// Where bmalloc has no Gigacage for the target at all, its header already defines this function.
#if GIGACAGE_ENABLED
void ensureGigacage() { }
#endif
}
