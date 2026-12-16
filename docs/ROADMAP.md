# Roadmap

Where Margen is, what is being worked on, and what comes next. Updated as work lands. For how the pieces fit together, see [ARCHITECTURE.md](ARCHITECTURE.md).

*Last updated: 2026-12-16.*

## Where we are

The stripped engine (HTML and CSS only) is finished and passes its reference tests as one CMake build (last full verification: the end of Phase 1, 2026-11-25, commit a4f3408a; no current machine runs that build). It is now being split into crates, bottom-up.

| Crate | State |
|---|---|
| `margen-build`, `cssparse`, `htmlparse` | Build and pass their tests on their own |
| `margen-wtf` | Builds; has no tests of its own and is exercised by the `cssparse` and `htmlparse` tests |
| `domtree`, `markdom`, `svgdom` | Build; their test programs do not link yet. About 200 functions they call belong to crates that do not exist yet (resource loading, URLs and origins, geometry) |
| Everything else | Planned; plans in [`plans/`](plans/) for most (not yet for `webdata`, `webnames`, `margen-skia`, `animtimeline`) |

## Stages

Each stage is something a person can use. (They are numbered Stage 1 to 5 so they are not confused with the milestones M1 to M9 of Phase 1, which older documents and the test history refer to.)

| Stage | Name | What it means | Needs |
|---|---|---|---|
| Stage 1 | **DOM on its own** | Parse HTML into a DOM, query and change it, serialize it back, with no style or layout code linked | `gfxtypes`, `webdata`, `webnames`, `resload`, `textshape` (fonts); the DOM's five references to the page `Settings` object cut (see open questions); then `domtree`, `markdom`, `svgdom` linking |
| Stage 2 | **Computed styles** | Get the computed style of every element for given stylesheets and viewport | `cssstyle` |
| Stage 3 | **Layout** | Get the position and size of every box and text line | `rendertree`, `boxlayout`, `stylecompose` |
| Stage 4 | **Pixels** | Render HTML and CSS to an image from crates alone, matching the reference build | `paintlist`, `imgcodec`, `pixpaint`, `paintcompose`, `margen-skia` |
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
| vendor-stage | Generate crates' `native/` and run compile checks on Depot, so no local engine build is needed | In progress |
| rendertree-v0 | First `rendertree` crate: the box-tree contracts, with tests | Next |
| gfxtypes-skia-cut | Remove the Skia graphics library from the colour and geometry types, so they can stand alone | After vendor-stage |
| textshape-dead-edges | Remove font code's references to style and rendering | After vendor-stage |
| base-support | Move per-thread state, timers and text encoders from `cssparse` into `margen-wtf` | After vendor-stage |
| webdata-origin-cuts | Remove the security-origin code's references to the document | After vendor-stage |
| resload-phase-a | Remove resource loading's references to the document and the page | After vendor-stage |

After these: the `gfxtypes`, `webdata`, `webnames` and `textshape` crates, then `domtree`, `markdom` and `svgdom` link (Stage 1).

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
| The DOM reads five settings through the page `Settings` object, which belongs to `pagerun`, the top layer. How does `domtree` link without it? | Move the settings the DOM reads into a small settings value (or interface) that `domtree` declares and its user fills in; `pagerun` fills it from `Settings` |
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
- Delete the merged remote branches `rust-workspace` (now `main`) and `agent/workspace-plumbing` (merged as #66), so `main` really is the only long-lived branch.
- Move the planner output for dropped crates (`docs/plans/data/{hostbridge,margen,margen-tools,pageview}.json`) next to their plans in `docs/plans/superseded/`.
- Remove `upstream` from the `exclude` list in `Cargo.toml`; no such directory exists.
- Decide whether `scripts/render-transcript.sh` (a tool for session logs, not for the engine) stays in the repository.
