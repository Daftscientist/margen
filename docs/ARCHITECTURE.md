# Architecture

> HTML and CSS as a native software primitive. Any language. Any renderer. No browser required.

How Margen is put together: where the code comes from, how it is split into crates, the rules that keep the crates independent, and how the web APIs reach other languages. For what Margen is and why, see the [README](../README.md). For what is being worked on, see the [roadmap](ROADMAP.md).

## Where the code comes from

Margen is a fork of WebKit's WebCore, taken from WebKitGTK 2.54.3. The git tag `webkitgtk-2.54.3-pristine` marks the untouched import in [`webkit/`](../webkit/).

The crates are the source of the code they own. Each C++ file lives in exactly one place: in the `native/` directory of the crate that owns it, or, while no crate has claimed it yet, in `webkit/`. As crates are built, their files move out of `webkit/`, which shrinks until nothing is left in it. Engine code is edited where it lives.

Two things have been done to it so far:

1. **The strip** (finished). Everything that is not HTML and CSS was removed: JavaScript, networking, media, WebGL, workers, storage and so on. What is left still renders pages the way Safari does, and a reference-test suite checks that (see [`tests/`](../tests/)).
2. **The split** (in progress; called *the cut* in older documents, whose records are in [docs/cut/](cut/README.md)). WebCore was written as one library in which almost everything can reach everything else: the DOM calls into the page, style calls into the render tree, and so on. The split removes those back-references so that each layer can be compiled and used without the layers above it. Each layer then becomes a crate.

## Crates

A crate is a normal Rust package that compiles its own slice of WebKit's C++ and exposes it.

```
crates/<name>/
  Cargo.toml       # depends on the lower crates it uses
  build.rs         # compiles native/ with clang, using margen-build
  native/          # the C++ this crate owns, in WebKit's layout (native/Source/WebCore/...)
  include/margen/  # the crate's C header: the functions between its Rust and its C++
  shim/            # the C++ that defines those functions on top of the WebKit classes
  src/             # the Rust side
  tests/           # tests that run against this crate alone
```

### How code reaches a crate

`native/` keeps WebKit's directory layout: `native/Source/WebCore/css/CSSRule.h` is the file that was `webkit/Source/WebCore/css/CSSRule.h`, and `native/generated/` holds files that WebKit's build generates (name tables, property lists). Next to them each crate has three records:

| File | What it says |
|---|---|
| `native/sources.txt` | The `.cpp` files the crate compiles, one per line |
| `native/forwarding.tsv` | The `<WebCore/X.h>` and `<pal/X.h>` names of the crate's own headers, and the file each one means. `margen-build` writes a small forwarding header for each, for this crate and every crate above it |
| `native/PROVENANCE.tsv` | Where each file came from when the crates became the source (2026-12-16): its path in `webkit/` (or the generated file it was), and how it differs from WebKitGTK 2.54.3: `identical`, `modified`, `moved` from another path, `moved-modified`, `added` by Margen, or `generated`. Later changes are in git history |

A crate finds the headers of the crates below it through their include directories, never through copies. `margen-build` passes each crate's directories to the crates that depend on it (Cargo `links` metadata, `DEP_<LINKS>_ROOTS`), so a crate lists only the crates it uses directly and sees everything under them.

So:

- **To change engine code**, edit the file where it lives: in its crate's `native/`, or in `webkit/` if no crate owns it yet.
- **To start a crate**, move its files out of `webkit/` with `git mv`, keeping their `Source/...` paths under `native/`, and add its `.cpp` files to `sources.txt`. Leave the headers of lower crates where they are and depend on those crates.
- **When two crates need the same file**, it belongs to the lowest one, and the other depends on it. If neither depends on the other, the file goes to a crate both depend on, or the dependency is cut.
- **To move a file to another crate**, `git mv` it and move its `sources.txt` and `forwarding.tsv` lines with it.

[`scripts/check-one-owner.py`](../scripts/check-one-owner.py) fails if a file is in two crates, if a crate's `sources.txt` or `forwarding.tsv` names a file it does not hold, or if a crate file still has a copy in `webkit/`.

### The C header

The functions a crate's Rust calls in its C++ are declared once, in C, in the crate's header `include/margen/<name>.h`, and both languages are checked against it. The C++ that defines them (the crate's `shim/`) includes the header, so clang rejects a definition that does not match its declaration, and a C function missing from the header too (`-Wmissing-prototypes` is an error in every shim). The Rust declarations are not written by hand: `margen-build` generates them from the same header with bindgen when the crate builds, into the crate's `sys` module. Objects cross as typed opaque handles (`margen_dom_node*`, `margen_paintlist_path*`), never as `void*`; the only `void*` left is the context pointer a caller hands to its own callbacks, and the untyped release of `margen-abi`. A header may use the handles of the crates below it, which keep one Rust type everywhere because the crate above imports them from the lower crate's `sys` module. Memory goes back to the side that allocated it: a string or array the C++ returns is freed by a `margen_<name>_..._free` function of the same crate, and what Rust hands over for the C++ to keep (a callback's user data) comes with the function that releases it (`free_user_data`). [`scripts/check-ffi.py`](../scripts/check-ffi.py) fails on an `extern` block written in a crate's Rust, on `void*` in a header, and on a C function that is defined without its header or declared and defined nowhere. The reasons and the details are in [DECISIONS.md](DECISIONS.md) (2026-12-21, "each crate's C header is the one definition of its interface").

### Rules that keep crates independent

- **Dependencies point down only.** A crate may use crates below it in the layer table and nothing above it. When old WebCore code reaches upward, the reach is removed rather than accepted: the lower layer declares a small interface and the upper layer implements it, or the code moves to the layer it belongs to.
- **Every C++ file has exactly one owning crate.** A crate that needs code from below depends on the crate that owns it; it never keeps or compiles its own copy, of a source file or of a header. Two copies of a header drift apart, and two copies of the same code cannot be linked into one program. [`scripts/check-one-owner.py`](../scripts/check-one-owner.py) enforces this.
- **No crate does I/O.** When a crate needs bytes (a stylesheet, an image, a font) or something only the application knows (the cursor, a file picker, the clipboard), it asks through a small callback interface that the application implements. Each crate defines its own interface, limited to what it needs.
- **No fake code to make things link.** If a crate cannot link because it reaches code it should not need, that reach is cut properly. Scope that is removed on purpose is listed in [`STUBS.md`](STUBS.md).

### Layers

The table lists the layers from lowest to highest. Dependencies point toward lower layers. The [four parts in the README](../README.md#use-all-of-it-or-one-part) show the steps from document to pixels, with each step using earlier steps as needed. "Exists" means the crate is in `crates/` today; 40 do (37 in `crates/`, `crates/support/` and `crates/internal/`, the 2 platform hosts and 1 adapter). The rest are planned, most with a written plan in [`plans/`](plans/) (`animtimeline` has one too; `webnames` and the other existing crates are described in [DECISIONS.md](DECISIONS.md)). Crates that exist but are not layers of the engine (`margen`, `margen-fonts`, `margen-abi`, `margen-bindgen`, `margen-docgen`, `webleaf`, `leaf-compare`, `engine-tests` and the platform hosts) are listed after the table.

| Layer | Crate | Contents | Exists |
|---|---|---|---|
| Build | `margen-build` | Helper used by every crate's `build.rs` to compile its C++. Build time only. | yes |
| Base | `margen-platform` | Everything the engine needs from outside itself, as one `no_std` interface a host implements: clocks, random bytes, memory pages, stack bounds, and optionally threads, thread-local storage, locks and fonts. Uses no operating system. See [the platform](#the-platform-what-the-engine-takes-from-outside) | yes |
| | `margen-wtf` | WebKit's standard library (strings, containers, smart pointers, threads), plus the few WebCore and PAL globals every layer needs (per-thread state, timers, logging, text codecs, SHA-2) and the run loop the host drives, with observers. Shared by everything, like Rust's `std`. | yes |
| Values | `gfxtypes` | Geometry, colours, colour spaces, transforms, paths, easing curves, the filter operation list a CSS `filter` becomes. It also holds the colour space objects that image buffers use (`DestinationColorSpace`, which no longer wraps a Skia type). A path's platform form is installed by the paint backend (`PathBackend.h`) | yes |
| | `webdata` | URLs, origins and security policy, MIME types, HTTP values, text decoding, the numbers and dates of form controls | yes |
| | `webnames` | The tables of HTML, SVG and XML element and attribute names, and event names | yes |
| | `fontvalues` | The font values: font descriptions, families and generic families, weights and the other selection values, feature and variation settings, palettes, text flags and spacing, the system font table (filled by the font backend). No font is loaded here, so the CSS and style crates need no font backend | yes |
| Resources | `resload` | Requests and responses, HTTP cache rules, form data, blob data, integrity metadata, and the memory cache of loaded resources, filled through the application's fetch callback. It sits just above Values, because the font crates and `imgcodec` read bytes through its `SharedBuffer`, and below `cssparse`, whose style sheets carry its loader options. The cached image is here, with the drawable image installed from above; the other cached resources (style sheets, fonts, SVG documents) are with the crates that own those objects | yes |
| Fonts | `fontcore` | The fonts, with no font backend: fonts and font cascades with their fallback, the font cache, glyph pages, text runs, bidi, and the two shapers that measure text. Everything that reads font files (finding fonts, metrics, glyphs, shaping a run) goes through one interface, `FontBackend.h`, that a font backend implements and the host installs; without one every font is an empty face. Style and layout use this crate and never see a backend | yes |
| Graphics | `margen-skia` | The Skia graphics library, built once for the crates that draw or measure text: CPU raster, fonts through FreeType from the font set (bundled fonts by default, system fonts on request). Skia only, no WebCore code | yes |
| | `paintlist` | A drawing vocabulary and display list, with no backend. First part: recording, dumping and replaying lists; the bitmap image layer is still in the engine tree. It also draws a font cascade's text runs (`FontCascade::drawText`) through its graphics context | yes |
| | `textshape` | The font backend on Skia: the fonts come from a font set (the bundled fonts of `margen-fonts` by default, or the system fonts when the program asks for them; fontconfig is not used), with Skia typefaces, glyph metrics, fallback within the set, and shaping with HarfBuzz, behind `fontcore`'s `FontBackend.h`. The host installs it (`textshape::install()`); drawing its glyphs into pixels is the paint backend's (`pixpaint`) | yes |
| | `imgcodec` | Image decoding: PNG, JPEG, GIF, WebP, BMP and ICO/CUR files to plain pixels with their size, frames and timing, with no paint backend. It reads bytes through `resload`'s `SharedBuffer`. Turning frames into drawable images (the bitmap-image layer) comes later, with `paintlist` | yes |
| | `pixpaint` | Turns a display list into pixels with Skia on the CPU: the Skia paint backend, which installs itself into `paintlist`'s registry. First part: raster surfaces, paths, gradients, images and glyphs, checked pixel by pixel; filters and form controls are compiled but not offered yet | yes |
| Parsing | `cssparse` | CSS parser and stylesheet model. Today it also holds the style sheet cache entries; it uses `webnames`, `webdata`, `gfxtypes`, `fontvalues` and `resload`, and no drawing or font backend code | yes |
| | `htmlparse` | HTML tokenizer, on `margen-wtf` and the name tables of `webnames` alone | yes |
| Document | `domtree` | The DOM | yes |
| | `markdom` | HTML and XML tree building into a `domtree` document | yes |
| | `svgdom` | SVG elements | yes |
| Style | `cssstyle` | Selector matching, the cascade, computed style, media query evaluation and the DOM's style layer. Without the style composer above it, it drives documents itself and resolves style on demand, measuring a viewport the program gives | yes |
| | `animtimeline` | CSS animations, transitions and the Web Animations timeline (optional). Runs on the time the host gives, with no clock or timer; takes scroll positions and boxes from the program or, for a document with a render tree, from its layout, through an interface; an element for which neither is there is animated as one without a box | yes |
| Render | `rendertree` | The tree of boxes built from DOM and style; scroll positions. Builds, walks and updates the tree of a document on its own, without layout | yes |
| | `stylecompose` | Keeps style and the box tree in step as the document changes: WebKit's tree resolver, render tree updater and the document's update driver. `Composer` runs it on a document from Rust. A layout engine under it lays out while it resolves style, where a style depends on a size or a position; it asks for layout through the render tree's interface and does not know `boxlayout` | yes |
| | `boxlayout` | Layout: the position and size of every box and line of text. It lays out the render tree of `rendertree` with the layout code of WebKit's renderers (block, inline, flex, grid, tables, columns, replaced elements, form controls, SVG), and, without a render tree, documents with block and inline layout, floats, positioning and tables straight from the DOM and computed style | yes |
| | `boxpaint` | Paints boxes that were laid out without a render tree: from boxes with their geometry and the style painting reads to drawing commands in CSS painting order (backgrounds, borders, text runs, floats, `z-index`, clips). New code in safe Rust on `core` and `alloc`, with no dependencies: its input and output are plain data, so it uses no other crate and the program joins it to `boxlayout` below and `paintlist` above ([`examples/html-to-png`](../examples/html-to-png/README.md)). First part | yes |
| | `paintcompose` | Paints a laid-out document into a display list: WebKit's own painters (layer painting, the paint halves of the renderers, backgrounds, borders, shadows, images, text and its decorations, SVG) and the entry that records a window or one element, which `paintlist`'s `record` asks. Draws into `paintlist`'s graphics context and never names a rasteriser. So far the crate owns this code and tests its boundary; the code is built and tested with the whole engine, and builds on its own once the headers it includes that no crate owns yet have one | yes |
| Extras | `axtree` | The accessibility tree: builds, walks and updates the tree of a document that has a render tree, on its own. Platform bridges (AT-SPI, UI Automation, NSAccessibility) are host adapters | yes |
| | `docshot` | Structured snapshot of a laid-out document. So far the format and codec, in pure Rust; capturing a live document comes later | yes |
| | `pagerun` | Live interaction: events, focus, selection, editing, forms, scrolling, drag and drop, observers. Knows nothing about windows or the operating system | |

Outside the layers:

| Crate | Contents |
|---|---|
| `margen` | The public entry point above the layers: the `Window` (a document made from content and the settings of a browser window, with the engines a program lists), the web API of the crates below it in Rust, and `libmargen`, the one C library that C, C++, Python and Bun load. It owns only the `Window`'s code; the web API it exports is compiled by the crates that own its C++ |
| `loader` | The load hook: how a page asks its host for the bytes of a style sheet, font or image, with controls (private addresses, limits), record and replay. Rust, C and C++ interfaces; no I/O of its own ([`crates/loader`](../crates/loader/README.md)) |
| `load-files` | A loader hook that answers from files on disk, host-side by design ([`crates/adapters/load-files`](../crates/adapters/load-files/README.md)) |
| `margen-fonts` | The bundled fonts, and the ordered list of fonts a program can give instead ([FONTS.md](FONTS.md)) |
| `margen-abi` | The C ABI runtime that generated bindings share: handles, strings, errors, callbacks, threads |
| `margen-bindgen` | A host tool that generates C headers, C++ glue, Rust wrappers and the C++ layer from WebIDL; no crate links it |
| `webleaf` | Leaf libraries from the Rust ecosystem (text encodings, Unicode algorithms, font reading, URLs) behind one cargo feature each, on by default only where they measured at least as good as what WebKit uses ([leaf-components.md](cut/leaf-components.md)). `no_std`, no OS code; nothing in the engine uses it yet |
| `margen-docgen` | A host tool that writes the API documentation (reference pages, guides, the static site and the comments editors show) for the five supported languages from the generator's model; no crate links it ([`crates/internal/margen-docgen`](../crates/internal/margen-docgen/README.md)) |
| `leaf-compare` | Tests only: the same standards data through `webdata` and `webleaf`, side by side |
| `engine-tests` | Tests only: programs that use several crates' Rust APIs together ([`crates/internal/engine-tests`](../crates/internal/engine-tests/README.md)) |
| `margen-host-std` | The ready-made platform host for Linux, macOS and Windows, on Rust's `std` ([`crates/hosts/`](../crates/hosts/README.md)). `margen-wtf` links it by default |
| `margen-host-test` | A platform host with no operating system, for tests and no-OS builds |

Two areas cross layers and are split along them:

- **Animation.** Parsing `@keyframes` and `transition` is in `cssparse`; the maths of blending one value into another is in `cssstyle`. The running part (clocks, timelines, play and pause, events, the Web Animations API) is its own optional crate, `animtimeline`. Time moves only when the host drives it. It asks the box tree for what it needs (whether an element has a box, compositing, scroll containers) through an interface, `AnimationRenderServices`, whose defaults answer as for an element with no box, so it also runs on documents without a render tree. A `Window` runs it when its engines list `Animations`, with the clock moved by `advance(ms)`. A program that renders still pages can leave it out.
- **Scrolling.** Scroll offsets and limits are state of the box tree (`rendertree`), drawing scrollbars is painting (`paintcompose`), and responding to wheel and keyboard input is interaction (`pagerun`). Today the code that turns wheel and keyboard input into a scroll (`KeyboardScroll*`, `ScrollAnimator`, `ScrollingEffectsController`) is in `rendertree` too, because WebKit's `ScrollableArea` owns its animator; `pagerun` takes it when the two are split.

## Crate dependencies

The layer table says which way dependencies may point; this table says exactly which crates each crate may depend on, and what it must never reach, directly or through the crates it uses. [`scripts/check-deps.py`](../scripts/check-deps.py) reads the table below from this file, compares it with the workspace's Cargo manifests (`cargo metadata`) and fails if a crate depends on a crate its row does not allow, if anything it reaches is in its "never reaches" column, or if a crate is missing from the table. The repository checks run it on every push ([.github/workflows/checks.yml](../.github/workflows/checks.yml)).

The rules that matter most:

- **Parsing, the DOM, style and layout draw nothing and load no fonts.** `htmlparse`, `cssparse`, `domtree`, `markdom`, `svgdom`, `cssstyle`, `animtimeline`, `rendertree` and `boxlayout` never reach Skia (`margen-skia`), a paint crate (`paintlist`, `pixpaint`), the font backend (`textshape`) or fontconfig. The values they need (colours, paths, filter operations, font descriptions) are in the Values layer, and they reach fonts through `fontcore`, whose font backend interface (`FontBackend.h`) a backend implements and the host installs: `textshape` on Skia, installed by the Margen platform strategies and by the tests that need real fonts.
- **The HTML tokenizer stands alone:** `htmlparse` is `htmlparse`, `margen-wtf` and the name tables of `webnames`.
- **fontconfig is an operating system library**, so it stays out of the engine core ([DECISIONS.md](DECISIONS.md), "the core is fully OS- and architecture-independent"). Only Skia's font manager (`margen-skia`) links it; the Skia font backend (`textshape`) does not use it, because its fonts come from the font set, and in this table it counts as a dependency of the crates whose `build.rs` asks pkg-config for it.

Only normal dependencies count. Build dependencies (`margen-build`, `cc`) run at build time, and development dependencies are for a crate's own tests, which may use crates above it (a layout test installs the `textshape` font backend to lay text out in a real font).

"Not yet cut" lists the dependencies a crate has today that its row does not allow: they are still to be removed. The check accepts them until then and fails once one is gone and still listed, so the list only shrinks. They count against the "never reaches" column like any other dependency, with everything they bring in, so that column always states what a crate reaches today. No crate has a dependency left to cut.

The DOM keeps what the paint layer draws as handles it only passes on. A loaded image is a `CachedImage` (`resload`): the DOM asks it the questions it has about the image (whether drawing it taints a canvas, its source URL, its SVG document, its animation setting) and the drawable image behind it is the paint layer's (`CachedImageContent`, installed by the host). A drag image is a `DragImage` whose bitmap and text indicator only the host fills in (`DocumentHost::createDragImageForElement` and `createDragImageForImage`). An SVG filter primitive keeps its filter effect as a `RenderingResource` (`gfxtypes`) that the render layer builds and updates (`DOMSVGRenderLayer`), and the filter values the elements parse (`FilterEffectValues.h`) are in `gfxtypes`.

<!-- check-deps: the table starts here -->
| Crate | May depend on | Never reaches | Not yet cut |
|---|---|---|---|
| `margen-build` | — | — | — |
| `margen-platform` | — | — | — |
| `margen-host-std` | `margen-platform` | — | — |
| `margen-host-test` | `margen-platform` | — | — |
| `margen-wtf` | `margen-platform`, `margen-host-std` | — | — |
| `margen-abi` | `margen-wtf`, `margen-platform` | — | — |
| `margen-bindgen` | — | — | — |
| `margen-docgen` | `margen-bindgen` | — | — |
| `margen-skia` | `margen-platform`, `fontconfig` | — | — |
| `margen-fonts` | `margen-platform` | — | — |
| `gfxtypes` | `margen-wtf` | — | — |
| `webdata` | `margen-wtf` | — | — |
| `webnames` | `margen-wtf` | — | — |
| `fontvalues` | `margen-wtf`, `gfxtypes`, `webnames` | `margen-skia`, `fontconfig` | — |
| `resload` | `margen-wtf`, `gfxtypes`, `webdata` | — | — |
| `fontcore` | `margen-wtf`, `gfxtypes`, `webnames`, `fontvalues`, `resload` | `margen-skia`, `paintlist`, `pixpaint`, `textshape`, `fontconfig` | — |
| `paintlist` | `margen-wtf`, `gfxtypes`, `webdata`, `resload`, `fontcore` | `margen-skia`, `pixpaint`, `textshape`, `fontconfig` | — |
| `textshape` | `margen-wtf`, `gfxtypes`, `webnames`, `fontvalues`, `resload`, `fontcore`, `margen-skia`, `margen-fonts` | `pixpaint`, `paintlist` | — |
| `imgcodec` | `margen-wtf`, `gfxtypes`, `resload` | `margen-skia`, `paintlist`, `fontconfig` | — |
| `pixpaint` | `margen-wtf`, `gfxtypes`, `imgcodec`, `paintlist`, `textshape`, `margen-skia` | — | — |
| `htmlparse` | `margen-wtf`, `webnames` | `cssparse`, `margen-skia`, `pixpaint`, `paintlist`, `fontconfig` | — |
| `cssparse` | `margen-wtf`, `webnames`, `webdata`, `gfxtypes`, `fontvalues`, `resload` | `margen-skia`, `pixpaint`, `paintlist`, `textshape`, `fontconfig` | — |
| `domtree` | `margen-wtf`, `margen-abi`, `webnames`, `webdata`, `resload`, `htmlparse`, `cssparse`, `fontcore` | `margen-skia`, `pixpaint`, `paintlist`, `textshape`, `fontconfig` | — |
| `markdom` | `margen-wtf`, `margen-abi`, `htmlparse`, `cssparse`, `domtree` | `margen-skia`, `pixpaint`, `paintlist`, `textshape`, `fontconfig` | — |
| `svgdom` | `margen-wtf`, `margen-abi`, `cssparse`, `domtree`, `markdom` | `margen-skia`, `pixpaint`, `paintlist`, `textshape`, `fontconfig` | — |
| `cssstyle` | `margen-wtf`, `margen-abi`, `resload`, `cssparse`, `domtree`, `markdom`, `svgdom`, `fontcore` | `margen-skia`, `pixpaint`, `paintlist`, `textshape`, `fontconfig` | — |
| `animtimeline` | `margen-wtf`, `margen-abi`, `resload`, `cssparse`, `domtree`, `svgdom`, `cssstyle`, `fontcore` | `margen-skia`, `pixpaint`, `paintlist`, `textshape`, `fontconfig` | — |
| `rendertree` | `margen-wtf`, `resload`, `cssparse`, `domtree`, `svgdom`, `cssstyle`, `animtimeline`, `fontcore` | `margen-skia`, `pixpaint`, `paintlist`, `textshape`, `fontconfig` | — |
| `axtree` | `margen-wtf`, `resload`, `cssparse`, `domtree`, `markdom`, `svgdom`, `cssstyle`, `animtimeline`, `fontcore`, `rendertree` | `margen-skia`, `pixpaint`, `paintlist`, `textshape`, `fontconfig` | — |
| `boxlayout` | `margen-wtf`, `margen-abi`, `markdom`, `resload`, `cssparse`, `domtree`, `svgdom`, `cssstyle`, `rendertree`, `stylecompose`, `fontcore` | `margen-skia`, `pixpaint`, `paintlist`, `textshape`, `fontconfig` | — |
| `margen` | `margen-platform`, `margen-wtf`, `margen-abi`, `domtree`, `markdom`, `svgdom`, `cssstyle`, `animtimeline`, `boxlayout`, `textshape`, `loader`, `imgcodec` | — | — |
| `loader` | `margen-platform`, `margen-abi`, `domtree`, `cssparse`, `cssstyle`, `margen-wtf` | — | — |
| `load-files` | `loader` | — | — |
| `stylecompose` | `margen-wtf`, `resload`, `cssparse`, `domtree`, `markdom`, `svgdom`, `cssstyle`, `animtimeline`, `rendertree`, `fontcore` | `margen-skia`, `pixpaint`, `paintlist`, `textshape`, `fontconfig` | — |
| `paintcompose` | — | `margen-skia`, `pixpaint`, `fontconfig` | — |
| `boxpaint` | — | `margen-skia`, `pixpaint`, `paintlist`, `textshape`, `fontconfig` | — |
| `docshot` | — | — | — |
| `engine-tests` | — | — | — |
| `webleaf` | — | `margen-skia`, `pixpaint`, `paintlist`, `textshape`, `fontconfig` | — |
| `leaf-compare` | — | — | — |
<!-- check-deps: the table ends here -->

`engine-tests` and `leaf-compare` hold tests across crates and depend on them for their tests only; `docshot`, `boxpaint` and `webleaf` are plain Rust. `margen-wtf` links the ready-made platform host `margen-host-std` only through its default `std-host` feature (`default-features = false` leaves it out); the platform hosts depend on nothing but `margen-platform`. The programs in `examples/` are hosts, which may use any crate, and have no row. A new crate gets a row before it is added to the workspace.

## Any renderer

Margen does not decide how a document reaches the screen. It offers three levels to take output from:

| Level | What you get | Crates |
|---|---|---|
| Geometry | The position and size of every box and line of text | `boxlayout` |
| Display list | A recorded list of drawing commands (rectangles, paths, text runs, images, clips, transforms), with no graphics backend | `boxpaint` (for pages `boxlayout` lays out without a render tree, in a program built from the crates) or `paintcompose` (every page, in the whole engine today) into `paintlist` |
| Pixels | A bitmap, drawn by Skia on the CPU | `pixpaint` |

The display list is the main contract: a GPU renderer, a terminal renderer, a remote viewer or a game engine can replay it with its own backend, the same way `pixpaint` replays it with Skia. `paintlist` never depends on `pixpaint` or Skia.

## Hosts: windows and platforms stay outside

An interactive document must run the same way inside a native window, embedded in another application, on a remote surface or with no screen at all. So no crate owns a window, an event loop or anything else from the operating system. That belongs to a **host adapter**, which sits outside the crates and drives them.

What `pagerun` takes from a host and gives back:

| From the host | To the host |
|---|---|
| Viewport size and device scale | Which areas need repainting |
| Input: pointer, keyboard, wheel, touch, text input (IME), in document coordinates | A display list or pixels for those areas (through `paintcompose` / `pixpaint`) |
| Media settings: colour scheme, reduced motion, and so on | Requests: cursor shape, open a picker, read or write the clipboard, start a drag, navigate |
| The current time, and "run pending work now" | When it next needs to run (the next timer or animation frame) |
| Fetched bytes, when asked | Accessibility tree changes (through `axtree`) |

All of it is plain data and callbacks. The host decides how to draw, how to wait and which platform services to call.

Examples of hosts, none of which are part of `pagerun`:

- **Native window.** An adapter for a desktop windowing system (SDL, GTK, Win32, AppKit) that also maps clipboard, cursors and pickers to the platform.
- **Embedded.** An application that already has its own surface and event loop, such as a game engine or another UI toolkit, renders the document into it.
- **Remote.** A host that sends display lists or pixels to another machine and returns its input.
- **Headless.** Tests, servers and screenshot tools: no screen, time advanced by the program.

The same applies to accessibility: `axtree` builds the tree, and a platform bridge such as AT-SPI on Linux is a separate adapter that the host chooses.

### The platform: what the engine takes from outside

The rule: the core crates (every crate under `crates/` except the hosts in `crates/hosts/` and the tools that never become part of a program: `margen-build`, `margen-bindgen`, `engine-tests` and `leaf-compare`) use no operating system: no OS header, no Rust `std`, no C++ library facility that needs an OS (threads, mutexes, system clocks, files), no OS-specific `cfg`. What they need from outside comes through [`margen-platform`](../crates/internal/margen-platform/README.md), a `no_std` + `alloc` trait that the program's host implements, with a C header for the engine's C++:

| Service | Required |
|---|---|
| Monotonic and wall clocks, a way to wait | yes |
| Random bytes, or a clear "none" | yes |
| Memory pages (allocate, release, discard, protect if possible) | yes |
| The calling thread's stack range, if known | yes |
| Threads, thread-local storage, mutexes, condition variables | no: without them the engine runs single-threaded on the program's one thread |
| Font faces and their bytes | no |
| The files a document names (describe, read, list, remove) | no: every file is then missing |
| The time zone's offset, the machine's memory, the number of processors, the process number | no: each has a default |

`std` is for host adapters and tools only. The hosts live in [`crates/hosts/`](../crates/hosts/README.md): `margen-host-std` for Linux, macOS and Windows (the default) and `margen-host-test` with no operating system. A new target needs one new host and no change to the engine. [`scripts/check-core-portable.py`](../scripts/check-core-portable.py) fails on any new OS use in a core crate. Today `margen-platform` meets the rule in full, WTF's threads, locks, clocks, pages, stack bounds and random bytes come from the host, and so do files, the time zone, memory and the number of processors, and every crate's own Rust is `no_std`. What is left (ICU's data, the C library's error output for logging, Skia's fontconfig, and conditions on the system in WebKit's and Skia's headers) is listed per file in the check's baseline and summarised, with how each part is removed, in [STUBS.md](STUBS.md) ("platforms" and the parts after it). CI builds every core crate, C++ included, for two targets with no operating system, and runs their tests on Linux, macOS and Windows ([PLATFORMS.md](PLATFORMS.md)).

One consequence for the base: WebKit's event loop and timers no longer need GLib's main loop. `margen-wtf` builds WTF's generic run loop and the host drives it: it calls `margen_run_pending_work(now)` (in Rust, `margen_wtf::HostLoop::run_pending`) and is told when to call again (a waker callback, and the time of the next timer). One call is one pass: observers registered on the loop (the hook WebCore uses to schedule a rendering update just before the loop would sleep) are called at the start and end of each pass, and nothing runs between calls. See the 2026-12-16 run-loop entry and the 2026-12-17 observers entry in [DECISIONS.md](DECISIONS.md).

## Threads: one engine thread

WebKit's engine belongs to one thread, its main thread. Atom strings, and with them every element, attribute and font family name, live in a table of the thread that made them; the name tables are built once; documents and nodes count their references without locks. So a Margen process has one **engine thread**, owned by `margen-wtf` (`margen_wtf::engine`), and every crate's Rust API runs its native calls there: the caller's thread sends a job and waits for the result. A program can therefore use any crates together, from any of its threads, and they all see the same atoms, name tables and documents.

- The thread starts on first use and becomes WebKit's main thread before its first job.
- What a crate needs once before its native code runs is an *initializer* that the crate declares and runs its calls through: `webnames` builds the name tables, `domtree` needs them, `markdom` and `svgdom` register their DOM layers. Each runs once, on the engine thread, and ensures the ones below it first, so the order follows the layer table.
- The engine thread has no event loop. It runs jobs only; WebKit's timers and the work dispatched to its main thread run when the host runs the loop there (`margen_wtf::engine::run_pending`, the host-driven loop above). No crate owns a thread that waits on the operating system.
- Calls that touch no thread-bound state (tokenizers, the graphics value types) run on the caller's thread.
- The C API and the language bindings use the same thread, which they call the document thread: any thread may call any function, the call is handed over and waited for, and a callback runs on the thread whose call caused it. All windows of a process share the thread, so windows on different threads do not run in parallel ([BINDINGS.md](BINDINGS.md#18-threading)).

The [engine-tests](../crates/internal/engine-tests/README.md) crate checks this with several crates in one program. The design and what was left out are in [DECISIONS.md](DECISIONS.md) ("One engine thread") and [STUBS.md](STUBS.md).

## Web APIs in other languages

Margen has no JavaScript engine. Instead, the APIs that JavaScript sees (DOM, CSSOM, events, observers and the rest; the list is in [the crates page](CRATES.md#web-apis-in-any-language)) are generated from WebKit's WebIDL files into a C ABI, and from there into language packages.

- **Source.** The `.idl` files under `webkit/Source/WebCore` define each interface exactly as browsers expose it. `margen-bindgen` reads them, in WebKit's dialect, and writes C instead of JavaScript bindings (WebKit's own generator scripts in `webkit/Source/WebCore/bindings/scripts/` are not used).
- **Shape.** Objects are opaque handles with explicit reference counting; attributes become getter and setter functions; callbacks (event listeners, observer callbacks) are function pointers with a user-data pointer; errors are returned, not thrown.
- **Per crate.** Each crate exports the interfaces it implements, so a program gets exactly the APIs of the crates it links.
- **Languages.** Rust, C, C++, Python and Bun are the supported languages. Rust wrappers are generated on top of the C ABI, C++ is a header-only layer over it, and the other languages bind the same C ABI with their own foreign function interface. Packages for Node, Go, C# and Swift are kept building but are not promised.

The design is written in [BINDINGS.md](BINDINGS.md). The generator is [`margen-bindgen`](../crates/internal/margen-bindgen/README.md). Since 2026-12-22 the groups whose crates are built run on the engine: `domtree` compiles the DOM, `markdom` the HTML elements, `cssstyle` the CSS object model, `boxlayout` element geometry and `animtimeline` Web Animations, and the [`margen`](../crates/margen/README.md) crate puts them behind a `Window` in Rust and in `libmargen`, which C, C++ and the supported packages in [`bindings/`](../bindings/README.md) (Python, Bun) load. The other groups are generated and wait for their crates (see the [roadmap](ROADMAP.md)).

## Building

Each crate builds with Cargo on its own (`cargo test -p cssparse`). A build script reruns when one of the crate's own sources or headers changes, and Cargo then reruns those of the crates above it. The `release-lto` profile adds link-time optimization across Rust and C++; it is opt-in (see [DECISIONS.md](DECISIONS.md), 2026-12-21, "cross-language LTO"). Compiling WebKit C++ is heavy, so a crate can also be built on GitHub's runners with a shared compiler cache ([BUILDING.md](BUILDING.md)): [`scripts/margen-build`](../scripts/margen-build) builds what is in your working tree there and returns one result line per crate. The programs in `examples/` are workspace packages too, so `margen-build html-to-png` builds and tests one the same way.

The engine job uses [`scripts/margen-engine`](../scripts/margen-engine) to assemble the crate-owned C++ and the rest of `webkit/`, then builds and tests the whole engine on GitHub's runners. See [Testing](TESTING.md) for the workflow and baselines. [`scripts/margen-vendor`](../scripts/margen-vendor) checks the syntax of single files against the assembled tree, for those who set up the [optional remote builder](BUILDING.md#depot-optional).
