# Crate plans

One plan per crate that is built or still to be built, written on 2026-12-16 and 2026-12-17 after reading the tree. Crates that already exist are marked; their plans stay as the record of how each was scoped. Each plan says what the crate will contain, which wrong-direction dependencies have to be cut first, what it waits for, and its first task. The order they are built in, and what is happening now, is in the [roadmap](../ROADMAP.md).

**Read the steps with the source flip in mind.** Several plans were written before 2026-12-16 and tell you to run `scripts/vendor-crates.sh`, `extract-native.py`, or to write `scripts/native/<crate>.sources` and `.flags`. Those tools are retired. Now a crate takes its files with `git mv` from `webkit/` or another crate into its own `native/Source/...` and lists its `.cpp` files in `native/sources.txt` (see [ARCHITECTURE.md](../ARCHITECTURE.md#how-code-reaches-a-crate)). The analysis in each plan (what to cut, in what order) still stands; only the mechanics changed.

**Depot.** Builds ran on Depot, a paid service, when these plans were written, and some still name it. They run on GitHub's runners now ([BUILDING.md](../BUILDING.md)). The `.depot/` folder kept its name and holds the build images.

Listed bottom to top, in the order of the [layer table](../ARCHITECTURE.md#layers).

| Crate | What it is or will be |
|---|---|
| [`gfxtypes`](gfxtypes.md) | Exists. Geometry, colours, colour spaces and transforms, with no graphics backend |
| [`webdata`](webdata.md) | Exists. URLs, origins, MIME types, HTTP values and text decoding |
| [`resload`](resload.md) | Exists. Requests and responses, HTTP cache rules and the memory cache of loaded resources, filled through a fetch callback |
| [`margen-skia`](margen-skia.md) | Exists. The Skia graphics library, built once for the crates that draw or measure text |
| [`paintlist`](paintlist.md) | Exists (first part). A drawing vocabulary and display list, with no backend |
| [`textshape`](textshape.md) | Exists. Fonts, font matching and text shaping, with the font backend on `margen-skia` |
| [`imgcodec`](imgcodec.md) | Exists. Image decoding to plain pixels |
| [`pixpaint`](pixpaint.md) | Exists (first part). Turns a display list into pixels with Skia |
| [`cssstyle`](cssstyle.md) | Exists; complete, [except what needs a laid-out page](cssstyle-complete.md). Selector matching, the cascade and computed style |
| [`animtimeline`](animtimeline.md) | Exists (first part). CSS animations, transitions and the Web Animations timeline (optional) |
| [`rendertree`](rendertree.md) | Exists. The tree of boxes built from DOM and style; built, walked and updated on its own |
| [`boxlayout`](boxlayout.md) | Exists. Layout: block, inline, flex, grid, tables, columns, text lines. A `Window` does not use all of it yet |
| [`stylecompose`](stylecompose.md) | Exists. Keeps style and the box tree in step as the document changes |
| [`paintcompose`](paintcompose.md) | Exists (owns the painters; built with the whole engine). Paints a laid-out document into a display list |
| [`axtree`](axtree.md) | Exists. The accessibility tree, for a host's platform bridge (AT-SPI and so on; the bridges themselves are host adapters, not part of the crate) |
| [`docshot`](docshot.md) | Exists. Structured snapshot of a laid-out document (format and codec so far) |
| [`pagerun`](pagerun.md) | Live interaction: events, focus, selection, editing, scrolling, observers |

Crates that exist without a plan here: `margen-build`, `margen-wtf`, `webnames` (its decision is in [DECISIONS.md](../DECISIONS.md)), `cssparse`, `htmlparse`, `domtree`, `markdom`, `margen-abi`, `margen-bindgen`, `margen-docgen`, `engine-tests`, `fontvalues`, `fontcore`, `margen` (the `Window` and `libmargen`; not the crate of the same name in the superseded plans), `webleaf` and `leaf-compare` (their decision is the leaf libraries entry of 2026-12-21), `margen-platform` and the hosts `margen-host-std` and `margen-host-test` (the platforms entry of 2026-12-21), `loader` and `load-files` (the loader entries), `margen-fonts` ([FONTS.md](../FONTS.md)), and `boxpaint`, which is new code written from the CSS specifications (the first pixels entry of 2026-12-21; it is the first part of what `paintcompose` will do with WebKit's own painters).

Also here:

- [cssstyle-complete.md](cssstyle-complete.md): every limit that `cssstyle` had, and what became of it.
- [document-crates.md](document-crates.md): every limit that `htmlparse`, `markdom`, `domtree` and `cssparse` had, and what became of it.
- [stage1-link.md](stage1-link.md): how the DOM crates (`domtree`, `markdom`, `svgdom`) were made to link and pass their tests (Stage 1, done 2026-12-17).
- [host-strings-locale.md](host-strings-locale.md): how user-visible strings, numbers, dates and locales reach the crates through host providers.
- [wave1-packages.md](wave1-packages.md): the first batch of work items, with acceptance criteria. (The plans call a work item a "package"; it is not a Cargo package.)
- [conformance-gaps.md](conformance-gaps.md): every failing web-platform-test and LayoutTest grouped by cause, with a brief for each group in [gaps/](gaps/).
- [wpt-coverage.md](wpt-coverage.md): the same for the engine tests that joined on 2026-12-23.
- [svgdom.md](svgdom.md): what SVG draws in the whole engine, and what it does not. It is about drawing, not about building the crate.
- [superseded/](superseded/): plans for crates that were dropped (an earlier `margen`, `margen-tools`, `pageview`, `hostbridge`).
- [data/](data/): the raw planner output these pages were generated from. It still includes the output for the dropped crates (`hostbridge.json`, `margen.json`, `margen-tools.json`, `pageview.json`), which is superseded like their plans.
