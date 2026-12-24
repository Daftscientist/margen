# Outlines: large negative offsets, SVG elements, and inline boxes

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-outlines`. Group 197, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 14 (14 WPT reftests) when it was opened; 2 left in [tests/css-outlines.txt](tests/css-outlines.txt) |
| First goal (stage) | paint |
| Crates | `boxpaint`, `paintcompose` |
| Effort estimate | 1.5 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

An outline whose offset is more negative than half the box is not drawn, though it should shrink to a filled box. SVG containers draw no outline, and the outline of an inline box does not cover the taller boxes in it.

Examples: `css/css-ui/negative-outline-offset.html`, `css/css-ui/outline-026.html`.

### Brief

1. Limit a negative offset so that the outline stays a box.
2. Draw outlines for SVG containers.
3. Take the lines of an inline box with their content.

### Done when

- every test of [tests/css-outlines.txt](tests/css-outlines.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/paint/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Result (`gap-paint-2`, 2026-12-24)

12 of 14 pass.

Checked causes, and what was done:

- **A negative offset** stops at an outline that is twice as wide and as high as its line, each direction on its own.
- **SVG containers** drew their outline in a paint phase that SVG never reaches. They draw it after their content now, as shapes do.
- **The outline of an inline element** goes around the taller boxes in it, and its edges are on whole pixels.

What is left:

| Test | Cause |
|---|---|
| `outline-020.html` | One pixel. The smoothed edge of a letter reaches into the outline. The outline is drawn on top, as it should be; the reference uses borders, which are drawn below the text |
| `resize-child-will-change-transform.html` | The resize handle is painted with its box, below a child with a layer of its own (KI-8 in [KNOWN-ISSUES.md](../../KNOWN-ISSUES.md)) |
