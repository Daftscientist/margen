/*
 * Copyright (C) 2017-2026 Apple Inc. All rights reserved.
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

#include "config.h"
#include "ImageDecoderNativeImage.h"

#include "DecodedFrame.h"
#include "ImageDecoder.h"
#include "NativeImage.h"
#include "PaintBackend.h"

namespace WebCore {

std::optional<std::tuple<Ref<NativeImage>, DecodingDestination>> createNativeImageAtIndex(ImageDecoder& decoder, size_t index, SubsamplingLevel subsamplingLevel, const DecodingOptions& options)
{
    DecodingOptions decodingOptions = options;

    auto gainMap = decoder.frameGainMapAtIndex(index, decodingOptions);
    if (!gainMap && decodingOptions.decodingDestination() == DecodingDestination::BaseAndGainMap)
        decodingOptions = { decodingOptions.decodingMode(), DecodingDestination::ShouldDecodeToHDR, decodingOptions.sizeForDrawing() };

    auto frame = decoder.decodeFrameAtIndex(index, subsamplingLevel, decodingOptions);
    if (!frame)
        return std::nullopt;

    RefPtr nativeImage = paintBackend().createNativeImage(WTF::move(*frame), WTF::move(gainMap));
    if (!nativeImage)
        return std::nullopt;

    return { { nativeImage.releaseNonNull(), decodingOptions.decodingDestination() } };
}

} // namespace WebCore
