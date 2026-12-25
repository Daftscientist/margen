# More of web-platform-tests: what was enrolled, what was not, and what fails

On 2026-12-23 every reference test and crash test in Margen's scope that the engine can run without a script, a browser layer or a server joined the [web-platform-tests subset](../../tests/wpt/README.md). This page says what that added and what it costs, and lists the new failures in groups, each with a brief that can be handed to an agent as a package.

## What changed

| | Before | After |
|---|---|---|
| Coverage: applicable test files that are enrolled | 20,077 of 41,488 (48.4%) | 32,525 of 41,488 (78.4%) |
| Engine tests that pass | 21,760 of 22,820 (95.4%) | 31,508 of 35,268 (89.3%) |
| Time of the `wpt` step in the engine job | 46 seconds | 92 to 132 seconds |

**Conformance fell because harder tests joined, not because anything broke.** No test that passed before fails now. Of the 12,448 new tests 9,748 pass (78.3%): 9,145 of the 11,841 reference tests and 603 of the 607 crash tests. Before, the subset took reference tests from the directories Margen had worked on. Now it takes them from every directory in scope, and whole features are missing in some of them.

The numbers are those of the day. The [README's table](../../README.md#web-platform-tests-results) has the current ones.

## How the tests are chosen

[`scripts/verify/wpt.py`](../../scripts/verify/wpt.py) takes the directories that [`tests/wpt/scope.tsv`](../../tests/wpt/scope.tsv) marks `in` and applies rules that read the test files, never the results. [docs/TESTING.md](../TESTING.md#which-engine-tests-are-enrolled) has the rules.

## What is still not enrolled

8,963 applicable files are not enrolled. [`tests/wpt/left-out.tsv`](../../tests/wpt/left-out.tsv) counts them for each directory with the reason. The largest reasons:

| Reason | Files |
|---|---|
| A page to draw that needs its script | 5,594 |
| A script test that comes to no result in Margen's window under Bun, or tests what Bun supplies | 2,446 |
| Shows another document or a plugin (`iframe`, `object`, `embed`) | 280 |
| Filled in by the test suite's own server | 186 |
| A test of printed pages | 171 |
| Shows a `<canvas>` element, which Margen does not have yet | 120 |
| Named as the reference of another test | 72 |
| Shows video or audio | 71 |
| Loads something from another host | 20 |
| Its reference is not in the checkout | 3 |

A page that is drawn and needs its script cannot run yet: the engine draws but runs no script, and Bun runs the scripts but its window draws nothing. A window with layout and painting in `libmargen` would open most of them.

## Groups of failures

The groups continue the numbers of the [conformance gap list](conformance-gaps.md), from 170 on, and use its terms for the stage, the effort and how sure the cause is. They are in the order of tests fixed per day of work on 2026-12-23. The tests of each group are in [gaps/tests/](gaps/tests/).

Three things to know before you start one:

- **Several groups wait for another.** Fragmentation (the groups named "Columns") shares its code with groups 103 to 108. Ruby structure comes after pairing.
- **Two groups are faults of the test programs**, not of the engine: pages in other encodings (176), and addresses that name a directory (221). Both are repaired (`gap-css-f`, 2026-12-24).
- **The largest group is one missing CSS module**, gap decorations: 493 tests, almost a fifth of the new failures.

<!-- groups: begin -->
| # | Group | Tests | Effort (days) | Tests per day | Stage | Crates | Cause is |
|---|---|---|---|---|---|---|---|
| 170 | [Emphasis marks: size, last mark, and the room they take in a line](gaps/css-text-emphasis.md) **(partly done: 117 pass, 1 moved to group 192)** | 119 | 2 | 59.5 | paint | paintlist, fontcore, boxlayout | checked |
| 171 | [CSS Gap Decorations: rules in the gaps of grid, flex and grid lanes](gaps/css-gap-decorations.md) | 493 | 12 | 41.1 | style | cssparse, cssstyle, boxlayout, paintcompose | checked |
| 172 | [line-clamp: auto, the ellipsis string, and boxes after the clamp point](gaps/css-line-clamp-layout.md) **(partly done: 95 pass)** | 209 | 6 | 34.8 | layout | boxlayout, rendertree | checked |
| 173 | [PNG: images that stop in the middle](gaps/png-progressive.md) **(done: 31 pass)** | 31 | 1 | 31.0 | paint | imgcodec | checked |
| 174 | [Line feeds between Chinese and Japanese characters](gaps/css-text-segment-breaks.md) | 22 | 1 | 22.0 | layout | boxlayout | checked |
| 175 | [Ideographic and other wide spaces at the end of a line](gaps/css-text-trailing-spaces.md) | 62 | 3 | 20.7 | layout | boxlayout | probable |
| 176 | [The engine test program reads every page as UTF-8](gaps/wpt-runner-page-encoding.md) **(done: 10 pass)** | 10 | 0.5 | 20.0 | harness issue | - | checked |
| 177 | [Counter styles: Chinese, Japanese and Korean numbers above 9,999](gaps/css-counter-style-ranges.md) **(partly done: 19 pass, 4 moved to group 44)** | 29 | 1.5 | 19.3 | style | cssstyle | checked |
| 178 | [Ruby: what an annotation may hang over](gaps/css-ruby-overhang.md) | 35 | 2 | 17.5 | layout | boxlayout | probable |
| 179 | [text-overflow: strings, clip and two values](gaps/css-text-overflow-layout.md) | 35 | 2 | 17.5 | layout | boxlayout, cssstyle | checked |
| 180 | [word-space-transform, full-width and full-size-kana in layout](gaps/css-text-transforms.md) | 35 | 2 | 17.5 | layout | boxlayout, cssstyle, svgdom | checked |
| 181 | [Generic families the test fonts do not have, and fonts by language](gaps/css-fonts-generic-and-language.md) **(partly done: 11 pass, 2 moved to group 270)** | 17 | 1 | 17.0 | harness issue | fontcore | checked |
| 182 | [Line breaks beside inline boxes, keep-all, break-all and auto-phrase](gaps/css-text-line-break-opportunities.md) | 57 | 4 | 14.2 | layout | boxlayout, cssstyle | probable |

| 174 | [Line feeds between Chinese and Japanese characters](gaps/css-text-segment-breaks.md) **(partly done: 21 pass)** | 22 | 1 | 22.0 | layout | boxlayout | checked |
| 175 | [Ideographic and other wide spaces at the end of a line](gaps/css-text-trailing-spaces.md) **(partly done: 45 pass)** | 62 | 3 | 20.7 | layout | boxlayout | checked |
| 176 | [The engine test program reads every page as UTF-8](gaps/wpt-runner-page-encoding.md) | 10 | 0.5 | 20.0 | harness issue | - | checked |
| 177 | [Counter styles: Chinese, Japanese and Korean numbers above 9,999](gaps/css-counter-style-ranges.md) | 29 | 1.5 | 19.3 | style | cssstyle | checked |
| 178 | [Ruby: what an annotation may hang over](gaps/css-ruby-overhang.md) **(partly done: 29 pass)** | 35 | 2 | 17.5 | layout | boxlayout | checked |
| 179 | [text-overflow: strings, clip and two values](gaps/css-text-overflow-layout.md) **(partly done: 27 pass)** | 35 | 2 | 17.5 | layout | boxlayout, cssstyle | checked |
| 180 | [word-space-transform, full-width and full-size-kana in layout](gaps/css-text-transforms.md) **(partly done: 13 pass)** | 35 | 2 | 17.5 | layout | boxlayout, cssstyle, svgdom | checked |
| 181 | [Generic families the test fonts do not have, and fonts by language](gaps/css-fonts-generic-and-language.md) | 17 | 1 | 17.0 | harness issue | fontcore | probable |
| 182 | [Line breaks beside inline boxes, keep-all, break-all and auto-phrase](gaps/css-text-line-break-opportunities.md) **(partly done: 36 pass)** | 57 | 4 | 14.2 | layout | boxlayout, cssstyle | checked |
| 183 | [Columns: flex containers that break between columns](gaps/css-break-flex.md) | 140 | 10 | 14.0 | layout | rendertree, boxlayout | probable |
| 184 | [CSS 2: anonymous table boxes, fixed tables, quotes and backgrounds](gaps/css2-tables-and-generated-content.md) | 70 | 5 | 14.0 | layout | rendertree, boxpaint, stylecompose | unconfirmed |
| 185 | [font-palette: palettes for light and dark, and overrides](gaps/css-font-palette.md) **(done: 13 pass)** | 13 | 1 | 13.0 | style | fontcore, cssstyle | checked |
| 186 | [fit-content() and stretch() in every kind of layout](gaps/css-size-functions.md) | 52 | 4 | 13.0 | layout | boxlayout, svgdom, rendertree | probable |
| 187 | [Underlines: skip-spaces, insets with percentages or negative values, and skipping ink](gaps/css-text-decoration-details.md) | 51 | 4 | 12.8 | paint | cssparse, cssstyle, paintcompose | probable |
| 188 | [justify-all, tabs in justified lines, and inter-character](gaps/css-text-justify-and-align.md) **(partly done: 11 pass)** | 24 | 2 | 12.0 | layout | boxlayout | checked |
| 189 | [letter-spacing, tab-size and text-autospace details](gaps/css-text-spacing-values.md) | 46 | 4 | 11.5 | layout | boxlayout, fontcore, cssstyle | unconfirmed |
| 190 | [Ruby: rb, rtc and pairing by position](gaps/html-ruby-pairing.md) | 57 | 5 | 11.4 | layout | htmlparse, boxlayout, stylecompose | checked |
| 191 | [shape-outside: shape(), path(), and boxes with margins](gaps/css-shapes.md) | 17 | 2 | 8.5 | layout | cssstyle, boxlayout | probable |
| 192 | [Ruby: boxes, breaks inside bases, white space and alignment](gaps/css-ruby-structure.md) | 55 | 5 | 11.0 | layout | boxlayout, stylecompose, cssparse | unconfirmed |
| 193 | [overflow-clip-margin and overflow: clip in painting](gaps/css-overflow-clip-painting.md) **(partly done: 25 pass, 5 moved to group 240)** | 32 | 3 | 10.7 | paint | paintcompose, rendertree, cssparse | checked |
| 194 | [initial-letter: size, sinking, and the lines around it](gaps/css-initial-letter-layout.md) | 63 | 6 | 10.5 | layout | cssparse, cssstyle, boxlayout, rendertree | checked |
| 195 | [CSS 2: first-letter with quotes, table captions with overflow, and small differences](gaps/css2-other.md) | 40 | 4 | 10.0 | layout | rendertree, boxlayout, stylecompose | unconfirmed |
| 196 | [Columns: borders, backgrounds and clone on a box that is split](gaps/css-break-decoration-clone.md) | 47 | 5 | 9.4 | layout | rendertree, boxpaint | probable |
| 197 | [Outlines: large negative offsets, SVG elements, and inline boxes](gaps/css-outlines.md) **(partly done: 12 pass)** | 14 | 1.5 | 9.3 | paint | boxpaint, paintcompose | checked |
| 198 | [Columns: grid lanes that break between columns](gaps/css-break-grid-lanes.md) | 55 | 6 | 9.2 | layout | rendertree, boxlayout | probable |
| 199 | [Vertical writing modes: central baselines, orthogonal boxes, table order](gaps/css-writing-modes-layout.md) | 64 | 7 | 9.1 | layout | boxlayout, rendertree | unconfirmed |
| 200 | [text-box-trim: columns, floats and positioned boxes](gaps/css-text-box-trim.md) | 18 | 2 | 9.0 | layout | boxlayout, rendertree | probable |
| 201 | [Columns: which break to take, floats, and content that does not fit](gaps/css-break-blocks.md) | 78 | 9 | 8.7 | layout | rendertree, boxlayout | unconfirmed |
| 202 | [Filters: empty and invalid primitives, feImage, and filters from another file](gaps/css-filter-details.md) **(partly done: 37 pass, 4 moved to groups 122, 241 and 242)** | 44 | 5 | 8.8 | paint | paintlist, pixpaint, svgdom | checked |
| 203 | [backdrop-filter is not painted](gaps/css-backdrop-filter.md) **(partly done: 38 pass, 1 moved to group 241)** | 41 | 5 | 8.2 | paint | paintcompose, pixpaint | checked |
| 204 | [Containment: counters, skipped content, and will-change](gaps/css-containment.md) **(partly done: 13 pass, 1 moved to group 44)** | 16 | 2 | 8.0 | style | stylecompose, rendertree | checked |
| 205 | [Fonts: synthesis, variations and descriptors](gaps/css-fonts-features.md) **(partly done: 24 pass, 2 moved to group 271)** | 32 | 4 | 8.0 | paint | fontcore | checked |
| 206 | [Columns: tables that break between columns](gaps/css-break-tables.md) | 55 | 7 | 7.9 | layout | rendertree | probable |
| 207 | [Alignment: static positions of positioned boxes, table cells, margin-trim](gaps/css-align-other.md) | 31 | 4 | 7.8 | layout | boxlayout, rendertree | probable |
| 208 | [Columns: positioned and transformed boxes](gaps/css-break-out-of-flow.md) | 44 | 6 | 7.3 | layout | rendertree | probable |
| 209 | [Hyphenation: words with limits, languages, and spelling that changes](gaps/css-text-hyphens.md) | 21 | 3 | 7.0 | layout | boxlayout | probable |
| 210 | [text-combine-upright and upright text](gaps/css-writing-modes-combine.md) | 21 | 3 | 7.0 | layout | rendertree, boxlayout | probable |
| 211 | [HTML rendering: framesets, legends, list owners and quirks](gaps/html-rendering-other.md) | 27 | 4 | 6.8 | layout | rendertree, boxlayout, stylecompose | unconfirmed |
| 212 | [::scroll-marker, ::scroll-marker-group and ::scroll-button()](gaps/css-scroll-markers-and-buttons.md) | 46 | 7 | 6.6 | layout | cssparse, stylecompose, boxlayout | checked |
| 213 | [Form controls: base appearance, customizable select, and empty controls](gaps/html-form-controls.md) | 50 | 8 | 6.2 | style | cssstyle, boxlayout, paintcompose | probable |
| 214 | [offset-path: url() to a shape, and ray()](gaps/css-motion-path.md) **(partly done: 10 pass)** | 12 | 2 | 6.0 | style | cssstyle, svgdom | checked |
| 215 | [Intrinsic sizes: aspect ratios, min-content heights, and the ch and ic units](gaps/css-sizing-other.md) | 24 | 4 | 6.0 | layout | boxlayout, rendertree, cssstyle | unconfirmed |
| 216 | [Anchor positioning: transforms, columns, and interestfor](gaps/css-anchor-position-other.md) | 22 | 4 | 5.5 | layout | rendertree, cssstyle | unconfirmed |
| 217 | [Columns: grid containers that break between columns](gaps/css-break-grid.md) | 39 | 7 | 5.6 | layout | rendertree, boxlayout | probable |
| 218 | [baseline-shift and alignment-baseline outside SVG](gaps/css-baseline-shift.md) | 10 | 2 | 5.0 | layout | boxlayout, cssstyle | checked |
| 219 | [calc-size()](gaps/css-calc-size.md) | 20 | 4 | 5.0 | style | cssparse, cssstyle, boxlayout | checked |
| 220 | [Eighteen tests with causes of their own](gaps/css-singletons.md) | 18 | 4 | 4.5 | style | cssstyle, domtree, boxlayout | unconfirmed |
| 221 | [The test programs stop when an address names a directory](gaps/wpt-runner-directory-address.md) **(done: 2 pass)** | 2 | 0.5 | 4.0 | harness issue | - | checked |
| 222 | [Shaping across the edges of inline boxes](gaps/css-text-shaping-across-boxes.md) | 18 | 5 | 3.6 | layout | boxlayout, fontcore | probable |
| 223 | [text-fit in layout](gaps/css-text-fit-layout.md) | 9 | 3 | 3.0 | layout | boxlayout, cssstyle | checked |
| 224 | [Grid: an assertion fails when an intrinsic size meets a flexible column](gaps/css-grid-fr-assertion.md) | 2 | 1 | 2.0 | layout | boxlayout | probable |
| 240 | [overflow: visible on images, and the text that stands in for an image](gaps/css-overflow-replaced.md) (opened 2026-12-24) | 5 | 4 | 1.2 | layout | rendertree, boxlayout, paintcompose | checked |
| 241 | [Filters inside SVG: backdrops, a hidden root element, and calc() in the filter region](gaps/svg-css-filters.md) (opened 2026-12-24) | 3 | 4 | 0.8 | paint | svgdom, rendertree, paintcompose | checked |
| 242 | [A filter on an inline element, and the floats inside it](gaps/css-filter-inline-floats.md) (opened 2026-12-24) | 1 | 2 | 0.5 | paint | paintcompose, boxlayout | checked |
| 270 | [font-language-override in shaping](gaps/css-font-language-override-shaping.md) (opened 2026-12-24) | 2 | 1 | 2.0 | paint | fontcore, cssstyle, textshape | checked |
| 271 | [Superscripts and subscripts that a font does not have](gaps/css-font-variant-position-synthesis.md) (opened 2026-12-24) | 2 | 2 | 1.0 | paint | fontcore, cssstyle | checked |
<!-- groups: end -->

`gap-paint-2` (2026-12-24) worked through groups 170, 173, 193, 197, 202 and 203. With its changes outside its paths 273 more web-platform-tests pass and one no longer does (KI-30 in [KNOWN-ISSUES.md](../KNOWN-ISSUES.md)): 31,719 to 31,991 of 35,268. Without them it is 31,883. What is left of each group has a checked cause in its brief.

`gap-css-f` (2026-12-24) worked through groups 176, 177, 181, 185, 204, 205, 214 and 221. Four of their 131 tests passed before. Now 98 of the other 127 pass, and 99 more web-platform-tests in all: 32,165 to 32,264 of 35,268. No test that passed before fails. What is left of each group has a checked cause in its brief; 9 tests moved to the groups that own their cause (44, 270 and 271).

`gap-text-layout` (2026-12-24) worked through groups 172, 174, 175, 178, 179, 180, 182 and 188: 277 of their 479 tests pass. In the whole subset that is 32,165 to 32,419 of 35,268. Three tests no longer pass (KI-80 in [KNOWN-ISSUES.md](../KNOWN-ISSUES.md)). The brief of each group names what is left and its cause. Most of what is left is in group 172: `line-clamp: auto` and the boxes after the clamp point need block layout, in `LineClampUpdater` and the code that calls it. The package's patch has a first version of `auto`.
