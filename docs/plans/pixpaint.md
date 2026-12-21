# Plan: `pixpaint`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

## Purpose

Skia CPU raster backend for Margen's painting vocabulary. It provides GraphicsContextSkia, the ImageBufferSkia{Unaccelerated,Surface} backends, PathSkia, the gradient and pattern shaders, the NativeImage Skia backend, Skia conversions, the filter appliers and the SkiaPaintBackend that installs all of these into paintlist's PaintBackend registry. GPU code is an optional `gpu` feature, not part of the default crate. Callers record a display list with paintlist; pixpaint replays it into pixels.

## Depends on

- margen-wtf
- gfxtypes (does not exist yet; G6 Z3)
- paintlist (does not exist yet; G6 Z3)
- margen-skia (does not exist yet; G6 Z2, CPU-only Skia from webkit/Source/ThirdParty/skia with the MARGEN_PROFILE_CORE source filter, CMakeLists.txt:1186-1192)
- textshape: G6 design section 6 lists it as a dependency, but this plan cuts that edge (see blocking_couplings); without the cut it is a hard dependency (G6 Z4)

## Where its code comes from

- webkit/Source/WebCore/platform/graphics/skia/{GraphicsContextSkia,ImageBufferSkiaBackend,ImageBufferSkiaUnacceleratedBackend,ImageBufferSkiaSurfaceBackend,PathSkia,GradientSkia,PatternSkia,NativeImageSkia,ColorSkia,ColorSpaceSkia,FloatRectSkia,FloatRoundedRectSkia,IntRectSkia,TransformationMatrixSkia,ImageUtilitiesSkia,ShareableBitmapSkia,SkiaUtilities,SkiaConversions,SkiaPaintBackend}.{h,cpp}, skia/SkiaGPUBridge.h, skia/SkiaSpanExtras.h, skia/SkiaDamageRegion.h (the 31 'pixpaint' skia/ rows of docs/cut/G6-paint-sources.txt)
- webkit/Source/WebCore/platform/graphics/filters/skia/** (5 TUs)
- webkit/Source/WebCore/platform/graphics/filters/FilterEffectApplierFactory.{h,cpp} (added by a09a7f4a, missing from the G6 manifest)
- webkit/Source/WebCore/platform/graphics/ShadowBlur.{h,cpp}, PixelBufferConversion.{h,cpp} (Skia part only)
- Backend-neutral files that the manifest also gives to pixpaint. They contain no Skia, so put them behind features or move them (see risks): platform/graphics/filters/software/** (42 files, 20 TUs), platform/graphics/cpu/arm/filters/** (8 files), platform/graphics/adwaita/** (22 files, 11 TUs)
- Not pixpaint, by the `gpu` feature only: the 193 'pixpaint-gpu' manifest rows (skia/Skia{PaintingEngine,Replay*,RecordingResult,*Atlas*,CompositingLayer*,SerializedImageBuffer}, ImageBufferSkiaAcceleratedBackend, texmap/**, egl/**, gbm/**, vulkan/**)

## Status before this plan

G6 (docs/cut/G6-design.md, G6-packages.md) is the gate that produces pixpaint. Its crate is created only in closing package Z5, which comes after Z1 through Z4.

Done:
- G6 P0 merged in PR #25 (merge 5e0a1495). It added PaintBackend.h/.cpp, NullPaintBackend, PaintFont/PreparedGlyphRun, skia/SkiaPaintBackend.{h,cpp}, skia/SkiaConversions.{h,cpp}, skia/SkiaGPUBridge.h, scripts/g6-gate.sh and scripts/g6-paint-includes.py. The P0 baseline for pixpaint is 230 seams, 84 of them WebCore-sourced, and 59 files with 903 include violations (G6-design "P0 deviations").
- S3/P3 (Path through the registry) landed as commit 8fc7d73d, and S8/P9 (filter appliers through the registry) as a09a7f4a, both inside G3 Z2.
- The S11 CompositeOperation.h move landed as 3282fbfd.

Not done (checked in the tree at d03ba494):
- P1/S6/S10: Color.h:46 still includes skia/core/SkColor.h; PlatformColorSpace.h:33-34,49 still uses sk_sp<SkColorSpace>.
- P2: the Skia conversion members are still in the geometry headers (FloatRectSkia.cpp, IntRectSkia.cpp, TransformationMatrixSkia.cpp define FloatRect::operator SkRect and similar).
- P4: Gradient.h:43 still uses SkShader; Pattern.h:45-46 still uses SkShader and SkiaGPUTypes.
- P5: ImageBuffer.cpp:53,99 still instantiates ImageBufferSkiaAcceleratedBackend; ImageBufferPlatformBackend.h:33 includes ImageBufferSkiaUnacceleratedBackend.h.
- P6: PlatformImage.h:37,48 still has sk_sp<SkImage>.
- P7: GraphicsContext.h:34 includes FontCascade.h; DisplayListItems.h:532 calls Font::buildTextBlob; DisplayListItems.cpp:38 includes GraphicsContextSkia.h.
- P8: GraphicsContextSkia.cpp has 20 MARGEN_GPU/PlatformDisplay hits (lines 45-47, 115-127, 223-230, 1087-1095) and SkiaUtilities.cpp has 21.
- P10: SharedBuffer.h:58,93,274 still uses SkData.
- P11: GraphicsLayer::create is defined 3 times (SoftwareGraphicsLayer.cpp:56, GraphicsLayerTextureMapper.cpp:35, GraphicsLayerCoordinated.cpp:69) and ControlFactory::create() 2 times (ControlFactoryAdwaita.cpp:55, controls/ControlFactory.cpp:38).
- Z1 through Z5: not started.

None of crates/pixpaint, gfxtypes, paintlist, textshape, imgcodec or margen-skia exists. The workspace Cargo.toml has no member for them, and scripts/vendor-crates.sh only knows margen-wtf, cssparse, htmlparse, domtree, markdom and svgdom. The orchestrator's list of stubs does not include pixpaint either: there is nothing to extend, so the crate has to be created.

## Status notes

### 2026-12-16: package pixpaint-prep (branch agent/pixpaint-prep)

The crate is not created yet: margen-skia, gfxtypes and paintlist do not exist, so there is nothing for a `crates/pixpaint` build to depend on. This package did the cuts that need no other crate. Each changed file and each includer of Adwaita.h passed the remote syntax checker (`scripts/margen-vendor --syntax-check`, 20 of 20 files OK, among them StyleThemeAdwaita.cpp, RenderThemeAdwaita.cpp, ThemeAdwaita.cpp and Source/Margen/g4_p7_theme.cpp). No crate vendors any of these files, so `margen-build` results are unchanged (margen-wtf, cssparse and htmlparse green; domtree, markdom and svgdom build and fail their test links exactly as on main).

Done (all paths under webkit/Source/WebCore/platform/graphics/):
- First task step 1, and the `Font` half of "pixpaint -> textshape (Font)" (a): skia/GraphicsContextSkia.cpp forwards the PaintFont to GraphicsContext::drawGlyphs without the `downcast<Font>`, and no longer includes Font.h or the unused ProcessCapabilities.h.
- First task step 2: ShadowBlur.cpp no longer includes WebCore's Timer.h (its purge timer is WTF's RunLoop::Timer).
- First task step 3: skia/ImageUtilitiesSkia.cpp no longer uses MIMETypeRegistry. The JPEG check became `isJPEGMIMETypeForEncoding()` in ImageUtilities.h, with the exact case-sensitive list of MIMETypeRegistry.cpp:883 (Core Graphics still asks the registry). It lives in ImageUtilities rather than as a static in the Skia file because ImageUtilities.cpp's encodeData() made the same call; paintlist's plan moves ImageUtilities to pixpaint, so both callers end up in this crate and the registry edge is gone from both.
- First task step 4: Adwaita.h holds only metrics and colors. paintFocus, paintArrow, systemAccentColor and systemFocusRingColor moved to the new adwaita/AdwaitaPainting.h, which only Adwaita.cpp, the adwaita/*Adwaita.cpp control painters that call them and GraphicsContextSkia.cpp include. Nothing under style/, rendering/ or platform/adwaita changed.
- "Small platform-support edges": PixelBufferConversion.cpp includes Logging.h only under `USE(ACCELERATE) && USE(CG)`, the guard of its only uses.

Remains, and why:
- First task steps 5 and 6 (classify FilterEffectApplierFactory.{h,cpp}, Adwaita.h and AdwaitaPainting.h in docs/cut/G6-paint-sources.txt; write scripts/native/pixpaint.sources and a vendor-crates.sh case): those files are outside this package. Since the source-flip decision a new crate is made by moving its files into crates/pixpaint/native/, so the .sources list may no longer be the right vehicle; the hub decides.
- "pixpaint -> textshape (Font)" (b) and "(FontRenderOptions surface props)": SkiaPaintBackend.cpp still builds the glyph run from a `Font`, and GraphicsContextSkia.cpp, ImageBufferSkiaUnacceleratedBackend.cpp and ShareableBitmapSkia.cpp still call FontRenderOptions::createSurfaceProps(). The planned SkiaGlyphRun and skiaSurfaceProps() contract goes in margen-skia's glue headers, which do not exist, and the lead has not yet decided to cut this edge. SkiaPaintBackend.{h,cpp} is also being changed by paintlist-prep and imgcodec-prep, so it was left alone here.
- "pixpaint -> imgcodec": ShareableBitmapSkia.cpp still calls BitmapImage::create. ShareableBitmap cannot simply leave pixpaint: Image.cpp (Image::create(RefPtr<ShareableBitmap>&&), Image::toShareableBitmap) uses it. The move waits for imgcodec or the Image factory (G6 S17).
- Link-time-selected members (ColorSkia, FloatRectSkia, IntRectSkia, GradientSkia, PatternSkia, NativeImageSkia, ShareableBitmapSkia): these need P1, P2, P4 and P6 in the gfxtypes and paintlist headers, owned by gfxtypes-skia-cut and paintlist-prep. `platformEncodeData` no longer needs the planned `PaintBackend::encodeImage`: with ImageUtilities moved to pixpaint (paintlist plan), the caller and the definition are in the same crate. PaintBackend.h was therefore not changed.
- paintlist -> pixpaint include edges (P5, P7, the PixelBufferConversion split): ImageBufferPlatformBackend.h, DisplayListItems.cpp and the PaintBackend::convertImagePixels operation belong to paintlist-prep, whose plan lists them.
- GPU and compositing: nothing to do for the CPU crate (USE_MARGEN_GPU is never defined). SkiaPaintBackend::createGraphicsLayer still calls the link-time GraphicsLayer::create; the GraphicsLayer registry is in paintlist's plan. P11 (ControlFactory::create defined twice) is also done in paintlist-prep (controls/ControlFactory.cpp is not pixpaint's).
- New edge found: Adwaita.cpp's systemAccentColor() reads platform/adwaita/AdwaitaThemeState.{h,cpp}, a plain value holder with no platform code. It should go to the same crate as Adwaita.h (gfxtypes) or to pixpaint; it is not classified in G6-paint-sources.txt.
- Latent break, not built in Margen: cairo/GraphicsContextCairo.cpp and cairo/CairoOperationRecorder.cpp call Adwaita::paintFocus through Adwaita.h. USE_CAIRO is 0 in every Margen configuration, so nothing breaks today; if Cairo is ever built they need `#include "AdwaitaPainting.h"`.
- Duplicate native code with cssparse: waits for gfxtypes (G6-O2).

### 2026-12-18: package paintlist-crate

`crates/paintlist` exists, so `pixpaint` has a crate to depend on. That package left the Skia backend here: `SkiaPaintBackend`, `GraphicsContextSkia`, `NativeImageSkia` (now `SkiaNativeImageBackend`, a `NativeImageBackend`), `GradientSkia`, `PatternSkia`, `SkiaConversions` (now also `skiaColorSpace()` and `destinationColorSpace()`, since `DestinationColorSpace` no longer holds an `SkColorSpace`), the Skia image buffers, `ShareableBitmap` (which now also defines `Image::create(ShareableBitmap)` and `Image::toShareableBitmap()`), `PlatformImage.h`, `PlatformPathImpl.h` and `ImageUtilities`. `GraphicsContextSkia::drawGlyphs` draws through `FontCascade::drawGlyphs`, and text runs are drawn by `FontCascadePaint.cpp`. The pixel tests that replay `paintlist` lists into a raster surface belong to this crate ([STUBS.md](../STUBS.md), "paintlist").

### 2026-12-18: package pixpaint-crate (first part)

The crate exists: `crates/pixpaint`, 121 files (61 translation units) git-moved with their records, as [DECISIONS.md](../DECISIONS.md) ("pixpaint, the Skia rasteriser behind paintlist") lists them; limits in [STUBS.md](../STUBS.md), "pixpaint". It depends on `paintlist`, `textshape`, `gfxtypes`, `margen-wtf`, `margen-skia`, and on `imgcodec` for the `DecodedFrame` header only. The Skia backend installs itself into `paintlist`'s registry; the Rust API offers `install`, `Surface` (a raster image buffer that is a `paintlist::GraphicsContext`, with its pixels read back) and `image_from_bgra`. 21 tests replay display lists into a surface and check pixels (rectangles, paths, a linear gradient, transforms, clips, an `imgcodec` PNG drawn scaled, Ahem glyphs and a text run painted by `textshape`), check the backend's registration and paths, and check the boundary (records, includes, and with `nm` that a drawing program links no GPU, compositing or upper-layer code). One scene is written as `target/tmp/pixpaint/scene.png` for people to look at.

Against the sections below:
- "pixpaint -> textshape (Font)": not cut. This crate depends on `textshape`, as G6's crate table has it: `SkiaPaintBackend` builds prepared glyph runs from a `Font` and `FontPaintSkia` draws them. The other direction is cut: glyph outlines (`Font::platformPathForGlyph`) are made by a function the backend installs into the font layer, so `textshape` does not reach `pixpaint`.
- "pixpaint -> textshape (FontRenderOptions surface props)": not cut, for the same reason; the dependency points down.
- "pixpaint -> imgcodec": `ShareableBitmapSkia.cpp` stays in `webkit/` with `ShareableBitmap`; the crate uses `imgcodec` only for `DecodedFrame.h`.
- "Link-time-selected members": the conversions are `SkiaConversions.h` free functions (since `gfxtypes`), and `NativeImage`, `Gradient` and `Pattern` reach the backend through `paintlist`'s interfaces; what remains of this kind is in the crate itself (`NativeImage::platformImage`, `Gradient`'s and `Pattern`'s shader members, `FontCascade::drawGlyphs`), defined here for classes of the crates below, which only this backend's code calls.
- "paintlist -> pixpaint include edges": gone (paintlist-crate).
- "GPU and compositing reached from raster code": the GPU and compositing files stay in `webkit/`; `USE(MARGEN_GPU)` is off, and the boundary test checks that no GPU or compositing code is linked.
- "Upper layers include a pixpaint header (Adwaita)": `Adwaita.h` and `AdwaitaThemeState` are in `gfxtypes`; `AdwaitaPainting.h` is here.
- `FilterEffectApplierFactory`, `AdwaitaPainting.h`: here, as the first task asked.

Next part:
- The Rust API and tests for filters (Skia against software appliers), patterns, shadows, radial and conic gradients, colour spaces and the Adwaita controls ("Tests to add").
- Image encoding needs `margen-skia`'s encoders (an `encoders` feature).
- The `gpu` feature.

## Dependencies to cut

### pixpaint -> textshape (Font)

**Evidence.** skia/SkiaPaintBackend.cpp:10 includes Font.h. Lines 35-42: SkiaPreparedGlyphRun calls font.buildTextBlob, font.enableAntialiasing and font.platformData().orientation(). skia/GraphicsContextSkia.cpp:33 includes Font.h, and line 1310 does downcast<Font>(paintFont) only to call the base GraphicsContext::drawGlyphs, which already takes a const PaintFont&.

**Cut.** (a) GraphicsContextSkia::drawGlyphs: drop the downcast and the Font.h include and forward the PaintFont directly. (b) Move the building of the prepared glyph run out of pixpaint. Put a tiny Skia-typed contract, `SkiaGlyphRun` (abstract: blob(), antialias(), vertical()), in the lowest crate that both sides already depend on (margen-skia's glue headers). textshape installs the PreparedGlyphRun factory (a separate paintlist registry slot instead of PaintBackend::prepareGlyphRun) and builds the SkTextBlob; pixpaint's drawPreparedGlyphRun casts to SkiaGlyphRun and calls drawSkiaText. After this there is no edge between pixpaint and textshape in either direction. This departs from G6 D3 and the section 6 crate table, so the lead must decide it.

### pixpaint -> textshape (FontRenderOptions surface props)

**Evidence.** FontRenderOptions::singleton().createSurfaceProps() is called at skia/GraphicsContextSkia.cpp:1099, skia/ImageBufferSkiaUnacceleratedBackend.cpp:30,49 and skia/ShareableBitmapSkia.cpp:30,63. FontRenderOptions.h and FontRenderOptionsSkia.cpp are owned by textshape (G7-textshape-backend-sources.txt).

**Cut.** Add a provider slot `skiaSurfaceProps()` in the same margen-skia glue header. Its default is SkSurfaceProps{}. textshape installs the provider that FontRenderOptions uses today, and the integrated engine installs it before the first paint, so pixels do not change. The pixpaint crate tests run on the default.

### pixpaint -> imgcodec

**Evidence.** skia/ShareableBitmapSkia.cpp:29,106 calls BitmapImage::create(createPlatformImage(...)).

**Cut.** Move ShareableBitmap::createImage to imgcodec, or route it through the Image factory that G1 Z-C and G6 S17 introduce. ShareableBitmap is an IPC shared-memory bitmap. If Margen has no caller outside the GPU or window-presentation paths, take ShareableBitmapSkia.cpp out of pixpaint altogether.

### Link-time-selected members of paintlist/gfxtypes classes defined in pixpaint TUs (ODR: the paintlist crate cannot link alone, and pixpaint would define another crate's symbols)

**Evidence.** ColorSkia.cpp: Color::Color(SkColor), operator SkColor/SkColor4f. FloatRectSkia/IntRectSkia/FloatRoundedRectSkia/TransformationMatrixSkia.cpp: ctors and operator Sk*. GradientSkia.cpp: Gradient::fill/shader/stopsChanged. PatternSkia.cpp: Pattern::createPlatformPattern. NativeImageSkia.cpp: NativeImage::create/size/hasAlpha/colorSpace/singlePixelSolidColor. ShareableBitmapSkia.cpp: ShareableBitmap::*. ImageUtilitiesSkia.cpp:133 defines platformEncodeData, which ImageUtilities.cpp:60 calls and ImageUtilities.h:95 declares; this edge is not listed in the G6 S-table.

**Cut.** S10/S11 (P1/P2): turn the conversions into SkiaConversions.h free functions. S4/S5 (P4) and S7 (P6) as designed. New: add a P0b `PaintBackend::encodeImage(const NativeImage&, mimeType, quality)` and move the body of platformEncodeData into SkiaPaintBackend; NullPaintBackend returns an empty Vector. ShareableBitmap's Skia half becomes a pixpaint free-function set.

### paintlist -> pixpaint include edges (pixpaint cannot be a separate crate while paintlist includes it)

**Evidence.** ImageBufferPlatformBackend.h:33 includes ImageBufferSkiaUnacceleratedBackend.h (S2/P5). displaylists/DisplayListItems.cpp:38 includes GraphicsContextSkia.h (S9/P7). filters/FilterImage.cpp:33 and ImageBufferBackend.cpp:34 include PixelBufferConversion.h, and PixelBufferConversion.cpp uses Skia.

**Cut.** Finish P5 and P7. Split PixelBufferConversion into a neutral byte-swizzle part (paintlist) and the SkPixmap-based conversion (pixpaint), selected through PaintBackend.

### GPU and compositing reached from raster code

**Evidence.** GraphicsContextSkia.cpp:45-50,115-127,1087-1095 and SkiaUtilities.cpp:44-47 are under USE(MARGEN_GPU). SkiaGPUTypes.h includes skia/gpu/ganesh/GrContextThreadSafeProxy.h unconditionally, and GraphicsContextSkia.h:31 and SkiaUtilities.h:44 include it. SkiaPaintBackend.cpp:13,22-23 includes GraphicsLayer.h, and createGraphicsLayer resolves to one of the three link-time GraphicsLayer::create definitions.

**Cut.** The CPU crate does not need P8. The crates' config (scripts/native/config/cmakeconfig.h) never defines USE_MARGEN_GPU, so every guarded branch compiles away, exactly as with OptionsGTK.cmake:516-518 in the core profile. Vendoring still has to keep Skia's include/gpu/ganesh headers, which are declarations only. P8 (SkiaGPUBridge) is needed only for the `gpu` feature and for D5 parity. Remove createGraphicsLayer from pixpaint's responsibilities: compositing layers belong to the GPU module or the paintcompose `compositing` feature (G7 L1), and the CPU backend returns the null layer. P11 replaces the link-time ControlFactory::create() with a named ControlFactoryAdwaita::create().

### Upper layers include a pixpaint header (Adwaita)

**Evidence.** platform/graphics/adwaita/Adwaita.h (pixpaint in the manifest) is included by style/theme/StyleThemeAdwaita.cpp:30, rendering/adwaita/RenderThemeAdwaita.cpp:32 and platform/adwaita/ThemeAdwaita.cpp:32. Apart from the paint helper declarations, Adwaita.h holds only constexpr metrics and colors (it includes Color.h and wtf/Forward.h).

**Cut.** Keep Adwaita.h as a constants-only header classified gfxtypes, so no includer in style/ or rendering/ changes (this respects G6's ban on touching those directories). Move the painting-function declarations (paintFocus and the others) to a new adwaita/AdwaitaPainting.h that only the pixpaint TUs include.

### Small platform-support edges

**Evidence.** ShadowBlur.cpp:38 includes Timer.h, but the code uses WTF's RunLoop::Timer (line 168), so the include is unused; WebCore Timer.cpp and ThreadGlobalData.cpp are already vendored by cssparse. GraphicsContextSkia.cpp:43 includes ProcessCapabilities.h but never references it. ImageUtilitiesSkia.cpp:30,93,116 calls MIMETypeRegistry::isJPEGMIMEType, which pulls in MIMETypeRegistry.cpp. PixelBufferConversion.cpp:32 includes Logging.h, used only by the vImage paths at lines 132 and 140.

**Cut.** Delete the two unused includes. Replace isJPEGMIMEType with a local helper that copies the list in MIMETypeRegistry.cpp:883 exactly. Put Logging.h under the same guard as its uses.

### Duplicate native code with cssparse (no gfxtypes crate exists yet)

**Evidence.** crates/cssparse/native/sources.txt compiles AffineTransform.cpp, FloatPoint.cpp, ColorConversion.cpp, ColorSerialization.cpp, Timer.cpp, ThreadGlobalData.cpp, MainThreadSharedTimer.cpp and PAL ThreadGlobalData.cpp, and vendors 57 Skia headers.

**Cut.** G6-O2: create gfxtypes and make cssparse depend on it (with --skip-vendored). Until then, any pixpaint closure that vendors gfxtypes TUs gives duplicate symbols when a program links it with cssparse.

## Ready to start

No.

### Waits for

- The engine build dir (build/htmlcss, or build/g1 via BUILD_DIR), needed for extract-native.py -MM scans and generated headers; it exists only on the old build container
- G6 Z2: crate margen-skia (CPU-only Skia, about 600+ TUs, MARGEN_PROFILE_CORE filter)
- G6 Z3: crates gfxtypes and paintlist, which need P1, P2, P4, P5, P6, P7, P10 and Z1 first; with them, cssparse switches to gfxtypes so the duplicate geometry/color TUs disappear
- G6 P11 (S13/S14 link-time factories) and the new encodeImage P0b, both of which can start now since P0 is merged
- Lead decision on cutting pixpaint -> textshape (glyph-run and surface-props contract in margen-skia); without it, pixpaint also waits for G6 Z4 textshape
- G6 P8 only for the optional `gpu` feature, not for the CPU crate

## First task

Goal: pixpaint decoupling, step 1. Remove every pixpaint-side coupling that needs no other crate, so that when gfxtypes, paintlist and margen-skia exist, the -MM closure of pixpaint's TUs reaches no textshape, imgcodec, GPU, page or style file. Change only pixpaint-owned files plus the manifest. Do not edit anything under rendering/, style/, css/, dom/ or page/ (G6 rule D7).

Context to read: docs/cut/G6-design.md (sections 0-5 and "P0 deviations"), the P0/P11 sections of docs/cut/G6-packages.md, and docs/cut/G6-paint-sources.txt. All paths below are under webkit/Source/WebCore/.

Steps (one compiling commit each):
1. platform/graphics/skia/GraphicsContextSkia.cpp: in drawGlyphs (lines 1308-1312), drop `downcast<Font>` and pass the PaintFont straight to GraphicsContext::drawGlyphs. Remove `#include "Font.h"` (line 33) and the unused `#include "ProcessCapabilities.h"` (line 43). Confirm with grep that no `Font::` or `ProcessCapabilities::` use remains.
2. platform/graphics/ShadowBlur.cpp: remove `#include "Timer.h"` (line 38). The purge timer is WTF's RunLoop::Timer (line 168).
3. platform/graphics/skia/ImageUtilitiesSkia.cpp: replace MIMETypeRegistry::isJPEGMIMEType (lines 93 and 116) with a static helper that copies the exact MIME list and case rules of MIMETypeRegistry.cpp:883, then drop the include at line 30. Behaviour must stay identical.
4. Adwaita split, with no includer edits outside pixpaint. platform/graphics/adwaita/Adwaita.h keeps only the constexpr metrics and colors (Color.h plus wtf includes). The function declarations (paintFocus and the others defined in Adwaita.cpp) move to a new adwaita/AdwaitaPainting.h. Every adwaita/*.cpp and skia/GraphicsContextSkia.cpp that calls those functions includes AdwaitaPainting.h. Check that StyleThemeAdwaita.cpp, RenderThemeAdwaita.cpp and ThemeAdwaita.cpp compile unchanged (they use constants only; verify by grep for `Adwaita::paint`). Request the Headers.cmake line from the lead.
5. In docs/cut/G6-paint-sources.txt: classify platform/graphics/filters/FilterEffectApplierFactory.{h,cpp} as pixpaint, Adwaita.h as gfxtypes, and AdwaitaPainting.h as pixpaint.
6. Write scripts/native/pixpaint.sources, the CPU TU list: the pixpaint .cpp rows of the manifest plus FilterEffectApplierFactory.cpp, minus GPU-only TUs. Add a `pixpaint)` case to scripts/vendor-crates.sh (--skip-vendored crates/internal/margen-wtf; gfxtypes, paintlist and margen-skia get added when those crates exist). Do not run it.

Done criteria:
- Every changed TU compiles in the configured engine build (full and core profiles), and scripts/check-profiles.sh stays green.
- `scripts/g6-gate.sh --report-only` reports pixpaint WebCore-sourced seams no higher than the P0 baseline of 84 (230 total).
- `python3 scripts/g6-paint-includes.py --report-only` reports pixpaint violations strictly below the baseline of 59 files / 903 violations. Put the before and after numbers in the PR.
- scripts/check-quick.sh is GREEN, F01-F28 pass, and golden lists are unchanged.
- `margen-build margen-wtf cssparse htmlparse` stays green; no vendored file changes, so nothing may regress.
- No test, tolerance, golden or check script is weakened.

`margen-build pixpaint` with the replay test becomes the done criterion of step 2, which creates the crate once margen-skia, gfxtypes and paintlist exist. Step 2: add the crates/pixpaint Cargo.toml with `links = "margen_pixpaint"`, a build.rs modelled on crates/domtree/build.rs with `.dep("margen_paintlist").dep("margen_gfxtypes").dep("margen_skia").dep("margen_wtf")`, a shim with pixpaint_install() and replay/encode entry points, and the tests listed in this plan.

## Tests to add

- replay_basic: record a display list with fillRect, strokeRect, clip and transform through paintlist's recorder, install the Skia backend, replay into an unaccelerated ImageBuffer, and compare the PNG with a golden produced once by the integrated engine for the same list (the G6 5.3 isolation test)
- path_geometry: PathSkia fill and stroke rendering, plus Path::contains, strokeContains, strokeBoundingRect and applyElements through the backend, against known values
- gradients: linear, radial and conic gradient pixels; check that the gradient cache is invalidated when stops or spread change and is not rebuilt otherwise
- pattern_fill: drawPattern with tile spacing and transform
- filters_skia_vs_software: feGaussianBlur, feDropShadow, feColorMatrix, feComponentTransfer, feComposite arithmetic, feMorphology, feTurbulence and feLighting through createFilterEffectApplier in Accelerated (Skia) and Software modes, with output compared to goldens
- shadow_blur: box shadow and inset shadow through ShadowBlur
- color_spaces: sRGB vs linear-sRGB ImageBuffer getPixelBuffer/putPixelBuffer round trips (PixelBufferConversion)
- glyph_run_contract: draw an SkiaGlyphRun built from Skia's default typeface (no textshape linked) and check the drawn coverage; check that a non-Skia context receives drawGlyphs decomposition
- backend_install: installSkiaPaintBackend() twice is a no-op; a crate test that never installs still paints after an explicit pixpaint::install() (guards against the linker dropping the static initializer)
- encode_png: PaintBackend::encodeImage to PNG, then decode with Skia and compare pixels (JPEG/WebP only if the encoders feature is on)
- adwaita_controls (feature adwaita-controls): paint a button, checkbox and slider through ControlFactoryAdwaita into a raster buffer and compare with goldens
- isolation: scripts/check-isolation.sh pixpaint 'Gr[A-Z]|skgpu|GLContext|PlatformDisplay|WebCore::(Font|FontCascade|FontCache|BitmapImage|ImageDecoder|GraphicsLayer|Render[A-Z][a-z]+|Document|Node|Element|Style::|Page|LocalFrame)\b' margen-wtf margen-build margen-skia gfxtypes paintlist. This is stricter than G6 5.3 because textshape is cut, and it records the binary size

## Files outside the crate that change

- Cargo.toml (workspace members: crates/pixpaint)
- scripts/vendor-crates.sh (new pixpaint case: --skip-vendored crates/internal/margen-wtf crates/internal/gfxtypes crates/paintlist crates/internal/margen-skia)
- scripts/native/pixpaint.sources and scripts/native/pixpaint.flags (new; core-profile flags, no USE_MARGEN_GPU)
- scripts/native/config/cmakeconfig.h (consider USE_SKIA_ENCODERS 0 or an encoders feature; it is 1 today at line 219, while the engine's core profile has no encoders)
- docs/cut/G6-paint-sources.txt (classify filters/FilterEffectApplierFactory.{h,cpp} as pixpaint; Adwaita.h becomes gfxtypes and AdwaitaPainting.h pixpaint; split PixelBufferConversion)
- docs/cut/G6-design.md (deviation: pixpaint no longer depends on textshape; the encodeImage and glyph-run contract additions)
- webkit/Source/WebCore/platform/graphics/skia/GraphicsContextSkia.cpp (lines 33, 43, 1308-1312, 1099)
- webkit/Source/WebCore/platform/graphics/skia/SkiaPaintBackend.{h,cpp} (glyph-run builder moves out; no GraphicsLayer include; encodeImage)
- webkit/Source/WebCore/platform/graphics/skia/ImageBufferSkiaUnacceleratedBackend.cpp, skia/ShareableBitmapSkia.cpp, skia/ImageUtilitiesSkia.cpp
- webkit/Source/WebCore/platform/graphics/PaintBackend.h, NullPaintBackend.{h,cpp} (P0b: encodeImage; glyph-run preparer slot), owned by the lead under the G6 shared-file rule
- webkit/Source/WebCore/platform/graphics/ImageUtilities.{h,cpp} (platformEncodeData goes through the registry)
- webkit/Source/WebCore/platform/graphics/PixelBufferConversion.{h,cpp}, filters/FilterImage.cpp, ImageBufferBackend.cpp
- webkit/Source/WebCore/platform/graphics/ShadowBlur.cpp (line 38)
- webkit/Source/WebCore/platform/graphics/adwaita/Adwaita.{h,cpp} plus a new adwaita/AdwaitaPainting.h and the adwaita/*Adwaita.cpp TUs that call the paint helpers
- webkit/Source/WebCore/platform/graphics/skia/FontSkia.cpp and FontRenderOptionsSkia.cpp (textshape side of the glyph-run and surface-props contract; P7 owner)
- crates/internal/margen-skia (new; hosts the glue headers SkiaGlyphRun.h and SkiaSurfaceProps.h)
- webkit/Source/Margen/MargenPlatformStrategies.cpp:52,101 (installSkiaPaintBackend; G7 moves it to composeEngine), webkit/Source/WebCore/Sources.txt and Headers.cmake (new TUs; lead-owned)

## Risks

- The crate does not exist, and neither do the crates it depends on (gfxtypes, paintlist, margen-skia, textshape). The orchestrator's premise that every crate already exists at least as a stub does not hold for pixpaint, and almost all of the remaining work is in other G6 packages (P1, P2, P4-P7, P10, P11, Z1-Z4).
- Overlap with textshape: Skia's font subsystem, FontRenderOptions, Font::buildTextBlob and SkiaPreparedGlyphRun sit on the boundary. The G6 design makes pixpaint depend on textshape; this plan proposes a margen-skia-hosted contract instead, which needs a lead decision and coordination with the P7 owner.
- Overlap with paintlist: filters/software (42 files), cpu/arm/filters (8) and adwaita (22) contain no Skia. They are backend-neutral GraphicsContext/PixelBuffer code that the manifest gives to pixpaint. Leaving them in pixpaint makes a 'Skia raster' crate about twice its real size. Options are features (`software-filters`, `adwaita-controls`) or a separate backend-neutral crate. FilterEffectApplierFactory.cpp hard-links all of them.
- Overlap with paintcompose, G4 P7 and G5: Adwaita metrics are consumed by StyleThemeAdwaita, RenderThemeAdwaita and ThemeAdwaita, so the theme metrics vs. control painting split must match G4 P7's control-theme result. Compositing (GraphicsLayer, GraphicsContextSkia use in page/scrolling/coordinated/ScrollerCoordinated.cpp:37) belongs to paintcompose's `compositing` feature or the GPU module, not to the CPU pixpaint.
- Overlap with imgcodec and the host: image encoders (ImageUtilitiesSkia) and ShareableBitmap::createImage -> BitmapImage straddle imgcodec; drag images (platform/skia/DragImageSkia.cpp) and window presentation belong to host adapters (the dropped `pageview` crate's job), which call pixpaint downward.
- Duplicate-symbol hazard: cssparse already compiles gfxtypes-level TUs (AffineTransform.cpp, FloatPoint.cpp, ColorConversion.cpp, ColorSerialization.cpp) and WebCore Timer.cpp/ThreadGlobalData.cpp, and vendors 57 Skia headers. Unless gfxtypes and a shared platform-support crate take these over, pixpaint (via paintlist) and cssparse cannot be linked together in margen.
- Vendoring needs a configured whole-engine build dir (flags reference build/htmlcss/WebCore/PrivateHeaders and DerivedSources), and that dir exists only on the old build container. Remote margen-build cannot verify webkit/ source edits until the crate is vendored, so step 1 still depends on the engine build for verification.
- Config skew: the crates' cmakeconfig.h has USE_SKIA_ENCODERS 1 and no USE_MARGEN_GPU, while the engine's core profile has no encoders and the full profile has GPU. Pixel goldens for the crate tests must come from an engine configuration that matches, or parity comparisons will drift.
- SkiaGPUTypes.h includes Ganesh headers even in CPU builds, so margen-skia must ship include/gpu/ganesh headers. The isolation regex must check symbols, not headers.
- The static-initializer install in SkiaPaintBackend.cpp can be dropped by the linker when pixpaint is a static archive, so crate tests and consumers need an explicit pixpaint::install().
- Skia compile cost (src is about 30 MB; about 600+ CPU TUs) lands on margen-skia. Without the Depot cache, pixpaint's first build will be slow, even though pixpaint itself is only about 25 Skia-specific TUs (about 60 with the software appliers and Adwaita).

## Size

About 20 hours; about 60 C++ files.
