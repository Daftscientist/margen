# Crate plans

One plan per crate that is built or still to be built, written on 2026-12-16 and 2026-12-17 after reading the tree. Crates that already exist are marked; their plans stay as the record of how each was scoped. Each plan says what the crate will contain, which wrong-direction dependencies have to be cut first, what it waits for, and its first task. The order they are built in, and what is happening now, is in the [roadmap](../ROADMAP.md).

**Read the steps with the source flip in mind.** Several plans were written before 2026-12-16 and tell you to run `scripts/vendor-crates.sh`, `extract-native.py`, or to write `scripts/native/<crate>.sources` and `.flags`. Those tools are retired. Now a crate takes its files with `git mv` from `webkit/` or another crate into its own `native/Source/...` and lists its `.cpp` files in `native/sources.txt` (see [ARCHITECTURE.md](../ARCHITECTURE.md#how-code-reaches-a-crate)). The analysis in each plan (what to cut, in what order) still stands; only the mechanics changed.

Listed bottom to top.

| Crate | What it is or will be |
|---|---|
| [`gfxtypes`](gfxtypes.md) | Exists. Geometry, colours, colour spaces and transforms, with no graphics backend |
| [`webdata`](webdata.md) | Exists. URLs, origins, MIME types, HTTP values and text decoding |
| [`paintlist`](paintlist.md) | A drawing vocabulary and display list, with no backend |
| [`textshape`](textshape.md) | Fonts, font matching and text shaping (next) |
| [`imgcodec`](imgcodec.md) | Image decoding |
| [`pixpaint`](pixpaint.md) | Turns a display list into pixels with Skia |
| [`resload`](resload.md) | Cache of images, fonts and stylesheets, filled through a fetch callback (next) |
| [`cssstyle`](cssstyle.md) | Selector matching, the cascade and computed style |
| [`animtimeline`](animtimeline.md) | CSS animations, transitions and the Web Animations timeline (optional) |
| [`rendertree`](rendertree.md) | Exists (v0). The tree of boxes built from DOM and style |
| [`boxlayout`](boxlayout.md) | Layout: block, inline, flex, grid, tables, text lines |
| [`stylecompose`](stylecompose.md) | Keeps style and the box tree in step as the document changes |
| [`paintcompose`](paintcompose.md) | Paints a laid-out document into a display list |
| [`axtree`](axtree.md) | The accessibility tree, for a host's platform bridge (AT-SPI and so on; the bridges themselves are host adapters, not part of the crate) |
| [`docshot`](docshot.md) | Exists. Structured snapshot of a laid-out document (format and codec so far) |
| [`pagerun`](pagerun.md) | Live interaction: events, focus, selection, editing, scrolling, observers |

Crates that exist without a plan here: `margen-build`, `margen-wtf`, `webnames` (its decision is in [DECISIONS.md](../DECISIONS.md)), `cssparse`, `htmlparse`, `domtree`, `markdom`, `svgdom`, `margen-abi`, `margen-bindgen`. `margen-skia` is planned and has no plan yet; its scope is described in the [wave 1 work list](wave1-packages.md) and the plans that use it.

Also here:

- [wave1-packages.md](wave1-packages.md): the first batch of work items, with acceptance criteria. (The plans call a work item a "package"; it is not a Cargo package.)
- [superseded/](superseded/): plans for crates that were dropped (`margen`, `margen-tools`, `pageview`, `hostbridge`).
- [data/](data/): the raw planner output these pages were generated from. It still includes the output for the dropped crates (`hostbridge.json`, `margen.json`, `margen-tools.json`, `pageview.json`), which is superseded like their plans.
