# Plan: `imgcodec`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

## Purpose

Image decoding: it sniffs the format, parses headers (size, frame count, orientation, alpha, frame durations, repetition) and decodes PNG/JPEG/GIF/WebP/BMP/ICO into straight or premultiplied BGRA pixels. It does this with no paint backend, no Skia and no DOM. Later, behind a paintlist dependency, it would also hold the bitmap-image layer (BitmapImage, BitmapImageSource, ImageFrame*, NativeImageSource), which turns decoded frames into NativeImage handles.

## Depends on

- margen-wtf
- margen-build (build-dependency)
- gfxtypes (stage 2 only; does not exist yet)
- paintlist (stage 2 only; does not exist yet)

## Where its code comes from

- webkit/Source/WebCore/platform/image-decoders/ScalableImageDecoder.{h,cpp}, ScalableImageDecoderFrame.{h,cpp}
- webkit/Source/WebCore/platform/image-decoders/{bmp,gif,ico,jpeg,png,webp}/* (avif/ and jpegxl/ are compiled but empty: scripts/configure.sh:67 sets -DUSE_AVIF=OFF -DUSE_JPEGXL=OFF; leave them out of the crate)
- webkit/Source/WebCore/platform/graphics/ImageBackingStore.h (pixel store only, without image())
- webkit/Source/WebCore/platform/graphics/ImageDecoder.{h,cpp}, ImageDecoderIdentifier.h, MIMESniffer.{h,cpp}
- webkit/Source/WebCore/platform/graphics/lcms/LCMSUniquePtr.h (USE(LCMS) is ON on GTK; png/jpeg decoders use it)
- Stage 2 (after paintlist exists): platform/graphics/{BitmapImage,BitmapImageSource,BitmapImageDescriptor,ImageSource,ImageFrame,ImageFrameAnimator,ImageFrameWorkQueue,NativeImageSource,CachedSubimage,ImageAdapter}.{h,cpp}, ImageObserver.h (all tagged imgcodec in docs/cut/G6-paint-sources.txt lines 13-22, 217-284)
- NOT imgcodec: platform/image-decoders/skia/ImageBackingStoreSkia.cpp (the manifest tags it imgcodec at line 838, but it is the SkImage adapter and belongs to pixpaint); platform/image-decoders/cairo/* (Cairo port, not built)

## Status before this plan

G6 owns the crate. docs/cut/G6-design.md (O3, the table at line 193) and G6-packages.md Z4 set it to be vendored after Z1 and Z2, with a "decode a PNG and a JPEG to RGBA" shim. Measured progress at d03ba494: only G6 P0 has merged (5e0a1495, PR #25: PaintBackend.h and NativeImageBackend.h exist), plus P3/P9/S11 work carried by G3 Z2 (8fc7d73d, a09a7f4a, 3282fbfd). P6 (S7, NativeImage backend and imgcodec's SkImage creation) has NOT landed: NativeImage.h:57-114 still holds PlatformImagePtr m_platformImage, and skia/NativeImageSkia.h does not exist. P10 (SharedBuffer without SkData) has NOT landed: SharedBuffer.h:58 includes skia/core/SkData.h, and :93/:274/:294 use sk_sp<SkData>. Z1 to Z5 have not started. No crates/support/imgcodec directory exists, and the workspace Cargo.toml does not list it. G1 Z-C has landed: Image.cpp:101-117 uses a registered SVGImageCreator, so S17 is unblocked. No commit since the pristine import (5e046b35) touches platform/image-decoders, ImageDecoder.h, BitmapImage.cpp or BitmapImageSource.cpp, so nobody is editing these files now. G5 (G5-design.md:209, p0-results.md:41/71) waits on "backend-free image sizing from imgcodec header parsing" for CachedImage -> SVGImage::resolvedIntrinsicSize.

## Dependencies to cut

### Decoded pixels are turned into a Skia SkImage inside the decoder

**Evidence.** ImageBackingStore.h:31 includes NativeImage.h, and :63 declares PlatformImagePtr image() const; platform/image-decoders/skia/ImageBackingStoreSkia.cpp:35-43 calls SkImages::RasterFromPixmap; ScalableImageDecoder.cpp:222-236 createFrameImageAtIndex returns buffer->backingStore()->image()

**Cut.** ImageBackingStore becomes a plain pixel store. Remove image() and the NativeImage.h include, and add accessors: size(), premultiplyAlpha(), Ref<FragmentedSharedBuffer::DataSegment> pixelStorage(). ImageBackingStoreSkia.cpp becomes a pixpaint adapter that builds the SkImage from a DecodedFrame{Ref<DataSegment>, IntSize, premultiplied}. It stays zero-copy because the DataSegment ref keeps the pixels alive, exactly as today's release callback does. Expose it as a P0b PaintBackend operation, createNativeImage(DecodedFrame&&), with a Null-backend version that holds the pixels.

### The ImageDecoder base vtable reaches NativeImage, ImageFrame and Skia

**Evidence.** ImageDecoder.h:126 has virtual fetchFrameMetaDataAtIndex(..., ImageFrame&), :129 has virtual PlatformImagePtr createFrameImageAtIndex, :131 has createNativeImageAtIndex -> NativeImage::create (ImageDecoder.cpp:157-188); ImageDecoder.h includes PlatformImage.h (-> skia/core/SkImage.h) and GainMap.h

**Cut.** Replace the virtual createFrameImageAtIndex with a virtual std::optional<DecodedFrame> decodeFrameAtIndex(size_t, SubsamplingLevel, const DecodingOptions&). Only ScalableImageDecoder implements it on GTK; the CG, AVF and GStreamer decoders are not built. Move fetchFrameMetaDataAtIndex (de-virtualized) and createNativeImageAtIndex out of ImageDecoder.cpp into a new bitmap-layer TU, platform/graphics/ImageDecoderNativeImage.cpp, as free functions. Their only callers are BitmapImageSource.cpp:489/605 and ImageFrameWorkQueue.cpp:82. ImageDecoder.h then drops PlatformImage.h and the ImageFrame/NativeImage forward uses.

### The decoder frame header pulls in NativeImage

**Evidence.** platform/image-decoders/ScalableImageDecoderFrame.h:34 #include "NativeImage.h" (nothing in the frame uses NativeImage)

**Cut.** Delete the include. The frame needs only Color.h, ImageBackingStore.h, ImageOrientation.h and DecodingOptions.h.

### SharedBuffer is the decoders' input type, but the manifest assigns it to paintlist, and it reaches Skia and IPC shared memory

**Evidence.** docs/cut/G6-paint-sources.txt:3-4 tags SharedBuffer as paintlist; SharedBuffer.h:58 includes SkData.h; SharedBuffer.cpp:31 includes SharedMemory.h, :35 includes wtf/persistence/PersistentCoders.h, :49 includes SkiaSpanExtras.h (pixpaint, manifest line 699), and :81-149 implement IPC through SharedMemory::map/copyBuffer

**Cut.** Apply S15/P10: the SkData alternative becomes a DataSegment::Provider, and create(sk_sp<SkData>) and createSkData move to platform/skia/SharedBufferSkia.h. Move the IPC/SharedMemory and persistence code into a new SharedBufferIPC.cpp that a lower-layer crate never vendors. Reclassify SharedBuffer from paintlist to the support level (gfxtypes, or a tiny data crate), because decoders, fonts and the loader all sit at or below paintlist. Until that crate exists, imgcodec vendors SharedBuffer.{h,cpp} itself, as cssparse already vendors gfxtypes TUs under G6-O2, and records it in UPSTREAM.md as a temporary copy.

### The paint vocabulary includes imgcodec headers (upward edges into imgcodec)

**Evidence.** Image.h:32 #include <WebCore/ImageAdapter.h> with member unique_ptr<ImageAdapter> (Image.h:220); Image.cpp:31/90 Image::nullImage() = BitmapImage::create() (G3 C12); ImageBuffer.cpp:31 #include "BitmapImage.h" (a dead include; no use)

**Cut.** S17 (now unblocked): move Image::create into BitmapImage.cpp. nullImage becomes a static decoder-free Image null object in paintlist (C12). Delete the dead include in ImageBuffer.cpp. Move ImageAdapter out of Image, or reclassify it to paintlist with loadPlatformResource behind a registered provider.

### Platform resource images are a generated build-tree table

**Evidence.** platform/graphics/glib/ImageAdapterGLib.cpp:31 #include "PlatformResourcesData.h" (DerivedSources) and :35-45 BitmapImage::create + platformResourceTable; called from loader/cache/CachedImage.cpp:225-234, platform/ScrollView.cpp:1475, rendering/RenderTheme.cpp:1803-1808

**Cut.** Keep this TU out of imgcodec. loadPlatformResource asks a registered PlatformResourceProvider (bytes by name), and whoever composes the crates (resload, or the program) installs the generated table. imgcodec then decodes the bytes like any other image.

### The bitmap layer needs paint and timers (stage 2)

**Evidence.** BitmapImage.cpp includes GraphicsContext.h and ImageBuffer.h (drawing); CachedSubimage.cpp includes ImageBuffer.h; ImageFrameAnimator.h:30 includes Timer.h and :79 has unique_ptr<Timer>; ImageFrameWorkQueue.cpp:97/116 use callOnMainThread; Timer.cpp/ThreadTimers.cpp are vendored today by crates/cssparse/native/sources.txt (cssparse sits above imgcodec in the CUT-PLAN order)

**Cut.** Move BitmapImage and the other image-source files into a stage-2 module (Cargo feature `bitmap`, or a separate crate; this is a lead decision) that depends on paintlist. Move Timer/ThreadTimers/MainThreadSharedTimer from cssparse to a support-level crate, so neither cssparse nor imgcodec owns them. The animator's frame timer could also become a scheduler interface the host drives.

## Status notes

### 2026-12-16: package imgcodec-prep (branch agent/imgcodec-prep)

The crate is not created yet. The decoders still need code that belongs to crates that do not exist: the out-of-line geometry and colour code (IntRect, Color, DestinationColorSpace) is gfxtypes', and under the one-owner rule imgcodec may not take those files itself; ImageDecoder.h reaches Skia headers through GainMap.h -> DestinationColorSpace.h -> PlatformColorSpace.h:33-34 (S6, a gfxtypes cut planned for a later wave), so a decoder crate today would have to carry Skia headers; and SharedBuffer has no lower-layer owner yet. This package therefore did every cut that needs no other crate.

Verification. Before the source flip (base 35182959), each changed file and the files that use the changed interfaces passed the remote syntax checker (`scripts/margen-vendor --syntax-check`), and a sweep of every TU under webkit/Source/WebCore and webkit/Source/Margen (`--syntax-check-built`, 2812 TUs) failed on exactly the 19 files that fail on that base (include problems of standalone TUs in style/, editing/, page/, rendering/ and Margen/snapshot, none touching these changes). The unified-bundle check (`--bundles`) did not run: the vendor stage failed while copying the base tree (`rsync: mkdir "/private/cache/base/htmlcss" failed`), a tool problem reported to the hub.

After rebasing onto main at b2db0932 (2026-12-17, after the source flip and after margen-wtf took the timers): SharedBuffer.h, graphics/ImageAdapter.h and graphics/ImageFrame.h now live in crates/domtree/native/Source/WebCore/platform/, and this package's edits to them are applied there; no copy exists under webkit/ and `scripts/check-one-owner.py` passes. The syntax checker can only configure the pre-flip layout, so for the check the crates' native/Source trees were copied back over webkit/ as uncommitted files (removed afterwards). With that, 34 files pass: every changed .cpp, ImageDecoderNativeImage.cpp, the 13 decoder TUs (AVIF, BMP, GIF, ICO, JPEG, JPEG XL, PNG, WebP and their readers), BitmapImage, BitmapImageSource, ImageFrame, ImageFrameWorkQueue, NativeImageSource, Image, ImageBuffer, CachedImage, ScrollView, RenderTheme, FontPlatformDataSkia, FontCustomPlatformDataSkia and SkiaConversions. An injected `#error` run confirmed the checker really compiles. `margen-build domtree markdom svgdom rendertree` (the crate that holds the three headers and every crate above it) gives the same results on this branch and on main at 471ea087 (b2db0932 changed no crate): domtree, markdom and svgdom build and fail their test links with the same set of undefined symbols (197, 199 and 197), and rendertree builds and passes 16 tests. No crate's sources.txt lists a changed .cpp file.

Done (paths under webkit/Source/WebCore, except SharedBuffer.h, graphics/ImageAdapter.h and graphics/ImageFrame.h, which are under crates/domtree/native/Source/WebCore/platform/):
- Decoded pixels no longer become a Skia image inside the decoder. ImageBackingStore.h is a plain pixel store: no NativeImage.h, no image(); new premultiplyAlpha() and pixelStorage(). The new value type platform/graphics/DecodedFrame.h (pixels, size, premultiplied; includes only IntSize.h and SharedBuffer.h) is what a decoder hands out. platform/image-decoders/skia/ImageBackingStoreSkia.cpp is deleted: its body is now PaintBackend::createNativeImage(DecodedFrame&&, std::optional<GainMap>&&) in skia/SkiaPaintBackend.cpp, still zero-copy (the SkImage's release callback drops the reference to the pixel storage) and still tagged sRGB. NullPaintBackend returns no image (see docs/STUBS.md).
- The ImageDecoder vtable no longer names NativeImage, ImageFrame or a platform image. createFrameImageAtIndex is replaced by decodeFrameAtIndex, which returns std::optional<DecodedFrame>; ScalableImageDecoder implements it with the same lock and guards. createNativeImageAtIndex is a free function in the new bitmap-layer file platform/graphics/ImageDecoderNativeImage.{h,cpp} (same gain-map and HDR fallback order). fetchFrameMetaDataAtIndex is gone: its only caller, BitmapImageSource::cacheMetadataAtIndex, fills the ImageFrame itself (it was already ImageFrame's friend; ImageFrame no longer befriends ImageDecoder). ImageDecoder.h no longer includes PlatformImage.h. No CG, AVFoundation or GStreamer decoder subclass remains in this tree, so nothing else implemented the old virtual.
- ScalableImageDecoderFrame.h no longer includes NativeImage.h.
- SharedBuffer: the inter-process and persistence code (fromIPCData, toIPCData, decoder()) moved from SharedBuffer.cpp to the new platform/SharedBufferIPC.cpp, so SharedBuffer.cpp no longer includes SharedMemory.h or PersistentCoders.h. The sk_sp<SkData> alternative of DataSegment is gone: SharedBuffer::create(sk_sp<SkData>&&) in platform/skia/SharedBufferSkia.cpp builds a DataSegment::Provider that owns the SkData (zero-copy as before). SharedBuffer.h includes no Skia header (it only forward-declares SkData and sk_sp for the two Skia members), and SharedBuffer.cpp no longer includes SkiaSpanExtras.h.
- ImageBuffer.cpp no longer includes BitmapImage.h (it used nothing from it).
- Built-in images: ImageAdapter::loadPlatformResource asks a provider installed with ImageAdapter::setPlatformResourceProvider (bytes by name) and decodes what it returns. glib/ImageAdapterGLib.cpp keeps the generated PlatformResourcesData.h table but only serves its bytes; it installs itself at startup (installEmbeddedPlatformResources(), also callable by a host), so the integrated engine keeps its icons and imgcodec never sees the generated table.

Remaining, and why:
- Creating crates/support/imgcodec (First task steps 2 to 4) waits for gfxtypes (the geometry and colour TUs and the S6 cut of PlatformColorSpace.h) and for a lower-layer owner of SharedBuffer (support level or gfxtypes): since the source flip SharedBuffer.h belongs to domtree, which sits above imgcodec, while SharedBuffer.cpp is still unowned in webkit/. docs/cut/G6-paint-sources.txt still tags ImageBackingStoreSkia.cpp (now deleted) as imgcodec and SharedBuffer as paintlist, and does not list ImageDecoderNativeImage.cpp, DecodedFrame.h or SharedBufferIPC.cpp; that manifest belongs to another package.
- SharedBuffer::create(sk_sp<SkData>&&) and createSkData() are still SharedBuffer members (declared with forward declarations, defined in platform/skia/SharedBufferSkia.cpp). Turning them into free functions in a new platform/skia/SharedBufferSkia.h needs their callers changed: platform/graphics/skia/FontPlatformDataSkia.cpp (textshape), FontCustomPlatformDataSkia.cpp and SkiaConversions.cpp, which other packages own.
- Image::create and Image::nullImage (S17, C12) are paintlist's cut and are being done in the paintlist package. Until that lands, Image.cpp still builds a BitmapImage. ImageAdapter.cpp still creates a BitmapImage in loadPlatformResource; whether ImageAdapter becomes a paintlist file or moves out of Image is a lead decision.
- Stage 2 (BitmapImage, BitmapImageSource, ImageFrame*, NativeImageSource, CachedSubimage, ImageAdapter): waits for paintlist. Timer, ThreadTimers and MainThreadSharedTimer, which ImageFrameAnimator needs, are in margen-wtf since 2026-12-17, so they no longer block it. Whether stage 2 is a Cargo feature of imgcodec or a separate crate is still a lead decision.
- ImageDecoder.h still includes GainMap.h, which reaches Skia through PlatformColorSpace.h until S6 lands.
- The integrated engine installs the built-in image provider only through the static initialiser in glib/ImageAdapterGLib.cpp. If the linker drops that file from a static library, built-in images are empty (loadPlatformResource now logs a warning). The engine's start-up, Margen::ensurePlatformStrategiesInstalled() in webkit/Source/Margen/MargenPlatformStrategies.cpp, next to its installSkiaPaintBackend() call, should also call WebCore::installEmbeddedPlatformResources() under USE(GLIB). That file is outside this package and was reported to the hub.

### 2026-12-17: package imgcodec-crate (branch agent/imgcodec-crate)

The crate exists: `crates/support/imgcodec`, the decoder core (stage 1). Decisions are in [DECISIONS.md](../DECISIONS.md) ("imgcodec, the image decoding crate"), gaps in [STUBS.md](../STUBS.md) ("imgcodec").

Done:
- Git-moved from `webkit/` (34 files, 14 translation units): `ImageDecoder.{h,cpp}`, `ImageDecoderIdentifier.h`, `DecodedFrame.h`, `ImageBackingStore.h`, `lcms/LCMSUniquePtr.h`, and all of `platform/image-decoders/` except `cairo/` (`ScalableImageDecoder`, its frames, and the BMP, GIF, ICO, JPEG, PNG and WebP decoders, plus the AVIF and JPEG XL decoders, which compile to nothing because `USE_AVIF` and `USE_JPEGXL` are off). `sources.txt`, `forwarding.tsv` and `PROVENANCE.tsv` (with `moved_from`) are written; `scripts/check-one-owner.py` passes.
- Dependencies: `resload` (`SharedBuffer`, so the crate sits above `resload`), `gfxtypes` and `margen-wtf`. `GainMap.h` moved from `domtree` to `gfxtypes` (an empty struct outside Apple ports). The one source edit is a dead include of `NotImplemented.h` removed from `ScalableImageDecoder.cpp`. The plan's waits on gfxtypes, a lower `SharedBuffer` owner and the Timer move are all resolved.
- Codec libraries: libpng, libjpeg(-turbo), libwebp, libwebpdemux and lcms2, found with pkg-config by `build.rs`; their `-dev` packages were added to `.depot/cargo.Dockerfile`. No Skia, no `NativeImage`, no DOM: `tests/boundary.rs` checks the include closure and the linked test program's symbols with `nm`.
- Rust API (`Decoder`, `Frame`, `probe`, `Options`, `Status`, `Repetition`, `Orientation`) over a C ABI in `shim/imgcodec_ffi.cpp`.
- Tests: 32, over 14 committed sample images (`tests/data`, written by `tests/data/make-samples.py`), covering most of "Tests to add" below: PNG (RGBA, interlaced, 16-bit), JPEG (baseline, progressive, EXIF orientation), GIF (frame count, durations with the 10 ms rule, loop count, composited frame), WebP (lossless, lossy, animated), BMP (24- and 32-bit), ICO with BMP and PNG entries, CUR hot spot, header-only probing and status progression, truncated, corrupt, short and zero-sized input, decoders moving between threads.
- `margen-build` of every crate gives the same results as `main` (6c42bf26); `imgcodec` passes all its tests.

Not done, and why:
- `MIMESniffer` is not in the crate: it sniffs audio and video types, not images, and has no caller (so `tests/sniff.rs` from the list below does not apply; signature detection is tested through `Decoder`).
- `ImageDecoderNativeImage.{h,cpp}` and the rest of stage 2 (the drawable-image layer) wait for `paintlist`. Whether stage 2 becomes a feature of this crate or a crate of its own is still open.
- The whole-engine comparison (the same samples decoded by the engine build give identical pixels) was not run: the whole-engine build is no longer maintained.
- AVIF and JPEG XL stay off (no libavif or libjxl in the build image).

## Ready to start

Yes.

### Waits for

- Lead assignment: the S7 imgcodec part of G6 P6 (ImageBackingStoreSkia.cpp) and G6 P10 (SharedBuffer SkData) are either folded into this task or merged first; neither has landed at d03ba494
- Access to a configured engine build tree (build/htmlcss) to run extract-native.py / vendor-crates.sh; today it exists only on the old build container
- Stage 2 (BitmapImage and the image-source layer) waits for the gfxtypes and paintlist crates (G6 Z3), the Timer move out of cssparse, and the S17/C12 Image.cpp cuts

## First task

Goal: create crates/support/imgcodec as a decoder-only native crate that builds and tests alone with `margen-build imgcodec`. Its only native dependency is margen-wtf. It contains no Skia symbols, no NativeImage, no GraphicsContext and nothing above platform/. Paths below are relative to webkit/Source/WebCore.

Steps:
1. Source cuts in the engine. Keep each step a separate, buildable commit. The monolithic build stays green and image reftests unchanged.
   a. ImageBackingStore.h: remove `#include "NativeImage.h"` and `PlatformImagePtr image() const`. Add `const IntSize& size()` (if not already public), `bool premultiplyAlpha() const`, and `Ref<FragmentedSharedBuffer::DataSegment> pixelStorage() const`.
   b. Add a value type `DecodedFrame { Ref<FragmentedSharedBuffer::DataSegment> pixels; IntSize size; bool premultiplied; }` in a new header platform/graphics/DecodedFrame.h. It includes only SharedBuffer.h and IntSize.h.
   c. ImageDecoder.h/.cpp: replace the pure virtual `createFrameImageAtIndex` with `virtual std::optional<DecodedFrame> decodeFrameAtIndex(size_t, SubsamplingLevel, const DecodingOptions&) = 0`, and drop `#include <WebCore/PlatformImage.h>`. Move `fetchFrameMetaDataAtIndex` (make it non-virtual) and `createNativeImageAtIndex` to free functions in a new platform/graphics/ImageDecoderNativeImage.{h,cpp}. Update the callers in BitmapImageSource.cpp:489/605 and ImageFrameWorkQueue.cpp:82, preserving call order and the gain-map/HDR fallback logic at ImageDecoder.cpp:176-179.
   d. ScalableImageDecoder.{h,cpp}: implement decodeFrameAtIndex. Take the same lock, apply the same empty-size, invalid and no-backing-store guards as lines 222-236, and return the backing store's pixelStorage, size and premultiply flag. ScalableImageDecoderFrame.h: drop the NativeImage.h include.
   e. Add a P0b commit that touches only PaintBackend.h/.cpp, NullPaintBackend.{h,cpp} and skia/SkiaPaintBackend.{h,cpp}: `RefPtr<NativeImage> createNativeImage(DecodedFrame&&)`. Move the body of skia/ImageBackingStoreSkia.cpp into it, keeping zero-copy: SkImages::RasterFromPixmap with a release proc that derefs the DataSegment. createNativeImageAtIndex calls paintBackend().createNativeImage(...) and then attaches the gain map as today.
   f. SharedBuffer: do S15. The sk_sp<SkData> alternative becomes a DataSegment::Provider; create(sk_sp<SkData>) and createSkData move to platform/skia/SharedBufferSkia.h. Split the SharedMemory/IPC and persistence code (SharedBuffer.cpp:31, 35, 81-149) into a new platform/SharedBufferIPC.cpp. Request the Sources.txt and ImageDecoders.cmake lines from the lead.
2. Vendor the crate. Add scripts/native/imgcodec.sources: platform/image-decoders/ScalableImageDecoder.cpp, ScalableImageDecoderFrame.cpp, bmp/BMPImageDecoder.cpp, bmp/BMPImageReader.cpp, gif/GIFImageDecoder.cpp, gif/GIFImageReader.cpp, ico/ICOImageDecoder.cpp, jpeg/JPEGImageDecoder.cpp, png/PNGImageDecoder.cpp, webp/WEBPImageDecoder.cpp, platform/graphics/ImageDecoder.cpp, MIMESniffer.cpp, platform/SharedBuffer.cpp (temporary copy until a support crate owns it; say so in UPSTREAM.md). Derive imgcodec.flags from cssparse.flags. Add an imgcodec case to scripts/vendor-crates.sh with `--skip-vendored crates/internal/margen-wtf` and the standard WTF/bmalloc --exclude. Run it on a configured build tree, then add whatever out-of-line geometry/color TUs the link reports (IntRect.cpp, etc.). Never add Skia headers: if the scan pulls in skia/, a cut in step 1 is incomplete.
3. Write the crate. Cargo.toml has `links = "margen_imgcodec"`, depends on margen-wtf, and has build-deps margen-build, cc and pkg-config. build.rs follows crates/cssparse/build.rs: Native::new().root(native).dep("margen_wtf"), define BUILDING_WebCore and USE_LCMS as the engine does, compile native/sources.txt plus shim/imgcodec_ffi.cpp, and pkg-config link libpng, libjpeg, libwebp, libwebpdemux and lcms2. The shim exposes a C ABI: imgcodec_decoder_new(bytes, len, all_data_received), _size, _frame_count, _frame_duration_ms, _repetition_count, _orientation, _decode_frame(index, out_ptr, out_len, out_premultiplied), _free. src/lib.rs provides the safe API: `probe(&[u8]) -> Result<Info>` and `Decoder::new(&[u8]).frame(i) -> Frame { width, height, bgra: Vec<u8> }`.
4. Write the tests listed in tests_to_add, with tiny committed fixtures under crates/imgcodec/tests/fixtures. Add `scripts/check-isolation.sh imgcodec 'Sk[A-Z]|sk_sp|Gr[A-Z]|skgpu|WebCore::(NativeImage|GraphicsContext|ImageBuffer|BitmapImage|Render[A-Z]|Document|Node|Element|Page|LocalFrame|Style::|Font)' margen-wtf margen-build`.

Done when: `margen-build imgcodec` passes (cargo build -p imgcodec && cargo test -p imgcodec), including all new tests; check-isolation passes; check-vendored-snapshots.py passes; margen-wtf, cssparse and htmlparse still pass; the monolithic build, check-quick.sh (ratchet GREEN) and the image reftests are unchanged; g6-gate.sh --report-only shows the imgcodec Skia seams (10 today, G6-design.md:66) going to 0 for the decoder TUs. No test, golden list or tolerance is weakened.

## Tests to add

- tests/decode_png.rs: 2x2 RGBA PNG fixture -> exact BGRA pixels, size and hasAlpha; also an interlaced PNG and a 16-bit PNG
- tests/decode_jpeg.rs: baseline and progressive 8x8 JPEG -> size, pixels within ±1 (libjpeg IDCT), plus EXIF orientation read from frameOrientationAtIndex
- tests/decode_gif.rs: 3-frame animated GIF -> frameCount 3, frameDurationAtIndex (including the <11ms -> 100ms clamp from ScalableImageDecoder.cpp), repetitionCount, frame 2 composited pixels
- tests/decode_webp.rs: lossless and lossy WebP, plus animated WebP through demux
- tests/decode_bmp_ico.rs: BMP 24/32-bit; ICO with an embedded PNG (ICO -> PNGImageDecoder path); CUR hotSpot()
- tests/probe.rs: header-only probe (size available with only the first N bytes through setData(partial, allDataReceived=false)) for G5's backend-free sizing; encodedDataStatus progression
- tests/robustness.rs: truncated, corrupt and zero-size inputs return errors or Partial without crashing; ScalableImageDecoder::create returns null for under 14 bytes and for unknown signatures
- tests/sniff.rs: MIMESniffer image MIME detection for each signature
- tests/isolation.rs or a check-isolation.sh invocation: the linked test binary has no symbol matching 'Sk[A-Z]|sk_sp|Gr[A-Z]|skgpu|WebCore::(NativeImage|GraphicsContext|ImageBuffer|BitmapImage|Image::|Render[A-Z]|Document|Node|Element|Page|LocalFrame|Style::|Font)'
- Monolithic comparison (final, not per-crate): the same fixtures decoded by the engine build produce byte-identical pixels

## Files outside the crate that change

- webkit/Source/WebCore/platform/graphics/ImageBackingStore.h (drop NativeImage.h and image(); add pixelStorage()/premultiplyAlpha() accessors)
- webkit/Source/WebCore/platform/image-decoders/skia/ImageBackingStoreSkia.cpp (becomes the pixpaint adapter DecodedFrame -> SkImage; G6 P6 owns this file)
- webkit/Source/WebCore/platform/graphics/ImageDecoder.h, ImageDecoder.cpp (decodeFrameAtIndex; remove fetchFrameMetaDataAtIndex/createNativeImageAtIndex)
- webkit/Source/WebCore/platform/image-decoders/ScalableImageDecoder.h, ScalableImageDecoder.cpp, ScalableImageDecoderFrame.h
- new webkit/Source/WebCore/platform/graphics/ImageDecoderNativeImage.{h,cpp} (bitmap layer: the moved free functions, which call paintBackend().createNativeImage)
- webkit/Source/WebCore/platform/graphics/BitmapImageSource.cpp (lines 489, 605) and ImageFrameWorkQueue.cpp (line 82): caller switch
- webkit/Source/WebCore/platform/graphics/PaintBackend.h, PaintBackend.cpp, NullPaintBackend.{h,cpp}, skia/SkiaPaintBackend.{h,cpp} (P0b: createNativeImage(DecodedFrame&&))
- webkit/Source/WebCore/platform/SharedBuffer.h, SharedBuffer.cpp, new platform/SharedBufferIPC.cpp, new platform/skia/SharedBufferSkia.h (P10/S15; G6 P10 owns these)
- webkit/Source/WebCore/Sources.txt, SourcesGTK.txt, platform/ImageDecoders.cmake, Headers.cmake (new TUs; ImageBackingStoreSkia moves to the pixpaint block)
- webkit/Source/WebCore/platform/graphics/ImageBuffer.cpp (remove the dead BitmapImage.h include, line 31)
- docs/cut/G6-paint-sources.txt (ImageBackingStoreSkia.cpp -> pixpaint; SharedBuffer -> support/gfxtypes; new ImageDecoderNativeImage -> imgcodec bitmap layer)
- scripts/native/imgcodec.sources, scripts/native/imgcodec.flags (new), scripts/vendor-crates.sh (new imgcodec case with --skip-vendored crates/internal/margen-wtf)
- Cargo.toml (workspace members += crates/support/imgcodec)
- docs/DECISIONS.md (SharedBuffer reclassification, the imgcodec core/bitmap split)

## Risks

- The crate name covers two different things. The G6 manifest puts both the pure decoders and the paint-facing BitmapImage/ImageSource/ImageFrame layer in imgcodec (G6-design.md:193). The second layer needs paintlist (Image base, NativeImage, GraphicsContext, ImageBuffer) and timers. Putting both in one crate makes imgcodec wait for paintlist and bloats the decoder-only test binary. Recommended: a decoder core now, with the bitmap layer as a feature or a separate crate after G6 Z3. The lead must decide.
- It overlaps with paintlist. Image.h embeds ImageAdapter (imgcodec), and Image::nullImage builds a BitmapImage (G3 C12). Until S17 and C12 land, paintlist and imgcodec depend on each other.
- It overlaps with pixpaint. ImageBackingStoreSkia.cpp is tagged imgcodec (manifest line 838), but it is the Skia image adapter. Keeping it in imgcodec would put Skia inside imgcodec and break the 'no Skia raster backend' bound of Z4.
- SharedBuffer ownership is unresolved. The manifest says paintlist, but decoders, fonts (textshape) and the loader all need it. A temporary copy in imgcodec risks ODR/duplicate definitions once paintlist or a support crate also vendors SharedBuffer.cpp. domtree already vendors SharedBuffer.h, BitmapImage.h, NativeImage.h and PlatformImage.h as headers (crates/domtree/native/MANIFEST.tsv), so those headers must later come through the lower crate via --skip-vendored rather than being duplicated.
- Timer/ThreadTimers/MainThreadSharedTimer are vendored by cssparse, which sits above imgcodec. Stage 2 (ImageFrameAnimator) cannot depend on cssparse, so those files need a support-level home first.
- File ownership collides with G6 P6 (owns ImageBackingStoreSkia.cpp and NativeImage*) and G6 P10 (owns SharedBuffer.*), and the shared PaintBackend headers require P0b commits. If those packages are assigned elsewhere at the same time, rebases will be needed.
- Vendoring needs a configured build/htmlcss, which exists only on the old build container. The decoder closure probably needs no DerivedSources headers apart from PlatformResourcesData.h, which this plan keeps out, but extract-native.py's flags still point at WebCore/PrivateHeaders.
- System libraries libpng, libjpeg, libwebp/libwebpdemux and lcms2 must exist on the remote builder. AVIF and JPEG XL are off in the Margen configure, so including their sources (manifest lines 828-829, 836) would vendor empty TUs or pull in libavif/libjxl if the flags differ.
- Pixel parity: changing createFrameImageAtIndex must keep zero-copy and the premultiply/sRGB colour-space tagging (ImageBackingStoreSkia.cpp:38 uses SkColorSpace::MakeSRGB). Otherwise image reftests can drift.
- The CG, AVF and GStreamer ImageDecoder subclasses are not built in Margen but will not compile after the virtual signature change. That is acceptable for the fork, but record it in DECISIONS.md.

## Size

About 22 hours; about 18 C++ files.

Stale upstream test: `webkit/Tools/TestWebKitAPI/Tests/WebCore/ImageDecoderTests.cpp` still calls `ImageDecoder::createFrameImageAtIndex`, which this cut removed. Margen does not build it (`ENABLE_TOOLS=OFF`); the imgcodec crate tests replace it.
