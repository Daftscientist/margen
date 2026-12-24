# imgcodec

WebKit's image decoders: PNG, JPEG, GIF, WebP, BMP and ICO/CUR files to plain 32-bit pixels.

A support crate. The pipeline crates pull it in; you rarely name it yourself.

## What it is

When WebKit shows an image it hands the bytes it has received to a decoder, which recognises the format by its signature, reads the header (the size is known long before the pixels) and decodes frames as more data arrives. This crate holds those decoders and nothing that draws: a decoded frame is an array of pixels, and turning it into something drawable is a paint backend's job. It reads no files and opens no connections; you pass the bytes. Every answer comes from the engine's own decoders, so it is the answer WebKit gives.

| Takes | Gives |
|---|---|
| The bytes of an image file received so far, and whether that is all | The format, how far decoding got, the size, the frame count, each frame's duration, alpha and EXIF orientation, the loop count, a cursor's hot spot |
| A frame index | The frame's pixels: width by height by 4 bytes, blue, green, red, alpha, in sRGB. For GIF and animated WebP a frame is the whole picture at that point of the animation |

PNG and JPEG pixels with an embedded ICC profile are converted to sRGB. A PNG file that ends too early gives the rows it has: `decode_frame` returns them and `frame_is_complete` says no, as while a file is still arriving. The AVIF and JPEG XL decoders are not built, as in the engine's build configuration ([docs/STUBS.md](../../../docs/STUBS.md)).

## Rust API

In [src/lib.rs](src/lib.rs): `Decoder` (`new` for a whole file, `with_options` and `set_data` for data arriving in pieces, then `size`, `frame_count`, `frame_duration`, `decode_frame` and more), `Frame`, `probe` (format and size from the first bytes), `Options`, `Status`, `Repetition` and `Orientation`. A `Decoder` can move to another thread; its native calls run on the process's one engine thread ([`margen_wtf::engine`](../../internal/margen-wtf/README.md#the-engine-thread)).

```rust
let bytes = std::fs::read("picture.png").unwrap();
let mut decoder = imgcodec::Decoder::new(&bytes).expect("a supported image format");
let (width, height) = decoder.size().expect("the header was readable");
let frame = decoder.decode_frame(0).expect("the first frame decodes");
assert_eq!((frame.width, frame.height), (width, height));
let [blue, green, red, alpha] = frame.pixel(0, 0);
```

## Crates it pulls in

[`margen-wtf`](../../internal/margen-wtf/README.md), [`resload`](../resload/README.md) (the `SharedBuffer` the decoders read) and [`gfxtypes`](../../internal/gfxtypes/README.md) (sizes, colours and image value types). `build.rs` finds `libpng`, `libjpeg`, `libwebp`, `libwebpdemux` and `lcms2` with pkg-config; on Debian and Ubuntu install `libpng-dev libjpeg-turbo8-dev libwebp-dev liblcms2-dev`. GIF, BMP and ICO need no library.

Its C++ is listed in [native/sources.txt](native/sources.txt); [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit. Edit the files here.

## Build and test

```bash
cargo test -p imgcodec
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). The tests decode the sample images in [tests/data](tests/data) (made by [make-samples.py](tests/data/make-samples.py)) and check sizes, frame counts, durations, loop counts, orientation, hot spots and pixel values for every format, data arriving in pieces, and bad input. [tests/boundary.rs](tests/boundary.rs) checks that no Skia, font, DOM or rendering code is linked.
