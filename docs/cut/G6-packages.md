# G6 implementation packages

G6 splits painting into **paintlist**, the backend-neutral painting vocabulary and display list, and **pixpaint**, the Skia CPU raster, with the GPU as a registered module of pixpaint. paintlist then reaches no Skia, GPU, font implementation, image decoder or upper layer, and pixpaint reaches no GPU and no upper layer (`docs/cut/G6-design.md`). The integrated renderer stays the parity oracle. Each numbered section is a brief that can be handed to its package agent together with this introduction.

Read `CLAUDE.md` and `docs/CUT-PLAN.md` (including its Scope rule). From `docs/cut/G6-design.md`, read sections 0–5 and its "P0 deviations". From `docs/cut/G1-design.md`, read decisions D8–D11, the interface rules G6 follows. Preserve call order, guards, default arguments, lazy evaluation, caching and object lifetimes. Old members coexist with the new free functions and registry only where G6-design D8 allows it, and closing step Z removes them.

**Start column.** *now*: the package can start on the current `rust-workspace`. *after G6 P0*: it needs P0's interfaces and gate. *after G1 Z-C*: it touches `platform/graphics/Image.{h,cpp}`, which G1 Z-C owns. No G6 package before Z touches a file owned by open G1 or G2 work (G1 Z-C: `Image.{h,cpp}`, `SVGImage.cpp`, `page/csp/**`, `loader/CrossOrigin*`, two `rendering/svg` roots; G1 Z-D: the relocation groups of `~/briefs/z-d.md`; G2 P1/P5 and R/Z: `css/**`, `style/**`, `loader/cache/**`, `rendering/style` headers). This was checked against `~/briefs/z-c.md`, `~/briefs/z-d.md`, `~/briefs/g2-packages.md` and the open branches' diffs (`git diff --name-only origin/rust-workspace...origin/g2-p{1,5}`: only `Sources.txt` outside css/style). G6 changes **no file under `dom/`, `html/`, `css/`, `style/`, `rendering/`, `layout/` or `page/`** before Z (design D7). The two exceptions outside `platform/` are named in their packages (P2: a `git mv` in `animation/`; P9: `svg/SVGPreserveAspectRatioValue.*`).

| Package | Content | Start | Depends on | Size |
|---|---|---|---|---|
| P0 | registry and interfaces, cross-file signature changes, `SkiaConversions.h`, gate tooling, manifest, docs | **now** | — | 1 day |
| P1 | colors and color spaces (S6, S10) | after G6 P0 | P0 | ½ day |
| P2 | geometry/transform Skia conversions, `CompositeOperation.h` move (S11) | after G6 P0 | P0 | ½ day |
| P3 | `Path` platform impl through the registry (S3) | after G6 P0 | P0 | ½ day |
| P4 | `Gradient` and `Pattern` shaders (S4, S5) | after G6 P0 | P0 | ½ day |
| P5 | `ImageBuffer` creation and backends (S2) | after G6 P0 | P0 | ¾ day |
| P6 | `NativeImage` backend; imgcodec's `SkImage` creation (S7) | after G6 P0 | P0 | ¾ day |
| P7 | text in the vocabulary: templates, `PaintFont`, prepared glyph runs (S9) | after G6 P0 | P0 | ¾ day |
| P8 | GPU bridge out of the raster code (S12) | after G6 P0 | P0 | ¾ day |
| P9 | filter appliers through the registry; `PreserveAspectRatio` (S8, S16) | after G6 P0 | P0 | ¾ day |
| P10 | `SharedBuffer` without `SkData` (S15) | after G6 P0 | P0 | ¼ day |
| P11 | default factories: graphics layers and controls; TZone split (S13, S14, S18) | after G6 P0 | P0 | ½ day |
| Z1 | `Image::create` to imgcodec (S17); transitional removal; final link and include gate | after G1 Z-C and P1–P11 | everything above | ½ day |
| Z2 | crates `margen-skia` | after P8 | P8 | ½ day |
| Z3 | crates `gfxtypes`, `paintlist` | after Z1 | Z1 | ½ day |
| Z4 | crates `textshape`, `imgcodec` | after Z1, Z2 | Z1, Z2 | ½ day |
| Z5 | crate `pixpaint`; gate wired into `check-quick.sh`; numbers in CUT-PLAN | after Z2–Z4 | all | ½ day |

**Start summary.** *Immediately:* P0. *After G6 P0 only, so before G1 and G2 close:* P1–P11, all in parallel. *After G1 Z-C:* Z1, for `Image.{h,cpp}`. *After G1 Z-D and G2 R:* R, which is optional. *After G2 closes:* only the cssparse switch to `gfxtypes` (G6-O2), which G2 Z or a follow-up does after Z3. No G6 package waits for G3, G4 or G5. They must only respect the collision table at the end.

P1–P11 own disjoint files (lists below; checked for duplicates). They depend on each other only through P0's interfaces, P0's `SkiaConversions.h` and P0's registry implementation, and all of them can run at once. Every file path is relative to `webkit/Source/WebCore/` unless it starts with `scripts/`, `docs/` or `crates/`.

**Shared-file rule (as in G1/G2).** The following belong to the lead and G6 P0: the interface headers (`PaintBackend.h`, `PaintFont.h`, `PreparedGlyphRun.h`, `GradientRendererCache.h`, `NativeImageBackend.h`, `FilterImageBackingStore.h`, `skia/SkiaGPUBridge.h`), their implementations (`PaintBackend.cpp`, `NullPaintBackend.{h,cpp}`, `skia/SkiaPaintBackend.{h,cpp}`, `skia/SkiaConversions.{h,cpp}`), `Sources.txt`, `Headers.cmake`, CMake files, gate scripts and `docs/layers.txt`. If a package needs an operation that is missing, it adds it in a separate `P0b: <what>` commit that touches only the interface header and its implementation(s). This includes moving a body into `SkiaPaintBackend.cpp`, which P3, P4, P5, P9 and P11 must do. New TUs are requested from the lead with their `Sources.txt` block (platform/graphics or platform/graphics/skia block; never another gate's block).

**Never** touch `rendering/**`, `layout/**`, `style/**`, `css/**`, `dom/**`, `html/**`, `page/**` before Z: G3–G5 own them in parallel. If a change would need a caller there, keep the old API as a transitional forwarder and list the call site under "For Z" in your PR. Never add a Skia, GPU, text or image-decoder include to a paintlist or gfxtypes file.

**Measurement for every package:** run `scripts/g6-gate.sh --report-only` before and after (it exists once P0 lands). Report the paintlist seams and pixpaint WebCore-sourced seams in total and for your package's sources, the render-boundary G6 rows, and `python3 scripts/g6-paint-includes.py --report-only` for your manifest files. Every number must go down and never up. Build the changed TUs, then the six Margen targets, then `check-quick.sh` (ratchet GREEN, F01–F28 passing). Golden lists stay unchanged. The full tier runs for P3, P5, P7, P9. `scripts/check-profiles.sh` runs for P5, P6, P8 and P11 (core profile builds, no `Gr*`/`skgpu` symbols).

## P0 — Registry, interfaces and gate tooling

**Own:** new `platform/graphics/{PaintBackend.h, PaintBackend.cpp, NullPaintBackend.h, NullPaintBackend.cpp, PaintFont.h, PreparedGlyphRun.h, GradientRendererCache.h, NativeImageBackend.h, FilterImageBackingStore.h}`; new `platform/graphics/skia/{SkiaPaintBackend.h, SkiaPaintBackend.cpp, SkiaConversions.h, SkiaConversions.cpp, SkiaGPUBridge.h}`. **Signature-only edits** (no body changes beyond what the new signature needs): `platform/graphics/Font.h` (`Font` also derives from `PaintFont`, with `ref`/`deref` forwarding to its `RefCounted`), `GraphicsContext.h` (`drawGlyphs`/`drawGlyphsImmediate` take `const PaintFont&`; new virtuals `drawPreparedGlyphRun(const PreparedGlyphRun&, const FloatPoint&)` and `skipsTextDrawing() const`), and the overriders' declarations and first lines: `NullGraphicsContext.h`, `BifurcatedGraphicsContext.{h,cpp}`, `displaylists/DisplayListRecorder.{h,cpp}`, `displaylists/DisplayListRecorderImpl.{h,cpp}`, `skia/GraphicsContextSkia.{h,cpp}` (`downcast<Font>` at the top of `drawGlyphs`; `drawPreparedGlyphRun` forwards to `drawSkiaText`). Also the process-initialization call site that installs the backend: find where WebCore initializes `FontCache`/`PlatformDisplay` for the process, normally `platform/glib`/`platform/gtk` initialization or `Source/Margen/Engine.cpp`. If that site is in `page/`, ask the lead. Plus `Headers.cmake`; `Sources.txt` (new TUs in the platform/graphics and platform/graphics/skia blocks only); `scripts/symbol-closure.py` (additive `--group-override REGEX=DIR`); new `scripts/g6-gate.sh`, `scripts/g6-paint-includes.py`; new `docs/cut/G6-paint-sources.txt`, `docs/cut/G6-design.md`, `docs/cut/G6-packages.md` (from `~/briefs/g6-design.md` and `~/briefs/g6-packages.md`), and the G6 paragraph and layer-order line in `docs/CUT-PLAN.md` (after lead decisions G6-O1/O2).

**Implement:**
- The interface headers of design 3.1. Copy each signature from the code it replaces: `ImageBuffer.cpp:80-200`, `PathImpl.h`, `FilterEffect.h:90-93`, `DisplayListRecorderImpl.cpp:197-216`, `GraphicsLayer.cpp`/`SoftwareGraphicsLayer.cpp:56`, `ControlFactory.h:59`.
- `SkiaPaintBackend` implements every operation by **calling today's code paths unchanged**:
  - `createImageBuffer` performs the switch currently in `ImageBuffer.cpp`, by calling the same `ImageBuffer::create<Backend>` templates.
  - `createPlatformPathImpl` returns `PathSkia::create()`.
  - `fillGradient` calls today's `Gradient::fill` body (forward to it for now).
  - `createFilterEffectApplier` calls the effect's current `createSoftwareApplier()`/`createAcceleratedApplier()` according to the mode, exactly as `FilterEffect::createApplier` does.
  - `prepareGlyphRun` wraps `Font::buildTextBlob` in a `SkiaPreparedGlyphRun`.
  - `createGraphicsLayer` and `createControlFactory` call the link-time-selected `GraphicsLayer::create(nullptr, …)` and `ControlFactory::create()`.

  Nothing calls the registry yet. Packages switch the callers one by one, and P3/P4/P5/P9/P11 then move the bodies into the backend.
- `NullPaintBackend` as in design section 4. `installPaintBackend` and `paintBackend()`. Install the Skia backend at process initialization, plus a static initializer in `SkiaPaintBackend.cpp` (decision G6-O5). Assert on double installation.
- `SkiaConversions.h`: the free functions of design D8, implemented with today's members and operators (`skRect(const FloatRect&)`, `skIRect`, `skRRect`, `skMatrix(const AffineTransform&)`, `skM44(const TransformationMatrix&)`, `skColor(const Color&)`, `skColor4f`, `colorFromSkColor`, `skiaColorSpace(const DestinationColorSpace&)`, `skiaImage(const NativeImage&)`, `skiaSurface(const ImageBuffer&)`, `skiaShader(const Gradient&, …)`, `skData(const SharedBuffer&)`). Packages migrate callers to them.
- `SkiaGPUBridge.h`: the abstract bridge of S12 with `installSkiaGPUBridge()`/`skiaGPUBridge()`, which returns `nullptr` when none is installed. No implementation yet (P8).
- Gate:
  - `--group-override` in `symbol-closure.py`, with `g1-gate.sh` and `g2-gate.sh` output byte-identical before and after (diff them in the PR).
  - `g6-gate.sh [--report-only]` with the four link measurements of design 5.1. The roots and regexes are in `~/briefs/g6-files/{pl-roots.txt, skia-rx.txt, gpu-rx.txt, text-rx.txt, img-rx.txt, up-dirs.txt}` and `measure5.sh`. Port the source classification of `split.py` into the gate's Python block. It must also count `FontCacheThreadGlobalSlot` as textshape (S19).
  - `g6-paint-includes.py [--report-only] [FILE...]` (design 5.2), modeled on `scripts/g2-model-includes.py`.
  - The manifest `docs/cut/G6-paint-sources.txt` starts from `~/briefs/g6-files/manifest-draft.tsv`. Add the `gfxtypes` component (D2: geometry, color, transforms, value enums, `DisplayUpdate`/`AnimationFrameRate`). Correct `TextMeasurementCache.h` to textshape. Review each file's classification.

**Verify:** syntax-check every new header on its own and every changed `.cpp`, build the six targets, quick tier. Record the `g6-gate.sh --report-only` baseline. Expected: paintlist about 82 seams, 6.1 MB plain; pixpaint about 85 WebCore-sourced seams; render boundary about 113 G6-row seams. Expected changes: the 4 `RenderingResourceIdentifierType` false seams disappear, and `drawGlyphs` now names `PaintFont`. Also record the include baseline in "P0 deviations". `g1-gate.sh --report-only` and `g2-gate.sh --report-only` must be unchanged.

**Do not touch:** any body that a later package owns (the signature edits above excepted), `Image.{h,cpp}` (G1 Z-C), anything outside `platform/`, `scripts/`, `docs/` and the one initialization call site.

## P1 — Colors and color spaces

**Own:** `platform/graphics/Color.{h,cpp}`, `platform/graphics/skia/ColorSkia.cpp`, `platform/graphics/DestinationColorSpace.{h,cpp}`, `platform/graphics/PlatformColorSpace.h`, `platform/graphics/skia/ColorSpaceSkia.{h,cpp}`, `platform/graphics/ColorSpace.{h,cpp}`.

**Implement:**
- S10: `Color`'s `SkColor`/`SkColor4f` constructors and conversion operators become the `SkiaConversions.h` functions (P0b: move their bodies from `ColorSkia.cpp` into `SkiaConversions.cpp` or keep `ColorSkia.cpp` as their TU). Remove `#include <skia/core/SkColor.h>` from `Color.h` once nothing in a paintlist file needs it. Callers in files you do not own keep compiling through P0's forwarding functions. Any caller still using the member is listed for Z.
- S6: `DestinationColorSpace` becomes a backend-neutral value (named space or ICC bytes; see the design row). `PlatformColorSpace.h` no longer includes Skia. The `SkColorSpace` mapping and the cached singletons move to pixpaint (`skiaColorSpace`, `destinationColorSpace(const SkColorSpace*)` in `ColorSpaceSkia.cpp`).

```cpp
// Before (DestinationColorSpace.cpp)
static const DestinationColorSpace& sRGBColorSpaceSingleton() { static LazyNeverDestroyed<DestinationColorSpace> s; ... SkColorSpace::MakeSRGB() ... }
bool operator==(const DestinationColorSpace& a, const DestinationColorSpace& b) { return SkColorSpace::Equals(a.platformColorSpace().get(), b.platformColorSpace().get()); }
// After: paintlist compares its own value; pixpaint owns the SkColorSpace objects
bool operator==(const DestinationColorSpace& a, const DestinationColorSpace& b) { return a.m_value == b.m_value; }   // named ↔ named, ICC bytes ↔ ICC bytes
sk_sp<SkColorSpace> skiaColorSpace(const DestinationColorSpace&);   // skia/ColorSpaceSkia.cpp: same singletons as today
```

**Verify:** no seam from `DestinationColorSpace`/`Color` to Skia; `Color.h`, `DestinationColorSpace.h`, `PlatformColorSpace.h` include no Skia header. Prove the equality rule in the PR: for each pair of spaces the engine creates (sRGB, linear sRGB, Display P3, ICC from images), the new `==` gives the same result as `SkColorSpace::Equals`. Quick tier, `css/css-color` reftests.

**Do not touch:** `GraphicsContextSkia.cpp` (P8), `NativeImage*` (P6). Ask the owner to switch a caller, or leave it on the forwarder and list it for Z.

## P2 — Geometry and transform conversions; `CompositeOperation.h`

**Own:** `platform/graphics/{IntRect.h, FloatRect.h, FloatRoundedRect.h}` (their Skia sections), `platform/graphics/transforms/{AffineTransform.h, TransformationMatrix.h}` (Skia sections and the include), `platform/graphics/skia/{FloatRectSkia.cpp, IntRectSkia.cpp, FloatRoundedRectSkia.cpp, TransformationMatrixSkia.cpp}`, and the move `platform/animation/CompositeOperation.h` → `platform/graphics/CompositeOperation.h`, with its `Headers.cmake` line (lead-approved, G6-O6).

**Implement:** S11. Each `USE(SKIA)` conversion member (`operator SkRect`, `FloatRect(const SkRect&)`, `operator SkIRect`, `operator SkRRect`, `operator SkMatrix`, `operator SkM44`, …) becomes a `SkiaConversions.h` function. Their bodies move from the four `*Skia.cpp` files into `SkiaConversions.cpp` as a P0b commit, or those TUs keep them; decide by what keeps `Sources.txt` unchanged. Migrate every caller in files no other package owns: `skia/PathSkia.cpp` belongs to P3 and `skia/GraphicsContextSkia.cpp` to P8, so leave those on the forwarders. Do the `CompositeOperation.h` move in a separate commit that is only `git mv` plus the Headers.cmake line, followed by a fresh configure.

**Verify:** the six headers include no Skia header and have no `USE(SKIA)` member. `AffineTransform.h` and the transform headers include nothing under `animation/`. Quick tier. Also check that the move changed no includer: `git show --stat` lists only the moved file and `Headers.cmake`.

**Do not touch:** callers in other packages' files (list them for Z), anything in `animation/` except the one move.

## P3 — `Path` through the registry

**Own:** `platform/graphics/{Path.h, Path.cpp, PathImpl.h, PathImpl.cpp, PlatformPathImpl.h, PathStream.h, PathStream.cpp, PathUtilities.cpp, PathTraversalState.cpp}`, `platform/graphics/skia/{PathSkia.h, PathSkia.cpp}`.

**Implement:** S3. `Path::ensurePlatformPathImpl()` and every other place that creates `PlatformPathImpl` call `paintBackend().createPlatformPathImpl()` (or the `PathStream` overload). Delete `PlatformPathImpl.h`'s Skia typedef, or make it name only `PathImpl`. Paths keep their `PathSegment` single-segment fast path unchanged. In a P0b commit, move `SkiaPaintBackend::createPlatformPathImpl`'s body (`PathSkia::create`) into the backend if it is not there already. Migrate `PathSkia.cpp`'s geometry conversions to `SkiaConversions.h`.

```cpp
// Before (Path.cpp)
PathImpl& Path::ensurePlatformPathImpl() { ... m_data = PathSkia::create(); ... }
// After
PathImpl& Path::ensurePlatformPathImpl() { ... m_data = paintBackend().createPlatformPathImpl(); ... }   // PathSkia when the Skia backend is installed
```

**Verify:** no seam from `Path::*`/`PathUtilities` to `PathSkia` (these are rows 8, 24 and 25 of the svgdom inventory in `G3-design.md`: `Path::transform`, `Path::ensurePlatformPathImpl`, `Path::applyElements`; G3 Z hands them over, 2026-12-08, and `g3-gate.sh` svgdom stays RED until they are gone). `Path.h`/`Path.cpp` include no pixpaint header. Full tier: SVG shapes and hit testing (`svg/` reftests), `clip-path: path()`, `offset-path`, border-radius clipping, focus rings.

**Do not touch:** `GraphicsContextSkia.cpp` (P8), `Gradient`/`Pattern` (P4).

## P4 — `Gradient` and `Pattern`

**Own:** `platform/graphics/{Gradient.h, Gradient.cpp, Pattern.h, Pattern.cpp}`, `platform/graphics/skia/{GradientSkia.cpp, PatternSkia.cpp}`; new pixpaint TU `skia/SkiaGradientCache.{h,cpp}` (request its Sources.txt line).

**Implement:** S4 and S5. `Gradient` drops `sk_sp<SkShader>` and the Skia include. It holds `RefPtr<GradientRendererCache>`, invalidated wherever `m_platformGradient`/the shader is invalidated today. `Gradient::fill` calls `paintBackend().fillGradient(*this, context, rect)`. The body of `GradientSkia.cpp`'s `fill` moves into `SkiaPaintBackend::fillGradient` (P0b), and `shader()` becomes `skiaShader(const Gradient&, float, const AffineTransform&)` with its cache in `SkiaGradientCache`. `Pattern` drops `PlatformPatternPtr`, `SkShader.h` and `SkiaGPUTypes.h`. `createPlatformPattern` becomes `skiaPatternShader(const Pattern&, const SkSamplingOptions&, const sk_sp<GrContextThreadSafeProxy>&)` in `PatternSkia.cpp`.

**Verify:** no seam from `Gradient::*`/`Pattern::*` to Skia. `Gradient.h` and `Pattern.h` include no Skia or GPU header. The shader is built once per (gradient, alpha, transform) exactly as today: show the cache hit/invalidate paths side by side in the PR. Full tier gradients and patterns: `css/css-images`, SVG gradients and patterns, `background-repeat`.

**Do not touch:** `GraphicsContextSkia.cpp` (P8; it calls `gradient.shader(...)` and switches to `skiaShader` there), `DisplayListItems.*` (P7).

## P5 — `ImageBuffer` creation and backends

**Own:** `platform/graphics/{ImageBuffer.h, ImageBuffer.cpp, ImageBufferBackend.h, ImageBufferBackend.cpp, ImageBufferPlatformBackend.h, ImageBufferAllocator.h, ImageBufferAllocator.cpp, ImageBufferDisplayListBackend.h, ImageBufferDisplayListBackend.cpp, ShareableBitmap.h, ShareableBitmap.cpp, ShadowBlur.cpp, SourceImage.cpp, ImageUtilities.cpp}`, `platform/graphics/skia/{ImageBufferSkiaBackend.h, ImageBufferSkiaBackend.cpp, ImageBufferSkiaUnacceleratedBackend.h, ImageBufferSkiaUnacceleratedBackend.cpp, ImageBufferSkiaSurfaceBackend.h, ImageBufferSkiaSurfaceBackend.cpp, ShareableBitmapSkia.cpp}`.

**Implement:** S2. The backend switch in `ImageBuffer.cpp` moves into `SkiaPaintBackend::createImageBuffer` (P0b). `ImageBuffer::create` keeps its signature and calls the registry. Accelerated creation goes through `SkiaGPUBridge::createAcceleratedImageBuffer`: P8 provides the bridge, and until then the backend keeps the `USE(MARGEN_GPU)` branch inside `SkiaPaintBackend.cpp`, which is pixpaint. `ImageBufferPlatformBackend.h` no longer typedefs a Skia class. `ImageBufferBackend.h` forward-declares `GraphicsLayerContentsDisplayDelegate` instead of including it. `ImageBuffer::surface()` becomes `skiaSurface(const ImageBuffer&)`. `sinkIntoSerializedImageBuffer` calls `paintBackend().serialize(*this)`. The contract is non-null: core/no-GPU and null-backend serialization use P0's `serializeImageBufferWithoutCopy` neutral wrapper, preserving clone, memory cost and buffer restoration. `ShareableBitmap.h` stops including `SkImageInfo.h`/`SkSurface.h`, and its Skia members move to `ShareableBitmapSkia.cpp` behind free functions. The static `ImageBuffer::create` callers in `ShadowBlur.cpp`, `SourceImage.cpp`, `ImageUtilities.cpp` and `GraphicsContext.cpp` keep compiling unchanged. Rendering/style/page callers are untouched.

```cpp
// Before (ImageBuffer.cpp)
if (auto imageBuffer = ImageBuffer::create<ImageBufferSkiaAcceleratedBackend>(size, ...)) return imageBuffer;
return ImageBuffer::create<ImageBufferSkiaUnacceleratedBackend>(size, ...);
// After
return paintBackend().createImageBuffer(size, mode, purpose, resolutionScale, colorSpace, pixelFormat, creationContext);   // same switch, in pixpaint
```

**Verify:** no seam from `ImageBuffer::*` to `ImageBufferSkia*` or `SkiaSerializedImageBuffer`. `ImageBuffer.h`, `ImageBufferBackend.h`, `ImageBufferPlatformBackend.h`, `ShareableBitmap.h` include no Skia, GPU or pixpaint header. Full tier, `check-profiles.sh` (core: unaccelerated only, as today). Canvas-free paths that create buffers: masks, filters, shadows (`ShadowBlur`), `-webkit-box-reflect`, SVG masks/patterns.

**Do not touch:** `skia/ImageBufferSkiaAcceleratedBackend.*` and `SkiaSerializedImageBuffer.*` (P8), `NativeImage*` (P6).

## P6 — `NativeImage` backend

**Own:** `platform/graphics/{NativeImage.h, NativeImage.cpp, PlatformImage.h, ImagePaintingOptions.h, ImageTypes.h}`, `platform/graphics/skia/{NativeImageSkia.cpp, ImageUtilitiesSkia.cpp}` (NativeImage creation and conversion parts; its GPU parts are P8's: coordinate by function), `platform/image-decoders/skia/ImageBackingStoreSkia.cpp`, `platform/skia/DragImageSkia.cpp` (caller migration only); new `platform/graphics/skia/NativeImageSkia.h` (request its Headers.cmake line).

**Implement:** S7. `NativeImage` holds `UniqueRef<NativeImageBackend>`. `SkiaNativeImageBackend` (in `NativeImageSkia.cpp`) holds the `sk_sp<SkImage>` and `GrDirectContext*`. `NativeImage::create(PlatformImagePtr&&, …)` keeps its signature but is declared in `NativeImageSkia.h`, and creators include that header: imgcodec's `ImageBackingStoreSkia.cpp`, pixpaint files, `DragImageSkia.cpp`. `platformImage()` becomes `skiaImage(const NativeImage&)`. `colorSpace()` uses P1's `destinationColorSpace(const SkColorSpace*)` (use the P0 forwarder until P1 merges). The GPU read in `singlePixelSolidColor` goes through `skiaGPUBridge()`; until P8 lands, keep the existing `USE(MARGEN_GPU)` code inside `NativeImageSkia.cpp`. `PlatformImage.h`, `ImagePaintingOptions.h` and `ImageTypes.h` lose their Skia includes; make any value they need a gfxtypes value.

**Verify:** no seam from `NativeImage::*` to Skia or `PlatformDisplay`. `NativeImage.h` includes no Skia header. Same `uniqueID` and observer notifications. Full tier images (`css/css-images`, `img` reftests, image orientation, animated image first frame), `check-profiles.sh`.

**Do not touch:** `GraphicsContextSkia.cpp` (P8; it switches to `skiaImage`), image decoder classes other than `ImageBackingStoreSkia.cpp`.

## P7 — Text in the vocabulary

**Own:** `platform/graphics/{GraphicsContext.h, GraphicsContext.cpp, NullGraphicsContext.h, BifurcatedGraphicsContext.h, BifurcatedGraphicsContext.cpp, TextShapingResultAndDisplayList.h}`, `platform/graphics/displaylists/**`, `platform/graphics/skia/FontSkia.cpp` (`buildTextBlob` only); new pixpaint TU `skia/SkiaPreparedGlyphRun.{h,cpp}` (request its line).

**Implement:** S9 (c) and (d), on top of P0's signatures:
- `drawText`, `drawBidiText` and `drawEmphasisMarks` become non-virtual function templates in `GraphicsContext.h` that forward to the font cascade. They return `{}` when `skipsTextDrawing()` (Null) is true.
- Delete the `NullGraphicsContext` and `BifurcatedGraphicsContext` overrides of those three functions. Show in the PR why Bifurcated's output is unchanged: it shapes once, and `drawGlyphs` goes to both contexts.
- `GraphicsContext.h` keeps `#include <WebCore/FontCascade.h>` as a transitional include, marked `// G6 Z removes`, because rendering files rely on it transitively and are not yours. Every other textshape include leaves the paintlist files: `DisplayListItems.{h,cpp}` → `Font.h`, `FontCascade.h`, `GlyphBuffer.h`; `DisplayList.cpp` → `Font.h`; `GraphicsContext.cpp` → `TextRunIterator.h`. Move `GlyphBufferGlyph`/`GlyphBufferAdvance` to a gfxtypes header if paintlist needs them.
- `DrawGlyphs` holds `Ref<const PaintFont>`. `DrawTextBlob` holds `Ref<const PreparedGlyphRun>` and replays through `drawPreparedGlyphRun`.
- `RecorderImpl`'s `TextBlob` mode calls `paintBackend().prepareGlyphRun(...)`. `Font::buildTextBlob` moves to `SkiaPreparedGlyphRun.cpp`, and `SkiaPaintBackend::prepareGlyphRun` uses it (P0b).
- Remove the `GraphicsContextSkia.h` include and the `static_cast` from `DisplayListItems.cpp`.

```cpp
// Before (GraphicsContext.h)
WEBCORE_EXPORT virtual FloatSize drawText(const FontCascade&, const TextRun&, const FloatPoint&, unsigned from = 0, std::optional<unsigned> to = std::nullopt);
// After
template<typename FontCascadeType> FloatSize drawText(const FontCascadeType& font, const TextRun& run, const FloatPoint& point, unsigned from = 0, std::optional<unsigned> to = std::nullopt)
{
    if (skipsTextDrawing())
        return { };
    return font.drawText(*this, run, point, from, to);
}
```

**Verify:** no seam from `GraphicsContext::*`, `DisplayList::*` or the item variant to `FontCascade`, `Font`, `SkTextBlob*` or `GraphicsContextSkia`. The display-list files and `GraphicsContext.cpp` include no textshape or Skia header (`GraphicsContext.h`'s one transitional include is listed). Full tier, all text reftests, `GlyphDisplayListCache` paths (repeated text painting), emphasis marks, bidi, ellipsis, list markers. `DisplayList::asText` output is unchanged for a recorded text run: add a before/after dump to the PR.

**Do not touch:** `Font.{h,cpp}` apart from `buildTextBlob`'s removal (P0 made the signature changes), `FontCascade.*` (the template uses its existing `drawText(GraphicsContext&, …)`), `rendering/**` (callers compile unchanged).

## P8 — GPU bridge out of the raster code

**Own:** `platform/graphics/skia/{GraphicsContextSkia.h, GraphicsContextSkia.cpp, SkiaUtilities.h, SkiaUtilities.cpp, ImageBufferSkiaAcceleratedBackend.h, ImageBufferSkiaAcceleratedBackend.cpp, SkiaSerializedImageBuffer.h, SkiaSerializedImageBuffer.cpp, SkiaGPUTypes.h, PlatformDisplaySkia.cpp}`, `ImageUtilitiesSkia.cpp`'s GPU functions (coordinate with P6 by function); new `platform/graphics/skia/gpu/SkiaGPUBridgeImpl.{h,cpp}` (request its line in the GPU-guarded block that the core profile excludes).

**Implement:** S12. Every `USE(MARGEN_GPU)` branch and every `PlatformDisplay`/`GLContext`/`GLFence`/`Gr*` use in the raster TUs becomes a call through `skiaGPUBridge()`. With no bridge installed, the result is what today's `#if !USE(MARGEN_GPU)` branch returns. The bridge includes accelerated image encoding and texture-backed pattern-tile creation; preserve the documented promise and shader-before-fence order, and leave the shader unchanged on tile-surface failure. `SkiaGPUBridgeImpl` holds today's GPU code unchanged and installs itself where `PlatformDisplay::sharedDisplay()` is first available (GPU-enabled builds only). `ImageBufferSkiaAcceleratedBackend` and `SkiaSerializedImageBuffer` become GPU-module files that only the bridge calls. Migrate `GraphicsContextSkia.cpp` to the `SkiaConversions.h` functions for color, geometry, images, gradients and patterns (P1, P2, P4 and P6 leave those call sites to you).

```cpp
// Before (GraphicsContextSkia.cpp, in every draw)
void GraphicsContextSkia::fillRect(...) { makeGLContextCurrentIfNeeded(); ... }
bool GraphicsContextSkia::makeGLContextCurrentIfNeeded() const { ... PlatformDisplay::sharedDisplay().skiaGLContext()->makeContextCurrent(); ... }
// After
bool GraphicsContextSkia::makeGLContextCurrentIfNeeded() const { auto* bridge = skiaGPUBridge(); return !bridge || bridge->makeContextCurrentIfNeeded(m_renderingMode); }   // null bridge = core's result
```

**Verify:** `g6-gate.sh` pixpaint WebCore-sourced seams go to 0 (from about 85). `GraphicsContextSkia.cpp` and `SkiaUtilities.cpp` contain no `USE(MARGEN_GPU)`, `PlatformDisplay`, `GLContext` or `Gr` identifier outside `skia/gpu/`. `check-profiles.sh`: core still has no `Gr*`/`skgpu` symbols, and core and full build the same raster TUs. Full tier.

**Do not touch:** `GraphicsContext.h`/display lists (P7), `NativeImage*` (P6), texmap/coordinated (P11).

## P9 — Filter appliers and `PreserveAspectRatio`

**Own:** `platform/graphics/filters/{FE*.h, FE*.cpp, SourceGraphic.*, SourceAlpha.*, FilterEffect.h, FilterEffect.cpp, FilterImage.h, FilterImage.cpp, FilterFunction.*, Filter.*}`, `platform/graphics/filters/skia/**`, `platform/graphics/filters/software/**`, `platform/graphics/cpu/arm/filters/**`; new `platform/graphics/PreserveAspectRatio.{h,cpp}` (gfxtypes; request its lines); new pixpaint TU `platform/graphics/filters/FilterEffectApplierFactory.cpp` (request); `svg/SVGPreserveAspectRatioValue.{h,cpp}` (**cross-gate: confirm with the lead that G3 does not own them at the time**).

**Implement:**
- S8: every `FE*::createSoftwareApplier()`/`createAcceleratedApplier()` override and every Skia-applier creation returns `paintBackend().createFilterEffectApplier(*this, mode)`. The effect files lose their applier includes. The per-effect choice moves unchanged into `FilterEffectApplierFactory.cpp` (pixpaint), which `SkiaPaintBackend` calls (P0b). That includes Neon on ARM and the software fallback when the Skia applier declines. `FilterImage`'s `SkPicture` members become an opaque `FilterImageBackingStore` slot (P0 interface), with the Skia implementation in `filters/skia/`. `FilterImage.cpp` stops including `PixelBufferConversion.h`; the conversion goes through the slot or pixpaint.
- S16: `PreserveAspectRatio` (align, meet-or-slice, `transformRect`, `getCTM`) becomes a platform value. `SVGPreserveAspectRatioValue` derives from it or holds it, with every `svg/` caller compiling unchanged. `FEImage` uses the platform value.

**Verify:** no seam from `FE*`/`SourceGraphic`/`SourceAlpha`/`FilterImage` to any applier, Skia or `svg/` (rows 37 and 39-44 of the svgdom inventory in `G3-design.md`: the `FE{Merge,Tile,Blend,Offset,DisplacementMap,Composite}SoftwareApplier` bodies reach `GraphicsContext::drawImageBuffer` and `ImageBuffer::create`; G3 Z hands them over, 2026-12-08). The filter headers include no applier or Skia header. Full tier: `css/filter-effects`, SVG filters, drop shadows, `backdrop-filter`.

**Do not touch:** `rendering/CSSFilterRenderer.*`, `svg/graphics/filters/SVGFilterRenderer.*` (render/svg gates), `GraphicsContextSkia.cpp` (P8).

## P10 — `SharedBuffer` without `SkData`

**Own:** `platform/SharedBuffer.{h,cpp}`, `platform/skia/SharedBufferSkia.cpp`, new `platform/skia/SharedBufferSkia.h` (request its Headers.cmake line), `platform/graphics/skia/FontCustomPlatformDataSkia.cpp` (caller migration only).

**Implement:** S15. The `sk_sp<SkData>` alternative of `DataSegment`'s variant goes. `sharedBufferFromSkData(sk_sp<SkData>&&)` builds a segment with the existing `Provider` alternative, and the provider's lambda owns the `SkData`. `SharedBuffer::create(sk_sp<SkData>&&)` and `createSkData()` become free functions in `SharedBufferSkia.h`, with the copy semantics unchanged (contiguous buffers wrap without copying). `SharedBuffer.h` includes no Skia header.

**Verify:** no seam from `SharedBuffer`/`DataSegment` destruction to Skia. Web fonts (`@font-face` with `url()`), image data, `check-quick`. `SharedBuffer.h` is included everywhere, so the full build is the test.

**Do not touch:** other `SharedBuffer` callers (their syntax does not change).

## P11 — Default factories: graphics layers and controls; TZone split

**Own:** `platform/graphics/{GraphicsLayer.h, GraphicsLayer.cpp, GraphicsTZoneImpls.cpp}`, `platform/graphics/texmap/coordinated/GraphicsLayerCoordinated.cpp` (the `GraphicsLayer::create` definition only), `platform/graphics/texmap/GraphicsLayerTextureMapper.cpp` (same), `platform/margen/SoftwareGraphicsLayer.cpp`, `platform/graphics/controls/{ControlFactory.h, ControlFactory.cpp, EmptyControlFactory.h, EmptyControlFactory.cpp}`, `platform/graphics/adwaita/ControlFactoryAdwaita.cpp`.

**Implement:**
- S13: one `GraphicsLayer::create(GraphicsLayerFactory*, GraphicsLayerClient&, Type)` in `GraphicsLayer.cpp`. It uses the given factory as today, otherwise `paintBackend().createGraphicsLayer(...)`. The three link-time definitions become registrations: the coordinated (GPU module) or `SoftwareGraphicsLayer` (default) creator is chosen by the same condition as the link-time choice today. Move the creation bodies into the backend (P0b).
- S14: one `ControlFactory::create()` that asks the registry. pixpaint registers `ControlFactoryAdwaita`, and the null backend returns `EmptyControlFactory`.
- S18: split `GraphicsTZoneImpls.cpp`'s type list per crate. Ask the lead for new TUs if a GPU-only list must leave the paintlist TU.

**Verify:** the render-boundary GPU/compositing row goes to 0. No duplicate definitions of `GraphicsLayer::create` or `ControlFactory::create`. Form-control F-tests and golden. `check-profiles.sh` (core: software layer).

**Do not touch:** `rendering/RenderLayerCompositor*`, `RenderLayerBacking*` (callers unchanged), `RenderThemeAdwaita*`.

## Z1 — `Image::create`, transitional removal, final gate (after G1 Z-C and P1–P11; lead or one agent, serial)

1. S17: after G1 Z-C has merged (its registered SVG image creator), move `Image::create` to imgcodec (`BitmapImage.cpp`) and remove `Image.cpp`'s includes of `BitmapImage.h`, `SVGImage.h` and `page/DeprecatedGlobalSettings.h`. The setting is passed in or read through the already-available settings value. Callers keep `Image::create(...)`.
2. Rewrite every call site listed under "For Z" in the package PRs to the `SkiaConversions.h` functions. Delete the transitional members and forwarders and `GraphicsContext.h`'s `FontCascade.h` include. Add explicit `#include <WebCore/FontCascade.h>` to each `rendering/`/`page/` file that relied on it. **This is the one G6 edit in those directories**; coordinate the file list with G5 (`rendering/`) and G7 (`page/`) owners at that time.
3. `scripts/g6-gate.sh` (not `--report-only`) passes the link criteria 1–3 and the include check. Report the render-boundary rows.

## Z2 — `margen-skia` (after P8)

Own `crates/internal/margen-skia/**`. Build Skia CPU-only from `Source/ThirdParty/skia` with the core profile's source filter (no `SK_GANESH`/`SK_GL`), with a `gpu` feature that adds Ganesh GL. Export include roots and flags through `links` metadata, as `margen-wtf` does. Isolation: `check-isolation.sh margen-skia 'Gr[A-Z]|skgpu'` with the default features.

## Z3 — `gfxtypes`, `paintlist` (after Z1)

Own `crates/internal/gfxtypes/**`, `crates/paintlist/**`. Vendor the manifest's `gfxtypes` and `paintlist` TUs with `extract-native.py`. Shim: record a display list (rects, path, gradient, image buffer through the null backend), then dump it as text. Isolation commands as in design 5.3. Tell G2 Z which `gfxtypes` TUs cssparse vendors today, so it can switch to the crate dependency (G6-O2).

## Z4 — `textshape`, `imgcodec` (after Z1, Z2)

Own `crates/support/textshape/**`, `crates/support/imgcodec/**`. Vendor from the manifest. Shims: shape a string to glyphs and advances with a system font; decode a PNG and a JPEG to RGBA. Each has an isolation test, with no render/dom/style symbols and no Skia raster backend classes of WebCore (`GraphicsContextSkia`, `ImageBufferSkia*`).

## Z5 — `pixpaint`, gate wiring, records (after Z2–Z4; lead)

Own `crates/pixpaint/**`, `scripts/check-quick.sh` (G6 step only), `docs/CUT-PLAN.md` (G6 numbers), `docs/cut/G6-design.md` ("Z results"), `docs/ARCHITECTURE-PHASE2.md` (crate table rows). Shim: replay the Z3 display list into a Skia raster surface and write a PNG. Test: compare with the integrated engine's rendering of the same list. Run `check-isolation.sh pixpaint …` as in design 5.3. Wire `g6-gate.sh` into `check-quick.sh` after G2's step. Run the full, viewer and Phase 1 tiers, plus `check-profiles.sh`. Record the before and after numbers.

## R — Relocation (optional, lead-run, after G1 Z-D and G2 R)

Classification is by manifest (`docs/cut/G6-paint-sources.txt`), as G2 D1 does. Directory moves are only for `docs/layers.txt` clarity: GPU-only Skia files move to `platform/graphics/skia/gpu/` (`ImageBufferSkiaAcceleratedBackend`, `SkiaSerializedImageBuffer`, `SkiaGPU*`, `SkiaPaintingEngine`, `SkiaReplay*`, `SkiaRecordingResult`, `SkiaImageAtlas*`, `SkiaTextureAtlasPacker`, `SkiaBackingStore`, `SkiaCompositingLayer*`, `PlatformDisplaySkia.cpp`). Each move is `git mv` with the same basename, one group per commit, plus a fresh configure. `layers.txt` gains `gfxtypes`, `paintlist`, `pixpaint`, `textshape` and `imgcodec`. The link and include reports must not change.

## Cross-gate collision risks

| File or area | G6 use | Likely other owner | Mitigation |
|---|---|---|---|
| `rendering/**` (TextPainter, EllipsisBoxPainter, RenderListMarker, RenderImage, RenderListBox, RenderFileUploadControl, RenderLayerBacking call `context.drawText`; GlyphDisplayListCache names `DrawTextBlob`; RenderSVGResourceMasker and LayoutShape call `ImageBuffer::create`; RenderLayerCompositor/Backing call `GraphicsLayer::create`) | none before Z: signatures stay (D7). Z1 adds `#include <WebCore/FontCascade.h>` where needed | **G5** | G5 must not rely on `GraphicsContext.h` pulling in `FontCascade.h`: include it explicitly when editing a file. Z1's file list is agreed with G5 |
| `rendering/CSSFilterRenderer.*`, `svg/graphics/filters/SVGFilterRenderer.*` | read only (they build filter graphs from style/SVG) | G5 / G3 | P9 keeps the `FilterEffect` construction API unchanged |
| `svg/SVGPreserveAspectRatioValue.{h,cpp}` | P9 splits the platform value out | **G3** (svg) | the lead decides the owner at P9 start; the alternative is that P9 adds `PreserveAspectRatio` and G3 rebases `SVGPreserveAspectRatioValue` onto it |
| `platform/animation/CompositeOperation.h` | P2 `git mv` to `platform/graphics/` | G4 (animation/style) | same basename; includers unchanged; only `Headers.cmake` changes |
| `style/values/images/kinds/StyleFilterImage.cpp` (`ImageBuffer::create`) | none (signature stable) | G4, G2 P3 | — |
| `page/Page.cpp`, `page/MemoryRelease.cpp`, `page/skia/MemoryReleaseSkia.cpp`, `page/DebugPageOverlays.cpp`, `page/scrolling/coordinated/ScrollerCoordinated.cpp` | none (downward users of pixpaint/GPU) | G7 | none needed |
| `platform/graphics/Image.{h,cpp}` | Z1 (S17) | **G1 Z-C** (now) | Z1 waits for Z-C |
| `platform/graphics/Font.{h,cpp}`, `FontCascade.*`, font selector | P0 adds the `PaintFont` base; P7 moves `buildTextBlob` | **G4** (style's font building may define a font-selector interface) | G6 does not change `FontCascade`'s API; G4 must not edit `Font.h`'s base list |
| `platform/SharedBuffer.{h,cpp}` | P10 changes the `DataSegment` variant | every gate includes it; G1 Z-D/G2 R relocate neighbouring data headers | header change keeps all public API; announce before P10 merges |
| `platform/margen/SoftwareGraphicsLayer.cpp` | P11 | Phase 1 `main` merges | small; rebase |
| `Sources.txt`, `Headers.cmake` | P0 new TUs (platform/graphics and skia blocks); P2 one rename; P4/P7/P8/P9/P10 new TUs on request | all gates (G1 Z-D end block, G2 css/style/loader-cache blocks) | blocks are disjoint; the lead applies the lines |
| `scripts/symbol-closure.py` | P0 adds `--group-override` | G2 owns `--forbid-dirs`; G3–G5 P0s may add options | additive options only; each P0 proves the other gates' output is byte-identical |
| `scripts/check-quick.sh`, `docs/CUT-PLAN.md`, `docs/ARCHITECTURE-PHASE2.md`, `docs/layers.txt` | Z5, P0 (G6 paragraph and order line) | every gate | lead-serialized |
| G2 Z's `crates/cssparse` | vendors `Color`/geometry today | G2 | G6-O2: switch to the `gfxtypes` crate after Z3 |
| G5's "render without paint backends" bound | G6 provides paintlist and reports the render-boundary metric (design 5.1(4)) | G5 | G5 decides whether to gate on that metric; the classifier is shared |

LEAD DECISIONS ON THE G6 DESIGN (2026-12-01; binding; no reply needed):
- O1: paintlist sits below the css model, as a leaf crate. The "paint" step above render becomes compose code in G7.
- O2: add the gfxtypes crate (geometry, colour, transforms), shared by cssparse and paintlist.
- O3: G6 also extracts textshape and imgcodec. Nothing is deferred.
- O4: margen-skia is CPU-only by default, with a gpu feature.
- O5: install the Skia backend at process init AND from a static initializer, and make the install idempotent (a second install is a no-op; assert that it is the same backend).
- O6: P0's Sources.txt and Headers.cmake lines and P2's git mv of platform/animation/CompositeOperation.h are approved.
- P9: G6 P9 owns svg/SVGPreserveAspectRatioValue.*. G3 must not touch it.
