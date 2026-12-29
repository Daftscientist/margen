# stylecompose

**Keeps computed style and the render tree in step with the document: after a change, only what changed is restyled and rebuilt.**

[![Pipeline step 2 of 4: Style](https://img.shields.io/badge/pipeline-2_of_4_%C2%B7_Style-B6DE39?labelColor=181B17)](../../README.md)
[![Status: works on its own, without layout](https://img.shields.io/badge/status-works_on_its_own%2C_without_layout-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![C++](https://img.shields.io/badge/C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-owns)

Where it sits: Document › **Style** › Layout › Paint, between computed style ([`cssstyle`](../cssstyle/README.md)) and the tree of boxes ([`rendertree`](../rendertree/README.md)). The main README shows [the four parts](../../README.md#use-all-of-it-or-one-part).

A page is not styled once. A class is added, an attribute changes, text is typed, a rule is inserted into a style sheet, and the next thing the program asks is where an element is now. Restyling the whole page for every such change would be correct and far too slow. WebKit instead does three things, and this crate is the second and third:

1. **Invalidation** (in `cssstyle`) works out, from the selectors in the style sheets, which elements a change can affect, and marks them.
2. **The tree resolver** (`Style::TreeResolver`) walks the marked parts of the tree, resolves their style again and records what really changed in a `Style::Update`.
3. **The render tree updater** (`RenderTreeUpdater`) applies that update: it creates, restyles or destroys only the renderers the update names, including the boxes of `::before`, `::after`, list markers, quotes and counters.

The next read of geometry, such as `getBoundingClientRect()`, then lays out what became dirty and nothing else. This is what makes a `Window` live.

> **Works on its own since 2026-12-22, for style and boxes.** `cargo build -p stylecompose` compiles all of its C++, and [`Composer`](#rust-api) keeps the styles and the render tree of a document up to date from Rust. It does not lay out: the renderers have styles, not sizes. The `Window` of the [`margen`](../margen/README.md) crate does not use it yet. In the whole engine it runs with layout.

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
| The boxes of generated content (`::before`, `::after`, counters, quotes), of the other pseudo-elements and of list markers, and the values of `display`, render as their references do | The web-platform-tests of `css/css-content`, `css/css-pseudo`, `css/css-lists`, `css/css-display`, `css/CSS2/generated-content` and `css/CSS2/lists`, and WebKit's own `fast/css-generated-content` and `fast/lists` (23 of 34 pass); a test that passes and stops passing fails the run |
| Pages render the same as before | The feature tests, the web-platform-tests subset and the LayoutTests reference tests, all of which build their render trees through this code |

¹ This crate's own engine test, [native/Source/Margen/stylecompose_plumbing.cpp](native/Source/Margen/stylecompose_plumbing.cpp).

**Works today, in this crate alone** (`cargo test -p stylecompose`, with only the crates below it):

| What | Checked by |
|---|---|
| Only what a change touches is redone. On a list of 200 items, one changed class resolves one style and makes no renderer; a class no rule reads does nothing; `display: none` and back rebuilds one item; a descendant selector restyles its matches; an inherited property restyles every descendant in place; changed text resolves no style; a new `<style>` element restyles what its rules match; a new viewport, or a rule added to an existing style sheet, restyles the whole document, in place. Running transitions and animations reach the renderers as the host moves the document's time | [tests/update.rs](tests/update.rs), which counts styles resolved and renderers made |
| An updated tree is the tree a new document gets: 30 changes of one attribute (generated content, counters, quotes, `details`, form controls, lists, tables, `display: contents`, SVG `use`, `:has()`, columns) | [tests/parity.rs](tests/parity.rs) |
| The same after random edits, compared after every step. 91 of 93 of WebKit's own test pages stay the same as a new document for 12 steps. Of long series of 40 steps, 88 of 99 do with blocks and inlines, 84 of 100 with lists, tables, columns and controls, and 69 of 100 with `::first-letter` too. The others are listed one by one in the test, which fails when the list changes; their causes are in [docs/STUBS.md](../../docs/STUBS.md) | [tests/parity.rs](tests/parity.rs) |
| The boundary: every file is recorded once, no crate below the composer includes or names it, and it includes only its own headers and headers of the crates it depends on | [tests/boundary.rs](tests/boundary.rs) |

The random edits compare what shows ([tests/shown/mod.rs](tests/shown/mod.rs)). An update can leave traces of an earlier state in the tree that change nothing on the page. These are left out of the comparison, and nothing else is:

- an anonymous block that is alone in its container. An anonymous block that has a block or another anonymous block beside it is compared, and so is every other anonymous box: table parts, flex and grid items, ruby and columns;
- whether a floating or absolutely positioned box is just before an anonymous block or first in it. One that comes after content is compared where it is;
- collapsible white space at the start or end of a line. White space between two texts, inline boxes, images, controls or inline blocks is compared, and so is white space that `white-space` preserves;
- whether a text is a text fragment. What the text says is compared.

**Not in this crate alone**, because each needs layout: size container queries (`@container (width > 1px)` never matches) and anchor positioning. `getComputedStyle()` gives computed values from `cssstyle`, not used values such as the pixel width of a `width: 50%` box.

**Planned:**

- **Reached through the `Window`.** The composer is not an engine of its own in a window's `engines` list. A window that runs `Layout` needs a render tree kept in step with its document, so the [`margen`](../margen/README.md) crate, which is above every layer, will depend on this one and attach the composer to that document; a window with `Style` only keeps `cssstyle`'s renderer-free driver. A change made through the web's API is then recorded, and the next `get_bounding_client_rect()` restyles, rebuilds and lays out only what it touched. This comes when the window's `Layout` engine, which lays out without a render tree today, moves to the render tree ([docs/plans/boxlayout.md](../../docs/plans/boxlayout.md)).
- **Splitting the update driver.** `DocumentUpdateDriver.cpp` still holds view work next to the composing (hit testing, the caret from a point, event regions, scroll animations, page boxes). That half belongs to the planned `pagerun`.
- **Script tests of restyling.** The web-platform-tests and WebKit's own tests of restyling after a change are written in JavaScript, which Margen does not run; until a script engine can be plugged in, `margen_stylecompose_plumbing` and this crate's Rust tests cover that ground.

The precise limits are in [docs/STUBS.md](../../docs/STUBS.md) ("stylecompose part 2"); the plan is in [docs/plans/stylecompose.md](../../docs/plans/stylecompose.md).

## Rust API

```rust
use domtree::Document;
use stylecompose::Composer;

let doc = Document::new("http://example.test/");
cssstyle::set_viewport(&doc, 800, 600);
markdom::parse_html_document(&doc, "<!DOCTYPE html><style>.new::before { content: 'New: ' }</style><p>One</p><p>Two</p>").unwrap();

// Resolves every style and builds the render tree.
let composer = Composer::attach(&doc).unwrap();

// Change the document in any way, then update.
let two = doc.node().query_selector("p:nth-of-type(2)").unwrap().unwrap();
two.set_attribute("class", "new").unwrap();
let work = composer.update();

// One style was resolved: the changed paragraph's. The first paragraph was left alone.
assert_eq!(work.elements_resolved, 1);
assert!(composer.outline().contains("p::before"));
```

| Call | What it does |
|---|---|
| `Composer::attach(&document)` | Resolves every style and builds the tree. The document needs a viewport (`cssstyle::set_viewport`) and must not have a render tree. Dropping the composer destroys the tree; the document stays |
| `update()` | Brings styles and tree up to date and returns the `Work` it took: passes, styles resolved, renderers made. All zero when nothing had changed |
| `initial_work()` | The work of building the tree, to compare an update with |
| `root()`, `renderer(&node)`, `outline()` | The tree, as [`rendertree`](../rendertree/README.md)'s `Renderer` handles or as text |

Use [`rendertree`](../rendertree/README.md)'s `RenderTree` for a document that is built once: it needs fewer crates, and its own `update()` resolves every style again to find what changed.

A document without a composer keeps `cssstyle`'s way: its styles are resolved when they are read.

## Crates it pulls in

[`rendertree`](../rendertree/README.md), [`animtimeline`](../animtimeline/README.md) (a style change can start transitions and animations), [`cssstyle`](../cssstyle/README.md), [`svgdom`](../svgdom/README.md), [`markdom`](../markdom/README.md), [`domtree`](../domtree/README.md), [`cssparse`](../cssparse/README.md), [`fontcore`](../support/fontcore/README.md), [`resload`](../support/resload/README.md), and what those need. It does not pull in [`boxlayout`](../boxlayout/README.md), painting or a graphics library: layout is reached through the render tree, so a program can compose style and boxes with a layout engine of its choice.

## Inside: the C++ it owns

16 `.cpp` files and 17 headers under `native/Source/WebCore/stylecompose/`, listed in [native/sources.txt](native/sources.txt), and the engine test under `native/Source/Margen/`:

| Files | What |
|---|---|
| `StyleTreeResolver`, `TreeResolutionState`, `StyleUpdate` | Tree style resolution: which elements to resolve, in what order, with which parent and previous style, and the record of what changed |
| `RenderTreeUpdater`, `RenderTreeUpdaterGeneratedContent`, `RenderTreeUpdaterViewTransition` | Applying a style update to the render tree, with the boxes of generated content and of view transitions |
| `StylePipeline`, `StylePipelineUpdate` | Running resolution and render tree updates together, with layout in between when a style depends on it |
| `StyleResolverInputsAdapter`, `StyleScopeInvalidationAdapter`, `StyleAnchorSessionAdapter`, `StyleQueryFactsAdapter`, `StyleResolutionSessionAssembly`, `G4StyleServices` | The render tree's answers to the questions `cssstyle` asks through its interfaces (sizes for queries, anchor boxes, what to invalidate), and their registration |
| `StyleUsedValueExtractor`, `StyleComputedStyleServices` | `getComputedStyle()` values that need a box |
| `DocumentUpdateDriver` | The document's entry points: update style, update layout, create and destroy the render tree |

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate; headers that belong to a lower crate are reached through that crate. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3: the tree resolver and the style update from `style/`, the render tree updater from `rendering/updating/`, the used-value extractor from `style/StyleExtractor`, and the rest added by Margen when the composer was separated from the layers below it.

## Build and test

```bash
cargo test -p stylecompose        # compiles this crate's C++ and the crates below it, and runs the tests above
scripts/margen-build stylecompose # the same on a remote builder
scripts/margen-engine             # the whole engine with this crate's code, and every check in the first table above
```

Setup is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). The scripts run on a remote builder; see [docs/TESTING.md](../../docs/TESTING.md).

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
