# Architecture

> HTML and CSS as a native software primitive. Any language. Any renderer. No browser required.

How Margen is put together: where the code comes from, how it is split into crates, the rules that keep the crates independent, and how the web APIs will reach other languages. For what Margen is and why, see the [README](../README.md). For what is being worked on, see the [roadmap](ROADMAP.md).

## Where the code comes from

Margen is a fork of WebKit's WebCore, taken from WebKitGTK 2.54.3. The fork lives in [`webkit/`](../webkit/) and is the only place engine code is edited. The git tag `webkitgtk-2.54.3-pristine` marks the untouched import, so `git diff webkitgtk-2.54.3-pristine -- webkit` shows every change Margen has made.

Two things have been done to it so far:

1. **The strip** (finished). Everything that is not HTML and CSS was removed: JavaScript, networking, media, WebGL, workers, storage and so on. What is left still renders pages the way Safari does, and a reference-test suite checks that (see [`tests/`](../tests/)).
2. **The split** (in progress; called *the cut* in older documents, whose records are in [docs/cut/](cut/README.md)). WebCore was written as one library in which almost everything can reach everything else: the DOM calls into the page, style calls into the render tree, and so on. The split removes those back-references so that each layer can be compiled and used without the layers above it. Each layer then becomes a crate.

## Crates

A crate is a normal Rust package that compiles its own slice of WebKit's C++ and exposes it.

```
crates/<name>/
  Cargo.toml       # depends on the lower crates it uses
  build.rs         # compiles native/ with clang, using margen-build
  native/          # the C++ this crate compiles: generated, never edited by hand
  src/             # the Rust side
  tests/           # tests that run against this crate alone
```

`native/` is a copy of exactly the WebKit files the crate needs, produced by [`scripts/vendor-crates.sh`](../scripts/vendor-crates.sh) (which drives `scripts/extract-native.py`). The copy carries its provenance: `MANIFEST.tsv` maps each file back to its place in `webkit/`, `MODIFIED.tsv` lists the Margen commits that changed it, and [`scripts/check-vendored-snapshots.py`](../scripts/check-vendored-snapshots.py) fails if a copy has drifted from `webkit/`. To change engine code you edit `webkit/` and regenerate. Regenerating needs a configured reference build first (`scripts/configure.sh`); the vendor-stage work item will remove this requirement.

### Rules that keep crates independent

- **Dependencies point down only.** A crate may use crates below it in the layer table and nothing above it. When old WebCore code reaches upward, the reach is removed rather than accepted: the lower layer declares a small interface and the upper layer implements it, or the code moves to the layer it belongs to.
- **Every C++ file has exactly one owning crate.** A crate that needs code from below depends on the crate that owns it; it never compiles its own copy. Two copies of the same code cannot be linked into one program. [`scripts/check-one-owner.py`](../scripts/check-one-owner.py) enforces this.
- **No crate does I/O.** When a crate needs bytes (a stylesheet, an image, a font) or something only the application knows (the cursor, a file picker, the clipboard), it asks through a small callback interface that the application implements. Each crate defines its own interface, limited to what it needs.
- **No fake code to make things link.** If a crate cannot link because it reaches code it should not need, that reach is cut properly. Scope that is removed on purpose is listed in [`STUBS.md`](STUBS.md).

### Layers

Bottom to top: a crate may use only crates in rows above it. "Exists" means the crate is in `crates/` today. The rest are planned, most with a written plan in [`plans/`](plans/) (not yet `webdata`, `webnames`, `margen-skia` and `animtimeline`).

| Layer | Crate | Contents | Exists |
|---|---|---|---|
| Build | `margen-build` | Helper used by every crate's `build.rs` to compile its C++. Build time only. | yes |
| Base | `margen-wtf` | WebKit's standard library (strings, containers, smart pointers, threads), plus the few WebCore globals every layer needs (per-thread state, timers, text encoders). Shared by everything, like Rust's `std`. | yes |
| Values | `gfxtypes` | Geometry, colours, colour spaces, transforms | |
| | `webdata` | URLs, MIME types, origins, text decoding | |
| | `webnames` | The tables of HTML, SVG and XML element and attribute names | |
| Graphics | `margen-skia` | The Skia graphics library, built once for the crates that draw | |
| | `paintlist` | A drawing vocabulary and display list, with no backend | |
| | `textshape` | Fonts, font matching, text shaping | |
| | `imgcodec` | Image decoding | |
| | `pixpaint` | Turns a display list into pixels with Skia | |
| Parsing | `htmlparse` | HTML tokenizer | yes |
| | `cssparse` | CSS parser and stylesheet model | yes |
| Resources | `resload` | Cache of images, fonts and stylesheets, filled through the application's fetch callback | |
| Document | `domtree` | The DOM | yes |
| | `markdom` | HTML and XML tree building into a `domtree` document | yes |
| | `svgdom` | SVG elements | yes |
| Style | `cssstyle` | Selector matching, the cascade, computed style | |
| | `animtimeline` | CSS animations, transitions and the Web Animations timeline (optional) | |
| Render | `rendertree` | The tree of boxes built from DOM and style; scroll positions | |
| | `boxlayout` | Layout: block, inline, flex, grid, tables, text lines | |
| | `stylecompose` | Keeps style and the box tree in step as the document changes | |
| | `paintcompose` | Paints a laid-out document into a display list, including scrollbars | |
| Extras | `axtree` | The accessibility tree. Platform bridges (AT-SPI, UI Automation, NSAccessibility) are host adapters | |
| | `docshot` | Structured snapshot of a laid-out document | |
| | `pagerun` | Live interaction: events, focus, selection, editing, forms, scrolling, drag and drop, observers. Knows nothing about windows or the operating system | |

Two areas cross layers and are split along them:

- **Animation.** Parsing `@keyframes` and `transition` is in `cssparse`; the maths of blending one value into another is in `cssstyle`. The running part (clocks, timelines, play and pause, events, the Web Animations API) needs the box tree, so it is its own optional crate, `animtimeline`. A program that renders still pages can leave it out.
- **Scrolling.** Scroll offsets and limits are state of the box tree (`rendertree`), drawing scrollbars is painting (`paintcompose`), and responding to wheel and keyboard input is interaction (`pagerun`).

## Any renderer

Margen does not decide how a document reaches the screen. It offers three levels to take output from:

| Level | What you get | Crates |
|---|---|---|
| Geometry | The position and size of every box and line of text | `boxlayout` |
| Display list | A recorded list of drawing commands (rectangles, paths, text runs, images, clips, transforms), with no graphics backend | `paintcompose` into `paintlist` |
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

One consequence for the base: WebKit's event loop and timers currently run on GLib's main loop (`margen-wtf` compiles the GLib backend). For host-driven timing they need a backend in which the host runs pending work and is told when to call again. That is planned work (see the [roadmap](ROADMAP.md)).

## Web APIs in other languages

Margen has no JavaScript engine. Instead, the APIs that JavaScript sees (DOM, CSSOM, events, observers and the rest; the list is in the [README](../README.md#web-apis-in-any-language)) will be generated from WebKit's WebIDL files into a C ABI, and from there into language packages.

- **Source.** The `.idl` files under `webkit/Source/WebCore` define each interface exactly as browsers expose it. WebKit's IDL parser (`webkit/Source/WebCore/bindings/scripts/`) is kept; a new generator writes C instead of JavaScript bindings.
- **Shape.** Objects are opaque handles with explicit reference counting; attributes become getter and setter functions; callbacks (event listeners, observer callbacks) are function pointers with a user-data pointer; errors are returned, not thrown.
- **Per crate.** Each crate exports the interfaces it implements, so a program gets exactly the APIs of the crates it links.
- **Languages.** Rust wrappers come first, generated on top of the C ABI. Other languages bind the same C ABI.

The detailed design is not written yet; it is on the [roadmap](ROADMAP.md).

## Building

Each crate builds with Cargo on its own (`cargo test -p cssparse`). Compiling WebKit C++ is heavy, so day-to-day builds run remotely on [Depot](https://depot.dev) with a shared compiler cache: [`scripts/margen-build`](../scripts/margen-build) sends only `Cargo.*`, `.cargo/` and `crates/` and returns one result line per crate.

The original single CMake build of the whole stripped engine still exists ([`scripts/configure.sh`](../scripts/configure.sh), [`scripts/build.sh`](../scripts/build.sh)). It is the reference: the reference tests run against it, and the crates must reproduce its output before it can be retired.
