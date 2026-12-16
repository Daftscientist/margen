# Crate plans

One plan per crate that is still to be built, written on 2026-12-16 after reading the tree. Each plan says what the crate will contain, which wrong-direction dependencies have to be cut first, what it waits for, and its first task. The order they are built in, and what is happening now, is in the [roadmap](../ROADMAP.md).

Listed bottom to top.

| Crate | What it will be |
|---|---|
| [`gfxtypes`](gfxtypes.md) | Geometry, colours, colour spaces and transforms, with no graphics backend |
| [`paintlist`](paintlist.md) | A drawing vocabulary and display list, with no backend |
| [`textshape`](textshape.md) | Fonts, font matching and text shaping |
| [`imgcodec`](imgcodec.md) | Image decoding |
| [`pixpaint`](pixpaint.md) | Turns a display list into pixels with Skia |
| [`resload`](resload.md) | Cache of images, fonts and stylesheets, filled through a fetch callback |
| [`cssstyle`](cssstyle.md) | Selector matching, the cascade and computed style |
| [`rendertree`](rendertree.md) | The tree of boxes built from DOM and style |
| [`boxlayout`](boxlayout.md) | Layout: block, inline, flex, grid, tables, text lines |
| [`stylecompose`](stylecompose.md) | Keeps style and the box tree in step as the document changes |
| [`paintcompose`](paintcompose.md) | Paints a laid-out document into a display list |
| [`axtree`](axtree.md) | The accessibility tree, for a host's platform bridge (AT-SPI and so on; the bridges themselves are host adapters, not part of the crate) |
| [`docshot`](docshot.md) | Structured snapshot of a laid-out document |
| [`pagerun`](pagerun.md) | Live interaction: events, focus, selection, editing, scrolling, observers |

`webdata`, `webnames`, `margen-skia` and `animtimeline` came out of cross-checking these plans and do not have a plan of their own yet; their scope is described in the [wave 1 work list](wave1-packages.md) and the plans that use them.

Also here:

- [wave1-packages.md](wave1-packages.md): the first batch of work items, with acceptance criteria. (The plans call a work item a "package"; it is not a Cargo package.)
- [superseded/](superseded/): plans for crates that were dropped (`margen`, `margen-tools`, `pageview`, `hostbridge`).
- [data/](data/): the raw planner output these pages were generated from. It still includes the output for the dropped crates (`hostbridge.json`, `margen.json`, `margen-tools.json`, `pageview.json`), which is superseded like their plans.
