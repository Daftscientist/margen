// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// Allocator shim for WTF built on the system allocator. WTF's Threading.cpp still names two bmalloc entry
// points; without bmalloc/libpas in this crate they are trivial.
#define USE_SYSTEM_MALLOC 1
#include <bmalloc/Gigacage.h>

namespace Gigacage {
void ensureGigacage() { }
}

extern "C" bool pas_process_is_shutting_down(void) { return false; }
