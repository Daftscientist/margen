// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/IntSize.h>
#include <WebCore/SharedBuffer.h>

namespace WebCore {

// One decoded image frame as plain pixels, with no paint backend attached.
//
// This is what an image decoder hands out (ImageDecoder::decodeFrameAtIndex). Turning it into something that can be
// drawn is the paint backend's job (PaintBackend::createNativeImage), so the decoders need no graphics library.
//
// pixels holds size.width() * size.height() 32-bit words, row after row with no padding. Each word is a colour in
// ARGB order read as a native-endian uint32_t (so the bytes are B, G, R, A on little-endian machines), in sRGB.
// When premultiplied is true the colour channels are already multiplied by alpha.
//
// pixels is shared, not copied: the decoder keeps the same storage and may still write into it while more of a
// progressively loaded image arrives. Holding the reference keeps the storage alive after the decoder is gone.
struct DecodedFrame {
    Ref<DataSegment> pixels;
    IntSize size;
    bool premultiplied { true };
};

} // namespace WebCore
