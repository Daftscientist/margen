# Plan: `gfxtypes`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

## Status (2026-12-17)

The crate exists (`crates/internal/gfxtypes`, branch `agent/gfxtypes-crate`): 175 files and 67 translation units, git-moved from `webkit/`, `cssparse`, `domtree`, `svgdom` and `markdom`, depending on `margen-wtf` alone. `cssparse` links it; the DOM crates reach its headers through `cssparse`. Its tests run the engine's geometry, colour conversion and serialization, transform composition and interpolation, path bounds, timing curves and aspect-ratio fitting, and check the crate boundary. The undefined-symbol lists of the `domtree`, `markdom` and `svgdom` test links each lost 16 symbols (colour luminance and blending, `Region`, `LayoutRect::unite`, `DoublePoint`, the `TransformationMatrix` operations) and gained none: 169, 171 and 169 on main (3cd9ebd5) became 153, 155 and 153.

Not done, and different from this plan: `DestinationColorSpace`, `PlatformColorSpace`, `GainMap`, `ImageBufferBackendParameters` and `PixelBufferFormat` stay out until S6, because a name-only colour space would lose ICC-profile colour spaces (see [DECISIONS.md](../DECISIONS.md), 2026-12-17 "gfxtypes, the graphics value types crate"). The three colour functions that take a `DestinationColorSpace` moved into `DestinationColorSpace.cpp` instead. S6 is the next step for this crate.

## Purpose

Support-layer crate for WebCore's backend-neutral graphics value types: geometry (Int/Float/Double/Layout points, sizes, rects, quads, polygons, rounded rects, Region, LayoutUnit), Color and its models/conversion/serialization/blending, DestinationColorSpace as a named value, AffineTransform/TransformationMatrix/TransformOperations/Quaternion/TransformState, timing curves (UnitBezier, SpringSolver), and the graphics value enums (GraphicsTypes, CompositeOperation, ImageOrientation, RenderingMode, PixelFormat, etc.). It sits directly above margen-wtf and below paintlist, cssparse/cssmodel, dom, style and render (G6 decision D2, G6-O2). It must contain no Skia, GPU, text, image-decoder, display-list or upper-layer code.

## Depends on

- margen-wtf
- margen-build (build-dependency)

## Where its code comes from

- webkit/Source/WebCore/platform/graphics/{AlphaPremultiplication,AnimationFrameRate,BezierUtilities,Color*,ContentsFormat,CopyImageOptions,CornerRadii,Damage,DashArray,DecodingOptions,DestinationColorSpace,DisplayUpdate,Double*,Float*,FourCC,GainMap,GeometryUtilities,Glyph,GlyphBufferMembers,GraphicsLayerEnums,GraphicsTypes,ImageBufferBackendParameters,ImageBufferFormat,ImageOrientation,ImagePaintingOptions,ImageResolution,ImageTypes,IntDegrees,Int*,Layout*,PathElement,PathSegment,PathSegmentData,PixelBufferFormat,PixelFormat,PlatformColorSpace,PlatformDynamicRangeLimit,Polygon4D,Region,RenderingMode,RenderingResourceIdentifier,RotationDirection,SpringSolver,TabSize,TextTransform,UnitBezier,VelocityData,WindRule}.{h,cpp} (the 167 rows tagged gfxtypes in docs/cut/G6-paint-sources.txt: 67 TUs, 100 headers, ~27.9k lines)
- webkit/Source/WebCore/platform/graphics/transforms/** (AffineTransform, TransformationMatrix, all *TransformOperation*, TransformOperations, Quaternion, TransformState)
- webkit/Source/WebCore/platform/graphics/CompositeOperation.h (moved from animation/ by 3282fbfd; missing from the G6 manifest, must be added as gfxtypes)
- new: webkit/Source/WebCore/platform/graphics/PreserveAspectRatio.{h,cpp} (G6 S16, not yet created)
- platform leaves the manifest does not list but the gfxtypes closure includes: webkit/Source/WebCore/platform/{LayoutUnit.h,LayoutUnit.cpp,BoxExtents.h,BoxExtents.cpp,BoxSides.h,RectEdges.h,RectCorners.h,FloatConversion.h,PODInterval.h,PODIntervalTree.h,PODRedBlackTree.h,PlatformExportMacros.h}, platform/text/WritingMode.h, platform/animation/{AnimationUtilities.h,IterationCompositeOperation.h}, WebCore/config.h

## Status before this plan

G6 gate. G6 P0 is merged (PR #25, 5e0a1495). It added the manifest docs/cut/G6-paint-sources.txt with 167 gfxtypes rows, scripts/g6-paint-includes.py (its forbidden() rule makes gfxtypes fail on any Skia header, any pixpaint/pixpaint-gpu/textshape/imgcodec/paintlist header, and any top-level dom/html/svg/css/style/rendering/layout/animation/page header), scripts/g6-gate.sh, and skia/SkiaConversions.{h,cpp} with free-function forwarders (skRect, skIRect, skRRect, skMatrix, skM44, skColor, skColor4f, colorFromSkColor, skiaColorSpace, destinationColorSpace). The baseline in G6-design.md "Gate baseline" is 6 gfxtypes seams and 57/167 gfxtypes files with 441 include violations. Other G6 work that landed through G3 Z2: P3 Path via the paint backend (8fc7d73d), P9 filter appliers via the backend (a09a7f4a), and the S11 CompositeOperation.h move to platform/graphics (3282fbfd). Still open: P1 (S6 DestinationColorSpace, S10 Color↔SkColor), the conversion half of P2 (S11 Skia members on the geometry and transform headers), S16 PreserveAspectRatio (platform/graphics/PreserveAspectRatio.h does not exist), and Z3, the crate itself. crates/internal/gfxtypes does not exist and is not a workspace member in Cargo.toml. G6-packages.md says Z3 runs "after Z1", but nothing in gfxtypes needs Z1 (Image::create). In practice crates/cssparse acts as gfxtypes today: it vendors 77 gfxtypes-manifest files, compiles 5 of their TUs (ColorConversion, ColorInterpolationMethod, ColorSerialization, FloatPoint, AffineTransform), and vendors Skia headers (SkColor.h, SkColorSpace.h, SkData.h, ...) because Color.h and PlatformColorSpace.h include them. domtree and svgdom vendor 12 more gfxtypes headers. G3-design.md "Z2: results" item 2 lists Color.cpp, ColorInterpolation.cpp, DoublePoint.cpp, LayoutRect.cpp, Region.cpp and TransformationMatrix.cpp among the 116 graphics/text/platform leaves behind domtree's undefined symbols.

## Dependencies to cut

### Color to Skia (S10)

**Evidence.** webkit/Source/WebCore/platform/graphics/Color.h:44-46 `#if USE(SKIA) #include <skia/core/SkColor.h>`; Color.h:163-168 Color(const SkColor&), operator SkColor(), Color(const SkColor4f&), operator SkColor4f(); bodies in platform/graphics/skia/ColorSkia.cpp:33-49

**Cut.** Delete the members and the include. Callers use SkiaConversions.h skColor/skColor4f/colorFromSkColor/colorFromSkColor4f. Their bodies move into skia/SkiaConversions.cpp (pixpaint) or stay in ColorSkia.cpp as free functions. Migrate the implicit-conversion callers in platform/graphics/skia/*.cpp (29 files there name Sk(Color|Rect|IRect|RRect|Matrix|M44)).

### DestinationColorSpace / PlatformColorSpace to Skia (S6)

**Evidence.** platform/graphics/PlatformColorSpace.h:31-50 includes skia/core/SkColorSpace.h and SkData.h, `using PlatformColorSpace = sk_sp<SkColorSpace>`; DestinationColorSpace.cpp:36 includes ColorSpaceSkia.h (pixpaint), :155 SkColorSpace::Equals, :46 sk_sp<SkColorSpace> singletons; DestinationColorSpace.h:64-67 platformColorSpace() returns sk_sp

**Cut.** Use the existing non-CG/non-Skia branch for every port: PlatformColorSpace is a Name enum (SRGB, LinearSRGB, DisplayP3, ...) plus an optional ICC Ref<SharedBuffer> later. operator== compares values. asRGB, usesExtendedRange and supportsOutput are answered from the name, which also removes the notImplemented() calls at :206/:227/:238; those pull NotImplemented.cpp, then Logging.cpp, into debug links. skiaColorSpace(const DestinationColorSpace&) with the cached singletons moves to skia/ColorSpaceSkia.cpp. Migrate the ~15 platformColorSpace() callers: PixelBufferConversion.cpp, ShareableBitmap.{h,cpp}, skia/ImageBufferSkia*Backend.cpp, ShareableBitmapSkia.cpp, SkiaConversions.cpp.

### Geometry/transform Skia conversion members (S11, P2 conversion half)

**Evidence.** IntRect.h:48-49,223-225 (SkIRect); FloatRect.h:45-46,229-231 (SkRect); FloatRoundedRect.h:40-41,98-100 (SkRRect); transforms/AffineTransform.h:45-46,76-77,199-200 (SkMatrix); transforms/TransformationMatrix.h:48-49,414-416 (SkM44); bodies in skia/{FloatRect,IntRect,FloatRoundedRect,TransformationMatrix}Skia.cpp

**Cut.** Delete the USE(SKIA) members and forward declarations. Move the bodies into SkiaConversions.cpp (or keep the *Skia.cpp TUs, which are pixpaint, as free functions) and migrate the callers to skRect()/skIRect()/skRRect()/skMatrix()/skM44() and back.

### FloatRoundedRect::path() reaches up into paintlist

**Evidence.** platform/graphics/FloatRoundedRect.cpp:35 `#include "Path.h"`, :155-160 `Path FloatRoundedRect::path() const { Path path; path.addRoundedRect(*this); ... }`; FloatRoundedRect.h:94; callers rendering/RenderLayerModelObject.cpp:740, rendering/svg/SVGRenderSupport.cpp:470,494, rendering/RenderLayer.cpp:3511

**Cut.** Delete the member. Add `Path pathForRoundedRect(const FloatRoundedRect&)` (or a Path(const FloatRoundedRect&) constructor) in paintlist's Path.h/Path.cpp and rewrite the four render call sites. Coordinate with G5, which owns rendering/**.

### CornerShapeUtilities builds Paths (misclassified)

**Evidence.** platform/graphics/CornerShapeUtilities.cpp:32 includes Path.h; :434 `void borderContourPath(Path&, const RectCorners<CornerInput>&, const FloatRect*)`; its only user is rendering/BorderShape.cpp:36,350

**Cut.** Reclassify CornerShapeUtilities.{h,cpp} from gfxtypes to paintlist in docs/cut/G6-paint-sources.txt. Only a manifest edit; the file does not move.

### PathSegment.cpp includes paintlist PathImpl.h

**Evidence.** platform/graphics/PathSegment.cpp:30 `#include "PathImpl.h"`. No PathImpl symbol is used in the file: every member works on m_data through WTF::switchOn

**Cut.** Delete the include and confirm the TU compiles in the crate.

### Manifest gaps (platform leaves owned by no crate)

**Evidence.** Headers the gfxtypes TUs and headers include that are not in G6-paint-sources.txt: platform/LayoutUnit.h (IntRect.h, LayoutSize.h, LayoutRange.h, LayoutRoundedRect.cpp), platform/BoxExtents.h (FloatRect.h:29, LayoutRect.h:33), RectEdges.h (BezierUtilities.cpp:31), RectCorners.h (CornerShapeUtilities.h:27), FloatConversion.h (FloatPoint/FloatRect/FloatSize/AffineTransform .cpp), PODIntervalTree.h (FloatPolygon.h:34), platform/animation/AnimationUtilities.h (ColorBlending.cpp:29 and 8 transforms/*TransformOperation*.cpp), platform/graphics/CompositeOperation.h (AffineTransform.h, Quaternion.h, TransformationMatrix.h, TransformOperation.h). LayoutUnit.cpp and BoxExtents.cpp define operator<< symbols that these types need.

**Cut.** Add them to the manifest as gfxtypes rows, add LayoutUnit.cpp and BoxExtents.cpp as gfxtypes TUs, and vendor them in gfxtypes only. cssparse then reaches them through the gfxtypes root. AnimationUtilities.h stays under platform/animation (not the forbidden top-level animation/); it is header-only blend math, so own it in gfxtypes. Moving it to platform/graphics is optional.

### cssparse duplicates gfxtypes (ODR and duplicate-definition risk)

**Evidence.** crates/cssparse/native/sources.txt compiles platform/graphics/{ColorConversion,ColorInterpolationMethod,ColorSerialization,FloatPoint}.cpp and transforms/AffineTransform.cpp; crates/cssparse/native vendors 77 gfxtypes-manifest files plus Source/ThirdParty/skia/include/core/{SkColor,SkColorSpace,SkData,...}.h and generated/Skia/Headers/top/skia/core/SkColor.h

**Cut.** In the same change that creates gfxtypes: cssparse depends on gfxtypes (Cargo dependency plus .dep("margen_gfxtypes") in build.rs), and its 77 gfxtypes files, its 5 gfxtypes TUs and their MANIFEST.tsv/MODIFIED.tsv rows are deleted. Its forwarding.tsv rows still resolve, because margen_build::write_forwarding searches every dependency root. Without this, the cssparse snapshot goes stale (check-vendored-snapshots.py) as soon as Color.h or FloatRect.h is edited, and any crate that links both cssparse and gfxtypes gets duplicate FloatPoint/AffineTransform/Color* definitions.

### Text-ish headers in gfxtypes

**Evidence.** platform/graphics/Glyph.h and GlyphBufferMembers.h are classified gfxtypes and vendored by domtree; G6-packages.md P7 says to move GlyphBufferGlyph/GlyphBufferAdvance into a gfxtypes header if paintlist needs them

**Cut.** Keep them as plain value typedefs in gfxtypes (no Font/FontCascade include). Fail the include gate if one ever appears.

## Ready to start

Yes.

### Waits for

- Nothing hard. gfxtypes depends only on margen-wtf, which builds and tests alone today.
- Coordination only: G5 owns rendering/** (4 call sites of FloatRoundedRect::path()), and the cssparse owner (G2 Z) should know their native/ snapshot shrinks in the same PR. The domtree/markdom/svgdom team (fixing Settings/Blob/FormData link errors now) must rebase on the new .dep("margen_gfxtypes") lines.
- S16 PreserveAspectRatio (second task) touches svg/SVGPreserveAspectRatioValue.{h,cpp}, which svgdom vendors; do it after the svgdom link fix lands, to avoid snapshot conflicts.

## First task

GOAL: Create crates/internal/gfxtypes, a real crate that builds and tests on its own. It holds WebCore's graphics value types with no Skia, no paint vocabulary and nothing above the platform layer. In the same PR, switch cssparse (and the DOM crates' include roots) to depend on it, so no crate vendors or compiles a duplicate gfxtypes file. Branch: main (planned against d03ba494). Read docs/cut/G6-design.md (D2, rows S6/S10/S11, section 5.3) and docs/cut/G6-packages.md (P1, P2, Z3) first.

STEP 1, cut the engine couplings, one compiling commit each:
(a) S10: in webkit/Source/WebCore/platform/graphics/Color.h, delete the `#if USE(SKIA) #include <skia/core/SkColor.h>` block (lines ~44-46) and the four SkColor/SkColor4f members (lines ~163-168). Make skia/ColorSkia.cpp define the free functions skColor/skColor4f/colorFromSkColor/colorFromSkColor4f that skia/SkiaConversions.h already declares (or move the bodies into SkiaConversions.cpp). Rewrite every implicit-conversion caller under platform/graphics/skia/** and platform/graphics/** to the free functions.
(b) S6: PlatformColorSpace.h uses its existing non-CG/non-Skia `class PlatformColorSpace { enum class Name ... }` branch for USE(SKIA) too, and drops the Skia includes. In DestinationColorSpace.cpp: knownColorSpace<Name> for SRGB and LinearSRGB (plus the P3 names when enabled); operator== compares names; asRGB, usesExtendedRange and supportsOutput are answered from the name with no notImplemented() and no NotImplemented.h include; the ColorSpaceSkia.h include goes. Move the sk_sp<SkColorSpace> singletons behind skiaColorSpace(const DestinationColorSpace&) and destinationColorSpace(const SkColorSpace*) in skia/ColorSpaceSkia.cpp, then fix the platformColorSpace() callers: PixelBufferConversion.cpp, ShareableBitmap.{h,cpp}, skia/ImageBufferSkia{Accelerated,Unaccelerated}Backend.cpp, skia/ShareableBitmapSkia.cpp, skia/SkiaConversions.cpp. Prove in the PR description that the new == agrees with SkColorSpace::Equals for each space the engine creates.
(c) S11: delete the USE(SKIA) members and forward declarations from IntRect.h, FloatRect.h, FloatRoundedRect.h, transforms/AffineTransform.h and transforms/TransformationMatrix.h. Their bodies become the SkiaConversions free functions, in skia/*Skia.cpp or SkiaConversions.cpp. Migrate the callers.
(d) Delete `Path FloatRoundedRect::path() const` and the Path.h include from FloatRoundedRect.{h,cpp}. Add `Path pathForRoundedRect(const FloatRoundedRect&)` to platform/graphics/Path.{h,cpp} and rewrite rendering/RenderLayerModelObject.cpp:740, rendering/svg/SVGRenderSupport.cpp:470 and :494, and rendering/RenderLayer.cpp:3511. Let the compiler find any other caller, and note these G5-owned edits in the PR.
(e) Delete `#include "PathImpl.h"` from platform/graphics/PathSegment.cpp.
(f) In docs/cut/G6-paint-sources.txt: add gfxtypes rows for platform/graphics/CompositeOperation.h, platform/LayoutUnit.{h,cpp}, platform/BoxExtents.{h,cpp}, platform/BoxSides.h, platform/RectEdges.h, platform/RectCorners.h, platform/FloatConversion.h, platform/PODInterval.h, platform/PODIntervalTree.h, platform/PODRedBlackTree.h, platform/PlatformExportMacros.h, platform/text/WritingMode.h, platform/animation/AnimationUtilities.h and platform/animation/IterationCompositeOperation.h; change CornerShapeUtilities.{h,cpp} from gfxtypes to paintlist.

STEP 2, create the crate. crates/internal/gfxtypes/{Cargo.toml (links = "margen_gfxtypes"; depends on margen-wtf; build-dependencies margen-build and cc), build.rs (copy cssparse's build.rs pattern: margen_build::Native::new().root(native).dep("margen_wtf"), define BUILDING_WebCore, STATICALLY_LINKED_WITH_WTF/PAL, NO SK_* defines; print cargo:root), src/lib.rs (safe Rust wrappers over a small C ABI), shim/gfxtypes_ffi.cpp, tests/*.rs}. Add the crate to the workspace members in Cargo.toml. Vendor native/ from the step-1(f) gfxtypes manifest rows: 66 TUs once CornerShapeUtilities.cpp leaves, plus LayoutUnit.cpp and BoxExtents.cpp, and their headers, mirrored under native/Source/WebCore/... Write MANIFEST.tsv (upstream path + sha256), MODIFIED.tsv, UPSTREAM.md, sources.txt and forwarding.tsv in the formats cssparse uses. The gfxtypes closure has no generated headers. So if build/htmlcss is unavailable, vendor from an explicit list (scripts/native/gfxtypes.sources plus the header list) with a copy-and-hash script instead of extract-native.py, and let the crate compile prove the closure is complete. Add a gfxtypes case to scripts/vendor-crates.sh for the canonical path. native/ must contain nothing under Source/ThirdParty, no generated/ directory, no Path*.h except PathElement.h and PathSegment*.h, and no GraphicsContext/Font/Image* headers beyond the manifest's gfxtypes rows.

STEP 3, switch the consumers. crates/cssparse: add the gfxtypes dependency and .dep("margen_gfxtypes"); delete its vendored copies of every gfxtypes-manifest file, including the 5 TUs from native/sources.txt (ColorConversion, ColorInterpolationMethod, ColorSerialization, FloatPoint, AffineTransform), and their MANIFEST/MODIFIED rows; delete the Skia headers that were reached only through Color.h/PlatformColorSpace.h. Keep any still reached through cssparse's paint-vocabulary headers (Path.h, Gradient.h, ImageBuffer.h) and list them for paintlist. crates/domtree, crates/markdom, crates/svgdom: add the gfxtypes dependency and .dep("margen_gfxtypes"), and delete their 12 vendored gfxtypes headers and the rows for them (domtree: GainMap.h, Glyph.h, GlyphBufferMembers.h, ImageResolution.h, IntDegrees.h; svgdom: DashArray.h, FloatSegment.h, IntPointHash.h, IntRectHash.h, IntSizeHash.h, UnitBezier.h, transforms/TransformState.h). Run scripts/check-vendored-snapshots.py.

STEP 4, tests: add the tests/color.rs, geometry.rs, transforms.rs, timing.rs, colorspace.rs, dump.rs and boundary.rs tests from this plan.

DONE WHEN: (1) `margen-build gfxtypes` passes, which runs cargo build -p gfxtypes and cargo test -p gfxtypes, with all the new tests. (2) `margen-build cssparse htmlparse` passes with cssparse still at 18 tests and htmlparse at 8. (3) `margen-build domtree markdom svgdom` builds, and their test links have no more undefined symbols than before, with no gfxtypes symbol among them. (4) scripts/check-isolation.sh gfxtypes with the forbidden regex from this plan reports ISOLATION OK in release and debug. (5) `python3 scripts/g6-paint-includes.py --report-only` shows 0 violations for gfxtypes rows, or each remaining one is listed with an owner. (6) check-vendored-snapshots.py passes. (7) Final comparison only: the monolithic quick tier stays green, which covers the skia/ caller rewrites. No test may be weakened or deleted. Record the crate and test-binary sizes in docs/cut/G6-design.md under a "Z3 gfxtypes" heading.

## Tests to add

- crates/internal/gfxtypes/tests/color.rs: Color::fromRGBA / SRGBA<uint8_t> round-trip; serializationForCSS and serializationForHTML of opaque, translucent and color(display-p3 ...) colors; ColorConversion sRGB→OKLab/OKLCH/Lab/XYZ-D50 against reference values (tolerance 1e-4); ColorBlending blendSourceOver; ColorLuminance contrastRatio(black,white)==21; ColorInterpolation midpoint in oklab and in srgb
- crates/internal/gfxtypes/tests/geometry.rs: FloatRect unite/intersect/contains/inflate; enclosingIntRect and roundedIntRect; LayoutUnit 1/64 fixed-point rounding, saturation at max, fromFloatCeil/Floor; snappedIntRect(LayoutRect); FloatRoundedRect isRenderable and intersectionIsRectangular; FloatQuad containsPoint and boundingBox; Region union/subtract rect counts; FloatPolygon contains with WindRule NonZero/EvenOdd; approximateAsRegion
- crates/internal/gfxtypes/tests/transforms.rs: AffineTransform inverse/mapRect/multiply; TransformationMatrix decompose2D/4D and blend; TransformOperations blend of rotate(0)→rotate(90deg) at 0.5; Quaternion slerp; TransformState mapping a quad through a translate+scale
- crates/internal/gfxtypes/tests/timing.rs: UnitBezier(0.25,0.1,0.25,1).solve(0.5) against a reference; SpringSolver settles; AnimationFrameRate/DisplayUpdate interval math
- crates/gfxtypes/tests/colorspace.rs: DestinationColorSpace::SRGB()==SRGB(), SRGB()!=LinearSRGB(), asRGB() of SRGB is SRGB, usesExtendedRange()==false; the S6 equality rule for every named space
- crates/internal/gfxtypes/tests/dump.rs: TextStream operator<< output of FloatRect, LayoutRect, IntBoxExtent, TransformationMatrix, Color, compared with fixed strings (guards the dump formats render-tree dumps depend on)
- crates/internal/gfxtypes/tests/boundary.rs: read native/MANIFEST.tsv and assert no row under Source/ThirdParty/skia, no generated/ row, no Source/WebCore/{dom,html,svg,css,style,rendering,layout,page,loader,animation}/ row, and no file tagged paintlist/pixpaint/textshape/imgcodec in docs/cut/G6-paint-sources.txt
- Isolation: scripts/check-isolation.sh gfxtypes 'Sk[A-Z]|sk_sp|skia|Gr[A-Z]|skgpu|WebCore::(Path|PathImpl|GraphicsContext|DisplayList|Font|FontCascade|ImageBuffer|NativeImage|Gradient|Render[A-Z][a-z]+|Document|Node|Element|Style::|Page|LocalFrame|Settings)\b|notImplementedLoggingChannel' margen-wtf margen-build, in release and ISOLATION_PROFILE=debug; record the libmargen_gfxtypes.a and test-binary sizes
- Regression: margen-build cssparse htmlparse domtree markdom svgdom after the switch. cssparse keeps 18 tests and htmlparse 8; domtree/markdom/svgdom may only lose undefined symbols, never gain them

## Files outside the crate that change

- Cargo.toml (add crates/internal/gfxtypes to workspace members)
- webkit/Source/WebCore/platform/graphics/Color.h, platform/graphics/skia/ColorSkia.cpp (S10)
- webkit/Source/WebCore/platform/graphics/PlatformColorSpace.h, DestinationColorSpace.{h,cpp}, platform/graphics/skia/ColorSpaceSkia.{h,cpp} (S6)
- webkit/Source/WebCore/platform/graphics/{IntRect.h,FloatRect.h,FloatRoundedRect.h}, transforms/{AffineTransform.h,TransformationMatrix.h}, skia/{FloatRectSkia,IntRectSkia,FloatRoundedRectSkia,TransformationMatrixSkia}.cpp (S11 conversion members)
- webkit/Source/WebCore/platform/graphics/skia/SkiaConversions.{h,cpp} and the implicit-conversion callers under platform/graphics/skia/*.cpp (GraphicsContextSkia.cpp, PathSkia.cpp, GradientSkia.cpp, ...), platform/graphics/{PixelBufferConversion.cpp,ShareableBitmap.h,ShareableBitmap.cpp}
- webkit/Source/WebCore/platform/graphics/FloatRoundedRect.{h,cpp}, platform/graphics/Path.{h,cpp} (pathForRoundedRect), rendering/RenderLayerModelObject.cpp:740, rendering/svg/SVGRenderSupport.cpp:470,494, rendering/RenderLayer.cpp:3511 (G5-owned files: coordinate)
- webkit/Source/WebCore/platform/graphics/PathSegment.cpp (drop the PathImpl.h include)
- docs/cut/G6-paint-sources.txt (add CompositeOperation.h, LayoutUnit.{h,cpp}, BoxExtents.{h,cpp}, BoxSides.h, RectEdges.h, RectCorners.h, FloatConversion.h, PODInterval*.h, PODRedBlackTree.h, PlatformExportMacros.h, WritingMode.h, AnimationUtilities.h, IterationCompositeOperation.h as gfxtypes; move CornerShapeUtilities.{h,cpp} to paintlist)
- scripts/native/gfxtypes.sources (new) and scripts/vendor-crates.sh (gfxtypes case; cssparse/domtree/markdom/svgdom gain --skip-vendored crates/internal/gfxtypes)
- crates/cssparse/{Cargo.toml,build.rs,native/sources.txt,native/MANIFEST.tsv,native/MODIFIED.tsv} plus deletion of its 77 vendored gfxtypes files and the Skia headers only Color.h/PlatformColorSpace.h needed
- crates/domtree, crates/markdom, crates/svgdom: Cargo.toml + build.rs (.dep("margen_gfxtypes")), and deletion of their 12 vendored gfxtypes headers from native/ + MANIFEST.tsv
- docs/cut/G6-design.md / G6-packages.md (Z3 status, S6/S10/S11/S16 done), docs/ARCHITECTURE-PHASE2.md crate table, docs/CUT-PLAN.md numbers

## Risks

- Overlap with cssparse: cssparse is the de facto gfxtypes today (77 files, 5 TUs, Skia headers). If gfxtypes lands without the cssparse switch, editing Color.h/FloatRect.h makes cssparse's snapshot stale (check-vendored-snapshots.py fails), and any binary linking both crates gets duplicate FloatPoint/AffineTransform/Color* definitions. The switch must be in the same PR.
- Overlap with paintlist: PathSegment/PathSegmentData/PathElement are classified gfxtypes, while Path/PathImpl/PathStream are paintlist; FloatRoundedRect::path() and CornerShapeUtilities cross that line today. Misplacing either side recreates an upward edge from gfxtypes into paintlist.
- Overlap with textshape: Glyph.h and GlyphBufferMembers.h are text types filed as gfxtypes; P7 may move more glyph typedefs here. Keep them free of Font includes or textshape will be pulled in.
- Overlap with the cssmodel/style layers: TextTransform.h, TabSize.h, WritingMode.h, BoxSides.h, RectEdges.h are CSS-flavoured value types. docs/layers.txt assigns platform/text to the 'text' layer, so moving WritingMode.h into gfxtypes ownership needs a lead decision.
- S6 changes semantics: DestinationColorSpace equality moves from SkColorSpace::Equals to name equality. ICC-profile color spaces from decoded images have no name. P1 says to hold them as Ref<SharedBuffer>; if that lands later, images with embedded ICC profiles could compare unequal or lose their profile. Needs the css-color reftests and image tests in the monolithic comparison.
- USE(SKIA) stays a global config constant (ImagePaintingOptions.h has a USE(SKIA) StrictImageClamping bitfield). gfxtypes must compile with the same cmakeconfig.h as every other crate, or object layout differs (ODR).
- The skia/** caller rewrites for S6/S10/S11 cannot be checked by any crate build today, because pixpaint does not exist as a crate. Only the monolithic build catches mistakes there, so that comparison must run before merging.
- The canonical vendoring path (scripts/vendor-crates.sh / extract-native.py) needs the configured build/htmlcss tree, which exists only on the old build container. The explicit-list copy works for gfxtypes because it has no generated headers, but it bypasses the -MM closure proof, which then rests on the crate compiling.
- Editing rendering/** (4 FloatRoundedRect::path() call sites) collides with G5, and the later S16 edit to svg/SVGPreserveAspectRatioValue collides with G3/svgdom; both need explicit coordination.
- domtree/markdom/svgdom are being fixed in parallel by another team; adding .dep("margen_gfxtypes") and deleting their gfx headers touches the same build.rs and MANIFEST.tsv files, so merge conflicts are likely.

## Size

About 18 hours; about 69 C++ files.
