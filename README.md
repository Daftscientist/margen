# Margen

An HTML/CSS engine based on WebKit, for native UI and server-side use. It takes HTML, CSS and bundled assets and produces a structured snapshot of the laid-out document, raster images, and (later) display lists, SVG and PDF. No JavaScript engine, no networking.

**Status:** early. Phase 1 (stripping WebCore down and building the embedding API, snapshot and viewer) is in progress. Nothing here is released.

**Layers** (one native library with build profiles): Core (DOM, CSS, layout, snapshots), Graphics (painting, raster, export), Runtime (events, state, editing, host bridge), View (viewport, input adapter, presentation; optional shell).

**Layout:** `webkit/` is the fork (tag `webkitgtk-2.54.3-pristine` marks the untouched WebKitGTK 2.54.3 import); `docs/` holds the design (`docs/PROJECT.md`) and the current goal (`docs/PHASE1-GOAL.md`); `scripts/` has the build and test tooling.

**Build** (Linux): `scripts/preflight.sh`, then `scripts/configure.sh` and `scripts/build.sh`.

**License:** LGPL-2.1-or-later for Margen's own code; WebKit-derived files keep their own licences. See `LICENSE.md`, `NOTICE.md` and `docs/LICENSING.md`. WebKit is a trademark of Apple Inc.; Margen is not affiliated with or endorsed by Apple or the WebKit project.

## Demo viewer

`margen-view` (built when SDL2 is installed) is a small host over the public API:

```
build/htmlcss/bin/margen-view tests/samples/interactive.html
build/htmlcss/bin/margen-view --screenshot out.png --size 800x600 tests/samples/hello.html   # headless, no display
```

See `docs/API-PHASE1.md` for the API it is built on.

