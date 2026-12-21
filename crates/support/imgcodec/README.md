# imgcodec

WebKit's image decoders: PNG, JPEG, GIF, WebP, BMP and ICO/CUR files to plain 32-bit pixels, with their size, frame count, frame durations, loop count, EXIF orientation and cursor hot spot. Every answer comes from the engine's own decoders, so it is the answer WebKit gives when it shows the image.

## What it is

When WebKit shows an image, it hands the bytes it has received to an `ImageDecoder`, which recognises the format by its signature, reads the header (the size is known long before the pixels) and decodes frames into a pixel buffer as more data arrives. This crate holds those decoders and nothing that draws: a decoded frame is an array of pixels, and turning it into something drawable (a Skia image, a texture) is a paint backend's job, outside this crate. It reads no files and opens no connections; the caller passes the bytes.

| Area | Engine code |
|---|---|
| The decoder interface | `ImageDecoder` (format-independent: size, frames, durations, orientation, `decodeFrameAtIndex`), `DecodedFrame` (the pixels it hands out), `ImageDecoderIdentifier` |
| The decoders' common base | `ScalableImageDecoder` (signature sniffing, the frame cache, locking), `ScalableImageDecoderFrame`, `ImageBackingStore` (the pixel buffer) |
| Formats | `PNGImageDecoder` (libpng), `JPEGImageDecoder` (libjpeg-turbo), `GIFImageDecoder` and `GIFImageReader` (WebKit's own), `WEBPImageDecoder` (libwebp and its demuxer, for animations), `BMPImageDecoder` and `BMPImageReader`, `ICOImageDecoder` (ICO and CUR, with BMP or PNG entries) |
| Colour | `LCMSUniquePtr` (Little CMS): PNG and JPEG pixels with an embedded ICC profile are converted to sRGB |
| Not built | The AVIF and JPEG XL decoders are here but compile to nothing: the build configuration has `USE_AVIF` and `USE_JPEGXL` off, as the engine's had (see [STUBS.md](../../../docs/STUBS.md)) |

It depends on `resload` (the `SharedBuffer` the decoders read and the storage the pixels live in), `gfxtypes` (sizes, colours and the image value types) and `margen-wtf`.

## What it takes and gives

| Takes | Gives |
|---|---|
| The bytes of an image file received so far, and whether that is all | The format (its usual file name extension), how far decoding got (`Status`), the size |
| The same, as more arrives | The frame count; each frame's size, completeness, alpha, duration and EXIF orientation; the loop count; a cursor's hot spot |
| A frame index | The frame's pixels: width × height × 4 bytes, blue, green, red, alpha, in sRGB, premultiplied unless asked otherwise. For GIF and animated WebP, a frame is the whole picture at that point of the animation |

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `Decoder` | `new(bytes)` for a whole file, `with_options(bytes, all_data_received, Options)` for part of one; `set_data` as more arrives; `status`, `size`, `frame_count`, `repetition`, `filename_extension`, `hot_spot`; per frame `frame_size`, `frame_is_complete`, `frame_has_alpha`, `frame_duration`, `frame_orientation`, `decode_frame` |
| `Frame` | `width`, `height`, `premultiplied`, `bgra`; `pixel(x, y)` |
| `probe(bytes)` | The format and size from the first bytes of a file, without decoding pixels |
| `Options` | Premultiplied alpha (default on) and colour profile conversion (default on) |
| `Status`, `Repetition`, `Orientation` | How far decoding got, how often an animation plays, how a frame must be turned |

```rust
let bytes = std::fs::read("picture.gif").unwrap();
let mut decoder = imgcodec::Decoder::new(&bytes).expect("a supported image format");
for index in 0..decoder.frame_count() {
    let frame = decoder.decode_frame(index).unwrap();
    println!("{}x{} for {:?}", frame.width, frame.height, decoder.frame_duration(index));
}
```

**Threading.** A `Decoder` can move to another thread; one decoder is used from one thread at a time. Its native calls run on the process's one engine thread ([`margen_wtf::engine`](../../internal/margen-wtf/README.md#the-engine-thread)), which every Margen crate shares, so decoding is serialized with the other crates' native work. WebKit's decoders are thread-safe (the engine decodes on worker threads), so a decoding pool is possible later; see [DECISIONS.md](../../../docs/DECISIONS.md), "One engine thread".

## Building

`build.rs` compiles `native/sources.txt` and `shim/imgcodec_ffi.cpp`, and finds the codec libraries with pkg-config: `libpng`, `libjpeg`, `libwebp`, `libwebpdemux` and `lcms2`. Their development packages must be installed (on Debian and Ubuntu: `libpng-dev libjpeg-turbo8-dev libwebp-dev liblcms2-dev`; the remote build image, `.depot/cargo.Dockerfile`, has them). GIF, BMP and ICO need no library.

## Tests

The tests decode small sample images in [tests/data](tests/data), written by [tests/data/make-samples.py](tests/data/make-samples.py), and check sizes, frame counts, durations, loop counts, orientation, hot spots and pixel values for every format, data arriving in pieces, and bad input (too short, unknown, truncated, corrupt, zero-sized). `tests/boundary.rs` checks that every include resolves to this crate or the crates below it, and that the linked test program contains no Skia, drawable-image, font, DOM or rendering code.
