# stylecompose

**Keeps computed style and the render tree in step with the document: after a change, only what changed is restyled and rebuilt.**

[![Pipeline step 2 of 4: Style](https://img.shields.io/badge/pipeline-2_of_4_%C2%B7_Style-B6DE39?labelColor=181B17)](../../README.md)
[![Status: runs in the whole engine, not yet on its own](https://img.shields.io/badge/status-runs_in_the_whole_engine-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![C++](https://img.shields.io/badge/C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-owns)

Where it sits: Document › **Style** › Layout › Paint, between computed style ([`cssstyle`](../cssstyle/README.md)) and the tree of boxes ([`rendertree`](../rendertree/README.md)). See the [pipeline graphic](../../README.md) at the top of the main README.

A page is not styled once. A class is added, an attribute changes, text is typed, a rule is inserted into a style sheet, and the next thing the program asks is where an element is now. Restyling the whole page for every such change would be correct and far too slow. WebKit instead does three things, and this crate is the second and third:

1. **Invalidation** (in `cssstyle`) works out, from the selectors in the style sheets, which elements a change can affect, and marks them.
2. **The tree resolver** (`Style::TreeResolver`) walks the marked parts of the tree, resolves their style again and records what really changed in a `Style::Update`.
3. **The render tree updater** (`RenderTreeUpdater`) applies that update: it creates, restyles or destroys only the renderers the update names, including the boxes of `::before`, `::after`, list markers, quotes and counters.

The next read of geometry, such as `getBoundingClientRect()`, then lays out what became dirty and nothing else. This is what makes a `Window` live.

> **Not usable on its own yet.** The composer builds renderers. The renderer classes are in [`rendertree`](../rendertree/README.md) since rendertree v1, but that crate's own build compiles only its stage contract, not the renderers. Until it builds them, `cargo build -p stylecompose` compiles none of this crate's C++ and the crate has no Rust API. The code is built, linked and tested as part of the whole engine by the engine job, which every change must keep green ([docs/TESTING.md](../../docs/TESTING.md)). Without this crate, a program built from the crates gets style from `cssstyle` on demand and a fresh layout from `boxlayout` on every call, which is correct but not incremental.

## What it takes and gives

| Takes | Gives |
|---|---|
| A document in which something changed: an element, attribute, class or text; a style sheet or a rule; the viewport or another part of the environment | Computed styles brought up to date, for the affected elements only |
| The record of those style changes (`Style::Update`) | The render tree updated in place: renderers created, restyled or destroyed; generated content; `display: contents` and `display: none`; top-layer backdrops and view-transition boxes |
| A read that needs geometry (`getBoundingClientRect()`, `offsetWidth`, hit testing) | Style, the render tree and layout brought up to date first, in that order; layout is asked for through the render tree's stage contract |
| A style that depends on layout: container queries, anchor positioning | Style resolved, the tree laid out, and the dependent styles resolved again against the result (the style pipeline) |
| `getComputedStyle()` for an element that has a box | Used values where layout decides them: the pixel width of a `width: 50%` box, resolved grid tracks |

## What works today, and what is planned

**Works today, in the whole engine.** The engine job builds this crate's files with the rest of the engine and runs these checks:

| What | Checked by |
|---|---|
| A page stays live through the web's own API: after a change of class, attribute, `style` attribute, text, child list, style sheet rule (`insertRule`, `deleteRule`) or `<style>` text, the next `getBoundingClientRect()` gives the new geometry | `margen_stylecompose_plumbing` ¹ |
| Only what changed is redone: one changed element of 200 is the only one restyled and all 200 keep their renderers; a class that no rule reads starts no style pass; `display: none` removes one renderer; a class read by a descendant selector restyles the matching descendants, not their 197 siblings | `margen_stylecompose_plumbing` ¹ |
| A class, child or style sheet change invalidates through the selectors; container query, anchor and viewport dependencies are tracked | `margen_g4_p3_plumbing` |
| A change is resolved and applied in one step; the style update of a one-element change holds one element; `display: none` and `contents`, generated content, list markers, `::first-letter` and `::first-line`, top-layer backdrops and SVG boxes are rebuilt and removed as classes change | `margen_g4_p11_plumbing` |
| Style and layout are interleaved for size containers and anchored boxes; root changes (writing mode) reach the view | `margen_g4_p11_plumbing` |
| `getComputedStyle()` returns used values for boxes: percentages, grid tracks, transforms, logical shorthands | `margen_g4_p5_plumbing` |
| A style change starts CSS transitions and CSS animations, on elements and on pseudo-elements | `margen_g4_p9_plumbing` |
| The boxes of generated content (`::before`, `::after`, counters, quotes), of the other pseudo-elements and of list markers, and the values of `display`, render as their references do | The web-platform-tests area "Generated content and the box tree" (394 of 598 pass) and WebKit's own `fast/css-generated-content` and `fast/lists` (23 of 34 pass); a test that passes and stops passing fails the run |
| Pages render the same as before | The feature tests, the web-platform-tests subset and the LayoutTests reference tests, all of which build their render trees through this code |

¹ This crate's own engine test, [native/Source/Margen/stylecompose_plumbing.cpp](native/Source/Margen/stylecompose_plumbing.cpp).

**Works today, in this crate alone.** Only its boundary is tested ([tests/boundary.rs](tests/boundary.rs)): every file is recorded once, no crate below the composer includes it or names it, and the composer includes nothing but its own headers, headers of the crates it will depend on, and the 13 render tree, scrolling and editing headers that no crate owns yet ([unclaimed-headers.tsv](unclaimed-headers.tsv)). The list was 38 headers long before `rendertree` took the renderers.

**Planned:**

- **Building and linking on its own.** `rendertree` holds the renderer classes now, but its own build does not compile them yet: they still include 46 headers that no crate owns and 23 of the layout and paint crates ([docs/STUBS.md](../../docs/STUBS.md), "rendertree v1"). When it builds them, and the 13 headers this crate waits for have owners, this crate gets a build script like the other C++ crates, depends on `rendertree`, `animtimeline` and `cssstyle`, and installs itself as the document update driver in place of `cssstyle`'s renderer-free one.
- **Reached through the `Window`.** The composer is not an engine of its own in a window's `engines` list. A window that runs `Layout` needs a render tree kept in step with its document, so the [`margen`](../margen/README.md) crate, which is above every layer, depends on this one and registers the composer as that document's update driver; a window with `Style` only keeps `cssstyle`'s renderer-free driver. A change made through the web's API is then recorded, and the next `get_bounding_client_rect()` restyles, rebuilds and lays out only what it touched. This needs `Layout` on the `Window` too, which comes with `boxlayout` laying out renderers ([docs/plans/boxlayout.md](../../docs/plans/boxlayout.md), part 2).
- **Tests of its own in Rust**, through the `Window`: change a page, read its geometry, and count what the change restyled and rebuilt, as `margen_stylecompose_plumbing` does on the whole engine today.
- **Splitting the update driver.** `DocumentUpdateDriver.cpp` still holds view work next to the composing (hit testing, the caret from a point, event regions, scroll animations, page boxes). That half belongs to the planned `pagerun`.
- **Script tests of restyling.** The web-platform-tests and WebKit's own tests of restyling after a change are written in JavaScript, which Margen does not run; until a script engine can be plugged in, `margen_stylecompose_plumbing` covers that ground.

The precise limits are in [docs/STUBS.md](../../docs/STUBS.md) ("stylecompose"); the plan is in [docs/plans/stylecompose.md](../../docs/plans/stylecompose.md).

## Rust API

None yet. [src/lib.rs](src/lib.rs) holds the crate's description only. When the crate builds on its own, a program reaches it through the `Window` of the [`margen`](../margen/README.md) crate, as described under "Planned" above; the crate's own Rust API is the registration that `margen` calls and what tests need to count the work of an update.

## Crates it pulls in

None today: nothing of it is compiled by Cargo. Its C++ includes headers of [`rendertree`](../rendertree/README.md), [`animtimeline`](../animtimeline/README.md), [`cssstyle`](../cssstyle/README.md), [`svgdom`](../svgdom/README.md), [`markdom`](../markdom/README.md), [`domtree`](../domtree/README.md), [`htmlparse`](../htmlparse/README.md), [`cssparse`](../cssparse/README.md), [`textshape`](../support/textshape/README.md), [`resload`](../support/resload/README.md) and the internal crates below them, and those become its dependencies when it builds on its own. It does not include [`boxlayout`](../boxlayout/README.md): layout is reached through the render tree, so a program can compose style and boxes with a layout engine of its choice.

## Inside: the C++ it owns

15 `.cpp` files and 16 headers under `native/Source/WebCore/stylecompose/`, listed in [native/sources.txt](native/sources.txt), and the engine test under `native/Source/Margen/`:

| Files | What |
|---|---|
| `StyleTreeResolver`, `TreeResolutionState`, `StyleUpdate` | Tree style resolution: which elements to resolve, in what order, with which parent and previous style, and the record of what changed |
| `RenderTreeUpdater`, `RenderTreeUpdaterGeneratedContent`, `RenderTreeUpdaterViewTransition` | Applying a style update to the render tree, with the boxes of generated content and of view transitions |
| `StylePipeline`, `StylePipelineUpdate` | Running resolution and render tree updates together, with layout in between when a style depends on it |
| `StyleResolverInputsAdapter`, `StyleScopeInvalidationAdapter`, `StyleAnchorSessionAdapter`, `StyleResolutionSessionAssembly`, `G4StyleServices` | The render tree's answers to the questions `cssstyle` asks through its interfaces (sizes for queries, anchor boxes, what to invalidate), and their registration |
| `StyleUsedValueExtractor`, `StyleComputedStyleServices` | `getComputedStyle()` values that need a box |
| `DocumentUpdateDriver` | The document's entry points: update style, update layout, create and destroy the render tree |

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate; headers that belong to a lower crate are reached through that crate. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3: the tree resolver and the style update from `style/`, the render tree updater from `rendering/updating/`, the used-value extractor from `style/StyleExtractor`, and the rest added by Margen when the composer was separated from the layers below it.

## Build and test

```bash
cargo test -p stylecompose        # the boundary tests; compiles no C++
scripts/margen-engine             # the whole engine with this crate's code, and every check in the table above
```

Setup is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). `scripts/margen-engine` runs on a remote builder; see [docs/TESTING.md](../../docs/TESTING.md).

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
