// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's image decoders (ImageDecoder and its ScalableImageDecoder subclasses for PNG, JPEG, GIF, WebP,
// BMP and ICO/CUR). The Rust side (src/lib.rs) holds a decoder and a decoded frame as opaque pointers.
//
// A decoder is fed the whole encoded file received so far (margen_imgcodec_decoder_set_data) and answers what that much
// data allows: the format, the size, the frame count, and the pixels of each frame. Pixels come back as the decoder's
// own storage (a DecodedFrame, shared, not copied), which a frame handle keeps alive until margen_imgcodec_frame_free.
//
// Decoders are thread-safe reference-counted objects with their own lock, as in the engine, where they decode on
// worker threads. One handle must still not be used from two threads at once: the caller serializes calls per handle.
// The Rust side calls everything on the process's engine thread (margen_wtf::engine), where WTF is initialized.
#include "config.h"
#include "DecodedFrame.h"
#include "ImageDecoder.h"
#include "SharedBuffer.h"
#include <cstdlib>
#include <cstring>
#include <span>
#include <wtf/Threading.h>
#include <wtf/text/CString.h>
#include <wtf/text/WTFString.h>
#include <margen/imgcodec.h>

// Every C function defined here is declared in margen/imgcodec.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

struct margen_imgcodec_decoder {
    Ref<ImageDecoder> decoder;
};

struct margen_imgcodec_frame {
    DecodedFrame frame;
};

namespace {

Ref<SharedBuffer> bufferFrom(const uint8_t* bytes, size_t length)
{
    if (!length)
        return SharedBuffer::create();
    return SharedBuffer::create(std::span { bytes, length });
}

} // namespace

extern "C" {

// Creates the decoder for the format the data's signature names, and gives it the data. Returns null when no decoder
// recognises the signature, including when there are too few bytes to tell yet (fewer than 14: the WebP signature is
// the longest). The options are the engine's: premultiplied alpha, and whether embedded colour profiles and gamma are
// applied.
margen_imgcodec_decoder* margen_imgcodec_decoder_new(const uint8_t* bytes, size_t length, bool allDataReceived, bool premultiplyAlpha, bool applyColorProfiles)
{
    auto buffer = bufferFrom(bytes, length);
    auto alpha = premultiplyAlpha ? AlphaOption::Premultiplied : AlphaOption::NotPremultiplied;
    auto gamma = applyColorProfiles ? GammaAndColorProfileOption::Applied : GammaAndColorProfileOption::Ignored;
    // The MIME type is not consulted on this port: decoders are chosen by signature.
    RefPtr decoder = ImageDecoder::create(buffer.get(), String(), alpha, gamma);
    if (!decoder)
        return nullptr;
    decoder->setData(buffer.get(), allDataReceived);
    return new margen_imgcodec_decoder { decoder.releaseNonNull() };
}

void margen_imgcodec_decoder_free(margen_imgcodec_decoder* decoder)
{
    delete decoder;
}

// Replaces the data with the whole file received so far (not just the new bytes), as the engine does while a load
// progresses.
void margen_imgcodec_decoder_set_data(margen_imgcodec_decoder* decoder, const uint8_t* bytes, size_t length, bool allDataReceived)
{
    decoder->decoder->setData(bufferFrom(bytes, length).get(), allDataReceived);
}

// EncodedDataStatus: 0 error, 1 unknown, 2 type available, 3 size available, 4 complete.
int margen_imgcodec_decoder_status(const margen_imgcodec_decoder* decoder)
{
    return static_cast<int>(decoder->decoder->encodedDataStatus());
}

void margen_imgcodec_decoder_size(const margen_imgcodec_decoder* decoder, int* width, int* height)
{
    auto size = decoder->decoder->size();
    *width = size.width();
    *height = size.height();
}

size_t margen_imgcodec_decoder_frame_count(const margen_imgcodec_decoder* decoder)
{
    return decoder->decoder->frameCount();
}

// RepetitionCount: 0 none (a still image), -1 forever, otherwise the number of times the animation plays.
int margen_imgcodec_decoder_repetition_count(const margen_imgcodec_decoder* decoder)
{
    return decoder->decoder->repetitionCount();
}

// The file name extension the format usually has ("png", "jpg", "gif", "webp", "bmp", "ico"), as UTF-8 allocated with
// malloc; free it with margen_imgcodec_string_free.
char* margen_imgcodec_decoder_filename_extension(const margen_imgcodec_decoder* decoder, size_t* length)
{
    auto utf8 = decoder->decoder->filenameExtension().utf8();
    auto* out = static_cast<char*>(std::malloc(utf8.length() + 1));
    RELEASE_ASSERT(out);
    std::memcpy(out, utf8.data(), utf8.length());
    out[utf8.length()] = 0;
    *length = utf8.length();
    return out;
}

void margen_imgcodec_string_free(char* string)
{
    std::free(string);
}

// The cursor hot spot of a CUR file; false for every other format.
bool margen_imgcodec_decoder_hot_spot(const margen_imgcodec_decoder* decoder, int* x, int* y)
{
    auto hotSpot = decoder->decoder->hotSpot();
    if (!hotSpot)
        return false;
    *x = hotSpot->x();
    *y = hotSpot->y();
    return true;
}

void margen_imgcodec_decoder_frame_size(const margen_imgcodec_decoder* decoder, size_t index, int* width, int* height)
{
    auto size = decoder->decoder->frameSizeAtIndex(index);
    *width = size.width();
    *height = size.height();
}

bool margen_imgcodec_decoder_frame_is_complete(const margen_imgcodec_decoder* decoder, size_t index)
{
    return decoder->decoder->frameIsCompleteAtIndex(index);
}

bool margen_imgcodec_decoder_frame_has_alpha(const margen_imgcodec_decoder* decoder, size_t index)
{
    return decoder->decoder->frameHasAlphaAtIndex(index);
}

// How long the frame is shown, in seconds, with the engine's rule that 10 ms or less means 100 ms.
double margen_imgcodec_decoder_frame_duration(const margen_imgcodec_decoder* decoder, size_t index)
{
    return decoder->decoder->frameDurationAtIndex(index).seconds();
}

// ImageOrientation: the EXIF orientation value 1 to 8 (1 is upright).
int margen_imgcodec_decoder_frame_orientation(const margen_imgcodec_decoder* decoder, size_t index)
{
    return static_cast<int>(decoder->decoder->frameOrientationAtIndex(index));
}

// Decodes the frame as far as the data allows. Returns null when there is nothing to show yet or the frame is invalid.
margen_imgcodec_frame* margen_imgcodec_decoder_decode_frame(margen_imgcodec_decoder* decoder, size_t index)
{
    auto frame = decoder->decoder->decodeFrameAtIndex(index);
    if (!frame)
        return nullptr;
    return new margen_imgcodec_frame { WTF::move(*frame) };
}

// The frame's pixels: width * height 32-bit words, rows top to bottom with no padding, each an ARGB colour read as a
// native-endian uint32_t (bytes B, G, R, A on little-endian machines), in sRGB.
const uint8_t* margen_imgcodec_frame_pixels(const margen_imgcodec_frame* frame, size_t* length, int* width, int* height, bool* premultiplied)
{
    auto span = frame->frame.pixels->span();
    *length = span.size();
    *width = frame->frame.size.width();
    *height = frame->frame.size.height();
    *premultiplied = frame->frame.premultiplied;
    return span.data();
}

void margen_imgcodec_frame_free(margen_imgcodec_frame* frame)
{
    delete frame;
}

} // extern "C"
