# The cut

> **Historical record.** The files in this folder were written during the work and describe the tree as it was then: they name build-machine paths, the old branch `rust-workspace` (now `main`), and crates that were later dropped (`margen`, `pageview`, `hostbridge`, `margen-tools`). None of it is an instruction for current work; see [Where the remaining work is](#where-the-remaining-work-is).

This folder records how WebCore was taken apart into layers that can each be built on their own. That work is called **the cut** (newer documents, such as the [architecture](../ARCHITECTURE.md), call it *the split*). If you want to know why a crate owns the files it owns, or why a piece of engine code calls an interface instead of a concrete class, the answer is usually somewhere in here.

Most readers do not need this folder. For what Margen is, read the [README](../../README.md). For what is being built now, read the [roadmap](../ROADMAP.md) and the [crate plans](../plans/).

## What the cut is

WebCore was written as one program. Its layers (DOM, CSS, style, layout, paint, the page runtime) call each other in every direction. The DOM, for example, called into the render tree, and the render tree called into `Page`, the object that represents a browser tab. With dependencies like that, you cannot build the DOM without also building layout, painting and the page runtime.

The cut removes the dependencies that point the wrong way. The layers are put in an order, lowest first:

```
support < graphics types < paint vocabulary < text, images < raster
        < tokenizers < css model < resource cache < dom < style < render
        < style and paint compose < accessibility, snapshot < page runtime
```

A layer may use the layers below it, never the ones above. The full order is in [CUT-PLAN.md](../CUT-PLAN.md). [layers.txt](../layers.txt) is a related but different list: the directory layering that `scripts/dir-deps.py` uses to find wrong-way edges in the whole-engine build. It is not the crate order; that is the layer table in [ARCHITECTURE.md](../ARCHITECTURE.md#layers).

When lower code needs something from above (the DOM needs a renderer for an element, say), the dependency is turned around: the lower layer declares a small interface, and the upper layer implements it and registers itself. Sometimes the fix is simpler: a function moves to the layer that owns it.

One rule was kept throughout: no wrong-way dependency is written off as "too tangled". It is restructured until the measurements show the layer standing alone. CUT-PLAN calls this the Scope rule.

## Words you will see

The documents here were written during the work and use its shorthand. These are the common terms.

| Term | Meaning |
|---|---|
| Gate | One stage of the cut (G1 to G7), and also the check script that decides whether that stage is done (`scripts/g1-gate.sh` and so on) |
| Seam | One wrong-way call: a function in a lower layer that calls a function in a higher one |
| Closure | All the code a starting function pulls in when linked, followed transitively. A small closure means the layer really stands alone. Sizes are given in MB of machine code |
| Package | One unit of work inside a gate, done on its own branch and merged through a reviewed pull request. Named `P0`, `P1`, ... or by area (`A1`, `B2`) |
| P0 | The first package of each gate: it adds the interfaces and the gate tooling the other packages use |
| P0b | A commit inside a package that adds to a shared interface, kept separate so other packages can pick it up |
| Z | The closing package of a gate: removes temporary bridges and runs the final check |
| R | A relocation package: moves files into the directory of the layer that owns them |
| TU | Translation unit: one `.cpp` file as the compiler sees it |
| Lead | Whoever coordinated the gate: made the design decisions and merged packages |
| Parity oracle | The single CMake build of the whole engine. Every change had to keep its reference tests passing |
| `rust-workspace` | The branch this work was done on. It has since become `main`; older documents still name it |

## The gates

Each gate separates one layer from the layers above it. Status below is taken from the merge commits on `main` (`git log --oneline | grep 'Merge G'`), not from the document headers. Many design headers still say "Design only, 2026-12-01" because they were written before the work started and were not updated afterwards.

| Gate | What it separates | Crates it produces | Status |
|---|---|---|---|
| G1 | The page runtime (`Page`, frames, the loader, editor, event handling, accessibility cache) from everything below it. DOM, CSS, style and rendering reach the page only through small interfaces | none directly | **Done.** Closing packages Z-A to Z-D merged (last: #30). Its gate measured zero wrong-way calls into the page from dom, style, render and css. A few leftover value headers were handed to G2 |
| G2 | The CSS model (stylesheet, rule, selector and value parsing) from the DOM, the loader and everything above. Also the resource cache (`resload`) from the loading runtime | `cssparse`; `webnames` and `resload` planned | **Done.** Z (#55) and L (#58) merged: zero seams for both the CSS model and the resource cache. `cssparse` builds and passes its tests on its own |
| G3 | The DOM from style, rendering, SVG, animation and accessibility | `domtree`, `markdom`, `svgdom` | **Done as far as it can go.** Z2 merged (#61); its gate passes with zero seams. The three crates compile but their tests do not link yet, because some code they call belongs to crates that do not exist yet |
| G4 | Style resolution from the render tree. The glue that runs style and builds renderers moves to a compose layer above both | `cssstyle`, `stylecompose` | **Partly done.** P0 to P11b merged, except P12 (the crate). R (relocation) is unfinished and kept as tag `wip/g4-r`. Z not started |
| G5 | The render tree and layout from the page runtime and from paint backends | `rendertree`, `boxlayout` | **Partly done.** P0, A1, A2, V, B1, B2, B3 and B4 merged (last: #118 and #119). The inline, line layout, flex and later packages not started |
| G6 | Painting: a backend-free drawing vocabulary and display list, separate from the Skia raster | `gfxtypes`, `paintlist`, `pixpaint`, `textshape`, `imgcodec`, `margen-skia` | **Started.** Only P0 (interfaces and gate tooling, #25) merged |
| G7 | The top: the page runtime as its own layer, accessibility, snapshots, and proof that the reference tests pass through the crates | `pagerun`, `axtree`, `docshot`, `stylecompose`, `paintcompose` | **Started.** P0 (#24) and P0A (accessibility interfaces, #28) merged |

G7's design also lists `margen` (a facade crate), `pageview` and `hostbridge`. Those crates were dropped on 2026-12-16: there is no facade crate, and each crate defines its own small callback interface. Their plans are kept in [plans/superseded/](../plans/superseded/).

## What is in this folder

Each gate has the same kinds of file. `GN` below stands for the gate number.

| File | What it is |
|---|---|
| `GN-design.md` | The design for the gate: what was measured, every wrong-way dependency found, and how each one is cut. Later sections ("P0 deviations", "Z results", per-package deviations) record what actually happened |
| `GN-packages.md` | The work packages for the gate. Each section is a brief that was handed to whoever implemented it, with the files it owned and its acceptance checks |
| `GN-*-sources.txt`, `G5-native-*.sources` | Manifests: one source file per line, saying which crate owns which file of `webkit/Source/WebCore/`. The gate scripts read them. Some G5 and G7 manifests are marked as drafts |
| `*-ownership.tsv` | Which package owned which file during the gate, so two packages never edited the same file |
| `*-moves.tsv` | Old path and new path of every file a relocation package moved. Useful when an older document names a path that no longer exists |
| `G5-couplings.tsv`, `G3-svgdom-upper-headers.tsv`, `G4-transitional-entries.tsv` | Inventories: every wrong-way call or header found, with the package responsible for it |
| `G7-unlinked.txt`, `G4-p8-owned.txt`, `G4-p10-owned.txt` | Small lists used by one gate script or one package |
| [`g4/`](g4/), [`g5/`](g5/) | Per-package results and measurements for G4 and G5 (baselines, stage tables, owned-file lists) |
| [`evidence/`](evidence/) | Test pages that reproduced problems found while fuzzing during G3 |

A few records do not follow the pattern:

| File | What it is |
|---|---|
| [WORKFLOW.md](WORKFLOW.md) | How packages were run: one branch per package, a pull request, a review by a model from a different AI provider than the author, then a merge by the lead |
| [G1-data-headers.md](G1-data-headers.md) | Why each header that G1 allowed across a layer boundary holds only data |
| [G1-P3-review.md](G1-P3-review.md), [P6-verification.md](P6-verification.md), [P8-implementation.md](P8-implementation.md) | Review and verification records for individual G1 packages |
| [G2-P2-implementation.md](G2-P2-implementation.md), [G2-R-relocation.md](G2-R-relocation.md), [G2-resload-handoff.md](G2-resload-handoff.md) | Records for G2 packages: media query evaluation, the big file relocation, and how the resource cache reached zero seams |

The overall plan for the cut, including the measured starting point and the closing numbers for G1 to G3, is [CUT-PLAN.md](../CUT-PLAN.md) one level up.

## Where the remaining work is

The gate packages are no longer the plan for what is left. On 2026-12-16 the remaining work was re-planned per crate:

- [docs/plans/](../plans/) has one plan for each crate still to be built: what it will contain, which wrong-way dependencies still have to be cut, and its first task.
- [docs/ROADMAP.md](../ROADMAP.md) has the order they are built in and what is being worked on now.

The documents in this folder stay as the record of how the code got its current shape. They are not instructions for current work.

## Paths in these records after the source flip

On 2026-12-16 the crates became the source of their code (see [ARCHITECTURE.md](../ARCHITECTURE.md#how-code-reaches-a-crate)). Every file a crate held was removed from `webkit/`, and each file now exists in one crate only. So a `webkit/Source/...` path named in these records is often now at `crates/<crate>/native/Source/...` (same relative path); `crates/<crate>/native/PROVENANCE.tsv` lists every file a crate took over. No `webkit/` file was kept for the reference build: the CMake build and the gate scripts need the tree as it was before the flip (commit `dc60d8a6` or earlier).

The ownership tables here decided which crate holds a file when they named one. Where two existing crates held copies of the same file, it went to the lower crate in the order `margen-wtf` < `cssparse` < `htmlparse` < `domtree` < `markdom` < `svgdom` < `rendertree`, and the higher crate now depends on it for its headers (Cargo dependency and include roots; nothing extra is linked). PAL headers, like WTF, belong to the base crate `margen-wtf`. The cases where these rules, not a table, decided:

| Files | Now in | Previously in (as well) | Why |
|---|---|---|---|
| PAL headers (`pal/ExportMacros.h`, `pal/SessionID.h`, `pal/crypto/*`, `pal/system/SleepDisabler.h`, `pal/text/*`) | `margen-wtf` | `cssparse`, `htmlparse`, `domtree` | PAL is part of the base library. These were not duplicates (except `ExportMacros.h`), but sat in the first crate that needed them |
| `config.h`, the export macros, `QualifiedName.h`, `CommonAtomStrings.h`, `CSSTokenizerInputStream.h`, the generated `HTMLNames.h` | `cssparse` | `htmlparse` | `htmlparse` now depends on `cssparse` for these headers (until `webnames` takes the name tables) |
| `dom/Attribute.h`, `platform/text/SegmentedString.h` | `htmlparse` | `domtree` | `domtree` now depends on `htmlparse` for them |
| 74 SVG element, value and property headers under `svg/`, and the generated `SVGElementTypeHelpers.h` | `markdom` | `svgdom` | The HTML and XML tree builders name SVG elements; `svgdom` now depends on `markdom` for these headers. When the tree builders reach SVG elements through an interface, the headers can move to `svgdom` |
| `rendering/stage/LayoutAttachment.h`, `rendering/stage/RenderStageServices.h` | `svgdom` | `rendertree` | Owned by `rendertree` in [G5-ownership.tsv](G5-ownership.tsv), but `svgdom` still carries render-object headers that include them ([G3-svgdom-upper-headers.tsv](G3-svgdom-upper-headers.tsv)). `rendertree` depends on `svgdom` for them until those headers leave `svgdom` |

## Unfinished work kept as tags

Three packages were in progress when the old branches were cleaned up on 2026-12-16. They never merged. Each is kept as a git tag. `wip/g4-r` can be picked up by the crate that needs it; the other two were done again from a newer `main` and merged, so their tags are only a record.

| Tag | What it was | State |
|---|---|---|
| `wip/g4-r` | G4 R: moving style contracts, animation types and DOM bridges into their final directories, and removing the temporary compatibility entries left by earlier G4 packages | Not merged; to be picked up by `cssstyle` |
| `wip/g5-b3` | G5 B3: splitting block layout algorithms, floats and positioning out of the render-tree classes, behind layout and paint services | Redone and merged as [#118](g5/b3-results.md) |
| `wip/g5-b4` | G5 B4: one commit of wiring only (build entries, interface headers, empty source files) for the block-flow layout step. No implementation | Redone and merged as [#119](g5/b4-results.md) |

To look at one: `git log main..wip/g4-r`. The tags are based on an older `main` and will need rebasing or reapplying.
