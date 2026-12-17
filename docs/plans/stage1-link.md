# Plan: Stage 1, the last undefined symbols of `domtree`, `markdom` and `svgdom`

> Written on 2026-12-17 (branch `agent/stage1-link`), after `webnames` (#86), `webdata` (#94), `gfxtypes` (#95), `resload` (#98), the strings and locales providers (#99) and the first part of `textshape` (#100). Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence.

Stage 1 means that the test programs of `domtree`, `markdom` and `svgdom` link and their tests run. This plan lists every symbol that kept them from linking at the start of this work item, the group it belongs to, and how it is resolved. Two groups are owned by other work items and are left alone here: image loading (`CachedImage`, which waits for the drawable-image stage of [plans/imgcodec.md](imgcodec.md)) and `FontCascade`'s copy constructor (the font backend, the follow-up of `textshape`).

## The starting point

`margen-build domtree markdom svgdom` on `main` at 6c42bf26: the three crates build, and their test programs fail to link on 27, 29 and 27 undefined symbols. `domtree` and `svgdom` have the same 27; `markdom` has those and two more (`Document::open` and `Document::implicitClose`, which only its tests reach). 29 distinct symbols, sorted:

| # | Symbol | Group |
|---|---|---|
| 1 | `Blob::Blob(ScriptExecutionContext*, Vector<uint8_t>&&, const String&)` | DOM file objects |
| 2 | `CachedCSSStyleSheet::saveParsedStyleSheet(Ref<StyleSheetContents>&&)` | Style sheet loading |
| 3 | `CachedImage::image() const` | Image loading (excluded) |
| 4 | `CachedImage::imageSizeForRenderer(const RenderElement*, float, ImageSizeType, float) const` | Image loading (excluded) |
| 5 | `CachedImage::unclampedImageSizeForRenderer(const RenderElement*, float, ImageSizeType, float) const` | Image loading (excluded) |
| 6 | `cryptographicDigestForBytes(ResourceCryptographicDigest::Algorithm, std::span<const uint8_t>)` | Subresource integrity hashing |
| 7 | `Document::implicitClose()` | Document opening and closing (markdom only) |
| 8 | `Document::open(Document*)` | Document opening and closing (markdom only) |
| 9 | `DragData::asFilenames() const` | DOM file objects (drop on a file input) |
| 10 | `FileChooser::create(FileChooserClient&, const FileChooserSettings&)` | DOM file objects |
| 11 | `FileChooser::~FileChooser()` | DOM file objects |
| 12 | `FileChooser::invalidate()` | DOM file objects |
| 13 | `File::create(ScriptExecutionContext*, const String&, const String&, const String&, const std::optional<unsigned long>&)` | DOM file objects |
| 14 | `File::createWithRelativePath(ScriptExecutionContext*, const String&, const String&)` | DOM file objects |
| 15 | `File::File(ScriptExecutionContext*, const Blob&, const String&)` | DOM file objects |
| 16 | `File::File(ScriptExecutionContext*, const File&, const String&)` | DOM file objects |
| 17 | `FileList::~FileList()` | DOM file objects |
| 18 | `FileList::paths() const` | DOM file objects |
| 19 | `FontCascade::FontCascade(const FontCascade&)` | Font backend (excluded) |
| 20 | `Icon::~Icon()` | DOM file objects (the icon of a file input) |
| 21 | `makeStyleSheetImportFetch(const CachedCSSStyleSheet&)` | Style sheet loading |
| 22 | `matchIntegrityMetadataSlow(const CachedResource&, const String&)` | Subresource integrity hashing |
| 23 | `PCM::EphemeralNonce::isValid() const` | Private click measurement |
| 24 | `PlatformKeyboardEvent::currentCapsLockState()` | Host state: keyboard modifiers |
| 25 | `PrivateClickMeasurement::appStoreURLAdamID(const URL&)` | Private click measurement |
| 26 | `PrivateClickMeasurement::setEphemeralSourceNonce(PCM::EphemeralNonce&&)` | Private click measurement |
| 27 | `requestCSSImport(ResourceRequester&, URL&&, const CSSImportRequest&, CSSImportFetchClient&, CSSImportFetch*)` | Style sheet loading |
| 28 | `ScrollAlignment::alignCenterIfNeeded` | Scroll alignment value |
| 29 | `SleepDisabler::~SleepDisabler()` | Host interface: keeping the display awake |

The linker reports only symbols reached from code it keeps, so moving a file in can bring new symbols into view. Those are listed in the group that brought them, under "found on the way".

## Resolutions

### Scroll alignment value (28)

`platform/ScrollAlignment.cpp` defines the alignment constants that `Element::scrollIntoView` passes on. It is a value with no dependencies beyond WTF's text stream; its header is already in `domtree`, its lowest user. The `.cpp` moves there with `git mv`.

### Keyboard modifiers (24)

`TextFieldInputType` asks whether Caps Lock is on, to show the caps-lock indicator of password fields. `platform/PlatformKeyboardEvent.cpp` is WebKit's portable half of the keyboard event: on GTK it answers from the modifier state that the input layer last set with `PlatformKeyboardEvent::setCurrentModifierState`, and from no modifiers (Caps Lock off) before that. The GTK half (`PlatformKeyboardEventGtk.cpp`), which reads GDK, stays in `webkit/`. The portable file moves to `domtree`, which already holds the header. The host's input adapter sets the state through the existing setter; until it does, the answer is "off".

### Keeping the display awake (29)

`Document` holds a `SleepDisabler` while it captures a camera or the screen. `platform/SleepDisabler.cpp` asks the process-wide `SleepDisablerClient` (`platform/SleepDisablerClient.{h,cpp}`) to keep the display awake, and without a client it fell back to `PAL::SleepDisabler`, whose GTK implementation calls the desktop's inhibit portal over D-Bus. The portal call is platform code and stays out: both files move to `domtree`, and without an installed client the disabler holds nothing. A host that can keep a display awake installs a client.

### Subresource integrity hashing (6, 22)

`resload` parses integrity metadata, but hashing (`ResourceCryptographicDigestHashing.cpp`) and matching (`SubresourceIntegrityMatching.cpp`) were split out into `webkit/` because PAL's `CryptoDigest` had no implementation that a crate could build: WebKitGTK's needs libgcrypt, the others OpenSSL or CommonCrypto, and none of them is in the build image. `margen-wtf`, which holds `CryptoDigest.h`, gets a built-in implementation, `pal/crypto/margen/CryptoDigestMargen.cpp`: SHA-1 through WTF's `SHA1`, and SHA-224, SHA-256, SHA-384 and SHA-512 written from FIPS 180-4, with no library. The two split files then move into `resload`. Tests check the digests against the FIPS 180-4 examples and integrity matching against real resources.

### Private click measurement (23, 25, 26)

`HTMLAnchorElement` parsed the `attributionsourceid`, `attributiondestination` and `attributionsourcenonce` attributes into a `PrivateClickMeasurement` and passed it to `DocumentHost::changeLocationForAnchor`. The measurement is a navigation feature (the loader hands it to the network layer), and building it needs `PrivateClickMeasurement.cpp`, which belongs with the loader. The parsing moves up with its caller: the frame's `changeLocationForAnchor` (in `webkit/`, for `pagerun`) builds the measurement from the anchor element it already receives, through the same functions, now free functions in `loader/AnchorPrivateClickMeasurement.{h,cpp}`. `DocumentHost::changeLocationForAnchor` loses the parameter, and the seven `PrivateClickMeasurement` headers that `domtree` held only for the anchor go back to `webkit/`.

### DOM file objects (1, 9 to 18, 20)

- `fileapi/Blob.cpp`, `BlobBuilder.{h,cpp}`, `EndingType.h`, `File.cpp` and `FileList.cpp` move to `domtree`, which holds their headers: they are DOM objects (`ActiveDOMObject`, a script execution context), on `resload`'s blob registry and `webdata`'s blob URLs.
- `platform/FileChooser.cpp` moves to `domtree`: the chooser is the plain object through which a host answers a file input's request (`chooseFiles`, `cancelFileChoosing`); it has no platform code.
- `DragData::asFilenames` (9): dropping files on a file input passed the whole platform drag (`DragData`) to `HTMLInputElement::receiveDroppedFiles`, which read only the file names. The caller moves up: `DragController` (`webkit/`, for `pagerun`) reads the names and passes them, as `receiveDroppedFiles(const Vector<String>&)`.
- `Icon::~Icon` (20): a file input holds the icon a host may give for the chosen files. WebKitGTK's `Icon` wraps a GIO `GIcon` (`IconGLib.cpp`), which is platform code. In the crates `Icon` takes WebKit's own implementation for ports without platform icons (`platform/graphics/Icon.cpp`: no image, nothing to paint, no icons for files), which moves to `domtree`; the GLib variant is removed. No host gives file icons yet; recorded in STUBS.md.
- Found on the way: `MIMETypeRegistry::mimeTypeForExtension`. Once `File.cpp` was in the link, its use of the extension-to-type lookup (to name a file's type from its name) became an undefined symbol: WebKitGTK's implementation reads the system's shared-mime-info database, so the function was declared but not built (STUBS.md, webdata). `webdata` gains `platform/margen/MIMETypeRegistryMargen.cpp`, a fixed table of common web types derived from WebKit's PlayStation port, as the four platform functions of `MIMETypeRegistry`; an extension outside the table gives the empty type, as the File API gives for unknown files.
- Found on the way: `BlobBuilder.cpp` includes `pal/text/TextCodecUTF8.h`, which `margen-wtf` held but did not forward; it now does.

### Style sheet loading (2, 21, 27)

`CachedCSSStyleSheet` (the memory cache's entry for a style sheet: the decoded text and the parsed `StyleSheetContents` kept for reuse) needs `cssparse`'s `StyleSheetContents` and `CSSParserContext` and `resload`'s cached resource, and nothing above. It goes to `cssparse`, the crate that owns the object it caches, with `CachedStyleSheetClient.h`. `resload` cannot take it: it sits below `cssparse`. `loader/cache/CachedResourceSlot.cpp` mixes the style sheet import fetches (`makeStyleSheetImportFetch`, `requestCSSImport`) with the slots of images, fonts and SVG documents. The style sheet half is split out, unchanged, into `loader/cache/CachedStyleSheetImport.{h,cpp}` in `cssparse`; the image, font and SVG half stays in `webkit/` until `CachedImage` and `CachedFont` have crates.

### Document opening and closing (7, 8)

`Document::open` and `Document::implicitClose` were defined in `page/DocumentPageRuntime.cpp` (`webkit/`) because parts of them drive the frame's loader. But `Document::setMarkupUnsafe` (which `markdom` uses to parse a whole document) opens and closes a document with no frame, and `document.close()` reaches `implicitClose`. Both are split: the document's own steps move into `dom/Document.cpp`, in the same order, and the frame's steps become `DocumentHost` operations, implemented by `LocalFrameServices` with the code they replace. A document without a frame takes only its own steps, as before.

## Excluded, left to other work items

- `CachedImage::image`, `imageSizeForRenderer` and `unclampedImageSizeForRenderer` (3, 4, 5): image loading. `imgcodec` (#101) took the decoders only; `CachedImage` turns them into drawable images and waits for the drawable-image stage of [plans/imgcodec.md](imgcodec.md).
- `FontCascade::FontCascade(const FontCascade&)` (19): the font backend, the follow-up of `textshape` (#100).

## Result

Measured on 2026-12-17 with `margen-build` of all 18 crates, on this branch rebased onto `main` at 987eaf31 (#102) and on `main` itself:

- The test programs of `domtree`, `markdom` and `svgdom` still fail to link, now on 4 undefined symbols each instead of 27, 29 and 27: the three `CachedImage` symbols and `FontCascade`'s copy constructor, the two excluded groups. The three lists are identical. Compared with `comm` against `main`'s sorted lists, 23, 25 and 23 symbols are gone and none is added. Every non-excluded symbol of the starting table is resolved, as are the two found on the way.
- `resload` passes 19 tests (16 on `main`): the three new ones check SHA-256, SHA-384 and SHA-512 against the FIPS 180-2 examples, a message of a million bytes, and integrity metadata against a loaded body.
- Every other crate gives the same result as on `main`: cssparse 18 tests, docshot 36, gfxtypes 43, htmlparse 8, imgcodec 32, margen-abi 39, margen-bindgen 33, margen-build 12, margen-skia 10, margen-wtf 17, rendertree 16, textshape 28, webdata 18, webnames 12.
- `scripts/check-one-owner.py` passes. `Cargo.lock` is unchanged.
- The whole-engine syntax check (`margen-vendor --syntax-check-built webkit/Source/WebCore webkit/Source/Margen`) passes: 2822 translation units, none failing beyond the 12 in `scripts/native/syntax-baseline.txt` that already fail on `main`.

The DOM tests do not run yet, so the moved code is checked by the build and the link only; the DOM crates' tests will exercise it once the last four symbols are gone. The decisions are recorded in [DECISIONS.md](../DECISIONS.md) (2026-12-17, "Stage 1 link") and what is still missing in [STUBS.md](../STUBS.md) ("Stage 1 link").

## CachedImage (follow-up, 2026-12-17)

The three image symbols (3, 4, 5) are resolved by moving `CachedImage` into `resload` (branch `agent/cachedimage-cut`, after #103), with the drawable image made by a `CachedImageContentProvider` the paint layer installs and sizes asked with `CachedImage::RendererInputs` instead of a `RenderElement` (DECISIONS.md, 2026-12-17 "CachedImage in resload"). The DOM callers now call `imageSize` and `unclampedImageSize`, which `resload` defines.

Measured with `margen-build` on that branch, first on `main` at d835775e (#103) and again after rebasing onto `main` at 1fb276bf (#104, the font backend, which removed symbol 19):

- On d835775e: the `domtree`, `markdom` and `svgdom` test links fail on 1 undefined symbol each instead of 4, `FontCascade::FontCascade(const FontCascade&)` (19). Compared with `comm` against `main`'s sorted lists, the three `CachedImage` symbols are gone and none is added.
- On 1fb276bf (where `main`'s DOM links fail on the three `CachedImage` symbols): the three test programs link, so Stage 1's link is complete. Their tests now run for the first time, and not all pass. `domtree`'s `tests/localization.rs` passes its 8 tests and `tests/tree.rs` crashes (SIGSEGV) before reporting one; `markdom`'s 6 parse tests fail (`parse_html_document` returns `DomError(9)`, though its shim returns only 0 or -1); `svgdom`'s `tests/svg.rs` fails 3 tests and crashes. None of the failing paths loads an image. Making these tests pass is the next step of Stage 1 and is not part of this work item.
- `resload` passes 20 tests (19 on `main`): `tests/image.rs` loads an image with no provider and checks its state, bytes, empty sizes, client notifications and cache eviction.
- Every other crate gives the same result as on `main` (the counts in "Result" above).
- The whole-engine syntax check passes (2823 translation units, none failing beyond the baseline) once `webkit/Source/Margen/g1_plumbing.cpp`, outside this work item's paths, follows the two interface changes: its recording `ResourceLoadDriver` implements `settingsHandle()` instead of `settings()` (and its call traces name it), and its size checks call `imageSize` and `unclampedImageSize` with the renderer's `RendererInputs`. Until then that file fails the check. `StyleCachedImage.cpp`, in `scripts/native/syntax-baseline.txt`, now passes (it gained the `CachedImageClient.h` include it needed) and can leave the baseline.
- `scripts/check-one-owner.py` passes. `Cargo.lock` is unchanged.
