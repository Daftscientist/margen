# G6 design: paint split (`paintlist`, `pixpaint`)

Status: design, 2026-12-01. No package has started. This document covers gate G6 of `docs/CUT-PLAN.md`: "Display list generation and Skia raster separate; crates `paintlist`, `pixpaint`." The package briefs are in `docs/cut/G6-packages.md`. The Scope rule (2026-11-25) applies: every coupling below has an owner and a structural fix. Nothing is allowlisted, and no component is merged into another to avoid a cut.

Measurements were taken on 2026-12-01 from `g1-zb/build/g1`, read-only. It was built from `53ebcfac`, the Z-B branch head. Its tree is `rust-workspace` `9a941945` minus the merge commit (G1 Z1, Z2, Z-A and Z-B merged; G2 P0, P2, P3, P4 and P6 merged). This build has the default `full` profile: `USE_MARGEN_GPU 1`, Skia built with Ganesh. Unlike G1 and G2, the symbol graph also includes `lib/libSkia.a`, so the closures count Skia code. Scripts and raw output are on the container in `~/briefs/g6-files/` (appendix).

## 0. What G6 separates

Margen paints in immediate mode today. `Margen::Page::paint` (`Source/Margen/Engine.cpp:459`) creates `ImageBuffer::create(..., RenderingMode::Unaccelerated, ...)`. `ImageBuffer.cpp` instantiates `ImageBufferSkiaUnacceleratedBackend` there directly. Then `LocalFrameView::paint` → `RenderLayer::paint` → `RenderObject::paint*` call the abstract `GraphicsContext`, which is `GraphicsContextSkia` drawing on an `SkCanvas`. The display-list recorder (`DisplayList::RecorderImpl`) is another `GraphicsContext` implementation. It is already used for glyph display lists (`rendering/GlyphDisplayListCache`, `TextPainter`) and for `ImageBufferDisplayListBackend`.

The split has three parts:

| Part | Content | Must not reach |
|---|---|---|
| **paintlist** (crate) | The painting **vocabulary**: abstract `GraphicsContext` (+ state, `NullGraphicsContext`, `BifurcatedGraphicsContext`), the display list (`DisplayList`, items, `Recorder`, `RecorderImpl`, replay into any `GraphicsContext`), `ImageBufferDisplayListBackend`. Plus the backend-neutral resource models: `Path` (+ `PathStream`, `PathSegment`), `Gradient`, `Pattern`, `NativeImage` and `ImageBuffer` as handles with abstract backends, the `Filter`/`FilterEffect` graph (parameters, geometry), `ControlPart` models, and the `PaintFont` handle | Skia (all of `ThirdParty/skia` and every `WebCore::*Skia*` class), GPU (Ganesh, GL/EGL, `PlatformDisplay`, compositing), text shaping and font implementation (`Font`, `FontCascade`, `FontCache`, `FontPlatformData`, `ComplexTextController`, …), image decoding (`ImageDecoder`, `BitmapImage*`, `ImageSource`, …), filter appliers, and every layer above the platform (`dom` … `pagerun`) |
| **pixpaint** (crate) | Skia **CPU raster**: `GraphicsContextSkia`, `ImageBufferSkia{Unaccelerated,Surface}Backend`, `PathSkia`, gradient/pattern shaders, `NativeImage` Skia backend, color/geometry conversions, all filter appliers (`filters/skia`, `filters/software`, `cpu/arm/filters`), `SkiaPaintBackend` (registers the above into paintlist), the Adwaita control factory | GPU (Ganesh `Gr*`/`skgpu::`, `PlatformDisplay`, `GLContext`, `GLFence`, `SkiaGPUAtlas`, `SkiaPaintingEngine`, compositing), anything above the platform. It may use paintlist, textshape (fonts are drawn from `SkFont`) and Skia |
| **pixpaint GPU module** (not a crate; the `gpu` feature of pixpaint, `USE(MARGEN_GPU)`) | `ImageBufferSkiaAcceleratedBackend`, `SkiaGPUBridge` implementation, `SkiaPaintingEngine`/`SkiaReplay*`/`SkiaRecordingResult`/atlases, `SkiaSerializedImageBuffer`, TextureMapper + coordinated graphics layers | registers itself through `SkiaGPUBridge` and the graphics-layer factory; nothing below it calls it directly |

**Position in the layer order (decision D1).** CUT-PLAN writes `render < paint < pagerun`. The render objects themselves paint: `RenderBox::paint`, `RenderLayer::paint` and the rest are methods of render classes. G5's bound already says that render objects use paint *interfaces*. paintlist is that interface. If paintlist sat above render, every render object would call upward. So G6 places **paintlist below `cssmodel`**: it is a leaf, as the crate table in `docs/ARCHITECTURE-PHASE2.md` already lists `paintlist`/`pixpaint` among the leaf crates. **pixpaint** is a leaf above paintlist and textshape. The "paint" step of the pipeline that sits above render is the *driver*, which runs `RenderView` painting into a recorder or a Skia context. That driver is compose code (G7: `docshot`/`pageview`, `Margen::Page::paint`). Resulting order: `support < gfxtypes < paintlist < textshape, imgcodec < tokenizers < cssmodel < … < render < compose`, with `pixpaint` beside the leaves (`paintlist`, `textshape`, Skia). D2 explains `gfxtypes`.

## 1. Measured starting point

### 1.1 Link closure (`symbol-closure.py`, archives WebCore+WTF+PAL+bmalloc+**Skia**, 37.5 MB graph)

**paintlist.** 12 root patterns (288 symbols):

```
^WebCore::DisplayList::RecorderImpl::RecorderImpl\(   ^WebCore::DisplayList::[A-Za-z]+::apply\(   ^WebCore::DisplayList::DisplayList::
^WebCore::GraphicsContext::   ^WebCore::Path::   ^WebCore::Gradient::create   ^WebCore::FilterEffect::   ^WebCore::ImageBuffer::create
^WebCore::(FE[A-Za-z]+|SourceGraphic|SourceAlpha|Filter)::create\(   ^WebCore::(NativeImage|Pattern|ControlFactory)::create   ^WebCore::(DestinationColorSpace|Color)::
```

The forbidden set G6-F-PL is the union of five parts: Skia (`skia-rx.txt`), GPU (`gpu-rx.txt`), the text implementation and all filter appliers (`text-rx.txt`), image decoding (`img-rx.txt`), and the directories above the platform plus `ThirdParty/skia` (`up-dirs.txt`).

| Measurement | Value |
|---|---|
| Plain closure (nothing cut) | **6.10 MB** (16.3 % of 37.5 MB), of which Skia 2.13 MB |
| Seams with G6-F-PL forbidden | **82** |
| Closure with every seam cut | **1.39 MB** |
| Same roots without the filter/image/color roots (first measurement) | 51 seams, 5.68 MB plain, 1.04 MB after cuts |

The 82 seams by source:

| Source | Seams | Lands on |
|---|---|---|
| `Gradient::shader`, `Gradient::fill` (`skia/GradientSkia.cpp`) | 14 | `SkShaders::*Gradient`, `SkPaint`, `SkCanvas::drawRect`, `SkiaUtilities::toSkiaBlendMode` |
| `Path::{addPath, applyElements, contains, strokeContains, strokeBoundingRect, transform, ensurePlatformPathImpl}` | 9 | `PathSkia` (Path's default implementation is hard-wired to `PlatformPathImpl` = `PathSkia`) |
| `ImageBuffer::create<…>` instantiations in `ImageBuffer.cpp` | 9 | `ImageBufferSkiaUnacceleratedBackend`, `ImageBufferSkiaSurfaceBackend`, `ImageBufferSkiaAcceleratedBackend` |
| `GraphicsContext::{drawText, drawBidiText, drawEmphasisMarks, drawGlyphs}` | 4 | `FontCascade::drawText/drawEmphasisMarks`, `Font` |
| `DisplayList::RecorderImpl::drawGlyphs`, `DrawTextBlob::{apply,dump}`, item variant `applyItem`/destroy | 7 | `Font::buildTextBlob`, `SkTextBlob*`, `GraphicsContextSkia::drawSkiaText` |
| `FE{GaussianBlur,DropShadow,ColorMatrix,ComponentTransfer,Composite,Image,Merge,Morphology,Offset,Tile,Turbulence,…}`, `SourceGraphic`, `SourceAlpha` (`create*Applier`) | 23 | `*SkiaApplier`, `*SoftwareApplier`, `*NeonApplier` |
| `sRGBColorSpaceSingleton`, `linearSRGBColorSpaceSingleton`, `DestinationColorSpace` `operator==`/`<<` | 4 | `SkColorSpace::MakeSRGB/MakeSRGBLinear/Equals` |
| `NativeImage`, `Pattern` | 4 | `SkImage`, `SkShader`, `PlatformDisplay` |
| `ImageBuffer::sinkIntoSerializedImageBuffer` | 1 | `SkiaSerializedImageBuffer` (GPU) |
| `FEImage::calculateImageRect` | 1 | `SVGPreserveAspectRatioValue::transformRect` (`svg/`) |
| tool artifact | 4 | `RenderingResourceIdentifierType`: `group_of()` files any class starting `Render` under `rendering/`. Fixed in P0 (section 5.1) |
| rest (thunks, `GraphicsContext::createImageBuffer`, `ImageBuffer` misc) | 2 | `ImageBufferSkia*` |

**pixpaint.** Roots: `GraphicsContextSkia::GraphicsContextSkia`, `ImageBufferSkiaUnacceleratedBackend::create`, `GraphicsContext::drawDisplayList`, `DisplayList::*::apply`. Plain closure **5.56 MB**: Skia 2.13 MB, including Ganesh GL, SkSL and the GLSL code generator. With the GPU forbidden (`Gr*`, `skgpu::`, `PlatformDisplay`, `GLContext`, `GLFence`, the accelerated and compositing classes) and the upper layers forbidden: **232 seams, 3.84 MB after cuts**. Of these, **85 seams start in WebCore code**: `GraphicsContextSkia` 58 (each drawing operation calls `PlatformDisplay::sharedDisplay().skiaGLContext()->makeContextCurrent()` for accelerated contexts, plus `imageForCurrentThread`, `drawPattern`), `SkiaUtilities` 20 (promise images, fences, rewrap for another context), `ImageBuffer::create<…Accelerated…>` 6, `NativeImage` 1. The other 147 are edges inside Skia: `SkImage`/`SkSurface` internals that reference Ganesh because Skia is compiled with `SK_GANESH` in the full profile. They vanish when Skia is built CPU-only, as `--profile core` already does (DECISIONS "GPU code out of core"). No upper-layer seam exists: GraphicsContextSkia's closure contains no DOM, style, render or page code (chain check: `--why SkSL::` goes `GraphicsContextSkia::drawPattern → PlatformDisplay::skiaGLContext → SkiaGLContext → GrDirectContexts::MakeGL → … → SkSL`).

**Render boundary** (shared metric with G5; roots `RenderLayer::paint`, `RenderView::paint`, `LocalFrameView::paint`; forbidden Skia, GPU and the pixpaint classes; the rest of the engine allowed): **200 seams**, 22.34 MB after cuts. Classified by the owner of the source symbol (`split.py`):

| Source owner | Seams | Meaning |
|---|---|---|
| textshape (`Font`, `FontPlatformData`, `FontCache`, `FontCustomPlatformData`, `ComplexTextController`, `GlyphPage`, `SkiaHarfBuzzFont`, …) | 73 | textshape's own use of Skia's font subsystem (`SkTypeface`, `SkFont`, `SkFontMgr_fontconfig`). Allowed: Skia is textshape's font backend (decision D3) |
| imgcodec (`ImageBackingStore`, `convertImagePixels`, decoders) | 10 | imgcodec's own `SkImage` creation. Goes through the NativeImage backend (S7) |
| **G6 vocabulary** (`Gradient`, `Path`, `NativeImage`, `DestinationColorSpace`, `ImageBuffer`, the item variant, `FontCacheThreadGlobalSlot`) | 53 | the couplings of section 3 |
| **GPU/compositing** (`CoordinatedPlatformLayer*`, `GraphicsLayerCoordinated` via `GraphicsLayer::create`, `BitmapTexture*`, `SkiaRecordingResult`) | 32 | `GraphicsLayer::create` falls back to `GraphicsLayerCoordinated` |
| pixpaint internals reached through the above | 28 | disappear with the vocabulary cuts |
| Skia-internal | 4 | — |

### 1.2 Include closure

Scan: plain `#include` scan resolved by basename (`incscan.py`, `classify.py`, `entries.py`), over compiled `platform/graphics` TUs plus all headers, with ports that are not built (cairo, cg, coretext, win, …) excluded. Draft classification: paintlist 375 files, pixpaint 111, pixpaint GPU 194, textshape 97, imgcodec 43, media 31 (not paint; stays with its current owner).

- **48 paintlist files have a direct entry edge** (a direct include of a header outside paintlist): 33 to pixpaint headers (filter appliers, `PixelBufferConversion.h`, `PathSkia.h`, `ColorSpaceSkia.h`, `GraphicsContextSkia.h`, `ImageBufferSkiaUnacceleratedBackend.h`), 12 to Skia headers (`Color.h`→`SkColor.h`, `Gradient.h`/`Pattern.h`→`SkShader.h`, `PlatformColorSpace.h`→`SkColorSpace.h`/`SkData.h`, `PlatformImage.h`→`SkImage.h`, `ShareableBitmap.h`→`SkImageInfo.h`/`SkSurface.h`, `FilterImage.h`→`SkPicture*.h`), 7 to textshape (`GraphicsContext.h`→`FontCascade.h`, display-list items → `Font.h`/`GlyphBuffer.h`, `TextMeasurementCache.h`→`TextRun.h`), 7 to GPU (`ImageBuffer.cpp`, `ImageBufferBackend.h`→`GraphicsLayerContentsDisplayDelegate.h`, `Pattern.h`→`SkiaGPUTypes.h`, `GraphicsTZoneImpls.cpp`), 6 to imgcodec (`Image.cpp`/`Image.h`, `ImageBuffer.cpp`→`BitmapImage.h`, `DisplayUpdate.h`→`AnimationFrameRate.h`), and 8 upward (`AffineTransform.h`, `TransformationMatrix.h`, `Quaternion.h`, `TransformOperation.h`, `FilterOperations.h` → `platform/animation/CompositeOperation.h`; `FEImage.h` → `svg/SVGPreserveAspectRatioValue.h`; `Image.cpp` → `page/DeprecatedGlobalSettings.h`, `page/svgimage/SVGImage.h`). Full list: `~/briefs/g6-files/paintlist-entries.txt`.
- Transitively, 267 of 375 paintlist files reach a Skia, GPU or upper header. `GraphicsContext.h` alone reaches 100 headers.
- `#if USE(SKIA)` blocks that only select behaviour, without naming a Skia type (`StrictImageClamping`, mask color space, `DrawTextBlob` in `GlyphDisplayListCache.cpp`), are **not** couplings. `USE(SKIA)` stays a platform configuration constant.

## 2. Decisions

- **D1. paintlist is a leaf below cssmodel; the paint driver is compose** (section 0). Record this in CUT-PLAN and ARCHITECTURE-PHASE2 (lead decision G6-O1).
- **D2. Graphics value types are a support crate, `gfxtypes`.** Geometry (`Float*`, `Int*`, `Layout*`, `Double*`), `Color` and its models, `AffineTransform`/`TransformationMatrix`/transform operations, the graphics value enums (`GraphicsTypes.h`, `CompositeOperation.h` after its move, `ImageOrientation`, …) are used by cssmodel (G2), dom, style and render, as well as by paintlist. If paintlist owned them, cssparse would have to vendor them while paintlist vendored them too: duplicate definitions once both crates link, and a css crate that drags in a display list. G6 classifies them as `gfxtypes` in the manifest. They obey the same bound as paintlist (no Skia, no GPU, nothing upward), and Z extracts them as their own crate, which `paintlist` and later `cssparse` depend on (G6-O2).
- **D3. Fonts and decoded images stay with their own components; paintlist holds handles.** textshape (fonts, shaping) legitimately uses Skia's font subsystem (`SkTypeface`, `SkFontMgr_fontconfig`, HarfBuzz through `SkiaHarfBuzzFont`). Inside Skia that subsystem reaches Skia's glyph rasterizer. Measured: forbidding `SkCanvas`/blitters from the textshape roots gives 434 seams, all inside `ThirdParty/skia`. So "textshape without Skia" would mean replacing `SkTypeface` with raw FreeType throughout. That is a port, not a cut, and outside G6. paintlist depends on neither: a glyph run holds a `PaintFont` handle (S9), and an image holds a `NativeImage` with an abstract backend (S7). Measured order: textshape → paintlist (`FontCascadeFonts::getOrCreateCachedShapedText` records glyph display lists), pixpaint → textshape (draws with `SkFont`). G6 extracts textshape and imgcodec as crates in Z, because pixpaint's isolation build needs textshape (G6-O3).
- **D4. Backends are registered, not linked.** Every place where a paintlist type creates or calls a Skia object today (`ImageBuffer::create`'s backend switch, `Path`'s platform impl, `Gradient`'s shader cache, filter appliers, the color-space singletons, the default `ControlFactory`, the default `GraphicsLayer` factory, the text-blob item) goes through **one registry**, `PaintBackend` (paintlist), which pixpaint installs. This is the pattern G1 Z6 used for the SVG image factory and G2 S6 for query evaluators. Behaviour is unchanged because the integrated engine installs the Skia backend before anything paints (S1). A paintlist-only user (the crate) can install a test backend or record display lists only.
- **D5. GPU is a registered module, not `#if` inside raster code.** Today `USE(MARGEN_GPU)` guards GPU branches inside `GraphicsContextSkia`, `SkiaUtilities`, `NativeImageSkia`, `ImageUtilitiesSkia` and `ImageBuffer.cpp`. G6 replaces each guarded branch with a call through `SkiaGPUBridge` (pixpaint, S12). The GPU module implements the bridge and registers it. Raster TUs are then identical in the core and full profiles, and `pixpaint` builds CPU-only. The `gpu` Cargo feature adds the module and a Ganesh-enabled Skia. `check-profiles.sh` keeps verifying that core has no `Gr*`/`skgpu` symbols.
- **D6. Skia is vendored once, as a support crate `margen-skia`.** It is CPU-only by default, with a `gpu` feature, and built from `Source/ThirdParty/skia` with the engine's flags, the way `margen-wtf` packages WTF. pixpaint and textshape depend on it through Cargo `links` metadata (G6-O4).
- **D7. Caller syntax stays stable.** Render, style, svg and page code is being cut by G3–G5 in parallel. G6 therefore changes **no call syntax** outside `platform/`. `GraphicsContext::drawText/drawBidiText/drawEmphasisMarks` become non-virtual function templates that forward to the `FontCascade` (S9). They are instantiated in the caller's TU, so the edge leaves paintlist. `ImageBuffer::create`, `Path`, `Gradient`, `NativeImage::create` and `GraphicsLayer::create` keep their signatures and move their bodies behind the registry. The `DisplayList::DrawTextBlob` item keeps its name (`GlyphDisplayListCache.cpp` names it) but holds an opaque `PreparedGlyphRun`.
- **D8. Transitional conversions.** P0 adds `skia/SkiaConversions.h` (pixpaint). It contains free functions for every implicit Skia conversion that paintlist types offer today: `FloatRect`/`IntRect`/`FloatRoundedRect`/`AffineTransform`/`TransformationMatrix`/`Color` ↔ `Sk*`, `DestinationColorSpace` → `sk_sp<SkColorSpace>`, `NativeImage` → `sk_sp<SkImage>`, `Gradient` → shader, `SharedBuffer` → `SkData`. At first they are implemented with today's members. Every package migrates the call sites in its own files. P1/P2/P5/P6 delete the members and the Skia includes from the value headers once their callers are migrated. Z rewrites any leftover call site and deletes what remains. Old members coexist only until Z (same rule as G2 D9).
- **D9. Interfaces follow G1 D11:** pure abstract, no data, forward-declared types, `AbstractRefCounted`/`AbstractThreadSafeRefCounted`/`AbstractCanMakeCheckedPtr` bases. paintlist's interface headers live in `platform/graphics/`. pixpaint's (`SkiaGPUBridge.h`, `SkiaConversions.h`) live in `platform/graphics/skia/`.

## 3. Seams and their solutions

Each row names the restructuring, its owning package (`G6-packages.md`) and the behaviour to preserve.

| # | Coupling (measured) | Solution | Owner | Behaviour to preserve |
|---|---|---|---|---|
| S1 | No registration point: paintlist code names Skia classes directly | `platform/graphics/PaintBackend.h`: `class PaintBackend` (abstract; operations below) + `installPaintBackend(UniqueRef<PaintBackend>&&)`/`paintBackend()`. pixpaint's `skia/SkiaPaintBackend.{h,cpp}` implements it and `installSkiaPaintBackend()` installs it. It is called from WebCore's process initialization (the place that initializes `FontCache`/`PlatformDisplay` today) and from a static initializer in the same TU, so every existing entry point sees it before the first paint. `paintBackend()` asserts when nothing is installed (release: the null backend of section 4) | P0 | every operation identical when the Skia backend is installed; installation happens before the first `ImageBuffer`/`Path`/`Gradient` use (the test is the full tier: any miss would crash the first paint) |
| S2 | `ImageBuffer.cpp` instantiates `ImageBuffer::create<ImageBufferSkia{Unaccelerated,Surface,Accelerated}Backend>` (9 seams); `ImageBufferPlatformBackend.h` typedefs the Skia backend; `ImageBufferBackend.h` includes `GraphicsLayerContentsDisplayDelegate.h`; `ImageBuffer::surface()` returns `SkSurface*`; `sinkIntoSerializedImageBuffer` → `SkiaSerializedImageBuffer` | `PaintBackend::createImageBuffer(size, scale, colorSpace, format, purpose, mode, creationContext)` performs today's switch (unaccelerated → `ImageBufferSkiaUnacceleratedBackend`, surface → `…SurfaceBackend`, accelerated → through `SkiaGPUBridge`). `ImageBuffer::create` keeps its signature and calls it. `ImageBufferDisplayListBackend` stays in paintlist. `surface()` becomes `skiaSurface(const ImageBuffer&)` in `SkiaConversions.h`. `sinkIntoSerializedImageBuffer` calls `PaintBackend::serialize(ImageBuffer&)` (GPU bridge; null without GPU, as in core today). The contents-display-delegate include moves to the GPU module (`ImageBufferBackend` holds a forward-declared pointer) | P5 | same backend chosen for every (mode, purpose) pair; fallback from accelerated to unaccelerated exactly as `ImageBuffer.cpp:98-110`; `RenderingResourceIdentifier` generation unchanged |
| S3 | `Path` hard-wires `PlatformPathImpl` = `PathSkia` (`ensurePlatformPathImpl`, `contains`, `strokeContains`, `strokeBoundingRect`, `transform`, `addPath`, `applyElements`; `PathUtilities::pathWithShrinkWrappedRects`) | `PaintBackend::createPlatformPathImpl()` (and `…(const PathStream&)` for conversion) returns `Ref<PathImpl>`. `PathImpl` is already abstract, and `PathSkia` is its Skia implementation. `PlatformPathImpl.h` and the `PathSkia.h` include leave paintlist. `Path`'s public API is unchanged | P3 | identical geometry and hit testing (SVG `contains`, stroke bounds, `getTotalLength` through `applyElements`); same impl chosen for single-segment vs. multi-segment paths (the `PathSegment` fast path is unchanged) |
| S4 | `Gradient` holds `sk_sp<SkShader>` (`Gradient.h:42-124` includes `SkShader.h`); `Gradient::shader`/`fill` in `skia/GradientSkia.cpp` (14 seams) | `Gradient` keeps only data plus an opaque, vtable-released `RefPtr<GradientRendererCache> m_rendererCache` (paintlist interface; invalidated wherever `m_platformGradient` is invalidated today). `Gradient::fill(GraphicsContext&, const FloatRect&)` becomes `paintBackend().fillGradient(*this, context, rect)`. Shader creation moves to pixpaint: `skiaShader(const Gradient&, float alpha, const AffineTransform&)` in `SkiaConversions.h`, caching in `SkiaGradientCache : GradientRendererCache` | P4 | shader reuse identical (cache invalidated on stop/spread/transform change exactly as now); pixel-identical gradients (`css/css-images`, golden) |
| S5 | `Pattern` holds `PlatformPatternPtr` = `sk_sp<SkShader>`, includes `SkShader.h` and `SkiaGPUTypes.h`; `createPlatformPattern(SkSamplingOptions, GrContextThreadSafeProxy)` | `Pattern` keeps the tile image/buffer and parameters; `createPlatformPattern` becomes pixpaint's `skiaPatternShader(const Pattern&, …)` | P4 | pattern fill/stroke identical (SVG patterns, `background-repeat` through `drawPattern`) |
| S6 | `DestinationColorSpace` wraps `PlatformColorSpace` = `sk_sp<SkColorSpace>`; `sRGBColorSpaceSingleton`/`linearSRGBColorSpaceSingleton` call `SkColorSpace::Make*`; `operator==`/`<<` call `SkColorSpace::Equals` (4 seams); `PlatformColorSpace.h` includes `SkColorSpace.h`, `SkData.h` | `DestinationColorSpace` becomes a backend-neutral value: a named space (`SRGB`, `LinearSRGB`, `DisplayP3`, …) or an ICC profile held as `Ref<SharedBuffer>`, with equality defined on that value. pixpaint maps it: `skiaColorSpace(const DestinationColorSpace&)` (cached singletons, same `SkColorSpace` objects as today) and `destinationColorSpace(const SkColorSpace*)` (reverse, for `NativeImage::colorSpace`) | P1 | equality semantics: two spaces compare equal exactly when `SkColorSpace::Equals` says so today (named spaces map one-to-one; ICC equality by profile bytes, which is what `Equals` compares); text dump unchanged |
| S7 | `NativeImage` holds `PlatformImagePtr` = `sk_sp<SkImage>` (+ `GrDirectContext*`); `colorSpace`, `singlePixelSolidColor`, `hasAlpha`, `size` read the `SkImage`; `singlePixelSolidColor` reaches `PlatformDisplay`; imgcodec (`ImageBackingStore::image`) creates `SkImage`s | `NativeImage` holds `UniqueRef<NativeImageBackend>` (paintlist interface: `size`, `hasAlpha`, `colorSpace`, `singlePixelSolidColor`, `sizeInBytes`, `uniqueID`, `headroom`). `SkiaNativeImageBackend` (pixpaint) holds the `sk_sp<SkImage>` and the `GrDirectContext*`. `NativeImage::create(PlatformImagePtr&&, …)` keeps its signature but is declared in `skia/NativeImageSkia.h` (pixpaint) and implemented there. `platformImage()` becomes `skiaImage(const NativeImage&)`. The GPU branch of `singlePixelSolidColor` goes through `SkiaGPUBridge` | P6 | one `SkImage` per `NativeImage`, replaced in place by `replacePlatformImage`; observers notified on destruction; `uniqueID` stable |
| S8 | Filter appliers chosen inside each effect: `FE*::createSkiaApplier/createSoftwareApplier/createAcceleratedApplier` (23 seams); `FilterImage.h` includes `SkPicture*.h`; `FilterImage.cpp` → `PixelBufferConversion` | `PaintBackend::createFilterEffectApplier(const FilterEffect&, FilterRenderingMode)`, keyed by `FilterEffect::Type`. Each `FE*.cpp` override of `createSoftwareApplier()`/`createAcceleratedApplier()` loses its applier includes and returns `paintBackend().createFilterEffectApplier(*this, mode)`. The applier classes stay where they are (`filters/skia`, `filters/software`, `cpu/arm/filters`) and are classified pixpaint. `FilterImage`'s `SkPicture` member becomes an opaque `FilterImageBackingStore` slot | P9 | the same applier for each (effect, mode) pair, including Neon selection on ARM and the software fallback when the Skia applier declines; filter output identical (`css/filter-effects`, SVG filters in the golden) |
| S9 | Text in the vocabulary: `GraphicsContext.h` includes `FontCascade.h`; `drawText`/`drawBidiText`/`drawEmphasisMarks` call `FontCascade` (4 seams); `drawGlyphs(const Font&)`; `DrawGlyphs` and `DrawTextBlob` hold `Ref<const Font>`; `DrawTextBlob` holds `sk_sp<SkTextBlob>` built by `Font::buildTextBlob` and replays through `static_cast<GraphicsContextSkia*>` | (a) `platform/graphics/PaintFont.h`: `class PaintFont : public AbstractRefCounted` (`ref`/`deref` virtual). `Font` derives from it and forwards to its `RefCounted`. (b) `GraphicsContext::drawGlyphs`, `drawGlyphsImmediate` and `Recorder::decomposeDrawGlyphsIfNeeded` take `const PaintFont&`. Callers that pass a `Font` compile unchanged, and overriders downcast (`downcast<Font>` in pixpaint and textshape only). (c) `drawText`/`drawBidiText`/`drawEmphasisMarks` become non-virtual function templates in `GraphicsContext.h`: `template<typename FontCascadeType> FloatSize drawText(const FontCascadeType& font, …) { if (skipsTextDrawing()) return { }; return font.drawText(*this, …); }`. `skipsTextDrawing()` is a new virtual, `true` only in `NullGraphicsContext`, which keeps its "returns zero size, draws nothing" result. The `BifurcatedGraphicsContext` overrides go: shaping once and drawing glyphs through `Bifurcated::drawGlyphs` to both contexts gives the same glyphs. (d) `DrawTextBlob` keeps its name, holds `Ref<const PreparedGlyphRun>` (paintlist interface; `dump` support) and replays through the new virtual `GraphicsContext::drawPreparedGlyphRun(const PreparedGlyphRun&, anchor)`. `RecorderImpl`'s `TextBlob` mode calls `paintBackend().prepareGlyphRun(font, glyphs, advances, smoothing)`, and `buildTextBlob` moves to pixpaint (`SkiaPreparedGlyphRun`) | P0 (signatures and interfaces: (a), (b), the `drawPreparedGlyphRun` virtual), P7 (bodies) | text pixels identical; `NullGraphicsContext` text calls still return `{}`; `GlyphDisplayListCache` sees the same item kinds; text-blob mode produces the same `SkTextBlob` |
| S10 | `Color.h` includes `SkColor.h`; implicit `Color` ↔ `SkColor`/`SkColor4f` conversions | conversions become `SkiaConversions.h` free functions; members and include deleted once callers move | P1 | bit-identical colors |
| S11 | Geometry/transform headers carry Skia conversions under `USE(SKIA)` (`IntRect.h`, `FloatRect.h`, `FloatRoundedRect.h`, `AffineTransform.h`, `TransformationMatrix.h`; bodies in `skia/{FloatRect,IntRect,FloatRoundedRect,TransformationMatrix}Skia.cpp`); `AffineTransform.h`, `TransformationMatrix.h`, `Quaternion.h`, `TransformOperation.h`, `FilterOperations.h` include `platform/animation/CompositeOperation.h` (upward) | Free functions in `SkiaConversions.h`. `git mv platform/animation/CompositeOperation.h platform/graphics/CompositeOperation.h` (pure enum header, same basename, so includers do not change) | P2 | bit-identical conversions; no includer edits |
| S12 | GPU inside raster: `GraphicsContextSkia` (58 seams: `makeGLContextCurrentIfNeeded` in every draw, `imageForCurrentThread`, `drawPattern`), `SkiaUtilities` (promise images, fences, `rewrapImageForContext`), `NativeImageSkia`, `ImageUtilitiesSkia`, `ImageBuffer.cpp` under `USE(MARGEN_GPU)` | `skia/SkiaGPUBridge.h` (pixpaint): `makeContextCurrentIfNeeded(RenderingMode)`, `imageForCurrentThread(const SkImage&)`, `rewrapImageForContext`, `createPromiseImageIfNeeded`, `flushAndSubmitImageWithFence`, `createAcceleratedImageBuffer(…)`, `serialize(ImageBuffer&)`, `readPixelOfTextureImage(...)`. The module is in `skia/gpu/` and registers it when GPU is compiled and a display exists. Without a bridge, each call returns what the core profile's `#if !USE(MARGEN_GPU)` branch returns today | P8 | full profile: identical (the bridge is installed whenever `PlatformDisplay::sharedDisplay()` would succeed); core profile: identical to today's core; `check-profiles.sh` green |
| S13 | `GraphicsLayer::create(factory, …)` is defined in three TUs (`texmap/coordinated/GraphicsLayerCoordinated.cpp:69`, `texmap/GraphicsLayerTextureMapper.cpp:35`, `platform/margen/SoftwareGraphicsLayer.cpp:56`) and chosen at link time (32 render-boundary seams) | `PaintBackend::createGraphicsLayer(GraphicsLayerType, GraphicsLayerClient&)`. The GPU module registers coordinated layers and pixpaint registers `SoftwareGraphicsLayer` as the default | P11 | same layer type in both profiles (Margen never composites; compositing entry points still link) |
| S14 | `ControlFactory::create()` is defined twice (`controls/ControlFactory.cpp`, `adwaita/ControlFactoryAdwaita.cpp`) and chosen at link time | `PaintBackend::createControlFactory()`. pixpaint registers `ControlFactoryAdwaita`; paintlist's null backend returns `EmptyControlFactory` | P11 | identical form-control painting (F-tests with controls, golden) |
| S15 | `SharedBuffer`/`DataSegment` hold an `sk_sp<SkData>` alternative (`platform/SharedBuffer.h:93-148, 274, 294`); `~DataSegment` reaches Skia (seen from paintlist and from the render boundary) | the `sk_sp<SkData>` alternative becomes a `DataSegment::Provider` (the existing alternative with data/size callbacks) that owns the `SkData`. `SharedBuffer::create(sk_sp<SkData>&&)` and `createSkData()` move to `platform/skia/SharedBufferSkia.h` as free functions (`sharedBufferFromSkData`, `skData(const SharedBuffer&)`). Callers: `FontCustomPlatformDataSkia.cpp`, `FontPlatformData` (textshape), `GraphicsContextGLImageExtractor.h` (GPU) | P10 | zero-copy where it is zero-copy today (`createSkData` of a contiguous buffer wraps without copying; the provider keeps the `SkData` alive) |
| S16 | `FEImage` (paintlist) uses `svg/SVGPreserveAspectRatioValue::transformRect` and includes its header | split the value: `platform/graphics/PreserveAspectRatio.{h,cpp}` (align, meet-or-slice, `transformRect`, `getCTM`) as a gfxtypes value. `SVGPreserveAspectRatioValue` keeps parsing and serialization and holds a `PreserveAspectRatio` (or derives from it, if every `svg/` caller compiles unchanged; prefer that). `FEImage` uses the platform value | P9 | identical image placement in `feImage`; SVG attribute parsing and serialization unchanged |
| S17 | `Image.cpp` (`Image::create`) includes `BitmapImage.h`, `SVGImage.h`, `page/DeprecatedGlobalSettings.h` | after G1 Z-C (owns `Image.{h,cpp}` and makes SVG creation a registered factory): move `Image::create` to imgcodec (`BitmapImage.cpp`), read the setting through the existing settings value passed in, and keep `Image` abstract in paintlist | Z (after G1 Z-C) | `Image::create` result identical per MIME type |
| S18 | `DisplayUpdate.h` → `AnimationFrameRate.h` (imgcodec classification); `TextMeasurementCache.h` → `TextRun.h`; `GraphicsTZoneImpls.cpp` lists GPU types | manifest correction (`AnimationFrameRate` and `DisplayUpdate` are display-refresh timing, `gfxtypes`; `TextMeasurementCache` is textshape) and splitting the TZone impl list per crate | P0 (manifest), P11 (TZone split) | none |
| S19 | `FontCacheThreadGlobalSlot` (G2 P6's per-subsystem slot) constructs `SkiaSystemFallbackFontCache` inline | textshape-internal (textshape → Skia is allowed, D3); listed so the render-boundary classifier counts it as textshape | P0 (classifier) | — |

Not couplings, recorded so nobody "fixes" them: `rendering/RenderImage.cpp:772` (`StrictImageClamping::No` under `USE(SKIA)`), the mask color-space choice in the two `RenderSVGResourceMasker` files, `GlyphDisplayListCache.cpp:196` (`DrawTextBlob` keeps its name, D7), `page/Page.cpp:4501` and `page/MemoryRelease.cpp` (the page runtime purging Skia caches is a downward call from pagerun to pixpaint), `platform/skia/DragImageSkia.cpp` (drag images are a pagerun/pageview concern and call pixpaint downward).

### 3.1 Interface sketches (P0)

```cpp
// platform/graphics/PaintBackend.h (paintlist)
namespace WebCore {
class FilterEffect; class FilterEffectApplier; class FilterImageBackingStore; class GraphicsContext; class GraphicsLayer;
class GraphicsLayerClient; class ControlFactory; class Gradient; class ImageBuffer; class PaintFont; class PathImpl; class PathStream;
class PreparedGlyphRun; struct ImageBufferCreationContext; struct ImageBufferParameters;
class PaintBackend {
public:
    virtual ~PaintBackend() = default;
    virtual RefPtr<ImageBuffer> createImageBuffer(const FloatSize&, RenderingMode, RenderingPurpose, float resolutionScale, const DestinationColorSpace&, ImageBufferPixelFormat, const ImageBufferCreationContext&) = 0;
    virtual std::unique_ptr<SerializedImageBuffer> serialize(ImageBuffer&) = 0;                 // non-null; neutral buffer-preserving wrapper without GPU
    virtual Ref<PathImpl> createPlatformPathImpl() = 0;
    virtual Ref<PathImpl> createPlatformPathImpl(const PathStream&) = 0;
    virtual void fillGradient(Gradient&, GraphicsContext&, const FloatRect&) = 0;               // body: GradientSkia.cpp's Gradient::fill
    virtual std::unique_ptr<FilterEffectApplier> createFilterEffectApplier(const FilterEffect&, FilterRenderingMode) = 0;   // software, accelerated (Skia) and Neon choices of today's FE*::create*Applier()
    virtual Ref<PreparedGlyphRun> prepareGlyphRun(const PaintFont&, std::span<const GlyphBufferGlyph>, std::span<const GlyphBufferAdvance>, FontSmoothingMode) = 0;
    virtual Ref<GraphicsLayer> createGraphicsLayer(GraphicsLayerType, GraphicsLayerClient&) = 0;
    virtual Ref<ControlFactory> createControlFactory() = 0;
};
WEBCORE_EXPORT void installPaintBackend(std::unique_ptr<PaintBackend>&&);   // once; later calls assert
WEBCORE_EXPORT PaintBackend& paintBackend();                                   // asserts if none installed
}
// platform/graphics/PaintFont.h:        class PaintFont : public AbstractRefCounted { public: virtual ~PaintFont() = default; };
// platform/graphics/PreparedGlyphRun.h: class PreparedGlyphRun : public AbstractThreadSafeRefCounted { public: virtual void dump(TextStream&) const = 0; };
// platform/graphics/GradientRendererCache.h, NativeImageBackend.h, FilterImageBackingStore.h: abstract, vtable-released slots.
// platform/graphics/skia/SkiaGPUBridge.h (pixpaint): abstract; installSkiaGPUBridge()/skiaGPUBridge() returning nullptr when absent.
// platform/graphics/skia/SkiaConversions.h (pixpaint): the D8 free functions.
```

P0 copies each signature from the code it replaces (`ImageBuffer.cpp:80-160`, `PathImpl.h`, `FilterEffect.h`, `DisplayListRecorderImpl.cpp:197-216`, `GraphicsLayer.cpp`, `ControlFactory.h`) and adjusts the sketch to match. The exact enum and type names come from those headers.

## 4. Null backend and the paintlist-only use

When nothing is installed, release builds use `NullPaintBackend` (paintlist). It creates `ImageBufferDisplayListBackend` buffers, `PathStream` paths and `EmptyControlFactory`. It records gradient fills as items, returns no filter applier (the effect then reports failure, as an unsupported mode does today), and its `prepareGlyphRun` gives runs that replay as `drawGlyphs`. With it, `paintlist` alone records display lists from any `GraphicsContext` user. The crate's isolation test records and dumps a display list (`DisplayList::asText`) with no Skia linked.

## 5. Gate measurement: `scripts/g6-gate.sh [--report-only]`

### 5.1 Link (integrated build)

Uses `symbol-closure.py` with `--archives lib/libWebCore.a,lib/libWTFGTK.a,lib/libPAL.a,lib/libbmalloc.a,lib/libSkia.a`, a private cache `build/closure/g6-graph.pkl`, and `--forbid-dirs` (G2 P0). P0 adds an additive option `--group-override REGEX=DIR` to `symbol-closure.py`, which attributes matching symbols before `group_of()` runs. g6-gate passes `'^(WTF::ObjectIdentifierGeneric<)?WebCore::RenderingResource=WebCore/platform/graphics'`. This removes the 4 false `rendering` seams without changing `g1-gate.sh` or `g2-gate.sh` output (both are verified byte-identical in P0).

1. **paintlist**: roots and G6-F-PL of section 1.1, with the regexes `skia-rx`, `gpu-rx`, `text-rx` (fonts + all filter appliers) and `img-rx` copied into the script. **Pass: 0 seams, and plain closure ≤ 2.0 MB.** Today: 82 seams, 6.10 MB plain, 1.39 MB after cuts.
2. **gfxtypes**: roots `^WebCore::(Color|FloatRect|IntRect|FloatRoundedRect|AffineTransform|TransformationMatrix|DestinationColorSpace|PreserveAspectRatio)::`; forbidden G6-F-PL ∪ paintlist's display list (`WebCore::DisplayList::`, `GraphicsContext`). **Pass: 0 seams.** P0 records the baseline.
3. **pixpaint**: roots of 1.1 plus `^WebCore::PathSkia::create`, `^WebCore::[A-Za-z]+SkiaApplier::create`, `^WebCore::SkiaPaintBackend::`; forbidden the GPU set (`gpu-rx`), the upper directories and `img-rx`. Seams are classified by source owner (`split.py`, ported into the gate). **Pass: 0 seams whose source is WebCore code.** Today: 85 of 232. The Skia-internal Ganesh edges are enforced by the isolation build (5.3), whose vendored Skia has no Ganesh.
4. **render boundary** (report-only in G6; G5 decides whether it gates on it): section 1.1's measurement and classification. G6 must bring the "G6 vocabulary", "GPU/compositing" and "pixpaint internal" rows to **0**. Today they total 113, plus 4 Skia-internal. textshape and imgcodec rows are reported.

### 5.2 Include (per translation unit)

`scripts/g6-paint-includes.py [--report-only] [FILE...]`, modeled on G2's `g2-model-includes.py`: it runs the per-TU scan of `extract-native.py` with the engine's flags over the TUs and headers of `docs/cut/G6-paint-sources.txt`. The manifest has one line per file with its component (`gfxtypes`, `paintlist`, `pixpaint`, `pixpaint-gpu`, `textshape`, `imgcodec`), started from `~/briefs/g6-files/manifest-draft.tsv`. A `gfxtypes`/`paintlist` file fails on any Skia header, any header of a component above it (pixpaint, pixpaint-gpu, textshape, imgcodec), and any header under `dom/ html/ svg/ xml/ css/ style/ page/ loader/ editing/ accessibility/ history/ rendering/ layout/ animation/`. A `pixpaint` file fails on GPU headers (`skia/gpu/**` after P8, `PlatformDisplay.h`, `GLContext.h`, `SkiaGPUTypes.h`, `gpu/ganesh/**` of Skia) and upper-layer headers. There is no allowlist. **Pass: 0.** Today: 48 paintlist files with a direct entry edge, 267/375 transitive (plain scan; P0 records the real per-TU baseline).

### 5.3 Isolation (crates, closing step Z)

- `margen-skia`: Skia CPU-only (`SK_GANESH` off, the core-profile source filter), with a `gpu` feature.
- `gfxtypes`, `paintlist`: vendored by `extract-native.py` from the manifest. Shim and test: record a display list with rects, a path, a gradient and an image buffer, then dump it. `check-isolation.sh paintlist 'Sk[A-Z]|sk_sp|skia|Gr[A-Z]|skgpu|WebCore::(Font|FontCascade|FontCache|FontPlatformData|ComplexTextController|ImageDecoder|BitmapImage|GraphicsContextSkia|PathSkia|Render[A-Z][a-z]+|Document|Node|Element|Style::|Page|LocalFrame)\b' margen-wtf margen-build gfxtypes`.
- `textshape`, `imgcodec` (decision G6-O3): vendored from the manifest, each with a shim test (shape a string to glyphs and advances; decode a PNG to pixels).
- `pixpaint`: test replays the recorded display list into a Skia raster surface and compares the PNG with the integrated engine's output for the same list. `check-isolation.sh pixpaint 'Gr[A-Z]|skgpu|GLContext|PlatformDisplay|WebCore::(Render[A-Z][a-z]+|Document|Node|Element|Style::|Page|LocalFrame|ImageDecoder)\b' margen-wtf margen-build margen-skia gfxtypes paintlist textshape`.
**Pass:** ISOLATION OK for each crate, with binary sizes recorded.

### 5.4 Parity

After every package: build the six Margen targets, quick tier GREEN, F01–F28. The full tier runs after P3, P5, P7, P9 and at Z. `scripts/check-profiles.sh` runs after P5, P6, P8 and P11 and at Z: the core profile still builds and contains no `Gr*`/`skgpu` symbols. `check-viewer.sh` and `check-phase1.sh` run at Z. Golden lists stay unchanged.

Script changes: `symbol-closure.py` (`--group-override`, additive), new `g6-gate.sh`, `g6-paint-includes.py`, `docs/cut/G6-paint-sources.txt`. At Z: `g6-gate.sh` without `--report-only`, wired into `check-quick.sh` after G2's step.

## 6. Crates produced

| Crate | Content | Depends on |
|---|---|---|
| `gfxtypes` | geometry, color, transforms, graphics value enums, `PreserveAspectRatio` | `margen-wtf` |
| `paintlist` | `GraphicsContext` vocabulary, display list, recorder/replay, resource handles and backend interfaces, filter graph, control models, null backend | `gfxtypes` |
| `textshape` | fonts, font cache, shaping (HarfBuzz through `SkiaHarfBuzzFont`), glyph display list cache | `paintlist`, `margen-skia` (font subset), system FreeType/fontconfig/HarfBuzz/ICU |
| `imgcodec` | image decoders, `BitmapImage`, `ImageSource`, frames | `paintlist` (NativeImage handle), system libpng/libjpeg/libwebp |
| `pixpaint` | Skia CPU raster backend, filter appliers, Adwaita controls; `gpu` feature: accelerated backend and compositing | `paintlist`, `textshape`, `margen-skia` |
| `margen-skia` | Skia built from the bundled source | system libs |

## 7. Order of work and dependencies

P0 can start now. Everything else starts after G6 P0 and runs in parallel. Only S17 needs G1 Z-C (`Image.{h,cpp}`), and G6 Z does it. No G6 package needs G2 to close. Collision analysis is in `G6-packages.md`.

## 8. Open decisions for the lead

- **G6-O1.** Layer position: paintlist (and gfxtypes) as leaves below cssmodel, pixpaint a leaf above paintlist and textshape; the "paint" stage above render is the compose driver (G7). Record in CUT-PLAN (order line and G6 paragraph) and ARCHITECTURE-PHASE2. *Recommended.*
- **G6-O2.** A separate `gfxtypes` crate for graphics value types, used by cssparse, paintlist and the core crates; G2 Z keeps vendoring them inside cssparse until G6 Z publishes `gfxtypes`, then switches. *Recommended* (the alternative, paintlist as the value crate, puts a display list into every css user).
- **G6-O3.** G6 Z extracts `textshape` and `imgcodec` too (pixpaint needs textshape for its isolation build; imgcodec's 39 measured seams are all G6 backend edges). textshape keeps Skia's font subsystem as its backend (section 2 D3). *Recommended.* Alternative: assign both to G7.
- **G6-O4.** `margen-skia` as a support crate (Skia CPU-only by default, `gpu` feature). *Recommended.*
- **G6-O5.** Backend installation point: explicit `installSkiaPaintBackend()` from WebCore's process initialization **and** a static initializer in `SkiaPaintBackend.cpp` (G2 S6 precedent), or explicit only. *Recommended:* both, with an assert on double install.
- **G6-O6.** `Sources.txt`/`Headers.cmake` additions by P0 (new TUs in the platform/graphics and platform/graphics/skia blocks only) and P2's `git mv` of `platform/animation/CompositeOperation.h` (one Headers.cmake line). Both are shared-file edits under the lead's rule.

## Appendix: how it was measured

On the container, in `~/briefs/g6-files/` (`sc.sh` wraps `symbol-closure.py` with the Skia archive and the `graph-skia.pkl` cache built from `g1-zb/build/g1`):

```sh
bash measure.sh pl|px      # first paintlist/pixpaint runs: pl-plain.txt, pl-seams.txt, px-plain.txt, px-seams.txt
bash measure2.sh           # pixpaint vs GPU: px-seams-gpu.txt
bash measure3.sh           # textshape / imgcodec leaf closures: ts-*.txt, ic-*.txt
bash measure4.sh           # render boundary: render-skia-seams.txt; python3 split.py render-skia-seams.txt
bash measure5.sh           # paintlist with G6-F-PL (the gate set): pl2-plain.txt, pl2-seams.txt; regex files *-rx.txt, up-dirs.txt, pl-roots.txt
python3 incscan.py <WebCore> inc-graphics.tsv; python3 classify.py <build> <WebCore> inc-graphics.tsv manifest-draft.tsv
python3 entries.py <WebCore> manifest-draft.tsv      # paintlist-entries.txt
```

## Lead decisions (2026-12-01)

Binding; they settle the open decisions of section 8.

- O1: paintlist sits below the css model, as a leaf crate. The "paint" step above render becomes compose code in G7.
- O2: add the gfxtypes crate (geometry, colour, transforms), shared by cssparse and paintlist.
- O3: G6 also extracts textshape and imgcodec. Nothing is deferred.
- O4: margen-skia is CPU-only by default, with a gpu feature.
- O5: install the Skia backend at process init AND from a static initializer, and make the install idempotent (a second install is a no-op; assert that it is the same backend).
- O6: P0's Sources.txt and Headers.cmake lines and P2's git mv of platform/animation/CompositeOperation.h are approved.
- P9: G6 P9 owns svg/SVGPreserveAspectRatioValue.*. G3 must not touch it.

## P0 deviations

Recorded by G6 P0 (2026-12-02). Later packages measure against these numbers.

**Interfaces (against the sketch in 3.1).**
- `createImageBuffer` takes `ImageBufferFormat` (the type `ImageBuffer::create` takes today), not `ImageBufferPixelFormat`.
- `installPaintBackend` is idempotent (lead decision O5): a second install of the same object is a no-op, a different object is a release assertion. `installSkiaPaintBackend()` creates the backend once (function-local static), so the static initializer in `SkiaPaintBackend.cpp` and the explicit process-initialization call share it. `installSkiaGPUBridge` follows the same rule.
- `PaintFont` has `isFont()` so that `downcast<Font>(const PaintFont&)` works (type traits in `Font.h`). `Font` derives from `PaintFont` first, and its `ref`/`deref` forward to `RefCounted<Font>`.
- `PreparedGlyphRun` derives from `AbstractRefCounted` (WTF has no `AbstractThreadSafeRefCounted`); the concrete runs use `ThreadSafeRefCounted`. It has `replay(GraphicsContext&, const FloatPoint&)` besides `dump`. `GraphicsContext::drawPreparedGlyphRun` calls `replay`. The Skia run checks the context's virtual `isSkiaContext()` before its asserted Skia fast path. Other contexts receive `drawGlyphs` with owned glyphs/advances and a strong font reference, preserving recorder decomposition and text-blob mode. Null contexts remain no-ops; bifurcated contexts forward safely to both legs. A null built blob reports length zero, as the legacy `DrawTextBlob` does.
- `PaintBackend::serialize` always returns a non-null wrapper. `SkiaPaintBackend` retains `SkiaSerializedImageBuffer` with GPU; without GPU it uses `serializeImageBufferWithoutCopy`, whose neutral wrapper preserves the buffer, cloning, memory cost and conversion back just like `ImageBuffer.cpp`'s legacy `DefaultSerializedImageBuffer`. `NullPaintBackend` uses that same neutral wrapper in every profile. P5 can route `sinkIntoSerializedImageBuffer` through the backend without a null-result fallback.
- `SkiaGPUBridge` also covers accelerated JPEG/WebP/PNG encoding and texture-backed pattern-tile preparation. The header specifies failures, promise handling and the existing shader-before-fence order; P8 moves the original GPU bodies unchanged. With no bridge, retain the core raster branches.
- `SkiaPaintBackend::createFilterEffectApplier` calls the effect's private `createSoftwareApplier`/`createAcceleratedApplier`. That needs `friend class SkiaPaintBackend` in `FilterEffect.h` (commit "P0b: expose legacy filter factories to the Skia paint adapter"); P9 removes it when the bodies move.
- `NullPaintBackend::fillGradient` records `fillRect(rect, gradient)`; its graphics layer is a no-op `GraphicsLayer`.

**Installation site.** `installSkiaPaintBackend()` is called from `Margen::ensurePlatformStrategiesInstalled()` (`Source/Margen/MargenPlatformStrategies.cpp`), which `Engine::create` runs once before the first `Page`. WebCore has no eager process-initialization function in `platform/` (`FontCache` and `PlatformDisplay` are created lazily), and the composition-root rule (G7 L4) keeps bootstrap code out of `Engine.cpp`. G7 P0 moves the call to `Margen::composeEngine()`.

**Gate baseline** (`scripts/g6-gate.sh --report-only`; "before" is the gate run on the base tree, `--group-override` active):

| measurement | design estimate | before P0 | after P0 |
|---|---|---|---|
| paintlist seams (WebCore-sourced) | 82 | 78 (76) | 73 (71) |
| paintlist plain / after cuts | 6.10 / 1.39 MB | 6.10 / 1.39 MB | 6.11 / 1.39 MB |
| gfxtypes seams | — | 6 | 6 |
| pixpaint seams (WebCore-sourced) | 232 (85) | 228 (82) | 230 (84) |
| render boundary seams; G6 rows | 113 G6 rows | 182; 98 | 179; 96 |

The estimates predate `--group-override`, which removes the 4 false `RenderingResourceIdentifier` seams (82 → 78), and G1 Z-C. paintlist loses 4 textshape seams and 1 vocabulary seam because `drawGlyphs` now names `PaintFont`. pixpaint gains 2 WebCore-sourced seams from its new root `SkiaPaintBackend::`: `createGraphicsLayer` reaches `GraphicsLayer::create` (GPU/compositing, P11) and one pixpaint-internal edge; both go when P11 and P8 move the bodies.

**Include baseline** (`python3 scripts/g6-paint-includes.py --report-only`, every gated manifest file, flags read from the configured engine builds: full profile `build/g1` and core profile `build/profile-core`, violations united; merged with `rust-workspace` at G5 P0). The core profile adds no violation beyond the full profile today. Before P0 (the 490 manifest files that exist on the base tree; P0 adds no forbidden include to an existing file): 279/490 files, 9958 file/header violations, 243 distinct forbidden headers (gfxtypes 57/167, 441; paintlist 165/210, 8657; pixpaint 57/113, 860). After P0: 282/504 files, 10102 violations, 252 distinct headers (gfxtypes 57/167, 441; paintlist 166/219, 8758; pixpaint 59/118, 903). The increase is P0's three new TUs: `NullPaintBackend.cpp` (paintlist, 101), `SkiaPaintBackend.cpp` (pixpaint, 32: Skia GPU headers through `ImageBufferSkiaAcceleratedBackend.h`/`SkiaSerializedImageBuffer.h` in its `USE(MARGEN_GPU)` branch, which P8 moves behind the bridge) and `SkiaConversions.cpp` (pixpaint, 11; Skia GPU headers through `ImageBuffer.h`/`NativeImage.h` and `SkiaGPUTypes.h`, as in `ImageBuffer.cpp` today; S7/S12 remove them). The headers new to the report come from `GraphicsLayer.h`, which both backends include for `createGraphicsLayer` (P11, S13, removes them), and from the GPU branch of `SkiaPaintBackend.cpp` (P8). The earlier figures (281/504, 9912) came from the fixed cssparse configuration, which preprocessed away every `USE(MARGEN_GPU)` branch.

## PR #25 review corrections

All seven findings are addressed in separate compiling commits; the PR comment maps findings to commits and records the verification. The include checker derives its flags from the configured engine builds (full: `BUILD_DIR`, default `build/g1`; core: `G6_CORE_BUILD_DIR`, default `build/profile-core`, scanned when configured) and unites both profiles, so `USE(MARGEN_GPU)` and core-only branches are both covered. `g6-gate.sh` always invokes the include checker, forwards `--report-only` and propagates failures. `ColorWellPart.h` belongs to paintlist alongside its control-part dependencies.
