# Stubs

Append-only until removed. A row that a later one replaced is struck through and marked superseded, not deleted. One row per stub: symbol or file, why it exists, the milestone step that removes it. At the end of Phase 1 only rows marked "Phase 2 restores" remain.

"Phase 2" means the work after Phase 1: splitting the engine into crates and generating the language bindings (see [ROADMAP.md](ROADMAP.md)). A "Phase 2 restores" row is scope that comes back through the generated bindings or a crate's callback interface.

| Stub | Reason | Removed by / Phase 2 restores |
|---|---|---|
| Custom element registry is parse-only (no define, no reactions; form-associated custom elements and ElementInternals removed) | JS is gone; undefined custom elements parse and render (F21) | Phase 2 restores (callback-based define from host languages) |
| Console sink: Document::addConsoleMessage drops the message | The inspector and JS console are gone | Phase 2 restores (host log hook) |
| Event handler content attributes (onclick, ...) create no listeners; script elements are inert | No script engine | Phase 2 restores (listener registration through the generated DOM API) |
| Promise-returning members removed (WebAnimation ready/finished, FontFace load, FontFaceSet ready, ImageLoader decode, CSSStyleSheet replace) | DOM promises need a JS engine | Phase 2 restores (future/callback-shaped API in the generated bindings) |
| NullPaintBackend::createNativeImage returns no image, so with the null backend installed an image frame decodes to nothing drawable | NativeImage still wraps a Skia image (PlatformImagePtr), and the null backend has no Skia. Decoders hand out their pixels with ImageDecoder::decodeFrameAtIndex, so code that needs pixels without a rasteriser takes them from there (imgcodec-prep, 2026-12-16) | G6 P6: NativeImage holds a NativeImageBackend; the null backend then wraps the DecodedFrame |
| `webnames` has no CSS property name lookups; the generated `CSSPropertyNames` table stays in `cssparse` | The generated `CSSPropertyNames.cpp` mixes the name table (`findCSSProperty`, `nameString`) with parser behaviour (`isExposed` against `Settings`, `CSSParserContext`, `CSSProperty` flags), so it cannot sit below `cssparse` as generated (docs/DECISIONS.md, 2026-12-17 "webnames, the name tables crate") | Removed when `css/scripts/process-css-properties.py` writes the name table as its own file and `webnames` takes it |
| ~~`gfxtypes` has no `DestinationColorSpace`, `PlatformColorSpace` or pixel buffer format, so it has no tests of image colour spaces~~ | ~~With Skia, `PlatformColorSpace` is an `SkColorSpace`, and colour spaces read from ICC profiles have no name to stand in for it (docs/DECISIONS.md, 2026-12-17 "gfxtypes, the graphics value types crate")~~ | Superseded 2026-12-18 by the "paintlist" section: the files are in `gfxtypes`, with ICC colour spaces as custom objects a backend makes |
| Image overlay text recognition from accessibility (`AccessibilityRenderObject::imageOverlayElements` no longer asks the chrome to recognize text in an image) | The request was Cocoa-only (`ENABLE_IMAGE_ANALYSIS`, off in this port), and accessibility must not reach the page chrome. Nothing changes in this port: the block was compiled out (axtree-prep, 2026-12-17) | Phase 2 restores, if a host wants image text: a callback on the accessibility runtime host |

Rows for permanent simplifications (pixel buffers, the Margen network layer, ResourceHandle, unread Settings for dropped features) moved to docs/DECISIONS.md, 2026-11-21 "Permanent simplifications": they are designed behaviour, not stubs awaiting removal.

## Language bindings (2026-12-16)

| What | Status |
|---|---|
| Go, C# and Swift packages in `bindings/` | Written but not yet run: no toolchain on the machine that built them. Run `go/test/run.sh`, `csharp/test/run.sh` and `swift/test/run.sh` on a machine that has them. |
| Template coverage | Parameters: string, nullable string, string list, bool, u32, interface handle (nullable too), dictionary, union. Returns: string, nullable string, bool, u32, interface handle. Dictionary fields: bool only. Union members: bool or dictionary. Callback parameters: handles only. `render.py` refuses anything else with a clear message; adding a kind means extending all five languages' templates. |
| All languages | Tested only against a C test double, not yet against the real engine (that needs the generated bindings wired into a linking crate). |

## Run loop (2026-12-16)

| What | Status |
|---|---|
| WebCore `RunLoopObserver` (schedules rendering updates around run-loop activity) | Implemented in `platform/glib/RunLoopObserverGLib.cpp`, which since #87 works on the host-driven loop (`margen-wtf`'s run loop reports observer activity from `run_pending`). Not in any crate yet. |
| `RunLoop` event and activity observers, `RunLoop::mainContext()` | GLib-backend only; not available on the host-driven loop. Nothing in the crates uses them. **Partly superseded:** activity observers work on the host-driven loop since #87; `RunLoop::mainContext()` and event observers still do not. |
| GLib still linked by margen-wtf | For WTF's file-system, URL and time-zone helpers and `GRefPtr`, not for the run loop. Removing it is separate work. |

## webdata (2026-12-17)

| What | Status |
|---|---|
| ~~`MIMETypeRegistry::mimeTypeForExtension`, `preferredExtensionForMIMEType`, `extensionsForMIMEType`, `isApplicationPluginMIMEType`~~ | ~~Declared, not built. WebKitGTK's implementation (`platform/xdg/MIMETypeRegistryXdg.cpp`, in `webkit/`) reads the system's shared-mime-info database, which a crate may not do. Code that reaches them does not link. Removed when a host interface (or a fixed table, as `platform/playstation/MIMETypeRegistryPlayStation.cpp` has) answers them.~~ **Superseded:** built now, from a fixed table, in the 2026-12-17 "Stage 1 link" section below. |
| ~~`cryptographicDigestForBytes`, `parseCryptographicDigest` (`platform/network/ResourceCryptographicDigest.cpp`, Subresource Integrity)~~ | ~~Not in any crate: hashing needs PAL's `CryptoDigest`, whose implementations need libgcrypt, OpenSSL or CommonCrypto, and none is in the build. Removed when a crate takes a crypto backend.~~ **Superseded:** SHA-2 is built into `margen-wtf` and the hashing is in `resload` ("Stage 1 link" below). |
| `TextResourceDecoder` for HTML | Needs a `<meta charset>` parser registered with `MetaCharsetParser::setFactory` (`HTMLMetaCharsetParser`, still in `webkit/`); without one, creating the decoder's charset parser stops the program. `webdata`'s Rust API decodes plain text, CSS and XML only. Removed when the HTML parser crate registers it. |
| `SecurityOrigin::passesAccessControlCheckForResponse` on its own | Fails for every response until `registerCrossOriginAccessControl()` (`domtree`) installs the CORS check; the engine does that in `registerEngineDOMLayers()`. Designed: the check needs the loading code above `webdata`. |
| `SecurityOrigin::canDisplay` from a `file:` document to a `file:` URL | Asks the file system whether both files are on the same volume (`FileSystem::filesHaveSameVolume`), as in WebKit: I/O inside a crate. Removed when a host interface answers it, or the check is dropped for embedders. |

## Strings and locales (2026-12-17)

| What | Status |
|---|---|
| GTK-only context-menu and media labels with mnemonics (`contextMenuItemTagPasteAsPlainText`, `contextMenuItemTagSelectAll` and the others that only `platform/gtk/LocalizedStringsGtk.cpp` defines) | Declared, not defined in any crate build: that file is gettext and stays in `webkit/` for the whole-engine build. Nothing in the crates reaches them yet. Removed when the crate that builds context menus needs them; they then get generic definitions that go through the user-strings provider, as the validation messages did. |
| `platform/text/LocaleICU.cpp` | Stays in `webkit/` (the whole-engine build's locale). It loads ICU's locale data, which a crate may not do. A host that wants ICU's formats can build a `LocaleData` from them. |
| Per-document locale data | A `Locale` asks the locale provider once and keeps the answer, as `LocaleICU` keeps ICU's. Installing a new locale provider changes the result for locales the engine has not asked about yet; a `Locale` that a form control already holds keeps its data. |
| ~~`DragData::asFilenames`, `Icon::~Icon`, `PlatformKeyboardEvent::currentCapsLockState`, `SleepDisabler::~SleepDisabler`~~ | ~~Still undefined in `domtree`, `markdom` and `svgdom`. WebKitGTK's implementations call GTK or GDK (the drag's selection data, file icons, the keyboard's caps-lock state); `SleepDisabler` needs a host that can prevent sleep. Each needs its own host question, in the crates that own input, drag and drop and media; they are outside this change.~~ **Superseded:** each is resolved or recorded on its own row in the "Stage 1 link" section below. |

## resload (2026-12-17)

| What | Status |
|---|---|
| ~~`cryptographicDigestForBytes`, `cryptographicDigestForSharedBuffer` (`platform/network/ResourceCryptographicDigestHashing.cpp`) and `matchIntegrityMetadataSlow` (`loader/cache/SubresourceIntegrityMatching.cpp`)~~ | ~~Split out of `resload` into `webkit/`: hashing needs PAL's `CryptoDigest`, whose implementations need libgcrypt, OpenSSL or CommonCrypto, and none is in the build. Integrity metadata is parsed in `resload`; a resource cannot be checked against it, and code that does so does not link. Supersedes the `parseCryptographicDigest` half of the webdata row above (parsing is now built). Removed when a crate takes a crypto backend.~~ **Superseded:** hashing and matching are in `resload` since the "Stage 1 link" work. |
| `internalError()` (`platform/network/ResourceErrorInternal.cpp`) | Split out of `resload` into `webkit/`: its description is a localized string (`WEB_UI_STRING`), and localization is platform code above the crates. Removed when localized strings are a host interface or a lower crate. |
| `CachedCSSStyleSheet`, `CachedResourceSlot`, `CachedImage`, `CachedFont`, `CachedSVGDocument`, `CachedSVGFont` (and their `saveParsedStyleSheet`, `makeStyleSheetImportFetch`, `requestCSSImport`, `image()`, `imageSizeForRenderer` symbols, still undefined in the DOM crates' links) | Not in `resload`: they decode into style sheets (`cssparse`, `domtree`), images and rendering, fonts (`textshape`) and the SVG DOM. Removed when the crates that own those objects take them, after the cuts in [plans/resload.md](plans/resload.md). **Partly superseded:** `CachedCSSStyleSheet` and the style sheet imports moved to `cssparse`, `CachedImage` to `resload`, and the font backend is in `textshape`; `CachedFont`, `CachedSVGDocument`, `CachedSVGFont` and the font, SVG and image slots of `CachedResourceSlot.cpp` still hold (see the sections below). |
| ~~`Blob`, `File`, `FileList` (DOM file objects; their constructors and `FileList::paths` are still undefined in the DOM crates' links)~~ | ~~Not in `resload`: they are DOM objects (`ScriptExecutionContext`, blob loaders). `resload` has the blob data, the blob registry interface and `URLKeepingBlobAlive`. Removed when `domtree` takes `fileapi/`.~~ **Superseded:** they moved into `domtree` ("Stage 1 link" below). |
| `CachedRawResource::responseReceived` without a loader | Reads the loader's identifier, so a cached resource filled without a `ResourceLoadDriver` (as `resload`'s tests and API do) takes its response through `CachedResource::responseReceived`, and raw clients are not told of the response itself (they are told of the data and the end of the load). Designed: loads come from the loader above. |
| `FormData` file lengths, `BlobDataFileReference` | Read file sizes and modification times through WTF's `FileSystem`, as in WebKit: I/O inside a crate. Removed when a host interface answers them. |
| `ThreadableBlobRegistry::isBlobURLCreatorSecureContext`, `CachedResourceRequest`'s video `Accept` types | Answer from lookups installed by `registerEngineDOMLayers()`; without them a blob creator's secure context is unknown and no video image types are offered. Designed: the answers need documents and image decoders above `resload`. |

## textshape (2026-12-17; the font backend later the same day)

| What | Status |
|---|---|
| Drawing text and glyph outlines (`FontCascade::drawText`, `drawGlyphs`, `drawEmphasisMarks`, `displayListForTextRun`, `displayListForGlyphBuffer`, `canUseGlyphDisplayList`, `lineSegmentsForIntersectionsWithRect`, `Font::pathForGlyph`, `Font::platformPathForGlyph`) | Declared in `textshape`'s `FontCascade.h` and `Font.h`, defined above it in `webkit/Source/WebCore/platform/graphics/FontCascadePaint.cpp`, `FontPaint.cpp` and `skia/FontPaintSkia.cpp`, since they draw through `GraphicsContext` and display lists and return a `Path`. A program that links `textshape` without those files cannot call them; the crate's own code never does. Removed when a paint crate takes the three files (docs/DECISIONS.md, 2026-12-17 "textshape, the font backend"). |
| Fonts come from fontconfig, inside the crate | The font cache finds and opens fonts through fontconfig and Skia: reading the fontconfig configuration and the font files is I/O inside a crate, as in WebKit. Tests point it at their own fonts with `FONTCONFIG_FILE`. Removed when a host interface supplies the installed fonts. |
| WOFF2 web fonts | `USE_WOFF2` is off in the build configuration the crates use and no crate links libwoff2, so WOFF2 data is not decoded (`WOFFFileFormat.cpp` handles WOFF 1 only). Removed when the configuration turns it on. |
| `FontTaggedSettings::hash()` | Declared in `FontTaggedSettings.h` and defined nowhere in WebKit; nothing calls it. The crate's Rust API does not offer a hash of feature settings. Removed if WebKit defines it or drops the declaration. |

## imgcodec (2026-12-17)

| What | Status |
|---|---|
| AVIF and JPEG XL decoding (`platform/image-decoders/avif/`, `jpegxl/`) | In `imgcodec` but compiled out: `USE_AVIF` and `USE_JPEGXL` are off in the build configuration, as in the engine's, and the build image has neither libavif nor libjxl. AVIF and JPEG XL files are not recognised (`Decoder::new` gives `None`). The JPEG XL decoder also needs `PixelBufferConversion` (paint) and `DestinationColorSpace` (G6 S6). Removed when the configuration turns them on and the image has the libraries. |
| The drawable-image layer (`BitmapImage`, `BitmapImageSource`, `BitmapImageDescriptor`, `ImageFrame`, `ImageFrameAnimator`, `ImageFrameWorkQueue`, `NativeImageSource`, `CachedSubimage`, `ImageAdapter`, `ImageDecoderNativeImage`) | Not in `imgcodec`: these turn decoded frames into `NativeImage`s, draw them and run animations, so they need `paintlist`. `imgcodec` gives pixels and frame durations, and schedules nothing. Removed by stage 2 of [plans/imgcodec.md](plans/imgcodec.md), after `paintlist` exists. |
| HDR gain maps, frame density, accessibility descriptions | Not in the Rust API: no decoder on this port produces them (`frameGainMapAtIndex`, `frameDensityAtIndex`, `accessibilityDescription` keep `ImageDecoder`'s defaults; the decoders that fill them are Apple's). Removed if a decoder here starts producing them. |
## margen-skia (2026-12-17)

| What | Status |
|---|---|
| Skia's image encoders (`SkPngEncoder::Encode`, `SkJpegEncoder::Encode`, `SkWebpEncoder::Encode` and the rest) return no data | `margen-skia` builds the core profile, which compiles the encoders' `*_none.cpp` entry points instead of the encoders (`USE_SKIA_ENCODERS=OFF`), so it links no libwebp. `toDataURL`-style encoding through `ImageUtilitiesSkia.cpp` produces nothing. Designed for the core profile; removed if a crate needs encoding, by building the encoders and linking libwebp (the build image has it since `imgcodec`). |
| No GPU backend in Skia (Ganesh, `SK_GANESH`, `SK_GL` and `src/gpu/` are not built) | Margen draws on the CPU. Code behind `USE(MARGEN_GPU)` cannot link against this crate. Designed (docs/DECISIONS.md, 2026-11-21 "build profiles `core` and `full`"). |

## Stage 1 link (2026-12-17)

The work item that resolved the DOM crates' undefined symbols ([plans/stage1-link.md](plans/stage1-link.md)) removes these earlier rows: the strings-and-locales row for `DragData::asFilenames`, `Icon::~Icon`, `PlatformKeyboardEvent::currentCapsLockState` and `SleepDisabler::~SleepDisabler`; the webdata rows for `MIMETypeRegistry`'s platform functions and for `cryptographicDigestForBytes`; the resload rows for Subresource Integrity hashing and matching and for `Blob`, `File` and `FileList`; and, in the resload row for cached resources, `CachedCSSStyleSheet`, `saveParsedStyleSheet`, `makeStyleSheetImportFetch` and `requestCSSImport`. The rest of that row (`CachedImage`, `CachedFont`, the SVG documents and fonts, and the image, font and SVG slots of `CachedResourceSlot.cpp`) still holds.

| What | Status |
|---|---|
| ~~`CachedImage::image`, `imageSizeForRenderer` and `unclampedImageSizeForRenderer`, and `FontCascade`'s copy constructor~~ | ~~The only symbols still undefined in the `domtree`, `markdom` and `svgdom` test links, which therefore still fail. Image loading and the font backend belong to other work items (the drawable-image stage of [plans/imgcodec.md](plans/imgcodec.md), and the textshape font backend). Removed by those.~~ **Superseded:** `CachedImage` moved into `resload` and the font backend landed ("CachedImage in resload" below). |
| File types from file names (`MIMETypeRegistry::mimeTypeForExtension` and the other platform functions, `platform/margen/MIMETypeRegistryMargen.cpp` in `webdata`) | A fixed table of about fifty common web types. WebKitGTK asks the system's shared-mime-info database, which a crate may not read, so a file with an extension outside the table gets the empty type (as the File API gives for unknown files), and a host cannot add types. Removed when a host interface lets the host answer, with the table as the built-in default. |
| `File`'s modification time and directory check | `File` reads them from the file system through WTF's `FileSystem`, as in WebKit: I/O inside a crate, like `FormData`'s file lengths (resload row above). Removed when a host interface answers them. |
| File icons (`Icon`) | A file input's icon is WebKit's portable `Icon`, which holds no image, and `Icon::createIconForFiles` gives none, so file inputs show no file icon. WebKitGTK's GIO icons were platform code. Phase 2 restores, if a host wants file icons: the host answers the file chooser's icon request with an image. |
| Keeping the display awake (`SleepDisabler`) | Goes only to a `SleepDisablerClient` that a host installs, and there is no Rust API to install one yet, so a document capturing the screen or a camera holds nothing awake. Without a client WebKitGTK asked the desktop's inhibit portal (platform code, removed). Phase 2 restores (a host callback). |
| Caps Lock state (`PlatformKeyboardEvent::currentCapsLockState`) | Answers from the modifier state the input layer last set with `PlatformKeyboardEvent::setCurrentModifierState`; no host sets it yet, so a password field never shows the Caps Lock indicator. Removed when the host input adapter (Stage 5) sets the state. |
| SHA digests in the whole-engine build | The crates hash with `margen-wtf`'s built-in SHA-2 (`pal/crypto/margen/CryptoDigestMargen.cpp`), which no `webkit/Source` list names; the whole-engine CMake build keeps WebKitGTK's libgcrypt implementation. Removed when that build is retired (Stage 4). |

## CachedImage in resload (2026-12-17)

`CachedImage` moved into `resload` (docs/DECISIONS.md, 2026-12-17 "CachedImage in resload"). This removes, from the Stage 1 link table above, the three `CachedImage` symbols (the textshape font backend, #104, removed `FontCascade`'s copy constructor, so that row is gone), and, from the resload row for cached resources, `CachedImage` and its `image()` and `imageSizeForRenderer` symbols. The rest of that row (`CachedFont`, the SVG documents and fonts, and the image, font and SVG slots of `CachedResourceSlot.cpp`) still holds.

| What | Status |
|---|---|
| A `CachedImage` with no `CachedImageContentProvider` installed (`resload`'s tests and API, and any program that links the DOM crates without the paint layer) | Loads and keeps its bytes but never gets an image: `image()` is null, sizes are empty, the load ends without a decoding error, and a failed load has no broken-image icon to paint. Designed: drawable images and their decoders are above `resload`. Removed for a program when the paint layer that installs a provider is in a crate (today `installDrawableImageContent()` in `webkit/`, called by `PageRuntimeServicesProvider`); the DOM crates' tests then decide whether to install one. |
| Image sizes asked by the DOM without a renderer (`HTMLImageElement`'s `width`, `height`, `naturalWidth`, `naturalHeight`, `ImageInputType`, the DOM layer registry) | Pass empty `CachedImage::RendererInputs`, as their old `nullptr` renderer meant: the image's own orientation and no SVG client. Same behaviour as WebKit; recorded because the inputs are now explicit. Not a stub to remove. |

## Stage 1 tests (2026-12-17)

The DOM crates' tests pass ([plans/stage1-link.md](plans/stage1-link.md), "The tests pass"). Nothing was stubbed to get there; these are the limits of what the crates now do.

| What | Status |
|---|---|
| SVG filter primitives without a render layer | `filterEffect()` of an `feBlend`, `feFlood`, ... element is null, and its attribute changes update no effect, when only the DOM crates are linked: the effects are built in the render layer (`SVGFilterEffectBuilder`, `webkit/`), as they were only ever built for a renderer. Designed. Removed for a program when the render layer is in a crate (Stage 3). |
| The DOM layers the crates leave null (style, render, animation, link loading, cross-origin access control, meta charset parser, editor notifications) | In the DOM crates these give the answers of the null implementations in `domtree`'s `DOMLayerRegistry.cpp`, which are those of a document with no style, renderer or frame. `registerEngineDOMLayers()` registers them in the integrated engine. Removed layer by layer as each layer's crate registers its own (the pattern `markdom` and `svgdom` now follow). |

## One engine thread (2026-12-17)

Every crate's Rust API runs its native calls on `margen-wtf`'s engine thread, so the crates can be used together in one program ([DECISIONS.md](DECISIONS.md), "One engine thread"; the earlier limit, "One engine thread per crate" under "Stage 1 tests", is gone). What remains:

| What | Status |
|---|---|
| ~~`htmlparse`'s standalone tokenizer and `markdom` in one program~~ | ~~Both define `WebCore::HTMLParserOptions::HTMLParserOptions()`: `htmlparse`'s shim has a copy (its seam for the tokenizer's default options) and `markdom` owns `HTMLParserOptions.cpp`. A program that calls `htmlparse::tokenize` and links `markdom` fails to link with a duplicate symbol; `engine-tests` leaves `htmlparse::tokenize` out. Removed when the default constructor is defined once: in `htmlparse`, the lower crate (dropping it from `markdom`'s `native/Source/WebCore/html/parser/HTMLParserOptions.cpp`).~~ **Superseded:** the default constructor is defined once, in `htmlparse/native/Source/WebCore/html/parser/HTMLParserOptionsDefault.cpp`; `markdom` keeps only the Document-based constructor, and `engine-tests` uses `htmlparse::tokenize` next to `markdom`. |
| Image decoding on one thread | `imgcodec` decodes on the engine thread, one image at a time with all other native work. WebKit's decoders are thread-safe; a decoding pool comes back when a crate above needs it. |
| The host's own thread as the engine thread | Not offered: the engine thread is always the one `margen-wtf` starts, and a host drives the run loop on it through `engine::run_pending`. |

## cssstyle (2026-12-17)

`cssstyle` resolves style without a renderer ([DECISIONS.md](DECISIONS.md), "The cssstyle crate resolves style without a renderer"). Nothing was stubbed to make it link or pass; these are the limits of the first part.

| What | Status |
|---|---|
| Used values | `computed_value` gives computed values, as `getComputedStyle` does for an element without a box: `width: 50%` stays `50%`, `width: auto` stays `auto`, and nothing depends on layout. Designed: used values need `boxlayout` (Stage 3). |
| Container queries, anchor positioning, `position-try` | Evaluated as for elements that have no box: the style services of a renderer-free document have no container sizes and no anchor geometry (`DetachedStyleRenderFactsProvider`). Not tested yet. Removed when layout is in a crate (Stage 3) and feeds the style services. |
| Interaction pseudo-classes (`:hover`, `:active`...) | There is no pointer and no event dispatch in the crates, so only the state the DOM itself records can match. Not tested yet; Stage 5 brings the events. |
| Environment facts other than the viewport size | A standalone viewport has page zoom 1, device scale factor 1, the `screen` media type, a light colour scheme, no pointer, no hover and an 8-bit sRGB screen; the Rust API cannot change them yet. `prefers-color-scheme: dark`, `print`, zoom and device pixel ratio need `set_viewport` to grow fields (the `StandaloneViewport` struct is where they go). Also, `domtree`'s own readers of the environment (the document's `useDarkAppearance`, `printing` and `deviceScaleFactor`) still read the host, so they keep their hostless defaults. |
| Cached computed styles of a renderer-free document | Dropped when the document's tree version changes, so any change to children, attributes or text (including a `<style>`'s text) is seen. A change made only through the CSSOM (`insertRule`, `CSSStyleDeclaration` setters on a rule) does not change the tree version and is not seen by styles already computed. Removed with precise invalidation for documents without a render tree. |
| Style sheets inserted before the style layer is registered | Not seen: the DOM records style sheet candidates through the layer, and the null layer of `domtree` records none. The Rust API documents the order (`STYLE_LAYER`, or `set_viewport`, first). Removed if `domtree` keeps candidates while no layer is registered. |
| Loads started by style (`@font-face` sources, `background-image` URLs, `@import`) | No resource loader is installed in the crates, so nothing is fetched: a web font never becomes available and the family list falls back, and an image has no size. Not tested yet. Removed when the page runtime's loader (`pagerun`) is in a crate, or a test installs a fetch callback. |
| Animations and transitions | Their properties are parsed and computed (`animation-name`, `transition-duration`...), but nothing runs: there is no timeline. Designed: `animtimeline` (Stage 5). |
| Conversions from style values to paint objects | `Style::ToPlatform` and the filter evaluation for `blur()` and `drop-shadow()`, and `createPlatformGradient`, call the paint layer (`FEGaussianBlur::create`, `FEDropShadow::create`, the `BlurFilterOperation` and `DropShadowFilterOperation` vtables, `Gradient::create`, `DestinationColorSpace::SRGB`), which is in `webkit/`. Nothing in the crate's API reaches them, so programs link and run; a program that calls them fails to link, it does not misbehave. `cssparse` has the same kind of conversions for the other filter functions. Removed when those conversions move to the paint layer's crate (`paintlist` or `paintcompose`), with the plan's "Files outside the crate" list. |

## boxlayout (2026-12-18)

`boxlayout` lays out documents without a render tree ([DECISIONS.md](DECISIONS.md), "The boxlayout crate lays out without a render tree"). Nothing was stubbed to make it link or pass. The box builder reports what it does not build (`LayoutError::Unsupported`, naming the element) instead of laying it out wrongly; these are the limits of the first part.

| What | Status |
|---|---|
| Tables, flex, grid, ruby (`display: table`, `flex`, `grid`, `ruby` and their inline and internal forms) | Reported as unsupported. The table and grid formatting contexts are compiled but not reached; the flex formatting context stays in `webkit/` (its headers include `RenderFlexibleBox.h`). In the engine, tables and flex boxes are laid out by the renderer code, not by these formatting contexts. Removed by parts 3 and 4 of [plans/boxlayout.md](plans/boxlayout.md) (the renderers' layout, then the flex, grid and table families). |
| Replaced elements and form controls (`<img>`, `<video>`, `<canvas>`, `<iframe>`, `<object>`, `<embed>`, `<input>`, `<select>`, `<textarea>`, `<button>`, SVG and MathML roots...) | Reported as unsupported: their size comes from their content (image metadata, the control theme) or from a renderer of their own. Removed when intrinsic sizes come from `imgcodec` and the control metrics from the style-level theme (plan, part 5). |
| Elements with a shadow tree, generated content (`::before`, `::after`, `::marker`), list markers | A shadow host is reported as unsupported; pseudo-elements and the marker of a `list-item` make no box (a list item is laid out as a block). The render tree builder makes those boxes. Removed when `stylecompose` builds the boxes (plan, part 2). |
| Fixed and sticky positioning | Reported as unsupported. Absolutely positioned boxes are built and laid out by the block formatting context, but not tested yet. Removed with the frame view's layout (plan, part 3). |
| A block inside an inline box | Reported as unsupported: the render tree splits the inline box around the block (continuations, or the block-in-inline layout of the inline formatting context, which calls the integration). The layout state's block-in-inline function is never called and stops the program if it is. Removed when `stylecompose` builds the boxes (plan, part 2). |
| `text-transform`, `-webkit-text-security` | Text is laid out as it is in the DOM: the render tree applies these to the text of `RenderText`. Removed with the render tree builder (plan, part 2). |
| Root and body style propagation to the viewport | The initial containing block has the initial style (horizontal writing mode, left to right); the root element's and body's writing mode, direction and `overflow` are not propagated to it, as the render view does. Removed with the render view (plan, part 3). |
| Vertical writing modes and right-to-left inline direction | Not tested yet. The inline formatting context adapter passes the root's left content edge as the visual left of its lines, which is right for left-to-right text only. Removed with the integration's line layout driver (plan, part 2), which computes it. |
| The shrink-to-fit width of a float next to earlier floats | WebKit 2.54 lays out block content with the renderer code, so the block formatting context of the layout core is not on the engine's production path, and some of its approximations show. One is tested around: a float with an auto width is sized against the space beside the floats before it, where CSS 2 (10.3.5) and the renderer code size it against its containing block (`tests/floats.rs` puts such floats in separate block formatting contexts). Removed when block layout runs through the renderers (plan, part 3), or by fixing `BlockFormattingContext::computeWidthAndMargin`. |
| Incremental layout | Every `layout()` builds the boxes and lays out the whole document. Removed with the box tree updater and the layout state's damage tracking (plan, part 2). |

## animtimeline (2026-12-18)

`animtimeline` runs CSS animations, CSS transitions and the Web Animations API objects on the time the host gives ([DECISIONS.md](DECISIONS.md), "The animtimeline crate runs animations on host time"). Nothing was stubbed to make it link or pass; these are the limits of the first part. In the integrated engine, with a render tree, the runtime works as before through `RenderAnimationServices`.

| What | Status |
|---|---|
| Animations on a compositing layer, and threaded animations | Without a render tree nothing is composited (`AnimationRenderServices::isComposited` answers no), so every animation is applied to style. This port builds without threaded animations (`ENABLE_THREADED_ANIMATIONS` off), so the compositor effect types in `platform/animation/` and the two updaters compile to little; their upward includes (the page, layers, scrollable areas) are inside that switch. Removed when a crate composites (`paintcompose`) and wants them. |
| Scroll and view timelines | Inactive without a render tree: nothing is a scroll container (`nearestScrollContainer` answers none, `scrollOffsets` and `viewTimelineSubjectGeometry` answer nothing), as for an element without a box. Not tested. Removed when `rendertree` has renderers and scroll positions and implements the interface. |
| Values that depend on the box | An animated transform with percentages resolves against a zero box (`borderBoxSize` answers nothing), and the extent of a transform animation (which the render tree uses for repaint and compositing) has no box to measure. An element is "being rendered" (for `commitStyles()`) when it is connected and its style and its ancestors' styles are not `display: none`. Removed with the render tree, as above. |
| Pseudo-element animations without a render tree | Their style is resolved, and so animated, only when it is read (`cssstyle` resolves a pseudo-element's style on demand); the host's `update` resolves elements only. Not tested. Removed when the renderer-free style pass resolves the pseudo-elements a box would have, or with the render tree. |
| Parts of the composer's style change event without a render tree | `DocumentAnimationLayer::animateRendererFreeStyle` does what `Style::TreeResolver::createAnimatedElementUpdate` does for transitions, animations, timelines and the animated style, but not `@starting-style` (no before-change style is made from it, so a transition from `@starting-style` does not run), the re-cascade after animation (`applyCascadeAfterAnimation`: properties that depend on an animated value, like `em` units on an animated `font-size`, keep their unanimated value), or the deferral of anchor-positioned elements. Removed when the renderer-free driver runs the composer's tree resolver, or the composer becomes a crate and is used. |
| Time | Only the host moves the time; `update` is the only rendering update, and the animations made pending between updates are ready at the next one. Nothing tells the host when to call it beyond `needs_update`: the frame rate of animations (`FrameRateAligner`) is not exposed. |
| Animations made from script (`Element.animate()`, `new Animation()`), and the `ready` and `finished` promises | There is no JavaScript engine; the promises were removed earlier (first table). The Rust API offers the animations style creates, with their state and control. Removed with the bindings (Phase 2). |
| Settings | The runtime reads the document's `Settings` for its feature switches, as in the browser; the Rust API cannot change them. |

## stylecompose (2026-12-18)

The `stylecompose` crate does not exist yet: it waits for the render tree's renderers ([DECISIONS.md](DECISIONS.md), "The style composer becomes a crate after the render tree has renderers"; the order is in [plans/stylecompose.md](plans/stylecompose.md)). Nothing was stubbed.

| What | Status |
|---|---|
| `color-interpolation-filters` of an SVG element without a renderer, in a program without the composer | `SVGElement::colorInterpolation()` asks the DOM's style layer for the resolved value; without the composer's computed-style services the layer answers as for an element without computed style, so the result is `auto`. (Before, `svgdom` called the composer's extractor directly, which no crate defines.) With a renderer the renderer's style is read, as before. Removed when the composer is a crate and registers its computed-style services. |

## paintlist (2026-12-18)

`paintlist` records, dumps and replays display lists with no rasteriser ([DECISIONS.md](DECISIONS.md), "paintlist, the drawing vocabulary without a rasteriser"). Nothing was stubbed to make it link or pass; these are the limits of the first part.

| What | Status |
|---|---|
| ~~Pixels~~ | ~~Nothing here rasterises: replaying a list into a Skia surface and checking its pixels is `pixpaint`'s, which does not exist yet. The Skia backend files are in `webkit/` for it. Removed by the `pixpaint` crate.~~ **Removed** (2026-12-18): `pixpaint` replays lists into a Skia raster surface and its tests check the pixels ("pixpaint" below). |
| ~~Glyph drawing~~ | ~~`GraphicsContext::drawText`, `drawBidiText` and `drawEmphasisMarks`, and `FontCascade::drawGlyphs`, are defined in `FontCascadePaint.cpp` (in `webkit/`), so a program of the crates can draw glyphs it shaped itself (`draw_glyphs`) but not a text run. `FontCascadePaint.cpp` goes to `textshape` when `textshape`'s include check lists `paintlist` among the crates below it; `FontPaintSkia` goes to `pixpaint`.~~ **Removed** (2026-12-18): `FontCascadePaint.cpp` is in `textshape` (with `FontPaint.cpp`), `FontPaintSkia` in `pixpaint`; `textshape::FontCascade::draw_text` paints a run into any context ("pixpaint" below). |
| Drawable images from decoded frames | A host wraps decoded pixels in a `NativeImageBackend` (the Rust API's `Image::from_bgra`). The engine's own path (`BitmapImage`, `BitmapImageSource`, `ImageDecoderNativeImage`, `DrawableImageContent`) is in `webkit/`: it needs both `imgcodec` and `paintlist`, and `imgcodec`'s tests forbid drawable-image code in it. `NullPaintBackend::createNativeImage` still returns no image (first table): it cannot read a `DecodedFrame`, which is `imgcodec`'s type. Removed when the bitmap image layer has an owner. |
| Colour spaces from ICC profiles without a backend | Only the named colour spaces (sRGB, linear sRGB) exist without a backend; a colour space read from an image's ICC profile is made by the Skia backend (`SkiaConversions.cpp`). Two custom colour spaces compare with the backend's equality. |
| Paths without a backend | Rectangles, rounded rectangles, ellipses and arcs stay single segments: walking them as lines (`applyElements`), transforming them and hit-testing (`contains`) are the backend's path's, so without one the walk yields nothing, a transform leaves them as they were and no point is inside. Lines and curves need no backend. As in the engine. |
| Replay | Replaying asks the installed backend for the platform's form controls, so it needs a backend (the null one will do); the Rust API checks and panics with a message. |
| Form controls, filters and image buffers | The models and the filter graph are here, and image buffers record display lists with the null backend, but the Rust API does not offer them yet, and their painting (Adwaita controls, Skia filter appliers, Skia image buffers) is `pixpaint`'s. |


## G5 G (2026-12-19)

RenderGrid's layout and paint bodies are in layout/algorithms/g5/g/ and paint/g5/g/, reached through typed families (rendering/stage/g/RenderGridStageClients.h); GridLayoutFunctions' layout helpers are in layout/algorithms/g5/g/GridLayoutFunctionsLayout.cpp, and GridTrackSizingAlgorithm, GridMasonryLayout, GridBaselineAlignment and RenderGridLayoutState are classified boxlayout as whole files (docs/cut/g5/g-results.md). Nothing was stubbed; this is what the split leaves for later.

| What | Status |
|---|---|
| The renderer owns the track sizing algorithm and the masonry layout | `m_trackSizingAlgorithm` (a `GridTrackSizingAlgorithm`) and `m_masonryLayout` (a `GridMasonryLayout`) are members held by value, so RenderGrid.h includes both headers and creating or destroying a RenderGrid needs the algorithm's constructor and destructor: the 2 symbols of boxlayout code the tree half still references (12 before the split; the masonry layout's constructor is inline). The tree half never reads either object. Because the two headers, GridBaselineAlignment.h and RenderGridLayoutState.h are now boxlayout, every rendertree file that includes RenderGrid.h counts 4 more L pairs in the per-file include scan. Removed when both objects move behind the layout service as a layout attachment of the grid (G5-design S2/S3, with the boxlayout crate's flex, grid and table part, plans/boxlayout.md): RenderGrid.h then needs neither header. |
| Layout members without a forwarder | The 70 moved members that are not virtual (`placeItemsOnGrid`, `gridGap`, `guttersSize`, `gridItemOffset`, `gridAreaRangeForOutOfFlow`, ...) keep their names and are defined directly in the layout half. Every caller is layout code: the layout half, GridTrackSizingAlgorithm, GridMasonryLayout, the grid formatting context integration and PositionedLayoutConstraints. A rendertree file that called one would not link without boxlayout; none does (the object check in g-results.md). |
| Four boxlayout files are listed as rendertree | docs/cut/G5-native-rendertree.sources still lists GridTrackSizingAlgorithm, GridMasonryLayout, GridBaselineAlignment and RenderGridLayoutState, so the include scan counts them as rendertree files that include layout headers. Removed by R (final manifests): they belong in G5-native-boxlayout.sources with the two new layout files. |
| The layout half keeps the original include list | Its 8 forbidden include pairs (all B: PaintInfo.h, RegionContext.h, GraphicsLayerEnums.h and the GraphicsContext headers, through RenderLayer.h and RenderView.h) come from that list, not from what the bodies use. Removed when the list is cut to what grid layout needs. |
| No G plumbing check | margen_g5_plumbing has no check that RenderGrid's operations go through the families (B1 and B2 have one), because this package may not run the whole-engine build such a check needs. Removed by the next package that runs the engine build: add `checkRenderGridStages` next to B1's. |

## G5 I1 (2026-12-18)

The [inline renderer split](cut/g5/i1-results.md) still needs integrated runtime verification.

| What | Status |
|---|---|
| Access to line geometry | `RenderInline`, `RenderText` and `RenderLineBreak` still use inline iterators to read the lines for hit testing, selection, caret placement and bounds. The layout client now finds the owning block and updates or invalidates its lines on text changes. I2 and L3 need to expose these line facts independently of the layout implementation. |
| Legacy line lifetime | The tree still unlinks and destroys legacy boxes. I2 owns the legacy text box destructor that removes its glyph cache entry. I2 and G6 need to route that removal through the cache observer while preserving the original box key and timing. The modern display boxes already notify the hook installed by P0. |
| Text in a tree with no layout engine | Text attached or edited before its tree has a layout service does not measure. RenderText keeps one bit for the glyph measurement of its first style and RenderCombineText its font-update bit. The layout client does the owed work in one operation (`resolvePendingTextLayoutWork`) before any text query, before the box tree copies the text and before inline layout clears the dirty bits. Such text does not join a block's existing lines; the block rebuilds them in its next layout. SVG text measurement (`SVGTextMetricsBuilder`, package S1c) does not call that operation yet: it reads the cached simplified-measuring answer and computes it itself when it is missing, which is also what it does on main after any text edit. S1c should call the operation when it splits that file. |
| Runtime coverage | `margen_g5_plumbing` attaches and edits text with no layout service, installs layout late and compares measurement state, direct queries, intrinsic sizing, layout and insertion into a block with lines against text that had layout from the start. It passes the syntax check with and without assertions but has not been run: running it needs a built engine, which this package may not build. Run it with the next integrated build. SVG box creation and the painting of combined vertical text have no runtime coverage yet. |

## G5 C1+C2 (2026-12-21)

The native controls, lists, scrollbar parts and text controls have their layout and paint bodies in layout/algorithms/g5/c/ and paint/g5/c/, reached through typed families (rendering/stage/c/NativeControlStageClients.h and TextControlStageClients.h; docs/cut/g5/c-results.md). Nothing was stubbed; this is what the split leaves for later.

| What | Status |
|---|---|
| The gate tool does not know package `c` | C1 and C2 are one package here, so the stage file, the output manifest and the directories are named `c`; scripts/g5-native-includes.py and the inventory name `c1` and `c2` and reject `c` (`unowned/foreign stage row`, `unknown output package: c`), so the gate cannot run on this branch until it accepts `c` (or the outputs are split into `c1` and `c2` directories, with two bundles and two registrars). The numbers in c-results.md come from a private copy with the two packages renamed. Removed by the gate tooling and the inventory owner. |
| Option widths are measured in the tree half | `RenderMenuList::updateOptionsWidth` and `RenderListBox::updateFromElement` measure the text of the options with the font when the style or the options change, as before. They need fonts, not a layout service, so the tree half works with no layout engine, but text measurement is layout work (DECISIONS.md, "text in a render tree with no layout engine records owed work"). Removed when they move to the layout half, with the owed-work flag (`m_needsOptionsWidthUpdate` and `m_optionsChanged` already are one) resolved by the first intrinsic width or layout operation. |
| The halves keep the original include lists | The 16 layout files have 125 forbidden include pairs (B 120, compose 5), all from the lists they inherited (the theme, the painter and the style resolver headers). Removed when the controls' metrics come from `RenderControlMetrics` instead of RenderTheme (G5-packages.md, "C1"), which is a cut in G6's RenderTheme and not part of the split, and the lists are cut to what the bodies use. |
| Flex and inline layout state in RenderButton and RenderMenuList | Both derive from RenderFlexibleBox and RenderButton updates the inner block's line layout on style change, so their tree files keep the flex and line-layout headers (57 L pairs each). Removed by F and I2/L3. |
| Paint bodies still reach the theme | The list box, file upload control and scrollbar part paint bodies call `theme()` and `RenderScrollbarTheme` directly. Removed when they ask the paint-side control services of G6. |
| No C plumbing check | margen_g5_plumbing has no check that the controls' operations go through the families (B1 and B2 have one), because this package may not run the whole-engine build such a check needs. Removed by the next package that runs the engine build: add `checkControlStages` next to B1's. |
| iOS-only members | `RenderButton::layout` and `RenderMenuList::layout` (forwarders and layout bodies) are compiled only with `PLATFORM(IOS_FAMILY)`, which this port does not define; they moved unchanged and were syntax-checked only as far as the preprocessor keeps them. |

## G5 H (2026-12-18)

RenderLayer's layout, paint and compositing bodies are in layout/algorithms/g5/h/ and paint/g5/h/, reached through typed families (rendering/stage/h/RenderLayerStageClients.h); compositing is its own stage ([DECISIONS.md](DECISIONS.md), "compositing is a stage of its own"; docs/cut/g5/h-results.md). Nothing was stubbed; this is what the split leaves for later.

| What | Status |
|---|---|
| The layer still owns its backing and filters | `m_backing` (a `RenderLayerBacking`) and `m_filters` (a `RenderLayerFilters`) are members, so the tree half needs both definitions to destroy them, and queries it keeps still read them: `isComposited()`, `compositedWithOwnBackingStore`, `paintsIntoWindow`, event-region and backing-sharing facts, filter outsets and the filter painting strategy. The tree half also notifies the compositor directly from style change, child removal and top-layer changes (`layerStyleChanged`, `layerWillBeRemoved`, `establishesTopLayerWillChangeForLayer`, `scheduleCompositingLayerUpdate`, `hasContentCompositingLayers`). Compiled, the tree half references 4 `RenderLayerBacking::` and 4 `RenderLayerCompositor::` symbols (14 and 9 before the split) and 5 of `RenderLayerFilters` (10). Removed by the opaque compositing attachment of G5-design D3/S4: the backing becomes a `RenderCompositingAttachment`, the queries become compositing-family operations with the answers of compositing turned off when no compositor is installed, and the filter object becomes a paint attachment. |
| Compositing has no crate | The compositing half (paint/g5/h/RenderLayerCompositing.cpp), LayerOverlapMap and the compositor itself stay in `webkit/`. The G5 gate tool knows no `compositing` stage, so h-stages.tsv counts them as `paint` with "stage compositing" in the evidence column. Removed when scripts/g5-native-includes.py accepts a `compositing` stage (counted as B) and its owner (a `compositing` feature of the paint crate, plans/paintcompose.md) exists. |
| The compositing family is gated on paint | It is installed with `RenderStageKind::Paint`, not `Compositing`: the integrated engine installs no `RenderCompositingClient` (it composites nothing) and margen_g5_plumbing checks that it does not. Revisit when a compositing service exists. |
| Paint bodies still call the compositor | The moved paint bodies call `backing()` and `compositor()` as before (1 `RenderLayerBacking::` symbol in the paint object). Removed when they ask `PaintCompositingClient` (paint/compose/PaintCompositingClient.h), as the A1, A2, B1, B2 and V paint bodies do. |
| The layout half keeps the original include list | Its 26 forbidden include pairs (25 B, 1 compose) all come from that list; the layer position update itself reaches 1 `RenderLayerBacking::` and 2 `RenderLayerCompositor::` symbols (compositing dirty flags and repaint containers). Removed when the position update asks the compositing family for those, and the list is cut to what the bodies use. |
| No H plumbing check | margen_g5_plumbing has no check that RenderLayer's operations go through the families, because this package may not run the whole-engine build such a check needs. Removed by the next package that runs the engine build: add `checkRenderLayerStages` next to B1's. |

## G5 B4 (2026-12-18)

RenderBlockFlow's layout and paint bodies are in layout/algorithms/g5/b4/ and paint/g5/b4/, reached through typed families (rendering/stage/b4/RenderBlockFlowStageClients.h); BaselineAlignment, BlockStepSizing and RenderLayoutState are classified boxlayout as whole files (docs/cut/g5/b4-results.md). Nothing was stubbed; this is what the split leaves for later.

| What | Status |
|---|---|
| The renderer owns its inline layout | RenderBlockFlow keeps `m_lineLayout` (a `LayoutIntegration::LineLayout` or the legacy line layout of SVG text) and `m_inlineContentCache`, so the tree half needs their definitions to destroy them, and its line queries, hit testing, positions and baselines read the laid-out lines through `inlineLayout()` and the inline iterators. That is most of RenderBlockFlow.cpp's 64 L pairs in the per-file include scan. Removed when the inline layout state moves behind the layout service (I2/L3 and the boxlayout crate's part 2, plans/boxlayout.md), with the line queries answered through a layout family. |
| RenderLayoutState is not split | The old wiring attempt (tag `wip/g5-b4`) planned a `RenderLayoutStateClient` that would compute the state's values in boxlayout and keep the values low. B4 classifies the whole file boxlayout instead: every user is layout code, most of it in renderers other packages have not split yet (the handoffs in b4-results.md). Removed when those packages move their layout code; if a rendertree file still needs the values then, add the client. |
| No B4 plumbing check | margen_g5_plumbing has no check that RenderBlockFlow's operations go through the families (B1 and B2 have one), because this package may not run the whole-engine build such a check needs. Removed by the next package that runs the engine build: add `checkRenderBlockFlowStages` next to B1's. |
| Text autosizing stays in the tree half | `adjustComputedFontSizes` and its helpers are compiled only with `ENABLE(TEXT_AUTOSIZING)`, which is off on this port; they stay unchanged in RenderBlockFlow.cpp. |

## pixpaint (2026-12-18)

`pixpaint` turns display lists into pixels with Skia on the CPU ([DECISIONS.md](DECISIONS.md), "pixpaint, the Skia rasteriser behind paintlist"). Nothing was stubbed to make it link or pass; these are the limits of the first part. It removes two rows of the "paintlist" table above: pixels (replay into a Skia surface, checked pixel by pixel) and glyph drawing (`FontCascadePaint.cpp` is in `textshape`, `FontPaintSkia` here).

| What | Status |
|---|---|
| GPU and compositing | Not in the crate: the accelerated image buffer, the painting engine and its replay canvas, compositing layers and atlases stay in `webkit/`, and an accelerated buffer request gives an unaccelerated one (`USE(MARGEN_GPU)` is never defined for the crates). Designed: an optional `gpu` feature ([plans/pixpaint.md](plans/pixpaint.md)). |
| Image encoding | `ImageUtilities` encodes through Skia's PNG, JPEG and WebP encoders, but `margen-skia` builds the engine's core profile, whose encoders return no data, so encoding an image (a canvas's `toDataURL`, `ImageBuffer::toData`) gives nothing. The tests write their PNG with a small writer of their own. Removed when `margen-skia` builds the encoders (an `encoders` feature). |
| Images a host wraps itself | `paintlist::Image::from_bgra` images hold no `SkImage`, and the Skia context does not draw them; images for the Skia backend are made by it (`pixpaint::image_from_bgra`). Removed if `NativeImageBackend` gains pixel access. |
| `ShareableBitmap` | Stays in `webkit/`: `ShareableBitmapSkia.cpp` makes a `BitmapImage`, which has no owning crate yet (STUBS "paintlist", drawable images from decoded frames). It is shared memory for the multi-process browser, which Margen does not need for painting. |
| Glyph outlines without a backend | Empty: the font layer asks the function the paint backend installs. With `pixpaint` they are Skia paths, as in the engine. |
| Filters, patterns, shadows and form controls | Compiled and linked (the backend hands out the Skia and software filter appliers and the Adwaita controls), but not offered by the Rust API and not tested yet. Removed when the Rust API offers them, with the tests [plans/pixpaint.md](plans/pixpaint.md) lists (`filters_skia_vs_software`, `pattern_fill`, `shadow_blur`, `adwaita_controls`). |
| Gradients other than linear, colour spaces other than sRGB | Radial and conic gradients and linear-sRGB buffers are drawn by the same code but not checked by a pixel test yet. |

## G5 B3 (2026-12-18)

RenderBlock's layout and paint bodies are in layout/algorithms/g5/b3/ and paint/g5/b3/, reached through typed families (rendering/stage/b3/RenderBlockStageClients.h), and FloatingObjects' offset queries are in layout/algorithms/g5/b3/FloatingObjectsLayout.cpp (docs/cut/g5/b3-results.md). Nothing was stubbed; this is what the split leaves for later.

| What | Status |
|---|---|
| Direct definitions in the halves | `paintChild` and `paintInfoForBlockChildren` (paint) and `hasPercentHeightContainerMap` (layout) are not forwarded: other renderers' code of the same stage calls them (RenderBlockFlow, RenderFlexibleBox, RenderGrid, the inline content painter, B1's layout family), and a forwarder would need a protected type, the paint header or a renderer the static query does not have. They keep their signatures. Removed when those callers are split (B4, F, G) and call them from their own halves; B4 did so for RenderBlockFlow (2026-12-18) and G for RenderGrid, whose paint half calls `paintChild` (2026-12-19). |
| FloatingObjects queries | Done by G5 B4 (2026-12-18): every caller of the moved float queries is in RenderBlockFlow's layout half, and RenderBlockFlow.cpp reaches them only through the B4 layout family (docs/cut/g5/b4-results.md). |
| No B3 plumbing check | margen_g5_plumbing has no check that RenderBlock's operations go through the families (B1 and B2 have one), because this package may not run the whole-engine build such a check needs. Removed by the next package that runs the engine build: add `checkRenderBlockStages` next to B1's. |
