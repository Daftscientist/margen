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

// The bitmap-image layer's side of ImageDecoder: turning a decoded frame into a NativeImage through the installed paint
// backend. This used to be an ImageDecoder member; it lives here so that ImageDecoder and the decoders below it know nothing
// about NativeImage or any paint backend. (Filling an ImageFrame's metadata, the other former member, is now done by its only
// caller, BitmapImageSource::cacheMetadataAtIndex.)

#pragma once

#include <WebCore/DecodingOptions.h>
#include <WebCore/ImageTypes.h>
#include <optional>
#include <tuple>
#include <wtf/Ref.h>

namespace WebCore {

class ImageDecoder;
class NativeImage;

// Decodes the frame and wraps its pixels in a NativeImage with paintBackend().createNativeImage, attaching the frame's
// gain map. When a base-and-gain-map decode is asked for but the frame has no gain map, it decodes to HDR instead; the
// returned destination says which one was used. Returns nullopt if the frame cannot be decoded or the backend makes no image.
std::optional<std::tuple<Ref<NativeImage>, DecodingDestination>> createNativeImageAtIndex(ImageDecoder&, size_t index, SubsamplingLevel, const DecodingOptions&);

} // namespace WebCore
