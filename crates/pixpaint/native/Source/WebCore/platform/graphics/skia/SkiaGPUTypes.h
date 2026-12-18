/*
 * Copyright (C) 2026 Margen contributors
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
 * THIS SOFTWARE IS PROVIDED BY THE AUTHORS ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 */

#pragma once

#if USE(SKIA)

// Margen build profiles: the Skia GPU types WebCore's raster code names in signatures. The Ganesh
// headers are always available and are declarations only; even in the core profile they are safe to
// include because nothing constructs or dereferences a GrContextThreadSafeProxy there (all GPU call
// sites are guarded by USE(MARGEN_GPU)), so no Ganesh symbol is referenced or linked. Wrapping the
// include here keeps the dependency in one place.
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/gpu/ganesh/GrContextThreadSafeProxy.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END

// Core does not include GrDirectContext.h; signatures only need the name.
class GrDirectContext;

#endif // USE(SKIA)
