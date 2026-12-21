# Plan: `paintlist`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

## Purpose

paintlist holds the backend-neutral painting vocabulary: the abstract GraphicsContext with its state and the Null and Bifurcated contexts, the display list (items, Recorder, RecorderImpl, replay, asText), ImageBufferDisplayListBackend, the PaintBackend registry and NullPaintBackend, and the backend-neutral resource models. Those models are Path/PathStream/PathImpl, Gradient, Pattern, NativeImage/ImageBuffer as handles, the FilterEffect graph, the ControlPart models and the PaintFont/PreparedGlyphRun handles. It must reach no Skia, GPU, font implementation, image decoder or upper layer (G6 design section 0, CUT-PLAN line 5: support < gfxtypes < paintlist < textshape/imgcodec < pixpaint < tokenizers ...).

## Depends on

- margen-wtf
- gfxtypes (does not exist yet; G6 D2/O2: geometry, Color, DestinationColorSpace, transforms, value enums, PreserveAspectRatio)
- margen-build (build-dependency)

## Where its code comes from

- webkit/Source/WebCore/platform/graphics/{GraphicsContext,GraphicsContextState,GraphicsContextSwitcher,GraphicsStyle,NullGraphicsContext,BifurcatedGraphicsContext,TransparencyLayerContextSwitcher,ImageBufferContextSwitcher}.{h,cpp}
- webkit/Source/WebCore/platform/graphics/displaylists/** (DisplayList, DisplayListItem, DisplayListItems, DisplayListRecorder, DisplayListRecorderImpl)
- webkit/Source/WebCore/platform/graphics/{PaintBackend,NullPaintBackend}.{h,cpp}, PaintFont.h, PreparedGlyphRun.h, GradientRendererCache.h, NativeImageBackend.h, FilterImageBackingStore.h
- webkit/Source/WebCore/platform/graphics/{Path,PathImpl,PathStream,PathUtilities,PathTraversalState}.{h,cpp}, PlatformPathImpl.h, PlatformPath.h
- webkit/Source/WebCore/platform/graphics/{Gradient,GradientColorStop,GradientColorStops,GradientImage,Pattern,SourceBrush,SourceImage}.{h,cpp}
- webkit/Source/WebCore/platform/graphics/{ImageBuffer,ImageBufferBackend,ImageBufferAllocator,ImageBufferDisplayListBackend,NullImageBufferBackend,PixelBuffer,ByteArrayPixelBuffer,ShareableBitmap,ShareableBitmapHandle}.{h,cpp}, ImageBufferPlatformBackend.h
- webkit/Source/WebCore/platform/graphics/{NativeImage,Image,GeneratedImage,ColorImageGeneratedImage,CrossfadeGeneratedImage,NamedImageGeneratedImage,Icon}.{h,cpp}, PlatformImage.h, SystemImage.h
- webkit/Source/WebCore/platform/graphics/filters/{FE*,Filter,FilterEffect,FilterFunction,FilterImage,FilterOperation,FilterOperations,FilterRenderingMode,FilterResults,SourceAlpha,SourceGraphic,*LightSource}.{h,cpp} (not filters/skia, filters/software, cpu/arm/filters, which are pixpaint)
- webkit/Source/WebCore/platform/graphics/controls/** (ControlPart models, ControlFactory, EmptyControlFactory)
- webkit/Source/WebCore/platform/graphics/GraphicsTZoneImpls.cpp (paintlist part after the S18 split)
- Manifest: docs/cut/G6-paint-sources.txt rows tagged paintlist (219 files, 85 TUs; all exist at d03ba494)

## Status before this plan

G6 (docs/cut/G6-design.md, G6-packages.md) covers paintlist. The crate does not exist: there is no crates/paintlist, and it is not a workspace member in Cargo.toml. gfxtypes, pixpaint, textshape, imgcodec and margen-skia are absent as well.

Done:
- G6 P0, merged as PR #25 (5e0a1495; de17a8c5, 73300320, 40034850). It added PaintBackend.h/.cpp, NullPaintBackend, PaintFont.h, PreparedGlyphRun.h, GradientRendererCache.h, NativeImageBackend.h, FilterImageBackingStore.h, skia/SkiaPaintBackend, skia/SkiaConversions, skia/SkiaGPUBridge.h, scripts/g6-gate.sh and g6-paint-includes.py, plus the manifest. Baseline after P0: 73 paintlist seams, 6.11 MB plain, 1.39 MB after cuts. Include violations are 166 of 219 paintlist files (8758).
- G6 P3 (S3, Path through the registry) was done by G3 Z2 (PR #61, 8fc7d73d, bc25c685, 444f2bc9, 2200a834). Path.cpp:95-109 now calls createBackendPathImpl(), which falls back to PathStream with no backend.
- G6 P9 S8 (filter appliers) was done by G3 Z2 (a09a7f4a) and G3 SV2 (c45a791d, dae98df9). FE*.cpp no longer include applier headers; FilterEffect.cpp:33 goes through PaintBackend.h.
- The CompositeOperation.h move (part of P2/S11) was done by G3 Z (3282fbfd).
- paintBackend() has no fallback (PaintBackend.cpp:50-57). installNullPaintBackend() is in NullPaintBackend.h:22.

NOT done, verified in the tree:
- P1: Color.h:46 still includes SkColor.h; PlatformColorSpace.h:33-34 includes SkColorSpace/SkData; DestinationColorSpace.cpp:36-100 uses sk_sp<SkColorSpace>.
- P2: USE(SKIA) members remain in FloatRect.h:229-231, IntRect.h:223, AffineTransform.h:76-77, FloatRoundedRect.h:98, TransformationMatrix.h:48.
- P4: Gradient.h:43 includes SkShader.h; skia/GradientSkia.cpp:136,208 still define Gradient::shader and Gradient::fill. Pattern.h:45-46 includes SkShader.h and SkiaGPUTypes.h.
- P5: ImageBuffer.cpp:52-59 includes GLContext, ImageBufferSkiaAcceleratedBackend, PlatformDisplay, SkiaSerializedImageBuffer and Ganesh headers; ImageBufferPlatformBackend.h:33 includes ImageBufferSkiaUnacceleratedBackend.h; ImageBufferBackend.h:31 includes GraphicsLayerContentsDisplayDelegate.h.
- P6: PlatformImage.h:37 includes SkImage.h; NativeImage members live in skia/NativeImageSkia.cpp:41-126.
- P7: GraphicsContext.h:34 includes FontCascade.h; virtual drawText/drawBidiText/drawEmphasisMarks remain at GraphicsContext.h:310-311 and GraphicsContext.cpp:170-198. DisplayListItems.h:34-35 includes Font.h and GlyphBuffer.h and holds Ref<const Font> (:498-519) and sk_sp<SkTextBlob> (:560). DisplayListItems.cpp:38 includes GraphicsContextSkia.h and does a static_cast at :297.
- P8: not started.
- P9 rest: FEImage.h:29 includes svg/SVGPreserveAspectRatioValue.h; PreserveAspectRatio.h does not exist; FilterImage.h:42-43 includes SkPicture headers.
- P10: SharedBuffer.h:58 includes SkData.h.
- P11: ControlFactory::create is defined twice (controls/ControlFactory.cpp:38 and adwaita/ControlFactoryAdwaita.cpp:55). GraphicsLayer::create is still selected at link time.
- Z1-Z5: not started.

## Status note, 2026-12-17 (package paintlist-prep)

The crate itself is not created yet: it needs gfxtypes, which does not exist. This package made the cuts that can be made in the source before gfxtypes and pixpaint exist. It was rebased onto main after the source flip (#71) and after webnames (#86): edits to files that now live in a crate are made in that crate's `native/` copy.

Done (each line names where the file lives now):
- **ImageBuffer creation (P5/S2).** With Skia, `ImageBuffer::create` asks `paintBackend().createImageBuffer(...)` and `sinkIntoSerializedImageBuffer` asks `paintBackend().serialize(...)`; the choice between the accelerated, unaccelerated and display-list backends moved unchanged into `SkiaPaintBackend::createImageBuffer`. webkit/.../ImageBuffer.cpp no longer includes GLContext, PlatformDisplay, the Skia accelerated backend, SkiaSerializedImageBuffer, the Ganesh headers, HostWindow, MIMETypeRegistry or ImageUtilities; ProcessCapabilities is included only for IOSurface. ImageBufferPlatformBackend.h names no Skia backend. In crates/cssparse/native: ImageBufferBackend.h forward-declares GraphicsLayerContentsDisplayDelegate instead of including it, and ImageBuffer.h no longer includes PlatformScreen.h (it declares `PlatformDisplayID` itself, the same alias).
- **Pixel conversion.** The SkPixmap fast path moved from PixelBufferConversion.cpp to `SkiaPaintBackend::convertImagePixels`, a new `PaintBackend` operation (the null backend has none and returns false). `convertImagePixels()` asks `convertImagePixelsWithBackend()` first, which answers false when no backend is installed, so the portable loops work without a rasteriser. PixelBufferConversion.{h,cpp} are now backend-neutral and belong to paintlist, not pixpaint.
- **Gradient::fill (P4, first half).** `Gradient::fill` calls `paintBackend().fillGradient(...)`; the Skia drawing moved into `SkiaPaintBackend::fillGradient`, and `Gradient::stopsChanged` (a no-op with Skia) moved to Gradient.cpp.
- **Filter graph (P9 S16, S8 rest).** New `PreserveAspectRatio` (gfxtypes) holds the align and meet-or-slice value with `transformRect` and `getCTM`, moved unchanged from `SVGPreserveAspectRatioValue`, which now derives from it and keeps parsing, serialization and the DOM setters. FEImage holds a `PreserveAspectRatio` and includes nothing from svg/. FilterImage.h (crates/cssparse/native) no longer includes the SkPicture headers (nothing in it used them). Until gfxtypes exists, PreserveAspectRatio.h lives in crates/markdom/native (beside SVGPreserveAspectRatioValue.h, which includes it) and PreserveAspectRatio.cpp in crates/svgdom/native (beside SVGPreserveAspectRatioValue.cpp, where its code was compiled before), so no crate's link closure changes; both move to gfxtypes when it is created.
- **Compositing layers out of PaintBackend.** `createGraphicsLayer` is removed from PaintBackend, NullPaintBackend (with its NullGraphicsLayer) and SkiaPaintBackend; nothing called it. Compositing code creates layers through `GraphicsLayer::create` and `GraphicsLayerFactory`, as before. This deviates from G6 design S13 (docs/DECISIONS.md, 2026-12-17).
- **ControlFactory (P11 S14).** One `ControlFactory::create()` (controls/ControlFactory.cpp) asks `paintBackend().createControlFactory()`. The Skia backend returns `ControlFactoryAdwaita::create()` (formerly the second `ControlFactory::create` definition) when the Adwaita theme is on, otherwise EmptyControlFactory; the null backend returns EmptyControlFactory.
- **Image (S17, first half).** `Image::create(ImageObserver&)`, `Image::nullImage`, `Image::setSVGImageCreator` and `Image::supportsType` moved unchanged to BitmapImage.cpp (imgcodec), so Image.cpp no longer includes BitmapImage, DeprecatedGlobalSettings, MIMETypeRegistry or PDFDocumentImage.
- **Theme cut.** NamedImageGeneratedImage draws its one named image ("wireless-playback") itself instead of asking `Theme::singleton()`, which tied it to ThemeAdwaita and SystemSettings. The drawing code is Theme::drawNamedImage's, unchanged; no platform overrode it.
- **Done by other packages since the plan was written:** SharedBuffer.h no longer includes SkData.h (imgcodec-prep, #81; P10 first half), and Timer moved into margen-wtf (#77), so Image.cpp's Timer.h include no longer reaches upward.

Verification (2026-12-17, on main at 33e42555; margen-build repeated after rebasing onto 2d5fb84c, with the same result):
- Every cut above was checked with grep: ImageBuffer.cpp names none of the removed headers; ImageBufferPlatformBackend.h, PixelBufferConversion.cpp and FilterImage.h include no Skia header; FEImage.{h,cpp} name nothing from svg/; PaintBackend.{h,cpp}, NullPaintBackend.{h,cpp} and SkiaPaintBackend.h mention no GraphicsLayer type; `ControlFactory::create()` is defined once; Image.cpp includes no BitmapImage, DeprecatedGlobalSettings, MIMETypeRegistry or PDFDocumentImage header; NamedImageGeneratedImage.cpp calls no Theme.
- Remote syntax checker (`scripts/margen-vendor --syntax-check`): all 15 changed .cpp files pass. A sweep of every TU under webkit/Source/WebCore and webkit/Source/Margen, with the unified bundles (`--syntax-check-built --bundles`), checked 3152 TUs and bundles with no new failure: every failure is a file listed in scripts/native/syntax-baseline.txt (it fails on main too) or one of the two unified bundles that contain RunLoopObserver.cpp and RunLoopObserverGLib.cpp (UnifiedSource-platform-6 and -16), which fail with those files' baseline error in WTF's ActivityObserver.h. Main fixed those two files afterwards (#87).
- `margen-build margen-wtf cssparse htmlparse domtree markdom svgdom rendertree docshot webnames` gives the same results on this branch as on main: margen-wtf, cssparse, htmlparse, rendertree, docshot and webnames build and pass all their tests; domtree, markdom and svgdom build and fail their test links on the same undefined symbols as on main (192, 194 and 192), none of them from these changes.
- `scripts/check-one-owner.py` passes.

What remains, and why:
- `ImageBuffer.cpp` still includes `GraphicsLayerContentsDisplayDelegate.h` (FIXME in the code) until `layerContentsDisplayDelegate()` is defined with the compositing code.
- **No gfxtypes crate; cssparse still compiles gfxtypes TUs.** Needs the gfxtypes crate (docs/plans/gfxtypes.md). Until then paintlist cannot be built as a crate, and the crate, its shim and its tests (First task steps 2 to 6) wait.
- **FloatRoundedRect::path().** Being moved into Path.cpp by the gfxtypes-skia-cut package, which owns FloatRoundedRect.cpp and Path.cpp in this wave.
- **Color and DestinationColorSpace reach Skia (P1).** Color is gfxtypes-skia-cut's (S10). DestinationColorSpace and PlatformColorSpace are a later package (S6): turning them into plain values would drop the ICC color spaces built from Skia images.
- **Gradient::shader and Pattern::createPlatformPattern are still Skia members** (Gradient.h in crates/cssparse/native and Pattern.h in crates/svgdom/native include SkShader.h). Making them free functions in pixpaint (`skiaShader`, a new `skiaPatternShader`) means changing their callers in skia/GraphicsContextSkia.cpp and skia/SkiaConversions.cpp, which gfxtypes-skia-cut is editing in this wave (it also owns the include lines of Gradient.h and Pattern.h). The declarations link nothing into paintlist: only pixpaint defines and calls them.
- **NativeImage wraps SkImage (P6).** Needs a NativeImageBackend that pixpaint implements and every `platformImage()` caller in skia/, filters/skia and texmap/ changed: pixpaint work.
- **Text in the vocabulary (P7).** GraphicsContext.h (crates/svgdom/native) still includes FontCascade.h, and the display list items hold Font and SkTextBlob. Needs the textshape split (PaintFont/PreparedGlyphRun everywhere) and caller edits under rendering/ and page/ that design D7 defers to Z.
- **SharedBuffer's home (P10, second half).** Its Skia members are only declared now; where it lives (a support crate or paintlist) is the lead's decision. It is in crates/domtree today.
- **Image (S17, rest).** Image.h and Image.cpp still use ImageAdapter and ImageObserver, which belong to imgcodec. Image stays abstract in paintlist once imgcodec takes them; that needs the imgcodec crate.
- **Manifest rows** (docs/cut/G6-paint-sources.txt, edited by gfxtypes-skia-cut in this wave): PixelBufferConversion.{h,cpp} move from pixpaint to paintlist; PreserveAspectRatio.{h,cpp} are new gfxtypes rows; ImageUtilities.{h,cpp} move to pixpaint; GraphicsTZoneImpls.cpp moves to pixpaint-gpu (it only holds GraphicsLayerAnimationValue and TiledBacking, both compositing).
- **Theme::drawNamedImage is now unused** (platform/Theme.{h,cpp}); it should be deleted, which this package could not do because those files are not in its list.
- **Vendoring needs the engine build tree.** Superseded: the crates are the source since #71, and scripts/margen-vendor reassembles the engine tree for syntax checks.

## Status note, 2026-12-18 (package paintlist-crate, first part)

The crate exists: `crates/paintlist`, 216 files (83 translation units) from the `paintlist` rows of [docs/cut/G6-paint-sources.txt](../cut/G6-paint-sources.txt), moved with their records from `cssparse`, `svgdom`, `domtree` and `webkit/`. It builds with only `resload`, `webdata`, `gfxtypes` and `margen-wtf` below it, links no Skia, and passes 25 tests: rectangles, state, transforms, clips, paths, gradients, text shaped by `textshape` (Ahem), an image decoded by `imgcodec`, replay, the null backend, the include boundary and the linked symbols. Decisions: [DECISIONS.md](../DECISIONS.md), 2026-12-18 "paintlist, the drawing vocabulary without a rasteriser"; limits: [STUBS.md](../STUBS.md), "paintlist".

Done, against the sections below:
- "DestinationColorSpace and Color reach Skia": the colour space is backend neutral and lives in `gfxtypes` with `PlatformColorSpace` and `PixelBufferFormat`; ICC colour spaces are custom objects the Skia backend makes.
- "NativeImage wraps SkImage": `NativeImage` holds a `NativeImageBackend`; the Skia one is in `skia/NativeImageSkia.cpp`.
- "Text in the vocabulary": `GraphicsContext.h` no longer includes `FontCascade.h`; text runs are drawn by `FontCascadePaint.cpp`, the display list holds a `PaintFont` or a backend's `PreparedGlyphRun` (`DrawPreparedGlyphRun` replaces `DrawTextBlob`), and `PaintFont.h` is in `gfxtypes`.
- "Gradient and Pattern hold Skia shaders": the headers forward-declare the Skia types; the members that make shaders are defined in `GradientSkia.cpp` and `PatternSkia.cpp`, for `pixpaint`.
- "Image and generated images reach imgcodec ...": `Image::adapter()` is defined with `ImageAdapter`, the `ShareableBitmap` conversions with `ShareableBitmap` (which stays for `pixpaint`), `ImageBuffer::layerContentsDisplayDelegate()` with the compositing code.
- "SharedBuffer is classified paintlist": it is `resload`'s (since the resload crate); `paintlist` uses it from there.
- "No gfxtypes crate" and "Vendoring needs the engine build tree": both gone (gfxtypes exists; crates are the source of truth).

Next part:
- Glyph drawing: `FontCascadePaint.cpp` to `textshape` (its include check must list `paintlist`), `FontPaintSkia.cpp` to `pixpaint`.
- The bitmap image layer (`BitmapImage`, `BitmapImageSource`, `ImageDecoderNativeImage`, `DrawableImageContent`) needs an owner above `imgcodec` and `paintlist`; then the null backend can wrap decoded frames.
- Replaying into a Skia raster surface and checking pixels, with the `pixpaint` crate.
- Rust API for image buffers, filters and form controls.

## Status note, 2026-12-18 (package pixpaint-crate)

Two items of "Next part" are done by the `pixpaint` crate ([plans/pixpaint.md](pixpaint.md), status notes): glyph drawing (`FontCascadePaint.cpp` and `FontPaint.cpp` are in `textshape`, whose include check lists `paintlist`; `FontPaintSkia.cpp` is in `pixpaint`) and replaying into a Skia raster surface with pixel checks. `paintlist` itself changed only in its Rust API: `Image::from_raw`, so a backend can hand out its own images. The bitmap image layer and the Rust API for image buffers, filters and form controls remain.

## Dependencies to cut

### No gfxtypes crate; cssparse vendors gfxtypes TUs itself

**Evidence.** crates/cssparse/native/sources.txt lists platform/graphics/{ColorConversion,ColorInterpolationMethod,ColorSerialization,FloatPoint}.cpp and transforms/AffineTransform.cpp. G6-design D2/O2 make these a separate crate that is not in the Cargo.toml workspace members

**Cut.** Create crates/internal/gfxtypes from the gfxtypes rows of G6-paint-sources.txt (67 TUs), with paintlist depending on it. Then switch cssparse to depend on gfxtypes and drop those 5 TUs (vendor-crates.sh --skip-vendored crates/internal/gfxtypes). Until that happens, no binary may link both cssparse and paintlist, because the symbols would be defined twice.

### gfxtypes -> paintlist upward edge (not in the G6 seam table)

**Evidence.** platform/graphics/FloatRoundedRect.cpp:35 includes Path.h, and :155 defines Path FloatRoundedRect::path(). The manifest classifies FloatRoundedRect.cpp as gfxtypes and Path as paintlist

**Cut.** Move the body of FloatRoundedRect::path() into paintlist (Path.cpp) so caller syntax stays stable (D7). At Z, replace it with Path(const FloatRoundedRect&) or addRoundedRect and delete the member. Callers include rendering/RenderLayer.cpp, RenderLayerModelObject.cpp and rendering/svg/SVGRenderSupport.cpp.

### DestinationColorSpace and Color reach Skia (gfxtypes, blocks every paintlist user, since RecorderImpl defaults to DestinationColorSpace::SRGB())

**Evidence.** DestinationColorSpace.cpp:36-100 (sk_sp<SkColorSpace>, SkColorSpace::Make*); PlatformColorSpace.h:33-34; Color.h:46 SkColor.h; displaylists/DisplayListRecorderImpl.h:39-41

**Cut.** G6 P1 (S6/S10): DestinationColorSpace becomes a value (a named space or ICC bytes) with value equality. skiaColorSpace()/destinationColorSpace(const SkColorSpace*) go in skia/ColorSpaceSkia.cpp (pixpaint). Color<->SkColor become free functions in skia/SkiaConversions.h.

### Gradient and Pattern hold Skia shaders

**Evidence.** Gradient.h:43 SkShader.h; skia/GradientSkia.cpp:136 Gradient::shader, :208 Gradient::fill; Pattern.h:45-46 SkShader.h and SkiaGPUTypes.h

**Cut.** G6 P4 (S4/S5): Gradient holds RefPtr<GradientRendererCache>, and Gradient::fill calls paintBackend().fillGradient. skiaShader() and SkiaGradientCache move to pixpaint. Pattern keeps only data, and skiaPatternShader() goes to skia/PatternSkia.cpp.

### ImageBuffer creation is hard-wired to Skia and GPU backends

**Evidence.** ImageBuffer.cpp:52-59 (GLContext.h, ImageBufferSkiaAcceleratedBackend.h, PlatformDisplay.h, SkiaSerializedImageBuffer.h, ganesh GrBackendSurface/SkSurfaceGanesh); :91 ProcessCapabilities::canUseAcceleratedBuffers; ImageBufferPlatformBackend.h:33; ImageBufferBackend.h:31 GraphicsLayerContentsDisplayDelegate.h; ImageBuffer.cpp:36,40 dead HostWindow.h/MIMETypeRegistry.h includes; ImageBuffer.h:33 unused PlatformScreen.h

**Cut.** G6 P5 (S2): ImageBuffer::create calls paintBackend().createImageBuffer(...), and the backend switch moves into SkiaPaintBackend.cpp. sinkIntoSerializedImageBuffer calls paintBackend().serialize. GraphicsLayerContentsDisplayDelegate becomes a forward declaration. Delete the dead HostWindow, MIMETypeRegistry and PlatformScreen includes. The ProcessCapabilities check moves into the backend.

### Pixel conversion reaches Skia (only partly covered by the design rows: S8 covers FilterImage, while the ImageBufferBackend use has no owning package)

**Evidence.** ImageBufferBackend.cpp:34 includes PixelBufferConversion.h, with calls to convertImagePixels at :152 and :187; filters/FilterImage.cpp:33,164. PixelBufferConversion.cpp:41-43,171-191 uses SkPixmap under USE(SKIA) and is classified pixpaint

**Cut.** Split PixelBufferConversion: the portable C++ conversion loop becomes a paintlist/gfxtypes TU, and the SkPixmap/Accelerate fast path becomes a pixpaint override reached through a new PaintBackend::convertImagePixels operation. Add that operation in a P0b commit.

### NativeImage wraps SkImage

**Evidence.** PlatformImage.h:37 SkImage.h; skia/NativeImageSkia.cpp:41-126 defines NativeImage::create/size/hasAlpha/colorSpace/singlePixelSolidColor/uniqueID

**Cut.** G6 P6 (S7): NativeImage holds UniqueRef<NativeImageBackend>, and SkiaNativeImageBackend (pixpaint) holds the sk_sp<SkImage>. NativeImage::create(PlatformImagePtr&&) is declared in a new skia/NativeImageSkia.h.

### Text in the vocabulary (textshape and Skia)

**Evidence.** GraphicsContext.h:34 FontCascade.h, :310-311 drawEmphasisMarks/drawBidiText virtuals; GraphicsContext.cpp:41 TextRunIterator.h, :170-198; DisplayListItems.h:34-35 Font.h/GlyphBuffer.h, :498-519 Ref<const Font>, :560 sk_sp<SkTextBlob>; DisplayListItems.cpp:32,38,297 static_cast<GraphicsContextSkia*>; displaylists/DisplayList.cpp:30 Font.h

**Cut.** G6 P7 (S9 c/d): drawText, drawBidiText and drawEmphasisMarks become non-virtual templates that use skipsTextDrawing(). DrawGlyphs holds Ref<const PaintFont>, and DrawTextBlob holds Ref<const PreparedGlyphRun> and replays through drawPreparedGlyphRun. buildTextBlob moves to skia/SkiaPreparedGlyphRun.cpp. GlyphBufferGlyph/GlyphBufferAdvance come from gfxtypes GlyphBufferMembers.h.

### Filter graph reaches svg/ and Skia, and its link closure drags in ImageBuffer

**Evidence.** filters/FEImage.h:29 includes svg/SVGPreserveAspectRatioValue.h; FilterImage.h:42-43 SkPicture/SkPictureRecorder; FilterEffect.cpp:182 FilterImage::create -> ImageBuffer. This contradicts the claim in G3 Z2 2200a834 that linking the filter effects drags in no ImageBuffer: a static link of FE*::create resolves FilterEffect::apply through the vtable

**Cut.** G6 P9 S16: a new gfxtypes platform/graphics/PreserveAspectRatio.{h,cpp} that SVGPreserveAspectRatioValue derives from. S8 rest: FilterImage's SkPicture members become a FilterImageBackingStore slot, implemented in filters/skia (pixpaint). The filter graph can therefore only enter the crate after the ImageBuffer cuts (S2).

### GraphicsLayer (compositing) inside the paintlist registry

**Evidence.** PaintBackend.h createGraphicsLayer(GraphicsLayerType, GraphicsLayerClient&); NullPaintBackend.cpp:11 includes GraphicsLayer.h; :61 class NullGraphicsLayer : public GraphicsLayer; :94. GraphicsLayer.cpp/.h are pixpaint-gpu in the manifest (rows 189-198); GraphicsTZoneImpls.cpp:28 includes GraphicsLayerAnimationValue.h

**Cut.** Take createGraphicsLayer out of PaintBackend into a separate GraphicsLayerBackend registry owned by the compositing side (pixpaint-gpu, or the compositing feature of paintcompose). NullPaintBackend then stops deriving from GraphicsLayer. Split GraphicsTZoneImpls.cpp per crate (S18). This deviates from design S13, which puts the operation on PaintBackend.

### ControlFactory chosen at link time

**Evidence.** controls/ControlFactory.cpp:38 and adwaita/ControlFactoryAdwaita.cpp:55 both define ControlFactory::create()

**Cut.** G6 P11 S14: a single ControlFactory::create() that calls paintBackend().createControlFactory(). pixpaint registers ControlFactoryAdwaita, and the null backend returns EmptyControlFactory.

### Image and generated images reach imgcodec, platform settings and the Adwaita theme (the Theme edge is not in the G6 design)

**Evidence.** Image.cpp:31-40 includes BitmapImage.h, ImageAdapter.h, ImageObserver.h, DeprecatedGlobalSettings.h, MIMETypeRegistry.h and Timer.h; Image.h:32 ImageAdapter.h; NamedImageGeneratedImage.cpp:32,53,64 Theme::singleton().drawNamedImage resolves to platform/adwaita/ThemeAdwaita.cpp:45

**Cut.** S17: Image::create moves to imgcodec (BitmapImage.cpp), while Image stays abstract in paintlist and ImageAdapter/ImageObserver move with imgcodec. New cut for NamedImageGeneratedImage: drawNamedImage goes through PaintBackend::drawNamedImage (pixpaint registers the Adwaita theme drawing), or NamedImageGeneratedImage is reclassified to pixpaint. Decide by its callers in style/ and rendering/.

### Image encoding classified as paintlist

**Evidence.** ImageUtilities.cpp:32,43 MIMETypeRegistry::isJPEGMIMEType; :60 platformEncodeData, defined in skia/ImageUtilitiesSkia.cpp (pixpaint)

**Cut.** Reclassify ImageUtilities.{h,cpp} (encodeData) to pixpaint in G6-paint-sources.txt. Nothing in paintlist calls it: ImageBuffer.cpp:40's MIMETypeRegistry include is dead.

### SharedBuffer is classified paintlist but is general data support

**Evidence.** G6-paint-sources.txt rows 1-2 tag platform/SharedBuffer.{h,cpp} as paintlist; SharedBuffer.h:58 includes SkData.h; SharedBuffer.cpp:49 includes SkiaSpanExtras.h; crates/domtree/native vendors SharedBuffer.h

**Cut.** G6 P10 (S15): remove the SkData alternative (DataSegment::Provider plus free functions in platform/skia/SharedBufferSkia.h). Then move SharedBuffer into a support crate below dom/resload, or accept paintlist as its home and have domtree/resload depend on paintlist. The lead must decide; it must not be vendored twice.

### Vendoring needs the engine build tree

**Evidence.** scripts/vendor-crates.sh:10-14 (BUILD=build/htmlcss); scripts/native/*.flags reference @REPO@/build/htmlcss/{WebCore/PrivateHeaders,WTF/Headers,PAL/Headers,bmalloc/Headers,Skia/Headers}. An include scan of every paintlist and gfxtypes file found no generated (DerivedSources) header outside Cocoa-only branches

**Cut.** Add scripts/native/header-root.py, which synthesizes the header-copy build root (WebCore/PrivateHeaders/WebCore/*.h, WTF/Headers, bmalloc/Headers, PAL/Headers, Skia/Headers/top) from the source tree plus scripts/native/config/cmakeconfig.h. extract-native.py and vendor-crates.sh can then vendor gfxtypes and paintlist without the old container. Alternatively, run vendor-crates.sh there with BUILD_DIR set.

## Ready to start

Yes.

### Waits for

- gfxtypes crate: no owner exists, so this plan's stage 1 creates its geometry subset; Color/DestinationColorSpace enter only after G6 P1 (S6/S10)
- A configured header build root (build/htmlcss on the old container) or the proposed scripts/native/header-root.py, before anything can be vendored
- cssparse switching to gfxtypes, before any binary links both cssparse and paintlist (svgdom will)
- Lead decision on SharedBuffer's home (paintlist vs a support crate) and on moving createGraphicsLayer out of PaintBackend (deviates from design S13)
- G5 (rendering/) and G7 (page/) owners for Z1's caller edits (explicit FontCascade.h includes, FloatRoundedRect::path() callers), per design D7

## First task

GOAL: make paintlist a real crate. Stage 1 is the Path family on top of a new gfxtypes geometry crate. The result must build and pass its tests alone with `margen-build gfxtypes paintlist`, with no Skia, font, image or upper-layer symbol linked. Work from the repository root, on main. Work on a new branch pkg-paintlist-s1.

CONTEXT TO READ: docs/cut/G6-design.md (sections 0, 2 D2, 3 S3, 4, 5.3, P0 deviations), docs/cut/G6-paint-sources.txt, webkit/Source/WebCore/platform/graphics/PaintBackend.{h,cpp} (createBackendPathImpl answers with no backend), scripts/vendor-crates.sh, scripts/extract-native.py, crates/svgdom/{Cargo.toml,build.rs,shim,src,tests} (the crate template).

STEPS:
0. Vendoring prerequisite. If build/htmlcss is not available, write scripts/native/header-root.py. It must create a directory that mimics the header copies the engine build makes: WebCore/PrivateHeaders/WebCore/<basename>.h for every header in Source/WebCore, WTF/Headers/wtf/**, bmalloc/Headers/bmalloc/**, PAL/Headers/pal/**, and Skia/Headers/top/skia -> Source/ThirdParty/skia/include. Contents must be byte-identical, because extract-native checks identity. Point vendor-crates.sh at it with BUILD_DIR. The gfxtypes and paintlist includes need no DerivedSources (verified by include scan; only Cocoa-only branches name generated headers).
1. Source cut in webkit/Source/WebCore/platform/graphics. FloatRoundedRect.cpp:35/:155 (gfxtypes) includes Path.h and defines FloatRoundedRect::path(). Move that definition verbatim into Path.cpp (paintlist) and remove the Path.h include from FloatRoundedRect.cpp. The declaration in FloatRoundedRect.h stays, so callers in rendering/ compile unchanged (G6 D7). Record it as a G6 deviation in docs/cut/G6-design.md, for Z to remove.
2. Create crates/internal/gfxtypes (links = "margen_gfxtypes", depends on margen-wtf). scripts/native/gfxtypes.sources holds the geometry TUs only: FloatPoint, FloatSize, FloatRect, FloatQuad, FloatRoundedRect, FloatPointGraph, GeometryUtilities, IntPoint, IntSize, IntRect, LayoutPoint, LayoutSize, LayoutRect, Region, transforms/AffineTransform, transforms/TransformationMatrix, and the other gfxtypes-tagged geometry/transform .cpp files whose closure stays inside gfxtypes. Leave out Color*, DestinationColorSpace and ColorSpace until G6 P1 removes their Skia use. scripts/native/gfxtypes.flags is a copy of svgdom.flags. Add the case to vendor-crates.sh (--skip-vendored crates/internal/margen-wtf). Add shim/gfxtypes_ffi.cpp, a minimal Rust API (rect union/intersect, AffineTransform multiply/inverse/map) and tests/geometry.rs. Pattern build.rs on crates/svgdom/build.rs: keep the SK_* defines, because USE(SKIA) headers still forward-declare Sk types; link no Skia.
3. Create crates/paintlist (links = "margen_paintlist", depends on margen-wtf and gfxtypes). scripts/native/paintlist.sources holds Path.cpp, PathImpl.cpp, PathStream.cpp, PathUtilities.cpp, PathTraversalState.cpp and PaintBackend.cpp. Leave out NullPaintBackend.cpp: it drags in GraphicsContext, ImageBuffer and GraphicsLayer. Vendor with --skip-vendored crates/internal/margen-wtf --skip-vendored crates/gfxtypes. build.rs uses .dep("margen_gfxtypes").dep("margen_wtf").
4. Write shim/paintlist_ffi.cpp (extern "C": path create/destroy, move_to, line_to, quad_to, bezier_to, close, add_rect, add_rounded_rect, transform, bounding_rect, fast_bounding_rect, element iteration, length, point_at_length, contains, shrink_wrapped_rects) and src/lib.rs as a safe Path wrapper.
5. Write tests/path.rs as listed in tests_to_add, stage 1: element sequence, bounds, the single-segment fast path versus PathStream, transform, rounded rect, length/pointAtLength, pathWithShrinkWrappedRects, and no-backend contains() == false. Also tests/isolation.rs, or a documented run of scripts/check-isolation.sh paintlist '<G6 5.3 regex plus GraphicsContext|ImageBuffer|GraphicsLayer>' margen-wtf margen-build gfxtypes.
6. Add crates/internal/gfxtypes and crates/paintlist to the workspace members in Cargo.toml.

CONSTRAINTS: do not edit crates/cssparse in this task. Note in the PR that a binary must not link cssparse and gfxtypes together until cssparse drops ColorConversion, ColorInterpolationMethod, ColorSerialization, FloatPoint and AffineTransform (follow-up task). No Skia library is linked. Make no edits under rendering/, style/, css/, dom/ or page/. No test may be weakened or skipped.

DONE WHEN:
- `margen-build gfxtypes paintlist` passes: both crates build, and `cargo test -p gfxtypes` and `cargo test -p paintlist` pass, including the new tests.
- The paintlist test binary has no symbols matching Sk[A-Z]|sk_sp|Font|GraphicsContext|ImageBuffer|GraphicsLayer|Render|Document.
- native/MANIFEST.tsv and MODIFIED.tsv were regenerated by vendor-crates.sh, not edited by hand.
- The PR lists the next stages: P1 (color into gfxtypes), the cssparse switch, S2+PixelBufferConversion (ImageBuffer), S8 rest and S16 (filters), S9 (display list text), S4/S5/S7, the GraphicsLayer and ControlFactory registries, S17 and the Theme cut. After those, add the display-list record and dump test with the null backend.

## Tests to add

- crates/paintlist/tests/path.rs (stage 1): with no backend installed, a Path built from moveTo/lineTo/quadCurveTo/bezierCurveTo/closeSubpath gives the expected applyElements sequence, boundingRect and fastBoundingRect. Also check the single-segment PathSegment fast path against the multi-segment PathStream, transform(AffineTransform::scale), addRect/addRoundedRect element counts, length and pointAtLength via PathTraversalState, PathUtilities::pathWithShrinkWrappedRects on two overlapping rects, and that contains() with no backend answers false as PaintBackend.h documents.
- crates/internal/gfxtypes/tests/geometry.rs (prerequisite): FloatRect/IntRect union, intersection and enclosingIntRect; AffineTransform multiply, inverse and mapRect; FloatRoundedRect isRenderable; Region add/subtract; GeometryUtilities. Later: Color serialization and conversion, DestinationColorSpace value equality (SRGB == SRGB, SRGB != LinearSRGB, ICC equality by bytes), and PreserveAspectRatio::transformRect.
- crates/paintlist/tests/display_list.rs: installNullPaintBackend(); RecorderImpl(FloatSize) records fillRect, fillPath, a gradient fillRect, setState, a clip, save/restore and drawImageBuffer of an ImageBuffer::create through the null backend (an ImageBufferDisplayListBackend). DisplayList::asText must match a checked-in golden string.
- crates/paintlist/tests/replay.rs: replay a recorded list into a second RecorderImpl; both asText dumps are identical. BifurcatedGraphicsContext over two recorders gives two identical lists.
- crates/paintlist/tests/glyphs.rs: a test PaintFont with drawGlyphs records a DrawGlyphs item; NullGraphicsContext drawText-template calls return an empty size (skipsTextDrawing).
- crates/paintlist/tests/filters.rs: build an FEGaussianBlur -> FEOffset -> FEMerge graph with SourceGraphic; calculateImageRect and FilterEffectGeometry results; with no backend, createApplier returns null and apply reports failure without crashing.
- crates/paintlist/tests/backend.rs: a Rust-side test PaintBackend installed through the shim receives createImageBuffer, fillGradient and createPlatformPathImpl calls. Installing the same object twice is a no-op; paintBackend() with nothing installed is not reached by Path or FilterEffect.
- Isolation: scripts/check-isolation.sh paintlist 'Sk[A-Z]|sk_sp|skia|Gr[A-Z]|skgpu|WebCore::(Font|FontCascade|FontCache|FontPlatformData|ComplexTextController|ImageDecoder|BitmapImage|GraphicsContextSkia|PathSkia|GraphicsLayer|Render[A-Z][a-z]+|Document|Node|Element|Style::|Page|LocalFrame|Theme)\b' margen-wtf margen-build gfxtypes (G6 design 5.3, extended with GraphicsLayer and Theme).

## Files outside the crate that change

- Cargo.toml (workspace members: add crates/internal/gfxtypes and crates/paintlist) and Cargo.lock
- scripts/vendor-crates.sh (add gfxtypes and paintlist cases with --skip-vendored crates/internal/margen-wtf [crates/internal/gfxtypes] and the usual --exclude)
- scripts/native/gfxtypes.sources, scripts/native/gfxtypes.flags, scripts/native/paintlist.sources, scripts/native/paintlist.flags (new; flags copied from svgdom.flags)
- scripts/native/header-root.py (new, optional: removes the need for build/htmlcss)
- crates/internal/gfxtypes/** (new crate, prerequisite; no other crate owns it)
- crates/cssparse/{Cargo.toml,build.rs,native/sources.txt} (switch to gfxtypes, drop ColorConversion/ColorInterpolationMethod/ColorSerialization/FloatPoint/AffineTransform TUs; coordinate with the cssparse owner)
- crates/svgdom/{Cargo.toml,build.rs} and a re-vendor with --skip-vendored crates/paintlist (svgdom vendors filters/FE*.h and its SVGFE*Element.cpp calls FE*::create, e.g. svg/SVGFEBlendElement.cpp:105)
- webkit/Source/WebCore/platform/graphics/FloatRoundedRect.cpp and Path.cpp (move FloatRoundedRect::path())
- webkit/Source/WebCore/platform/graphics/{Color.h,PlatformColorSpace.h,DestinationColorSpace.{h,cpp},ColorSpace.{h,cpp}}, skia/{ColorSkia.cpp,ColorSpaceSkia.{h,cpp}} (P1)
- webkit/Source/WebCore/platform/graphics/{IntRect.h,FloatRect.h,FloatRoundedRect.h}, transforms/{AffineTransform.h,TransformationMatrix.h}, skia/{FloatRectSkia,IntRectSkia,FloatRoundedRectSkia,TransformationMatrixSkia}.cpp (P2)
- webkit/Source/WebCore/platform/graphics/{Gradient.{h,cpp},Pattern.{h,cpp}}, skia/{GradientSkia.cpp,PatternSkia.cpp}, new skia/SkiaGradientCache.{h,cpp} (P4)
- webkit/Source/WebCore/platform/graphics/{ImageBuffer.{h,cpp},ImageBufferBackend.{h,cpp},ImageBufferPlatformBackend.h,ShareableBitmap.{h,cpp}}, skia/{ImageBufferSkia*Backend.*,ShareableBitmapSkia.cpp} (P5)
- webkit/Source/WebCore/platform/graphics/PixelBufferConversion.{h,cpp} (split portable/Skia)
- webkit/Source/WebCore/platform/graphics/{NativeImage.{h,cpp},PlatformImage.h,ImagePaintingOptions.h,ImageTypes.h}, skia/{NativeImageSkia.cpp,new NativeImageSkia.h,ImageUtilitiesSkia.cpp}, platform/image-decoders/skia/ImageBackingStoreSkia.cpp (P6)
- webkit/Source/WebCore/platform/graphics/{GraphicsContext.{h,cpp},NullGraphicsContext.h,BifurcatedGraphicsContext.{h,cpp}}, displaylists/**, skia/FontSkia.cpp, new skia/SkiaPreparedGlyphRun.{h,cpp} (P7)
- webkit/Source/WebCore/platform/graphics/filters/{FilterImage.{h,cpp},FEImage.{h,cpp}}, new platform/graphics/PreserveAspectRatio.{h,cpp}, svg/SVGPreserveAspectRatioValue.{h,cpp} (P9 S16; lead decision gives this file to G6 P9)
- webkit/Source/WebCore/platform/SharedBuffer.{h,cpp}, platform/skia/SharedBufferSkia.{h,cpp}, skia/FontCustomPlatformDataSkia.cpp (P10)
- webkit/Source/WebCore/platform/graphics/{PaintBackend.h,NullPaintBackend.{h,cpp},GraphicsLayer.{h,cpp},GraphicsTZoneImpls.cpp}, skia/SkiaPaintBackend.{h,cpp}, texmap/coordinated/GraphicsLayerCoordinated.cpp, texmap/GraphicsLayerTextureMapper.cpp, platform/margen/SoftwareGraphicsLayer.cpp, controls/ControlFactory.cpp, adwaita/ControlFactoryAdwaita.cpp (P11 plus the GraphicsLayer registry move)
- webkit/Source/WebCore/platform/graphics/{Image.{h,cpp},BitmapImage.cpp,NamedImageGeneratedImage.cpp,ImageUtilities.cpp}, platform/adwaita/ThemeAdwaita.cpp (S17 and the new Theme cut)
- webkit/Source/WebCore/Sources.txt and Headers.cmake (new TUs, lead-owned; only for the final monolith comparison)
- docs/cut/G6-paint-sources.txt (reclassify ImageUtilities.* to pixpaint, the PixelBufferConversion split, the SharedBuffer decision); docs/cut/G6-design.md (record deviations: GraphicsLayer registry, Theme cut, FloatRoundedRect::path)

## Risks

- Name and scope overlaps. paintcompose (G7 L1) owns the painters, PaintInfo and the paint driver: G5's 'consumed by G6's paintlist source manifest' wording must not pull render-typed code into this leaf. pixpaint owns the backends, PixelBufferConversion's Skia path and ImageUtilities (encodeData), although the manifest tags ImageUtilities paintlist. textshape owns Font, GlyphBuffer, TextRun and GlyphDisplayListCache, and records into paintlist. imgcodec owns BitmapImage, ImageAdapter and ImageObserver, which Image.h/Image.cpp still include. Compositing (GraphicsLayer) sits inside PaintBackend today. SharedBuffer is tagged paintlist but is general data support that domtree already vendors (crates/domtree/native/.../platform/SharedBuffer.h).
- Duplicate symbols. cssparse already compiles 5 gfxtypes TUs, and svgdom vendors filters/FE*.h and calls FE*::create. Once svgdom depends on paintlist and cssparse, the cssparse switch to gfxtypes and a re-vendor with --skip-vendored crates/paintlist must land first, or the link fails with multiple definitions.
- G3 Z2's statement (2200a834, PaintBackend.h comment) that linking Path and the filter effects drags in no ImageBuffer holds for a symbol-closure root set, not for a static link. FilterEffect.cpp:182 reaches FilterImage::create, which reaches ImageBuffer. The filter graph therefore cannot join the crate before the S2, S8-rest and pixel-conversion cuts; plan the order accordingly.
- Undefined references from unused code fail the link, as the current domtree/svgdom test link failures show. Every TU vendored into paintlist must have its whole symbol closure resolved inside margen-wtf + gfxtypes + paintlist. Partial cuts are not enough.
- The vendoring tooling depends on a build tree that exists only on the old container (scripts/vendor-crates.sh:10). If header-root.py is not byte-identical to the CMake header copies, extract-native's identity check fails.
- margen-build builds only crates, and the monolith is only a final comparison. Source edits in webkit/ (backend install order, gradient shader caching, ImageBuffer backend selection, text-blob mode) are then not exercised by the full engine tests until late, so pixel or behaviour regressions surface late. Keep parity checks (reftests, golden) scheduled at each stage where the old container is available.
- Design D7 forbids caller edits under rendering/ and page/ before Z, but several cuts need them eventually: drawText templates still need FontCascade.h transitively, and FloatRoundedRect::path() has callers in rendering/. The transitional forwarders leave header-level couplings until G5 and G7 agree on Z1's file list.
- USE(SKIA) stays a config constant, so vendored headers keep Skia forward declarations, and the crate vendors some Skia headers (as cssparse does) until P1/P2 remove the member conversions. The include gate (g6-paint-includes.py) stays RED until then.
- Making Font::ref/deref virtual through PaintFont (P0, already merged) and the PreparedGlyphRun indirection add virtual calls on hot text paths. Performance should be measured against the monolith.
- Size target: the G6 gate wants a plain closure of at most 2.0 MB against 6.11 MB today (1.39 MB after cuts). Extra edges such as Theme::singleton, MIMETypeRegistry (Image.cpp:36, ImageUtilities.cpp:32) and Timer/ThreadTimers (Image.cpp:40) will pull in more support code unless they are cut or rehomed.

## Size

About 56 hours; about 83 C++ files.
