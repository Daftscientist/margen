# Roadmap

Where Margen is, what is being worked on, and what comes next. Updated as work lands. For how the pieces fit together, see [ARCHITECTURE.md](ARCHITECTURE.md).

*Last updated: 2026-12-18.*

## Where we are

The stripped engine (HTML and CSS only) is finished and passes its reference tests as one CMake build (last full verification: the end of Phase 1, 2026-11-25, commit a4f3408a; no current machine runs that build). It is now being split into crates, bottom-up.

| Crate | State |
|---|---|
| `margen-build`, `margen-wtf`, `webnames`, `webdata`, `gfxtypes`, `resload`, `margen-skia`, `textshape` (values and font backend), `imgcodec`, `cssparse`, `htmlparse` | Build and pass their tests on their own |
| `rendertree` | v0: the contract between the render stages, with tests. The renderer classes are not in it yet |
| `docshot` | The snapshot format and codec, in pure Rust, with tests |
| `margen-abi`, `margen-bindgen` | The C ABI runtime and the WebIDL-to-C/C++/Rust generator, with tests. Not yet connected to the engine crates |
| `domtree`, `markdom`, `svgdom` | Build and pass their tests on their own (Stage 1, done 2026-12-17): the DOM runs on one engine thread, the crates register the DOM layers they own, and the SVG filter effects are built by the render layer ([plans/stage1-link.md](plans/stage1-link.md)) |
| `cssstyle` | First part (Stage 2): builds and passes its tests on its own. Computed values by property name for parsed documents with style sheets, a given screen (viewport, zoom, pixel ratio, colour scheme, print) and live CSSOM edits ([plans/cssstyle.md](plans/cssstyle.md)) |
| `boxlayout` | First part (Stage 3): builds and passes its tests on its own. Box geometry, text fragments and line boxes for parsed documents with style sheets and a given viewport, laid out without a render tree ([plans/boxlayout.md](plans/boxlayout.md)) |
| `animtimeline` | First part (Stage 5, ahead of the other Stage 5 crates because `stylecompose` follows it): builds and passes its tests on its own. CSS animations, CSS transitions and the Web Animations API (animations the host makes with `animate()`, their timing and keyframes, `advance(ms)`) on parsed documents, stepped by the host's time, without a render tree ([plans/animtimeline.md](plans/animtimeline.md)) |
| `paintlist` | First part (Stage 4): builds and passes its tests on its own. The drawing vocabulary (`GraphicsContext`, paths, gradients, images as handles) and the display list, recorded, dumped and replayed with no rasteriser; text shaped by `textshape` and images decoded by `imgcodec` record into it ([plans/paintlist.md](plans/paintlist.md)) |
| `pixpaint` | First part (Stage 4): builds and passes its tests on its own. The Skia paint backend: display lists replayed into a raster surface and drawing straight into it, checked pixel by pixel (rectangles, paths, gradients, transforms, clips, decoded images, Ahem text); text runs are painted by `textshape`, which now holds the text drawing code ([plans/pixpaint.md](plans/pixpaint.md)) |
| `boxpaint` | First part (Stage 4, 2026-12-21): builds and passes its tests on its own. A new box painter in safe Rust (`core` and `alloc`, no dependencies): boxes with their geometry and painting style in, drawing commands in CSS painting order out. [`examples/html-to-png`](../examples/html-to-png/README.md) joins it to `boxlayout`, `paintlist` and `pixpaint`: the first path from an HTML string to a PNG, tested against reference pictures |
| Everything else | Planned (`stylecompose`, `paintcompose`, `axtree`, `pagerun`); each has a plan in [`plans/`](plans/) |
| `stylecompose` | Not a crate yet: it builds and updates renderers, so it follows `rendertree` with renderers. Its second set of boundary cuts is done (2026-12-18); the order of the work before it is in [plans/stylecompose.md](plans/stylecompose.md) |

So 25 crates exist. Preparation ("prep") work, which cuts the wrong-direction dependencies out of the old code before a crate takes it over, has merged for `pixpaint`, `stylecompose`, `paintcompose`, `cssstyle`, `imgcodec`, `webdata`, `textshape`, `resload`, `paintlist`, `animtimeline`, `pagerun`, `boxlayout`, `gfxtypes` and `axtree`.

## Stages

Each stage is something a person can use. (They are numbered Stage 1 to 5 so they are not confused with the milestones M1 to M9 of Phase 1, which older documents and the test history refer to.)

| Stage | Name | What it means | Needs |
|---|---|---|---|
| Stage 1 | **DOM on its own** | Parse HTML into a DOM, query and change it, serialize it back, with no style or layout code linked | Done (2026-12-17). `gfxtypes`, `webdata`, `webnames`, `resload`, `imgcodec` and `textshape`; the `domtree`, `markdom` and `svgdom` test programs link and pass ([plans/stage1-link.md](plans/stage1-link.md)) |
| Stage 2 | **Computed styles** | Get the computed style of every element for given stylesheets and viewport | First part done (2026-12-17): `cssstyle` builds and its tests pass (display, colours, font sizes and families, relative and viewport units, inheritance, the cascade, pseudo-classes, media queries on the width, custom properties). The rest is in [plans/cssstyle.md](plans/cssstyle.md) |
| Stage 3 | **Layout** | Get the position and size of every box and text line | First part done (2026-12-18): `boxlayout` builds and its tests pass, laying out documents without a render tree (block layout with margin collapsing, padding, borders and widths; inline layout with line breaking, measured with the Ahem font; floats and clearance). The rest needs `rendertree` with renderers and `stylecompose`, and is in [plans/boxlayout.md](plans/boxlayout.md). `rendertree` with renderers comes first; its prerequisites are listed in [plans/stylecompose.md](plans/stylecompose.md) |
| Stage 4 | **Pixels** | Render HTML and CSS to an image from crates alone, matching the reference build | First path done (2026-12-21): simple pages (blocks, text, floats, borders, positioned boxes) render from HTML to PNG through `boxlayout`, `boxpaint`, `paintlist` and `pixpaint` ([`examples/html-to-png`](../examples/html-to-png/README.md)); what it cannot do yet is in [STUBS.md](STUBS.md), "First pixels". Matching the reference build on every page needs `paintcompose`, and layout for tables, flex, grid and images |
| Stage 5 | **Interactive** | Events, focus, selection, editing, scrolling, observers, accessibility | `pagerun`, `axtree`, `animtimeline` |

Bindings run alongside, starting once Stage 1 lands:

| # | Bindings step |
|---|---|
| B1 | Design of the IDL-to-C generator (handles, lifetime, callbacks, errors) |
| B2 | DOM and Mutation Observer API from `domtree` / `markdom`, with Rust wrappers |
| B3 | CSSOM and CSSOM View |
| B4 | Events, Pointer Events, Selection, Resize and Intersection Observer, Drag and Drop |
| B5 | Accessibility, Web Animations; first non-Rust language |

When Stage 4 passes the reference tests, the single CMake build is retired.

## Current work

Work is done in small work items, each on its own branch with an independent review before it merges into `main`. (Older documents call a work item a "package"; it has nothing to do with a Cargo package.) The full list with acceptance criteria is in the [wave 1 work list](plans/wave1-packages.md).

| Work item | What | State |
|---|---|---|
| workspace-plumbing | Cargo workspace takes every crate in `crates/`; include paths pass through dependency chains; the one-owner check | Merged (#66) |
| rendertree-v0 | First `rendertree` crate: the box-tree contracts, with tests | Merged (#68) |
| docshot, margen-abi, margen-bindgen, language bindings | Snapshot format and codec; the C ABI runtime; the generator; packages for five languages | Merged (#69, #70, #72, #84) |
| source flip | The crates become the source of truth: each file lives once, in its owning crate | Merged (#71) |
| base-support, run loop | Per-thread state, timers, logging and text codecs move into `margen-wtf`; a run loop the host drives, with observers | Merged (#76, #77, #87) |
| vendor stage | `scripts/margen-vendor` becomes a syntax checker on Depot; regeneration is retired | Merged (#85) |
| Prep work | Cut the wrong-direction dependencies for `pixpaint`, `stylecompose`, `paintcompose`, `cssstyle`, `imgcodec`, `webdata`, `textshape`, `resload`, `paintlist`, `animtimeline`, `pagerun`, `boxlayout`, `gfxtypes`, `axtree`; the page `Settings` object is split | Merged (#73 to #96) |
| webnames, webdata, gfxtypes | The name tables, web value types and graphics value types crates | Merged (#86, #94, #95) |
| Strings and locales | User-visible strings, numbers, dates and locales through host providers, with built-in defaults | Merged (#99) |
| resload | Resource cache and fetch callback crate | Merged (#98) |
| textshape, imgcodec, margen-skia | Font values, then the font backend; image decoding; Skia built once for the crates | Merged (#100, #104; #101; #102) |
| Stage 1 | The DOM crates' last undefined symbols resolved; `CachedImage` moves into `resload`; the DOM test programs link and pass | Merged (#103, #105, #106) |

Stage 1 is done. The next crates follow the stages below: `cssstyle` (Stage 2), `boxlayout` and `stylecompose` (Stage 3), `paintlist`, `pixpaint` and `paintcompose` (Stage 4), `pagerun`, `axtree` and `animtimeline` (Stage 5). The order inside a stage is decided as the previous crates land. `animtimeline` came early (2026-12-18), because the style composer calls into it and so follows it. `stylecompose` waits for `rendertree` with renderers, which needs `paintlist` and a decision on how renderers reach layout and painting (2026-12-18, [DECISIONS.md](DECISIONS.md)).

## Decisions

Recorded in full in [DECISIONS.md](DECISIONS.md). The ones that shape the plan:

- **The crates are the API.** No facade crate and no engine-wide host interface; each crate defines its own small callback interface. (2026-12-16)
- **Web APIs are generated from WebIDL into a C ABI**, with the same names and behaviour as in JavaScript, per crate. (2026-11-19, restated 2026-12-16)
- **Animation** is its own optional crate, `animtimeline`, between style and rendering. (2026-12-16)
- **Scrolling** is split: state in `rendertree`, scrollbar drawing in `paintcompose`, input handling in `pagerun`. (2026-12-16)
- **Shared base.** Per-thread state, timers and text encoders join `margen-wtf` rather than a separate crate. (2026-12-16)
- **The crates are the source of truth.** Each file lives once, in its owning crate; `webkit/` shrinks. (2026-12-16)
- **Windows and platforms stay outside the crates.** `pagerun` and `axtree` know nothing about windows, event loops or the operating system; host adapters (native window, embedded, remote, headless) supply input, time and platform services. (2026-12-16)
- **Builds run on Depot**; the old dedicated build machine is no longer used. (2026-12-16)
- **The vendor stage is a syntax checker**, not a regenerator. (2026-12-17)

## Open questions

| Question | Proposed answer |
|---|---|
| `docshot` needs the FlatBuffers headers to capture a snapshot from a live document. Add a pinned copy of v2.0.8 (Apache-2.0) to `webkit/Source/ThirdParty/`? | Yes, with its checksum recorded |

Settled since the last update: which PNG encoder writes test images (2026-12-21, [DECISIONS.md](DECISIONS.md) "First pixels": a small writer in the example, with no dependency; tests compare decoded pixels, not file bytes), how a host drives the run loop (#76, #87: the host calls "run pending work"; see [ARCHITECTURE.md](ARCHITECTURE.md#hosts-windows-and-platforms-stay-outside)) and how the DOM reads page settings (#79: a page-less settings value the DOM declares and `pagerun` fills in).

## Unfinished earlier work

Three pieces of work from before the crate plans never merged. They are kept as git tags and will be picked up by the crate they belong to:

| Tag | What it was | Picked up by |
|---|---|---|
| `wip/g4-r` | Moving style code into its final place and removing temporary bridges | `cssstyle` |
| `wip/g5-b3` | Separating render-tree code from layout and paint code | `rendertree` / `boxlayout` |
| `wip/g5-b4` | Wiring for the next render-tree step | `rendertree` |

## Housekeeping

- Move the Phase 1 and strip-era documents into `docs/history/`. (The vendored files that linked to them are gone since the source flip, so nothing blocks this any more.)
- Reorganize `scripts/` into folders; the retired tools are already removed. See the candidates list in [scripts/README.md](../scripts/README.md#candidates-to-retire).
- Retire the old dedicated build container.
- Delete the merged remote branches `rust-workspace` (now `main`) and `agent/workspace-plumbing` (merged as #66), so `main` really is the only long-lived branch.
- Move the planner output for dropped crates (`docs/plans/data/{hostbridge,margen,margen-tools,pageview}.json`) next to their plans in `docs/plans/superseded/`.
- Remove `upstream` from the `exclude` list in `Cargo.toml`; no such directory exists.
- Decide whether `scripts/render-transcript.sh` (a tool for session logs, not for the engine) stays in the repository.
