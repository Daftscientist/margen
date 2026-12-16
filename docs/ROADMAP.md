# Roadmap

Where Margen is, what is being worked on, and what comes next. Updated as work lands. For how the pieces fit together, see [ARCHITECTURE.md](ARCHITECTURE.md).

*Last updated: 2026-12-16.*

## Where we are

The stripped engine (HTML and CSS only) is finished and passes its reference tests as one CMake build. It is now being split into crates, bottom-up.

| Crate | State |
|---|---|
| `margen-build`, `margen-wtf`, `cssparse`, `htmlparse` | Build and pass their tests on their own |
| `domtree`, `markdom`, `svgdom` | Build; their test programs do not link yet. About 200 functions they call belong to crates that do not exist yet (resource loading, URLs and origins, geometry) |
| Everything else | Planned; one plan per crate in [`plans/`](plans/) |

## Milestones

Each milestone is something a person can use.

| # | Milestone | What it means | Needs |
|---|---|---|---|
| M1 | **DOM on its own** | Parse HTML into a DOM, query and change it, serialize it back, with no style or layout code linked | `gfxtypes`, `webdata`, `webnames`, `resload`; `domtree`, `markdom`, `svgdom` linking |
| M2 | **Computed styles** | Get the computed style of every element for given stylesheets and viewport | `cssstyle` (+ `textshape` for fonts) |
| M3 | **Layout** | Get the position and size of every box and text line | `rendertree`, `boxlayout`, `stylecompose` |
| M4 | **Pixels** | Render HTML and CSS to an image from crates alone, matching the reference build | `paintlist`, `imgcodec`, `pixpaint`, `paintcompose`, `margen-skia` |
| M5 | **Interactive** | Events, focus, selection, editing, scrolling, observers, accessibility | `pagerun`, `axtree`, `animtimeline` |

Bindings run alongside, starting once M1 lands:

| # | Bindings milestone |
|---|---|
| B1 | Design of the IDL-to-C generator (handles, lifetime, callbacks, errors) |
| B2 | DOM and Mutation Observer API from `domtree` / `markdom`, with Rust wrappers |
| B3 | CSSOM and CSSOM View |
| B4 | Events, Pointer Events, Selection, Resize and Intersection Observer, Drag and Drop |
| B5 | Accessibility, Web Animations; first non-Rust language |

When M4 passes the reference tests, the single CMake build is retired.

## Current work

Work is done in small packages, each on its own branch with an independent review before it merges into `main`. The full package list with acceptance criteria is in [wave 1 package list](plans/wave1-packages.md).

| Package | What | State |
|---|---|---|
| workspace-plumbing | Cargo workspace takes every crate in `crates/`; include paths pass through dependency chains; the one-owner check | Merged (#66) |
| vendor-stage | Generate crates' `native/` and run compile checks on Depot, so no local engine build is needed | In progress |
| rendertree-v0 | First `rendertree` crate: the box-tree contracts, with tests | Next |
| gfxtypes-skia-cut | Remove the Skia graphics library from the colour and geometry types, so they can stand alone | After vendor-stage |
| textshape-dead-edges | Remove font code's references to style and rendering | After vendor-stage |
| base-support | Move per-thread state, timers and text encoders from `cssparse` into `margen-wtf` | After vendor-stage |
| webdata-origin-cuts | Remove the security-origin code's references to the document | After vendor-stage |
| resload-phase-a | Remove resource loading's references to the document and the page | After vendor-stage |

After these: the `gfxtypes`, `webdata` and `webnames` crates, then `domtree`, `markdom` and `svgdom` link (M1).

## Decisions

Recorded in full in [DECISIONS.md](DECISIONS.md). The ones that shape the plan:

- **The crates are the API.** No facade crate and no engine-wide host interface; each crate defines its own small callback interface. (2026-12-16)
- **Web APIs are generated from WebIDL into a C ABI**, with the same names and behaviour as in JavaScript, per crate. (2026-11-19, restated 2026-12-16)
- **Animation** is its own optional crate, `animtimeline`, between style and rendering. (2026-12-16)
- **Scrolling** is split: state in `rendertree`, scrollbar drawing in `paintcompose`, input handling in `pagerun`. (2026-12-16)
- **Shared base.** Per-thread state, timers and text encoders join `margen-wtf` rather than a separate crate. (2026-12-16)
- **Windows and platforms stay outside the crates.** `pagerun` and `axtree` know nothing about windows, event loops or the operating system; host adapters (native window, embedded, remote, headless) supply input, time and platform services. (2026-12-16)
- **Builds run on Depot**; the old dedicated build machine is no longer used. (2026-12-16)

## Open questions

| Question | Proposed answer |
|---|---|
| `docshot` needs the FlatBuffers headers. Add a pinned copy of v2.0.8 (Apache-2.0) to `webkit/Source/ThirdParty/`? | Yes, with its checksum recorded |
| WebKit's event loop and timers run on GLib's main loop. How does a host drive them? | A host-driven backend in `margen-wtf`: the host calls "run pending work" and is told the next wake-up time; GLib becomes one adapter |
| Which PNG encoder for test images? | The Rust `png` crate; compare decoded pixels, not file bytes |

## Unfinished earlier work

Three pieces of work from before the crate plans never merged. They are kept as git tags and will be picked up by the crate they belong to:

| Tag | What it was | Picked up by |
|---|---|---|
| `wip/g4-r` | Moving style code into its final place and removing temporary bridges | `cssstyle` |
| `wip/g5-b3` | Separating render-tree code from layout and paint code | `rendertree` / `boxlayout` |
| `wip/g5-b4` | Wiring for the next render-tree step | `rendertree` |

## Housekeeping

- Move the Phase 1 and strip-era documents into `docs/history/` once vendor-stage can regenerate the three vendored files that link to them.
- Reorganize `scripts/` into folders once vendor-stage has merged (it edits several scripts).
- Retire the old dedicated build container.
