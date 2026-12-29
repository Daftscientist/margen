# Conformance gaps: every failing test, grouped by cause

This page lists every test that failed in the engine job on 2026-12-22, grouped by the thing that has to change for it to pass, ordered by how many tests each change fixes per day of work. It is a work list, not today's result: what has been done since is under [Progress](#progress), and the current numbers are in [TESTING.md](../TESTING.md#results). Each group has a brief in [gaps/](gaps/) that can be handed to an agent as a package.

## Totals

Source: `scripts/margen-engine --steps build,wpt,layouttests` on main (186563b47). The per-test results of that run are the input; the group assignment is in [gaps/tests/](gaps/tests/), one file per group, one line per failing test.

| Suite | Run | Passing | Failing | In groups below |
|---|---|---|---|---|
| WPT, testharness cases | 12,604 | 11,143 | 1,461 | 1461 |
| WPT, reftests | 2,571 | 2,451 | 120 | 120 |
| WPT total | 15,175 | 13,594 | 1,581 | 1581 |
| LayoutTests | 1,074 | 903 | 171 | 171 |
| All | 16,249 | 14,497 | 1,752 | 1752 |

Revisions: WPT 4f52a077e116ab514602459a21f59a334037bd55, WebKit LayoutTests from webkitgtk-2.54.3 (eb74cd57254e5b9738fbaa5ad13df320a68a7119). Every failing test is in exactly one group; the counts above are checked by the script that wrote this page (the sums of the groups equal the engine totals, and no test appears twice).

## How to read it

- **Stage.** The first goal of the group: *document*, *style* or *layout* (the first things that must be right: the tree, the computed style and the box geometry), then *paint* (the pixels of a correct layout), or *harness issue* (the test runner or the list of tests is wrong, not the engine).
- **Effort** is an estimate in working days by one agent, including tests and docs: 0.5 for a keyword or a runner fix, 1.5 to 2 for a property with a grammar and a computed value, 3 to 4 for a layout algorithm. Tests per day is the count divided by the effort; the order of the page is by that number, so the first group is the cheapest way to raise the pass rate.
- **How sure the cause is.** *checked*: the test, the failure line and the engine code were read. *probable*: the test and failure line were read, and the engine code was not traced to the line. *unconfirmed*: a first guess from the failing output or the size and place of the pixel difference; the brief starts with a step that confirms it. When a group is unconfirmed, the count is right but the grouping may split when the cause is found.
- **Also fails in WebKit.** For each group the page says how many of its test files have a Failure, Timeout or Skip entry in WebKit's own TestExpectations (the shared file, the GTK file and the glib file at the pinned WebKit revision). These are tests that the WebKit project itself does not pass on Linux, so they are the cheapest to give up or to skip. WebKit imports an older copy of WPT, so many WPT files are not in its list at all, which says nothing about them.
- **Who owns the paths.** Some of the crates are being changed by packages that are in flight. The brief of a group names them under *Read only*; start the group after that package merges, or coordinate the paths.

## Summary, in the order to do them

| # | Group | Tests | WPT cases | WPT reftests | LayoutTests | Effort (days) | Tests per day | Stage | Crates | Cause is |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | [Turn on the CSS properties WebKit ships switched off](gaps/settings-flags-off.md) **(done: 176 pass, 59 moved to groups 90 to 92)** | 235 | 234 |  | 1 | 2 | 117.5 | style | cssparse, cssstyle, animtimeline | checked |
| 2 | [Apple system fonts (-apple-system, system-ui design variants, system-font-width)](gaps/lt-apple-system-fonts.md) | 35 |  |  | 35 | 0.5 | 70.0 | harness issue (scope: removed, not fixed) | - | checked |
| 3 | [WPT case reader counts test calls that are commented out](gaps/harness-commented-calls.md) | 32 | 32 |  |  | 0.5 | 64.0 | harness issue | - | checked |
| 4 | [grid-template-columns and -rows: repeat(auto-fill or auto-fit) with intrinsic track sizes](gaps/css-grid-repeat-intrinsic.md) **(done: 92 pass, 14 moved to group 94)** | 106 | 106 |  |  | 2 | 53.0 | style | cssparse, cssstyle, boxlayout | probable |
| 5 | [CSS Align 3: flow-start and flow-end replace flex-start and flex-end in the spec text](gaps/css-align-flow-keywords.md) **(done: 103 pass)** | 103 | 103 |  |  | 2.5 | 41.2 | style | cssparse, cssstyle, boxlayout | probable |
| 6 | [Apple Pay buttons and -webkit-named-image](gaps/lt-apple-pay.md) | 20 |  |  | 20 | 0.5 | 40.0 | harness issue (scope: removed, not fixed) | - | checked |
| 7 | [CSS Text 4: text-autospace values, text-spacing and text-autospace-size](gaps/css-text-autospace-spacing.md) **(done: 77 pass, 2 moved to group 102)** | 79 | 79 |  |  | 2 | 39.5 | style | cssparse, cssstyle | checked |
| 8 | [font-palette: palette-mix()](gaps/css-palette-mix.md) **(done: 78 pass)** | 78 | 78 |  |  | 2 | 39.0 | style | cssparse, cssstyle, textshape | checked |
| 9 | [Align: overflow-position keywords before normal](gaps/css-align-overflow-position-normal.md) **(done: 34 pass)** | 34 | 34 |  |  | 1 | 34.0 | style | cssparse, cssstyle | checked |
| 10 | [display: multi-keyword forms of list-item](gaps/display-list-item-keywords.md) **(done: 64 pass)** | 64 | 64 |  |  | 2 | 32.0 | style | cssparse, cssstyle, boxlayout | checked |
| 11 | [HTML parser: &lt;?...> makes a processing instruction, not a comment](gaps/html-processing-instructions.md) | 88 | 88 |  |  | 3 | 29.3 | document | htmlparse, markdom, domtree | checked |
| 12 | [display: run-in](gaps/display-run-in.md) **(done: 54 pass)** | 54 | 54 |  |  | 2 | 27.0 | style | cssparse, cssstyle | checked |
| 13 | [Element.animate() and updateTiming(): the argument checks that JavaScript bindings do](gaps/wa-input-validation.md) | 40 | 40 |  |  | 1.5 | 26.7 | style | animtimeline | checked |
| 14 | [font-language-override](gaps/css-font-language-override.md) **(done: 21 pass)** | 21 | 21 |  |  | 1 | 21.0 | style | cssparse, cssstyle, textshape | checked |
| 15 | [CSS Sizing 4: size, min-size and max-size](gaps/css-size-shorthands.md) **(done: 28 pass, 10 moved to group 95)** | 38 | 38 |  |  | 2 | 19.0 | style | cssparse, cssstyle | checked |
| 16 | [Inline content sits one pixel low with the default serif font](gaps/wpt-ref-default-font-strut.md) **(done: 38 pass)** | 38 |  | 38 |  | 2 | 19.0 | layout | boxlayout, textshape | checked |
| 17 | [fit-content(&lt;length-percentage>) and stretch() as sizes](gaps/css-fit-content-function.md) **(done: 46 pass)** | 46 | 46 |  |  | 3 | 15.3 | style | cssparse, cssstyle, boxlayout | checked |
| 18 | [CSS Text 4: hyphenate-limit-chars and hyphenate-limit-lines](gaps/css-hyphenate-limits.md) **(done: 30 pass)** | 30 | 30 |  |  | 2 | 15.0 | style | cssparse, cssstyle | checked |
| 19 | [font-synthesis: position and oblique-only](gaps/css-font-synthesis-position.md) **(done: 29 pass)** | 29 | 29 |  |  | 2 | 14.5 | style | cssparse, cssstyle, textshape | checked |
| 20 | [Serialization details of five properties](gaps/css-serialization-details.md) **(partly done: 9 pass with the package patch, 20 remain)** | 29 | 29 |  |  | 2 | 14.5 | style | cssparse, cssstyle | checked |
| 21 | [CSS Overflow 5: scroll-marker-group, scroll-target-group and scroll-axis-lock](gaps/css-scroll-markers.md) **(done: 42 pass)** | 42 | 42 |  |  | 3 | 14.0 | style | cssparse, cssstyle | checked |
| 22 | [Unprefixed box-decoration-break](gaps/css-box-decoration-break-unprefixed.md) **(done: 7 pass)** | 7 | 7 |  |  | 0.5 | 14.0 | style | cssparse, cssstyle | checked |
| 23 | [ime-mode](gaps/css-ime-mode.md) **(done with the package's patch: 7 pass)** | 7 | 7 |  |  | 0.5 | 14.0 | style | cssparse, cssstyle | checked |
| 24 | [Unprefixed initial-letter](gaps/css-initial-letter-unprefixed.md) **(done: 7 pass)** | 7 | 7 |  |  | 0.5 | 14.0 | style | cssparse, cssstyle | checked |
| 25 | [CSS Fonts 5: text-fit](gaps/css-text-fit.md) **(done: 20 pass)** | 20 | 20 |  |  | 1.5 | 13.3 | style | cssparse, cssstyle | checked |
| 26 | [Relative colour syntax: the alpha() function](gaps/css-color-alpha-function.md) **(done: 25 pass)** | 25 | 25 |  |  | 2 | 12.5 | style | cssparse, cssstyle | checked |
| 27 | [CSS Text 4: word-space-transform](gaps/css-word-space-transform.md) **(done: 12 pass)** | 12 | 12 |  |  | 1 | 12.0 | style | cssparse, cssstyle | checked |
| 28 | [CSS Multicol 2: column-height and column-wrap](gaps/css-multicol-height-wrap.md) **(done: 20 pass)** | 20 | 20 |  |  | 2 | 10.0 | style | cssparse, cssstyle | checked |
| 29 | [symbols() as list-style-type](gaps/css-symbols-function.md) **(done: 18 pass)** | 18 | 18 |  |  | 2 | 9.0 | style | cssparse, cssstyle, boxlayout | checked |
| 30 | [user-select (unprefixed) and interactivity](gaps/css-ui-user-select-interactivity.md) **(done: 18 pass)** | 18 | 18 |  |  | 2 | 9.0 | style | cssparse, cssstyle, domtree | checked |
| 31 | [Selectors: class-name prefix selectors (.foo-*)](gaps/sel-class-prefix.md) **(done: 24 pass)** | 24 | 24 |  |  | 3 | 8.0 | document | cssparse, domtree | checked |
| 32 | [Align: baseline for content alignment, and anchor-center only for self-alignment](gaps/css-align-baseline-and-anchor-center.md) **(done: 8 pass)** | 8 | 8 |  |  | 1 | 8.0 | style | cssparse | checked |
| 33 | [CSS Text 4: text-align-all and text-align: justify-all](gaps/css-text-align-all.md) **(done: 8 pass)** | 8 | 8 |  |  | 1 | 8.0 | style | cssparse, cssstyle | checked |
| 34 | [Reftest runner: a chain of references that loops back counts as FAIL](gaps/wpt-ref-cyclic-references.md) | 4 |  | 4 |  | 0.5 | 8.0 | harness issue | - | checked |
| 35 | [Legacy values that are no longer valid: margin-trim keyword pairs and line-break: after-white-space](gaps/css-legacy-value-grammar.md) **(done: 6 pass; 1 contradicts tests of WebKit, group 101)** | 7 | 7 |  |  | 1 | 7.0 | style | cssparse | checked |
| 36 | [HTML parser: U+0000 and U+FFFD handling and the frameset-ok flag](gaps/html-nul-and-frameset-ok.md) **(done: 13 pass)** | 13 | 13 |  |  | 2 | 6.5 | document | htmlparse, markdom | checked |
| 37 | [Selectors: :has-slotted](gaps/sel-has-slotted.md) **(done: 19 pass; needs the pseudo-class entry, see the brief)** | 19 | 19 |  |  | 3 | 6.3 | document | cssparse, domtree | checked |
| 38 | [Web animations: image values animate discretely, not as cross-fades](gaps/wa-discrete-image.md) **(done)** | 12 | 12 |  |  | 2 | 6.0 | style | cssstyle | checked |
| 39 | [Computed values that keep a keyword or an angle](gaps/css-computed-value-keywords.md) **(done: 2 pass; 4 contradict their own test file and stay failing)** | 6 | 6 |  |  | 1.5 | 4.0 | style | cssstyle, cssparse, fontvalues, boxlayout | checked |
| 40 | [System font keywords (caption, icon, menu, message-box, small-caption, status-bar) and -webkit-*-control](gaps/lt-system-font-keywords.md) **(done: 9 pass)** | 9 |  |  | 9 | 1.5 | 6.0 | style | textshape, fontcore, fontvalues | checked |
| 41 | [overflow: clip with a scrolling axis stays clip](gaps/css-overflow-clip-keyword.md) | 6 | 6 |  |  | 1 | 6.0 | style | cssstyle | checked |
| 42 | [SVG pathLength as a CSS property](gaps/svg-path-length.md) **(done with the package's patch: 6 pass)** | 6 | 6 |  |  | 1 | 6.0 | style | cssparse, cssstyle, svgdom | checked |
| 43 | [getComputedTiming().startTime and endTime](gaps/wa-computed-timing-start-time.md) **(done: 6 pass)** | 6 | 6 |  |  | 1 | 6.0 | style | animtimeline | checked |
| 44 | [Text after an inline-block or float is offset by a fraction of a pixel](gaps/wpt-ref-subpixel-text-offset.md) **(3 of 14 pass)** | 14 |  | 14 |  | 2.5 | 5.6 | layout | boxlayout, textshape | checked |
| 45 | [Selectors: forgiving lists, :is()/:where() edge cases and ::part() followed by pseudo-classes](gaps/sel-grammar-edge-cases.md) **(done: 8 pass)** | 8 | 8 |  |  | 1.5 | 5.3 | document | cssparse | checked |
| 46 | [stroke-linejoin animates discretely, with miter-clip and arcs](gaps/svg-stroke-linejoin-animation.md) **(done: 5 pass; the cause was the runner)** | 5 | 5 |  |  | 1 | 5.0 | style | none (WPT runner) | checked |
| 47 | [background-clip: border-area](gaps/css-background-clip-border-area.md) **(done: 7 pass)** | 7 | 7 |  |  | 1.5 | 4.7 | style | cssparse, cssstyle, paintlist | checked |
| 48 | [caret-color with two colours](gaps/css-caret-color-pair.md) **(done: 7 pass)** | 7 | 7 |  |  | 1.5 | 4.7 | style | cssparse, cssstyle | checked |
| 49 | [Four small value additions: opacity: auto, outline-color: auto, word-break: auto-phrase and manual, cursor with gradients](gaps/css-value-additions-misc.md) **(done: 4 pass, 5 moved to group 101)** | 9 | 9 |  |  | 2 | 4.5 | style | cssparse, cssstyle | checked |
| 50 | [Language-dependent font choice and shaping](gaps/lt-locale-fonts.md) **(4 of 12 pass; closed)** | 12 |  |  | 12 | 3 | 4.0 | paint | textshape | checked |
| 51 | [cross-fade() images](gaps/css-cross-fade.md) **(done: 8 pass)** | 8 | 8 |  |  | 2 | 4.0 | style | cssparse, cssstyle, pixpaint | checked |
| 52 | [Container query units in math functions with sign()](gaps/css-math-container-units.md) | 6 | 6 |  |  | 1.5 | 4.0 | harness issue | - | checked |
| 53 | [HTML parser: form element pointer inside template contents](gaps/html-template-form-pointer.md) **(done: 2 pass)** | 2 | 2 |  |  | 0.5 | 4.0 | document | markdom | checked |
| 54 | [Floats: negative margins and image floats](gaps/lt-floats-legacy.md) **(6 of 7 pass)** | 7 |  |  | 7 | 2 | 3.5 | layout | boxlayout | checked |
| 55 | [Floats that do not fit beside the line are placed too high or overlap](gaps/wpt-ref-float-does-not-fit.md) **(7 of 12 pass)** | 12 |  | 12 |  | 4 | 3.0 | layout | boxlayout | checked |
| 56 | [text-overflow with a string value](gaps/css-text-overflow-string.md) **(done with the package's patch: 6 pass)** | 6 | 6 |  |  | 2 | 3.0 | style | cssparse, cssstyle, boxlayout | checked |
| 57 | [min-width and max-width on table-column-group](gaps/wpt-ref-table-column-width.md) **(done: 6 pass)** | 6 |  | 6 |  | 2 | 3.0 | layout | boxlayout | probable |
| 58 | [Emoji presentation and colour emoji fonts](gaps/lt-emoji.md) **(4 of 8 pass; 3 tests added; closed)** | 8 |  |  | 8 | 3 | 2.7 | paint | textshape, boxpaint | checked |
| 59 | [Kerning, feature properties, synthetic bold, font collections, SVG-in-OpenType](gaps/lt-font-features-and-synthesis.md) **(6 of 8 pass; 1 test added)** | 8 |  |  | 8 | 3 | 2.7 | paint | textshape | checked |
| 60 | [inline-block with vertical-align: bottom and a bottom margin](gaps/wpt-ref-inline-block-valign-margin.md) **(0 of 4 pass)** | 4 |  | 4 |  | 1.5 | 2.7 | layout | boxlayout | checked |
| 61 | [:nth-last-child(An+B of S) matches nothing](gaps/wpt-ref-nth-child-of.md) **(done: 4 pass)** | 4 |  | 4 |  | 1.5 | 2.7 | document | cssparse, domtree | probable |
| 62 | [Text layout singletons](gaps/lt-text-layout-edge-cases.md) **(4 of 10 pass)** | 10 |  |  | 10 | 4 | 2.5 | layout | boxlayout, textshape | checked |
| 63 | [counter-reset: reversed() counters](gaps/css-counter-reversed.md) | 5 | 5 |  |  | 2 | 2.5 | style | cssparse, cssstyle, boxlayout | checked |
| 64 | [accent-color on form controls](gaps/lt-accent-color.md) | 5 |  |  | 5 | 2 | 2.5 | paint | cssstyle, boxpaint | probable |
| 65 | [Outlines and focus rings on inlines, with radius and offset](gaps/lt-outline-painting.md) | 7 |  |  | 7 | 3 | 2.3 | paint | boxpaint | probable |
| 66 | [Hyphenation (hyphens: auto and soft hyphen rendering)](gaps/lt-hyphenation.md) **(3 of 9 pass)** | 9 |  |  | 9 | 4 | 2.2 | layout | boxlayout, textshape | checked |
| 67 | [Variable fonts, optical sizing and the trak table](gaps/lt-font-variations.md) | 6 |  |  | 6 | 3 | 2.0 | paint | textshape | unconfirmed |
| 68 | [Vertical writing mode text](gaps/lt-vertical-text.md) **(1 of 6 passes)** | 6 |  |  | 6 | 3 | 2.0 | layout | boxlayout, textshape | checked |
| 69 | [A box that makes its own formatting context next to a float: margins and size](gaps/wpt-ref-bfc-beside-float.md) **(3 of 6 pass)** | 6 |  | 6 |  | 3 | 2.0 | layout | boxlayout | checked |
| 70 | [Line box and intrinsic size details](gaps/wpt-ref-line-box-sizing.md) **(3 of 6 pass)** | 6 |  | 6 |  | 3 | 2.0 | layout | boxlayout, textshape | checked |
| 71 | [Style singletons](gaps/lt-style-edge-cases.md) | 4 |  |  | 4 | 2 | 2.0 | style | cssstyle, domtree | unconfirmed |
| 72 | [text-overflow: ellipsis placement](gaps/lt-text-overflow.md) **(2 of 4 pass)** | 4 |  |  | 4 | 2 | 2.0 | layout | boxlayout | checked |
| 73 | [Clearance: when a cleared block gets no clearance](gaps/wpt-ref-clearance.md) **(3 of 4 pass)** | 4 |  | 4 |  | 2 | 2.0 | layout | boxlayout | checked |
| 74 | [Paint order of floats against overflow scrollers and positioned boxes](gaps/wpt-ref-float-paint-order.md) | 4 |  | 4 |  | 2 | 2.0 | paint | boxpaint | unconfirmed |
| 75 | [width: -webkit-fill-available and height: fill-available](gaps/lt-fill-available.md) | 3 |  |  | 3 | 1.5 | 2.0 | layout | cssparse, boxlayout | unconfirmed |
| 76 | [Kana voiced sound marks and Vietnamese NFD](gaps/lt-text-normalization.md) **(done: 3 pass)** | 3 |  |  | 3 | 1.5 | 2.0 | paint | textshape | unconfirmed |
| 77 | [em and percentage lengths inherited as computed values](gaps/wpt-ref-inherited-em-lengths.md) | 3 |  | 3 |  | 1.5 | 2.0 | style | cssstyle | checked |
| 78 | [Reftests that need script to reach their final state](gaps/wpt-ref-needs-script.md) | 2 |  | 2 |  | 1 | 2.0 | harness issue | - | checked |
| 79 | [Block and inline layout singletons](gaps/lt-block-inline-layout-edge-cases.md) **(3 of 5 pass)** | 5 |  |  | 5 | 3 | 1.7 | layout | boxlayout | checked |
| 80 | [text-box-edge and text-box-trim](gaps/lt-text-box-trim.md) **(0 of 4 pass)** | 4 |  |  | 4 | 2.5 | 1.6 | layout | boxlayout | checked |
| 81 | [Inline box decorations: box-decoration-break: clone, background-clip: text](gaps/lt-inline-decoration-painting.md) **(1 of 3 passes)** | 3 |  |  | 3 | 2 | 1.5 | paint | boxpaint | unconfirmed |
| 82 | [white-space: mixed collapse and preserve in one block](gaps/wpt-ref-white-space-mixed.md) **(2 of 3 pass)** | 3 |  | 3 |  | 2 | 1.5 | layout | boxlayout | checked |
| 83 | [A block inside an inline together with floats or a relative position](gaps/wpt-ref-block-in-inline.md) **(2 of 4 pass)** | 4 |  | 4 |  | 3 | 1.3 | paint | paintcompose | checked |
| 84 | [Paint singletons](gaps/lt-paint-edge-cases.md) | 2 |  |  | 2 | 1.5 | 1.3 | paint | boxpaint | unconfirmed |
| 85 | [Auto margins on a block box, and max-height separating margins](gaps/wpt-ref-block-width-margin-edge.md) **(1 of 2 passes)** | 2 |  | 2 |  | 1.5 | 1.3 | layout | boxlayout | checked |
| 86 | [Root element: display none on html, and margin collapsing through the root](gaps/wpt-ref-root-element.md) **(1 of 2 passes)** | 2 |  | 2 |  | 1.5 | 1.3 | paint | paintcompose | checked |
| 87 | [Bidirectional text in lines with inline boxes](gaps/wpt-ref-bidi-lines.md) **(1 of 2 passes)** | 2 |  | 2 |  | 2 | 1.0 | layout | boxlayout | checked |
| 88 | [:host inside :is()/:not() in declarative shadow DOM, and :visited inside :is()/:where()](gaps/wpt-ref-shadow-and-visited-selectors.md) **(done: 2 of 2 pass)** | 2 |  | 2 |  | 2 | 1.0 | document | domtree, cssparse | checked |
| 89 | [@keyframes in a tree scope with var() and anchor positioning](gaps/wpt-ref-anchor-positioning.md) | 1 |  | 1 |  | 3 | 0.3 | style | animtimeline, cssstyle | checked |
| 90 | [line-clamp, max-lines, block-ellipsis and continue: the current draft](gaps/css-line-clamp-current-draft.md) **(done: 38 pass)** (opened 2026-12-22) | 38 | 37 |  | 1 | 2 | 19.0 | style | cssparse, cssstyle, svgdom | checked |
| 91 | [overflow-clip-margin: negative lengths](gaps/css-overflow-clip-margin-negative.md) **(done: 8 pass)** (opened 2026-12-22) | 8 | 8 |  |  | 0.5 | 16.0 | style | cssparse, svgdom | checked |
| 92 | [text-spacing-trim: normal, space-first, trim-start and trim-both](gaps/css-text-spacing-trim-values.md) **(done: 13 pass)** (opened 2026-12-22) | 13 | 13 |  |  | 1.5 | 8.7 | style | cssparse, cssstyle, textshape | checked |
| 93 | [font-size-adjust: from-font reads the fallback font in the WPT runner](gaps/wpt-web-font-in-runner.md) **(done: 3 pass)** (opened 2026-12-22) | 3 | 3 |  |  | 1.5 | 2.0 | harness issue | - | checked |
| 94 | [Grid lanes: how many times an intrinsic auto repeat repeats](gaps/grid-lanes-intrinsic-auto-repeat-count.md) **(done: 12 pass, 2 moved to group 114)** (opened 2026-12-22) | 14 | 14 |  |  | 3 | 4.7 | layout | boxlayout | checked |
| 95 | [size as a shorthand of width and height: the name is the @page descriptor](gaps/css-size-shorthand-name.md) (opened 2026-12-22) **(done with the package's patch: 10 pass)** | 10 | 10 |  |  | 2 | 5.0 | style | cssparse, cssstyle | checked |
| 96 | [Reversed counters count down: counter-reset: reversed(name) without an integer](gaps/css-counter-reversed-count-down.md) **(done: 56 of 62 pass)** (opened 2026-12-22) | 62 |  | 62 |  | 3 | 20.7 | layout | rendertree | checked |
| 97 | [Pages that need the default font to match another font](gaps/lt-default-font-metrics.md) **(1 of 4 passes)** (opened 2026-12-22) | 4 |  |  | 4 | 1 | 4.0 | harness issue | - | checked |
| 100 | [fit-content() and stretch(): the argument in layout](gaps/fit-content-function-layout.md) (opened 2026-12-22) | 2 |  | 2 |  | 2 | 1.0 | layout | boxlayout, svgdom | checked |
| 101 | [Values one test requires and another forbids: cursor with gradients, opacity: auto, line-break: after-white-space](gaps/wpt-contradicting-value-tests.md) (opened 2026-12-22) | 6 | 6 |  |  | 0.5 | 12.0 | harness issue | - | checked |
| 102 | [text-autospace and text-spacing-trim: the initial value normal](gaps/css-text-spacing-initial-values.md) (opened 2026-12-22) | 2 | 2 |  |  | 3 | 0.7 | layout | cssparse, fontvalues, fontcore, boxlayout | checked |
| 103 | [Columns: a box that cannot be split goes past the end of the column](gaps/css-multicol-unsplittable-boxes.md) (opened 2026-12-22) | 20 |  | 20 |  | 8 | 2.5 | layout | rendertree, boxlayout | checked |
| 104 | [Columns: which break to take when every break is one to avoid](gaps/css-multicol-break-priorities.md) (opened 2026-12-22) | 6 |  | 6 |  | 5 | 1.2 | layout | rendertree, boxlayout | checked |
| 105 | [Columns: spanners that move, overlap or leave a box with a height](gaps/css-multicol-nested-spanners.md) (opened 2026-12-22) | 15 |  | 15 |  | 7 | 2.1 | layout | rendertree, boxlayout | checked |
| 106 | [columns: the column height in the shorthand](gaps/css-multicol-columns-shorthand-height.md) **(done: 2 pass)** (opened 2026-12-22) | 2 |  | 2 |  | 1 | 2.0 | style | cssparse, cssstyle | checked |
| 107 | [box-decoration-break: clone on a box that is split between columns](gaps/css-multicol-decoration-clone.md) (opened 2026-12-22) | 3 |  | 3 |  | 3 | 1.0 | layout | rendertree, boxpaint | checked |
| 108 | [Multi-column: seven separate causes](gaps/css-multicol-other.md) (opened 2026-12-22) | 7 |  | 7 |  | 6 | 1.2 | layout | rendertree, boxlayout, cssparse | checked |
| 109 | [Sticky positioning tests that scroll from a script](gaps/css-position-sticky-scripted-scroll.md) (opened 2026-12-22) | 9 |  | 9 |  | 0.5 | 18.0 | harness issue | - | checked |
| 110 | [Baseline content alignment in grid items: align-content: baseline](gaps/grid-baseline-content-alignment.md) **(done: 3 of 12 pass, 9 moved)** (opened 2026-12-22) | 12 |  | 12 |  | 4 | 3.0 | layout | rendertree, boxlayout | checked |
| 111 | [The baselines and heights of multi-column containers](gaps/multicol-container-baselines.md) (opened 2026-12-22) **(done: 9 of 9 pass)** | 9 |  | 9 |  | 2 | 4.5 | layout | boxlayout | checked |
| 112 | [Form controls as grid and flex items: fixed theme sizes, button text colour, overflow of text fields](gaps/grid-form-control-items.md) (opened 2026-12-22) | 9 |  | 9 |  | 2 | 4.5 | style | cssstyle | checked |
| 113 | [Grid: sizes that depend on each other across the two axes](gaps/grid-track-sizing-cycles.md) (opened 2026-12-22) **(3 of 9 pass)** | 9 |  | 9 |  | 5 | 1.8 | layout | rendertree, boxlayout | checked |
| 114 | [Grid and flexbox tests whose reference does not follow the specification or needs another font](gaps/grid-tests-against-reference.md) (opened 2026-12-22) | 35 | 2 | 33 |  | 1 | 35.0 | harness issue | - | checked |
| 115 | [Tables: collapsed borders of spanning cells and groups](gaps/css-tables-collapsed-borders.md) (opened 2026-12-22) | 4 |  | 4 |  | 3 | 1.3 | layout | rendertree, boxpaint | checked |
| 116 | [Tables: white space, collapsed tracks and overflow](gaps/css-tables-other.md) (opened 2026-12-22) | 7 |  | 7 |  | 4 | 1.8 | layout | rendertree | checked |
| 117 | [Flexbox: aspect ratios, form controls and intrinsic sizes of items](gaps/css-flexbox-form-controls-and-intrinsic-sizes.md) **(done: 6 of 12 pass, 6 moved)** (opened 2026-12-22) | 12 |  | 12 |  | 6 | 2.0 | layout | boxlayout, rendertree | checked |
| 118 | [Flexbox: safe alignment, paint order, vertical -webkit-box and text at fractions of a pixel](gaps/css-flexbox-other.md) **(done: 3 of 9 pass, 6 moved)** (opened 2026-12-22) | 9 |  | 9 |  | 4 | 2.2 | layout | boxlayout, boxpaint | checked |
| 119 | [Two tests that a render tree dump of WebKit contradicts](gaps/wpt-against-render-tree-dumps.md) (opened 2026-12-22) | 2 |  | 2 |  | 0.5 | 4.0 | layout | - | checked |
| 120 | [flex-wrap: balance and flex-line-count](gaps/css-flex-wrap-balance.md) (opened 2026-12-22) | 29 |  | 29 |  | 4 | 7.2 | style | cssparse, svgdom, boxlayout | checked |
| 121 | [Static position in text that runs in the other direction](gaps/css-position-static-position-rtl.md) **(done: 19 of 19 pass)** (opened 2026-12-22) | 19 |  | 19 |  | 3 | 6.3 | layout | boxlayout, rendertree | checked |
| 122 | [Absolute positioning in an inline box that is split over lines](gaps/css-position-inline-containing-block.md) **(done: 11 pass)** (opened 2026-12-22) | 11 |  | 11 |  | 3 | 3.7 | layout | rendertree | checked |
| 123 | [Relative positioning of table rows with a percentage](gaps/css-position-relative-table-parts.md) **(done: 3 of 3 pass)** (opened 2026-12-22) | 3 |  | 3 |  | 1 | 3.0 | layout | rendertree | checked |
| 124 | [Positioning: fractions of a pixel, and sticky boxes in right-to-left scrollers](gaps/css-position-other.md) **(done: 4 of 5 pass, 1 moved)** (opened 2026-12-22) | 5 |  | 5 |  | 3 | 1.7 | layout | rendertree, boxpaint | checked |
| 121 | [Static position in text that runs in the other direction](gaps/css-position-static-position-rtl.md) (opened 2026-12-22) | 19 |  | 19 |  | 3 | 6.3 | layout | boxlayout, rendertree | checked |
| 123 | [Relative positioning of table rows with a percentage](gaps/css-position-relative-table-parts.md) (opened 2026-12-22) | 3 |  | 3 |  | 1 | 3.0 | layout | rendertree | checked |
| 124 | [Positioning: fractions of a pixel, and sticky boxes in right-to-left scrollers](gaps/css-position-other.md) (opened 2026-12-22) | 5 |  | 5 |  | 3 | 1.7 | layout | rendertree, boxpaint | checked |
| 125 | [Tables: background images of rows and columns behind cells that span](gaps/css-tables-track-backgrounds.md) (opened 2026-12-22) | 4 |  | 4 |  | 2 | 2.0 | paint | boxpaint | checked |
| 126 | [3D transforms: perspective, preserve-3d, depth order and hidden back faces](gaps/paint-3d-rendering-contexts.md) **(80 of 82 pass)** (opened 2026-12-22) | 82 |  | 82 |  | 4 | 20.5 | paint | paintcompose, paintlist, pixpaint | checked |
| 127 | [Backgrounds: sizes of images without a ratio, the canvas background, fixed and local attachment](gaps/paint-background-images.md) **(29 of 36 pass)** (opened 2026-12-22) | 36 |  | 36 |  | 2 | 18.0 | paint | paintcompose, rendertree | checked |
| 128 | [Masks: <mask> elements as layers, mask-clip: no-clip, one mask per fragment](gaps/paint-mask-layers.md) **(5 of 9 pass)** (opened 2026-12-22) | 9 |  | 9 |  | 2 | 4.5 | paint | paintcompose, cssstyle | checked |
| 129 | [Masks, clip paths, reference boxes and 3D transforms of SVG elements](gaps/svg-mask-and-clip-path.md) **(3 of 40 pass)** (opened 2026-12-22) | 40 |  | 39 | 1 | 6 | 6.7 | paint | paintcompose, rendertree, svgdom | checked |
| 130 | [clip-path on inlines and with reference boxes](gaps/paint-clip-path-boxes.md) **(3 of 17 pass)** (opened 2026-12-22) | 17 |  | 17 |  | 2 | 8.5 | paint | paintcompose, rendertree | checked |
| 131 | [border-shape (CSS Borders 4)](gaps/css-border-shape.md) (opened 2026-12-22) | 35 |  | 35 |  | 8 | 4.4 | style | cssparse, cssstyle, rendertree, paintcompose | checked |
| 132 | [corner-shape (CSS Borders 4)](gaps/css-corner-shape.md) **(26 of 56 pass)** (opened 2026-12-22) | 56 |  | 56 |  | 4 | 14.0 | paint | rendertree, paintcompose, paintlist | checked |
| 133 | [Equal images fail where a test's fuzzy range starts above zero for one of its two numbers](gaps/wpt-fuzzy-zero-range.md) **(done: 8 of 8 pass)** (opened 2026-12-22) | 8 |  | 8 |  | 0.2 | 40.0 | harness issue | - | checked |
| 134 | [Gradients: wide colours, none components, hue interpolation, a single stop](gaps/paint-gradients.md) **(12 of 14 pass)** (opened 2026-12-22) | 14 |  | 14 |  | 2 | 7.0 | paint | pixpaint | checked |
| 135 | [Newer CSS values that painting tests use](gaps/css-values-in-painting-tests.md) (opened 2026-12-22) | 28 |  | 28 |  | 9 | 3.1 | style | cssparse, cssstyle | checked |
| 136 | [Colours: rec2020 with gamma 2.4, and Lab colours as light as white](gaps/gfx-colour-conversions.md) **(done: 18 of 18 pass)** (opened 2026-12-22) | 18 |  | 18 |  | 0.5 | 36.0 | paint | gfxtypes | checked |
| 137 | [image-orientation on backgrounds and borders, and in PNG files](gaps/paint-image-orientation.md) **(8 of 10 pass)** (opened 2026-12-22) | 10 |  | 10 |  | 1.5 | 6.7 | paint | paintcompose, pixpaint, imgcodec | checked |
| 138 | [background-clip: text and border-area](gaps/paint-background-clip-text.md) **(3 of 9 pass)** (opened 2026-12-22) | 9 |  | 9 |  | 2 | 4.5 | paint | paintcompose, pixpaint | checked |
| 139 | [Shadows, rounded corners and border images: spread radii, fragments, whole tiles](gaps/paint-shadows-and-borders.md) **(6 of 14 pass)** (opened 2026-12-22) | 14 |  | 14 |  | 3 | 4.7 | paint | paintcompose, paintlist, rendertree | checked |
| 140 | [Pages that differ from their reference by rounding or edge antialiasing](gaps/paint-rounding-differences.md) (opened 2026-12-22) | 17 |  | 17 |  | 4 | 4.2 | paint | pixpaint | checked |
| 141 | [Painting tests that fail before painting: style, layout and SVG images](gaps/style-and-layout-in-painting-tests.md) (opened 2026-12-22) | 9 |  | 9 |  | 4 | 2.2 | layout | rendertree, cssstyle | probable |
| 160 | [Upright vertical text: origin, advance and vertical forms](gaps/lt-upright-vertical-origin.md) (opened 2026-12-23; tests from groups 68 and 205) | 4 |  | 2 | 2 | 3 | 1.3 | paint | textshape, fontcore | checked |
| 150 | [Flexbox: an item with a small width counts with its content in the size of its container](gaps/css-flexbox-content-contributions.md) (opened 2026-12-23) | 2 |  | 2 |  | 2 | 1.0 | layout | boxlayout | checked |
| 151 | [Tests that need scroll bars that take up space](gaps/tests-with-classic-scrollbars.md) (opened 2026-12-23) | 1 |  | 1 |  | 1 | 1.0 | harness issue | - | checked |
| 152 | [-webkit-box in a vertical writing mode](gaps/css-webkit-box-vertical.md) (opened 2026-12-23) | 1 |  | 1 |  | 3 | 0.3 | style | cssstyle, boxlayout | checked |
| | **All 89 groups** | **1752** | **1461** | **120** | **171** | **170.5** | | | | |

The totals above are those of the first triage. Groups 90 to 95 hold tests of earlier groups that still fail for a new cause (90 to 92 from group 1, 93 from group 39, 94 from group 4, 95 from group 15); they are not new failures, so they are not added to the totals. Group 96 holds 62 reftests of `css/css-lists` that failed in the baseline but were in no group of the first triage; they are not added to the totals either. Group 97 holds four LayoutTests that passed before group 16 was done; they are not in the totals either. Group 100 holds two reftests that failed in the baseline but were in no group, group 101 five tests of group 49, and group 102 two tests of group 7; none is added to the totals. Groups 110 to 114 hold the 61 tests of `css/css-grid` that fail after `gap-grid-lanes`: 59 reftests that were in no group, because grid tests were enrolled after the triage (#175), and two cases of group 94. They are not added to the totals. Groups 103 to 109 and 115 to 125 hold the 166 reftests of `css/css-multicol`, `css/css-flexbox`, `css/css-tables` and `css/css-position` that still fail after the package `gap-flex-table-columns`, with its patch to files outside its paths applied; these areas were enrolled after the first triage, so they are not in the totals. Two more failures of `css/css-flexbox` are group 100. Groups 150 to 152 hold four tests of groups 117 and 118 with causes of their own; they are not new failures.

## Progress

| Group | Package | Result |
|---|---|---|
| 1. Turn on the CSS properties WebKit ships switched off | `gap-css-a` (2026-12-22) | Done. 176 of 235 tests pass; 59 still fail and moved to groups 90 (38), 91 (8) and 92 (13). |
| 5. CSS Align 3: flow-start and flow-end | `gap-css-a` (2026-12-22) | Done. 103 of 103 pass. |
| 7. CSS Text 4: text-autospace values, text-spacing and text-autospace-size | `gap-text-spacing` (2026-12-22) | Done. 77 of 79 pass; the 2 of the initial value `normal` moved to group 102 ([brief](gaps/css-text-autospace-spacing.md)). |
| 92. text-spacing-trim: normal, space-first, trim-start and trim-both | `gap-text-spacing` (2026-12-22) | Done. 13 of 13 pass (parsing, computed values and animation; shaping treats the four values as `space-all`). |
| 9. Align: overflow-position keywords before normal | `gap-css-a` (2026-12-22) | Done. 34 of 34 pass. |
| 20. Serialization details of five properties | `gap-selectors` (2026-12-22), `cssstyle-complete` (2026-12-29) | Partly done: 21 of 29 pass. Left are `mask` in the whole engine (7) and the digits of `hue-rotate` (1) ([brief](gaps/css-serialization-details.md)). |
| 31. Selectors: class-name prefix selectors | `gap-selectors` (2026-12-22) | Done. 24 of 24 pass. |
| 37. Selectors: :has-slotted | `gap-selectors` (2026-12-22) | Done. 19 of 19 pass. The pseudo-class entry is in `webkit/Source/WebCore/css/CSSPseudoSelectors.json`, outside the package's paths, so the package's patch has to be applied with it. |
| 45. Selectors: forgiving lists, :is()/:where() edge cases and ::part() | `gap-selectors` (2026-12-22) | Done. 8 of 8 pass. |
| 61. :nth-last-child(An+B of S) | `gap-selectors` (2026-12-22) | Done. 4 of 4 pass. |
| 88. :host inside :is()/:not(), and :visited inside :is()/:where() | `gap-selectors`, `gap-visited-is` (2026-12-22) | Done. 2 of 2 pass. A rule with `:link` or `:visited` inside `:is()`, `:where()` or `:not()` is matched once per link state ([brief](gaps/wpt-ref-shadow-and-visited-selectors.md)). |
| 4. grid-template-columns and -rows: repeat(auto-fill or auto-fit) with intrinsic track sizes | `gap-css-b` (2026-12-22) | Done. 92 of 106 pass; 14 need the repetitions counted from the items in a grid lanes container and moved to group 94. |
| 10. display: multi-keyword forms of list-item | `gap-css-b` (2026-12-22) | Done. 64 of 64 pass with the package's patch to files outside its paths (`gap-css-b.needs-outside.patch`). |
| 12. display: run-in | `gap-css-b` (2026-12-22) | Done. 54 of 54 pass with the same patch. |
| 14. font-language-override | `gap-css-b` (2026-12-22) | Done. 21 of 21 pass with the same patch. |
| 15. CSS Sizing 4: size, min-size and max-size | `gap-css-b` (2026-12-22) | Done. 28 of 38 pass; the 10 of `size` moved to group 95. |
| 16. Inline content sits one pixel low with the default serif font | `gap-font-strut` (2026-12-22) | Done. 38 of 38 pass, with 8 more WPT tests and 31 LayoutTests. No WPT test regressed. Four LayoutTests that depend on the old metrics no longer pass (group 97). |
| 96. Reversed counters count down | `gap-counter-reversed` (2026-12-22) | Done for 56 of 62 reftests (WPT 17,567 of 19,302 cases pass, no regression). The 6 that remain are named in the [brief](gaps/css-counter-reversed-count-down.md). `fast/css/counters/counter-list-item.html` of the LayoutTests, which expects two different numbers for one counter, no longer passes and was removed from `tests/layouttests/pass.txt` ([DECISIONS.md](../DECISIONS.md#2026-12-22-the-list-item-number-comes-from-the-counter-tree)). |
| 36. HTML parser: U+0000 and U+FFFD handling and the frameset-ok flag | `gap-parser-anim` (2026-12-22) | Done. 13 of 13 pass. |
| 53. HTML parser: form element pointer inside template contents | `gap-parser-anim` (2026-12-22) | Done. 2 of 2 pass. |
| 43. getComputedTiming().startTime and endTime | `gap-parser-anim` (2026-12-22) | Done. 6 of 6 pass. The IDL member and the Rust field are not enabled (docs/STUBS.md). |
| 46. stroke-linejoin animates discretely | `gap-parser-anim` (2026-12-22) | Done. 5 of 5 pass. The property was already discrete; the WPT runner made SVG elements outside an `<svg>` root, which do not animate. |
| 38. Web animations: image values animate discretely | `gap-parser-anim` (2026-12-22) | Done. 12 of 12 pass. The change is one function in `cssstyle` (`crossfadeBlend`). |
| 89. @keyframes in a tree scope with var() and anchor positioning | `gap-parser-anim` (2026-12-22) | Still fails, cause confirmed: the page needs anchor positioning, which the engine does not do ([brief](gaps/wpt-ref-anchor-positioning.md)). |
| 44. Text after an inline-block or float is offset by a fraction of a pixel | `gap-inline-floats` (2026-12-22) | 0 of 14 pass. Ten tests have the right layout and differ in the anti-aliasing of glyphs, four want another baseline than WebKit gives. ([brief](gaps/wpt-ref-subpixel-text-offset.md#result)) |
| 54. Floats: negative margins and image floats | `gap-inline-floats`, `gap-block-floats` (2026-12-22) | 6 of 7 pass. Four tests showed the outline of an image without a source, one a block with a negative margin beside a float. The one that fails depends on the width of a word. ([brief](gaps/lt-floats-legacy.md#result)) |
| 55. Floats that do not fit beside the line are placed too high or overlap | `gap-inline-floats`, `gap-block-floats` (2026-12-22) | 7 of 12 pass. Lines treated a float as a place to break unbreakable content, and ignored floats without height. No current browser passes four of the 5 that fail, and one contradicts tests of WebKit. ([brief](gaps/wpt-ref-float-does-not-fit.md#result)) |
| 60. inline-block with vertical-align: bottom and a bottom margin | `gap-inline-floats` (2026-12-22) | 0 of 4 pass. The tests and their reference are different pages. ([brief](gaps/wpt-ref-inline-block-valign-margin.md#result)) |
| 62. Text layout singletons | `gap-inline-floats` (2026-12-22) | 3 of 10 pass. Glyphs and widths of fonts the machine does not have or that differ from the ones the tests were made with, and one difference of paint. None is in the inline layout code. ([brief](gaps/lt-text-layout-edge-cases.md#result)) |
| 66. Hyphenation (hyphens: auto and soft hyphen rendering) | `gap-inline-floats` (2026-12-22) | 3 of 9 pass. There was no hyphenation. English text is hyphenated now; the tests that remain have the line breaks of another dictionary or font written into the reference. ([brief](gaps/lt-hyphenation.md#result)) |
| 68. Vertical writing mode text | `gap-inline-floats` (2026-12-22) | 1 of 6 passes. A decoration line is snapped to device pixels along the text in vertical modes; the others need fonts or widths the machine does not have. ([brief](gaps/lt-vertical-text.md#result)) |
| 69. A box that makes its own formatting context next to a float: margins and size | `gap-inline-floats`, `gap-block-floats` (2026-12-22) | 3 of 6 pass. Margins beside a float are counted once per side now. Two that fail overlap a float outside of the container in every browser, one is about a table with a wide caption. ([brief](gaps/wpt-ref-bfc-beside-float.md#result)) |
| 70. Line box and intrinsic size details | `gap-inline-floats` (2026-12-22) | 3 of 6 pass. Three tests needed the metrics of group 16; the others disagree with their reference or with a test of WebKit. ([brief](gaps/wpt-ref-line-box-sizing.md#result)) |
| 72. text-overflow: ellipsis placement | `gap-inline-floats` (2026-12-22) | 2 of 4 pass. The page does not focus the element with `autofocus`; the two float tests are rendered without a difference and fail because they ask for one. ([brief](gaps/lt-text-overflow.md#result)) |
| 73. Clearance: when a cleared block gets no clearance | `gap-inline-floats`, `gap-block-floats` (2026-12-22) | 3 of 4 pass. Clearance is decided from every margin that collapses. The one that fails is about the baseline of a table with empty cells. ([brief](gaps/wpt-ref-clearance.md#result)) |
| 79. Block and inline layout singletons | `gap-block-floats` (2026-12-22) | 3 of 5 pass, two of them before. The list marker beside a flex container is fixed; one test needs a script, one is table layout. ([brief](gaps/lt-block-inline-layout-edge-cases.md#result)) |
| 80. text-box-edge and text-box-trim | `gap-block-floats` (2026-12-22) | 0 of 4 pass. One reference has the metrics of another font, two follow an older draft, one needs `line-fit-edge`, which is off as in WebKit. ([brief](gaps/lt-text-box-trim.md#result)) |
| 83. A block inside an inline together with floats or a relative position | `gap-block-floats` (2026-12-22) | 2 of 4 pass, both before. The layout is right; floats in an inline box with an offset or a layer are painted without them. ([brief](gaps/wpt-ref-block-in-inline.md#result)) |
| 85. Auto margins on a block box, and max-height separating margins | `gap-block-floats` (2026-12-22) | 1 of 2 passes. The other contradicts a test that passes. ([brief](gaps/wpt-ref-block-width-margin-edge.md#result)) |
| 86. Root element: display none on html, and margin collapsing through the root | `gap-block-floats` (2026-12-22) | 1 of 2 passes. The background image of the root element starts at its box now. The other contradicts CSS Backgrounds 3. ([brief](gaps/wpt-ref-root-element.md#result)) |
| 82. white-space: mixed collapse and preserve in one block | `gap-inline-floats` (2026-12-22) | 2 of 3 pass. One stray pixel of paint, the metrics of group 16, and one conflict with a test of WebKit. ([brief](gaps/wpt-ref-white-space-mixed.md#result)) |
| 87. Bidirectional text in lines with inline boxes | `gap-inline-floats` (2026-12-22) | 1 of 2 passes. White space did not collapse across bidi control characters; the other test has the right layout. ([brief](gaps/wpt-ref-bidi-lines.md#result)) |
| 17. fit-content(&lt;length-percentage>) and stretch() as sizes | `gap-css-c` (2026-12-22) | Done. 46 of 46 pass. The argument is not used by layout yet: group 100. |
| 18. CSS Text 4: hyphenate-limit-chars and hyphenate-limit-lines | `gap-css-c` (2026-12-22) | Done. 30 of 30 pass. |
| 19. font-synthesis: position and oblique-only | `gap-css-c` (2026-12-22) | Done. 29 of 29 pass. |
| 21. CSS Overflow 5: scroll-marker-group, scroll-target-group and scroll-axis-lock | `gap-css-c` (2026-12-22) | Done. 42 of 42 pass (parsing and computed values). |
| 25. CSS Fonts 5: text-fit | `gap-css-c` (2026-12-22) | Done. 20 of 20 pass (parsing and computed values). |
| 27. CSS Text 4: word-space-transform | `gap-css-c` (2026-12-22) | Done. 12 of 12 pass (parsing and computed values). |
| 28. CSS Multicol 2: column-height and column-wrap | `gap-css-c` (2026-12-22) | Done. 20 of 20 pass (computed values and animation). |
| 30. user-select (unprefixed) and interactivity | `gap-css-c` (2026-12-22) | Done. 18 of 18 pass. |
| 33. CSS Text 4: text-align-all and text-align: justify-all | `gap-css-c` (2026-12-22) | Done. 8 of 8 pass. |
| 49. Four small value additions: opacity: auto, outline-color: auto, word-break: auto-phrase and manual, cursor with gradients | `gap-css-c` (2026-12-22) | Done. 4 of 9 pass; the 5 that other WPT tests contradict moved to group 101. |
| 90. line-clamp, max-lines, block-ellipsis and continue: the current draft | `gap-css-c` (2026-12-22) | Done. 38 of 38 pass, the LayoutTest included. |
| 91. overflow-clip-margin: negative lengths | `gap-css-c` (2026-12-22) | Done. 8 of 8 pass. |
| 26. Relative colour syntax: the alpha() function | `gap-css-values` (2026-12-22) | Done. 25 of 25 pass. |
| 29. symbols() as list-style-type | `gap-css-lists` (2026-12-22) | Done. 18 of 18 pass. |
| 51. cross-fade() images | `gap-css-values` (2026-12-22) | Done. 8 of 8 pass. |
| 8. font-palette: palette-mix() | `gap-css-d` (2026-12-22), `gap-css-f` (2026-12-24) | Done. 78 of 78 pass (parsing and computed values). The mixed colours are painted since 2026-12-24. |
| 32. Align: baseline for content alignment, and anchor-center only for self-alignment | `gap-css-d` (2026-12-22) | Done. 8 of 8 pass. |
| 39. Computed values that keep a keyword or an angle | `gap-css-d` (2026-12-22) | Done. 2 of 6 pass. The 4 background-position cases contradict their own test file and stay failing ([brief](gaps/css-computed-value-keywords.md)). |
| 94. Grid lanes: how many times an intrinsic auto repeat repeats | `gap-grid-lanes` (2026-12-22) | Done. 12 of 14 pass; the other two contradict the rest of their files and moved to group 114. |
| 57. min-width and max-width on table-column-group | `gap-flex-table-columns` (2026-12-22) | Done. 6 of 6 pass. |
| Multi-column, flexbox, tables and positioning (enrolled after the first triage) | `gap-flex-table-columns` (2026-12-22) | Of 315 failing reftests, 147 pass. Tests of other areas pass too: seven of `css/css-grid` (group 111) and group 57. The rest is in group 100 (2) and the groups 103 to 109 and 115 to 125 (166), each with a checked cause. The layout of `column-height` and `column-wrap` works (group 28 made them parse). |
| 126. 3D transforms: perspective, preserve-3d, depth order and hidden back faces | `gap-paint` (2026-12-22) | Partly done. 80 of 82 pass with the package's changes outside its paths, 77 without them; the causes of the other 2 are in the [brief](gaps/paint-3d-rendering-contexts.md). |
| 127. Backgrounds: sizes of images without a ratio, the canvas background, fixed and local attachment | `gap-paint` (2026-12-22) | Partly done. 29 of 36 pass; the causes of the other 7 are in the [brief](gaps/paint-background-images.md). |
| 128. Masks: <mask> elements as layers, mask-clip: no-clip, one mask per fragment | `gap-paint` (2026-12-22); `gap-paint-2` (2026-12-24) | Partly done. 5 of 9 pass, one of them since backdrop filters are drawn; the causes of the other 4 are in the [brief](gaps/paint-mask-layers.md). |
| 130. clip-path on inlines and with reference boxes | `gap-paint` (2026-12-22) | Partly done. 3 of 17 pass; the causes of the other 14 are in the [brief](gaps/paint-clip-path-boxes.md). |
| 132. corner-shape (CSS Borders 4) | `gap-paint` (2026-12-22); `gap-paint-2` (2026-12-24) | Partly done. 26 of 56 pass, two of them since backdrop filters are drawn; the causes of the other 30 are in the [brief](gaps/css-corner-shape.md). |
| 133. Equal images fail where a test's fuzzy range starts above zero for one of its two numbers | `gap-paint` (2026-12-22) | Done. 8 of 8 pass with the package's changes outside its paths, 0 without them. |
| 134. Gradients: wide colours, none components, hue interpolation, a single stop | `gap-paint` (2026-12-22) | Partly done. 12 of 14 pass; the causes of the other 2 are in the [brief](gaps/paint-gradients.md). |
| 136. Colours: rec2020 with gamma 2.4, and Lab colours as light as white | `gap-paint` (2026-12-22) | Done. 18 of 18 pass with the package's changes outside its paths, 0 without them. |
| 137. image-orientation on backgrounds and borders, and in PNG files | `gap-paint` (2026-12-22) | Partly done. 8 of 10 pass with the package's changes outside its paths, 5 without them; the causes of the other 2 are in the [brief](gaps/paint-image-orientation.md). |
| 138. background-clip: text and border-area | `gap-paint` (2026-12-22) | Partly done. 3 of 9 pass; the causes of the other 6 are in the [brief](gaps/paint-background-clip-text.md). |
| 139. Shadows, rounded corners and border images: spread radii, fragments, whole tiles | `gap-paint` (2026-12-22) | Partly done. 6 of 14 pass with the package's changes outside its paths, 5 without them; the causes of the other 8 are in the [brief](gaps/paint-shadows-and-borders.md). |
| 50. Language-dependent font choice and shaping | `gap-text-fonts-g` (2026-12-23) | Closed. 4 of 12 pass, all since the test fonts. The others need fonts we do not have, or the fonts and system language of macOS. ([brief](gaps/lt-locale-fonts.md#result)) |
| 58. Emoji presentation and colour emoji fonts | `gap-text-fonts-g` (2026-12-23) | Closed. 4 of 8 pass, all since the test fonts. The others have Apple's emoji written into the reference. ([brief](gaps/lt-emoji.md#result)) |
| 59. Kerning, feature properties, synthetic bold, font collections, SVG-in-OpenType | `gap-text-fonts-g` (2026-12-23) | 6 of 8 pass. Fixed: text that differs only in kerning, named faces of font collections, SVG glyphs, `optimizeSpeed`, oblique angles. ([brief](gaps/lt-font-features-and-synthesis.md#result)) |
| 66. Hyphenation (hyphens: auto and soft hyphen rendering) | `gap-text-fonts-g` (2026-12-23) | Checked again: no change, 3 of 9 pass. British patterns are not in the repository, and no test of the group needs them. ([brief](gaps/lt-hyphenation.md#result)) |

Together `gap-text-fonts-g` made 8 more web-platform-tests and 4 more LayoutTests pass, with no regression in either baseline.

| 121. Static position in text that runs in the other direction | `gap-layout-f` (2026-12-23) | Done. 19 of 19 pass. ([brief](gaps/css-position-static-position-rtl.md)) |
| 122. Absolute positioning in an inline box that is split over lines | `gap-layout-f` (2026-12-23) | Done. 10 of 10 pass. ([brief](gaps/css-position-inline-containing-block.md)) |
| 123. Relative positioning of table rows with a percentage | `gap-layout-f` (2026-12-23) | Done. 3 of 3 pass. ([brief](gaps/css-position-relative-table-parts.md)) |
| 124. Positioning: fractions of a pixel, and sticky boxes in right-to-left scrollers | `gap-layout-f` (2026-12-23) | Done. 4 of 5 pass; one differs in the edge pixels of its text only and moved to group 44. ([brief](gaps/css-position-other.md)) |
| 117. Flexbox: aspect ratios, form controls and intrinsic sizes of items | `gap-layout-f` (2026-12-23) | Done. 6 of 12 pass; the other six have causes outside flex layout and moved to groups 112 (3), 150 (2) and 151 (1). ([brief](gaps/css-flexbox-form-controls-and-intrinsic-sizes.md)) |
| 118. Flexbox: safe alignment, paint order, vertical -webkit-box and text at fractions of a pixel | `gap-layout-f` (2026-12-23) | Done. 3 of 9 pass; the others moved to groups 44 (3), 114 (2) and 152 (1). ([brief](gaps/css-flexbox-other.md)) |
| 110. Baseline content alignment in grid items: align-content: baseline | `gap-layout-f` (2026-12-23) | Done. Baseline content alignment works. 3 of 12 pass; the references of 7 do not follow the specification (group 114), one differs in the edge pixels of its text (group 44), and one needs grids that break between columns (group 217). ([brief](gaps/grid-baseline-content-alignment.md)) |
| 113. Grid: sizes that depend on each other across the two axes | `gap-layout-f` (2026-12-23) | Partly done. 3 of 9 pass, and 3 moved to group 114. The 3 that are left need another order of sizing for subgrids that a grid lanes container places itself. ([brief](gaps/grid-track-sizing-cycles.md)) |
| 111. The baselines and heights of multi-column containers | `gap-flex-table-columns` (2026-12-22), `gap-layout-f` (2026-12-23) | Done. 9 of 9 pass. ([brief](gaps/multicol-container-baselines.md)) |
| 106. columns: the column height in the shorthand | `gap-decorations` (2026-12-24) | Done. 2 of 2 pass. ([brief](gaps/css-multicol-columns-shorthand-height.md)) |
| 22. Unprefixed box-decoration-break | `gap-css-e` (2026-12-22) | Done. 7 of 7 pass. |
| 24. Unprefixed initial-letter | `gap-css-e` (2026-12-22) | Done. 7 of 7 pass. |
| 35. Legacy values: margin-trim keyword pairs and line-break: after-white-space | `gap-css-e` (2026-12-22) | Done. 6 of 7 pass. The `line-break` case contradicts LayoutTests of WebKit that pass, and moved to group 101 ([brief](gaps/css-legacy-value-grammar.md)). |
| 47. background-clip: border-area | `gap-css-e` (2026-12-22) | Done. 7 of 7 pass. `border-area text` is painted with the package's patch to files outside its paths (`gap-css-e.needs-outside.patch`). |
| 48. caret-color with two colours | `gap-css-e` (2026-12-22) | Done. 7 of 7 pass (parsing and computed values). The second colour is not painted. |
| 23. ime-mode | `gap-css-e` (2026-12-22) | Done. 7 of 7 pass with the same patch. The property has no effect. |
| 42. SVG pathLength as a CSS property | `gap-css-e` (2026-12-22) | Done. 6 of 6 pass with the same patch. |
| 56. text-overflow with a string value | `gap-css-e` (2026-12-22) | Done. 6 of 6 pass with the same patch. |
| 95. size as a shorthand of width and height | `gap-css-e` (2026-12-22) | Done. 10 of 10 pass with the same patch. |

Together `gap-css-a` made 313 more tests pass, with no regression in either baseline.

Together `gap-selectors` made 56 more WPT tests pass in the committed state (24 + 19 + 8 + 4 + 1), and 9 more with the patch, with no regression in either baseline.

Together `gap-css-b` made 277 more WPT tests pass with its patch: 259 of its groups, three reftests that use inline list items, and 15 grid lanes reftests of intrinsic auto repeats that were enrolled after the triage (#175). Web-platform-tests 17,229 to 17,511 of 19,302 in the engine job, LayoutTests unchanged at 1,159 of 1,385, no regression. The run also passes 5 cases of group 20 that the baseline still listed as failing; they pass on main since the selectors package's patch was merged (#168), and the baseline now holds them. Without the patch the package does not build: its `CSSProperties.json` names the new value type and parser function.

Together `gap-parser-anim` made 26 more WPT tests pass in the committed state (13 + 2 + 6 + 5), and 12 more with the patch, with no regression in either baseline: web-platform-tests 17,567 to 17,593 of 19,302, LayoutTests unchanged at 1,158 of 1,385.

Together `gap-css-c` made 275 more tests pass together with its changes outside the package: 274 web-platform-tests, 17,613 to 17,887 of 19,302 in the engine job, and one LayoutTest, non-blank passes 1,162 to 1,163 of 1,385 (`fast/block/css-line-clamp-simple.html`), with no regression in either baseline. All of them are tests of its groups. Without the patch the package does not build: its `CSSProperties.json` names new value types and their storage.

Together `gap-inline-floats` made 10 more tests of its groups pass, 7 web-platform-tests and 3 LayoutTests, with no regression in either baseline. Its changes outside its paths added 15 more: 4 web-platform-tests and 11 LayoutTests, 9 of the 15 in these groups. The counts of the groups above are those of the first triage.

`gap-grid-lanes`, with its changes outside its paths, made 494 more web-platform-tests pass (292 without them), 17,937 to 18,443 of 19,302 in the engine job; the other 12 of the difference are list tests that merges after the last baseline update had fixed. LayoutTests are unchanged at 1,201 of 1,385 and 1,031 of 1,060 render tree dumps, with no regression in either baseline. 471 of them are in `css/css-grid`, where 2,540 of 2,601 pass now: grid lanes (CSS Grid 3) placement, stacking-axis alignment, track sizing, baselines, subgrids and `grid-lanes-direction`, the static position of absolutely positioned boxes in a grid, and intrinsic auto repeats. The other 23 are in `css/css-flexbox`: 21 files start with a byte order mark, which was read as text. With `main` at #197 merged, the engine job passes 20,669 of 21,756 web-platform-tests and 1,440 of 1,682 LayoutTests.

`gap-paint` made 138 reftests of the painting area pass that failed when the area was enrolled, and 195 with its changes outside its paths, with no regression in the web-platform-tests and one in the LayoutTests (`svg/compositing/svg-poster-circle.html`, group 129). It also sorted the 206 that remain by cause: most need a property that is not parsed yet, the shapes of `BorderShape`, or the SVG renderer.

Together `gap-css-e` made 44 more web-platform-tests pass in the committed state, 31,711 to 31,755 of 35,268 in the engine job, and 72 more with its patch, to 31,827. The LayoutTests are unchanged at 1,902 of 2,133, with no regression in either baseline. Of the 116, 63 are tests of its groups and 18 are tests of `path-length` in the SVG area, which was added after the groups were made. 33 are reftests that joined on 2026-12-23 ([wpt-coverage](wpt-coverage.md)): 23 of group 179, 4 of group 187, 3 of group 194, 2 of group 196 and 1 of group 172. The other two are reftests: `css/css-backgrounds/box-shadow/block-in-inline-fragmentation-001.html`, which sets `box-decoration-break`, and with the patch `css/css-backgrounds/background-clip/clip-border-area-text.html`.

## Script tests of the DOM and HTML

The groups above are failures of the engine tests. Groups 300 to 346 are failures of the [script tests](../TESTING.md#running-a-page-under-bun): pages of JavaScript that Bun runs on Margen's window. They sort the largest cause, "The engine gave another answer than the test expects", for `dom/`, `html/syntax/`, `html/dom/`, `html/semantics/`, `domparsing/` and `shadow-dom/` into what has to change. [gaps/script-dom-html.md](gaps/script-dom-html.md) has the counts, the cause of each group and how to count again.

<!-- script-groups:begin -->
| Whose | Groups | Tests failing |
|---|---|---|
| Engine | 300, 301, 302, 303, 305, 306 | 9 |
| C interface | 304, 321, 322, 323, 324 | 192 |
| Test layer | 310, 311, 312, 333 | 40 |
| Left out on purpose | 330, 331, 334, 335, 336 | 2,224 |
| Layout | 332 | 198 |
| Not in WebKit 2.54.3 | 340, 341, 342, 343, 344, 345, 346 | 1,537 |
| **All** | | **4,200** |
<!-- script-groups:end -->

The tests of `dom/`, `domparsing/`, `html/syntax/` and `html/dom/` that stop before they reach the engine, at a member, a frame or a setting that is not there, are in groups 425 to 431 and some of the groups above: [gaps/script-dom-members.md](gaps/script-dom-members.md).

## Script tests of animations

Groups 380 to 395 do the same for the script tests of animations, transitions and the Web Animations API, which run since 2026-12-24. [gaps/script-animations.md](gaps/script-animations.md) has the counts and the causes. Most of these failures are a value or a property that WebKit 2.54.3 does not have; each makes many tests fail, because a page checks it at several moments and in up to five ways.

<!-- script-groups-animations:begin -->
| Whose | Groups | Tests failing |
|---|---|---|
| Not in WebKit 2.54.3 | 380, 381, 382, 383, 384 | 6,172 |
| Switched off in WebKit | 395 | 154 |
| Layout | 385, 386, 387 | 908 |
| C interface | 388, 389 | 238 |
| Engine | 390, 391, 392, 394 | 80 |
| Left out on purpose | 393 | 9 |
| **All** | | **7,561** |
<!-- script-groups-animations:end -->

## Script tests of CSS syntax, the CSSOM and CSS parsing

Groups 410 to 424 are the failing script tests of `css/css-syntax/`, `css/cssom/` and of every `parsing/` directory under `css/`: pages that ask the engine to read a value, a selector or a rule and to write it again. [gaps/script-css-parsing.md](gaps/script-css-parsing.md) has the counts, the cause of each group, whose it is, and how to count again. About two in five of these tests are for properties and values that WebKit 2.54.3 does not have.

## Script tests of style

Groups 432 to 456 do the same for the script tests of style (custom properties, the cascade, values, selectors, media queries). [gaps/script-style.md](gaps/script-style.md) has the counts, the causes and the owners.

## By stage

| Stage | Groups | Tests | Effort (days) |
|---|---|---|---|
| style | 48 | 1354 | 79.5 |
| document | 8 | 160 | 16.5 |
| layout | 24 | 229 | 59.5 |
| paint | 12 | 64 | 28.5 |
| harness issue | 8 | 107 | 6.5 |

## By main crate

The first crate named by each group is its main one. A change in the main crate may need a smaller one in the others.

| Main crate | Groups | Tests | Effort (days) | Package in flight on it |
|---|---|---|---|---|
| `cssparse` | 44 | 1322 | 77 | cssom-live |
| `boxlayout` | 20 | 158 | 51 | boxlayout-2 and g5-modern |
| `(runner and test lists)` | 9 | 112 | 7.5 |  |
| `htmlparse` | 2 | 101 | 5 |  |
| `rendertree` | 1 | 62 | 3 |  |
| `textshape` | 7 | 50 | 16 | fonts-determinism |
| `animtimeline` | 3 | 47 | 5.5 | anim-live |
| `cssstyle` | 6 | 36 | 10 | cssom-live |
| `boxpaint` | 4 | 16 | 8.5 | g5-modern |
| `paintcompose` | 2 | 6 | 4.5 |  |
| `markdom` | 1 | 2 | 0.5 |  |
| `domtree` | 1 | 2 | 2 | cssom-live |

## What is already in flight

- `cssom-live` (owns `crates/cssstyle/**` and `crates/cssparse/**`): most style groups touch these crates, so they start after it merges. It may also fix some of them (for example computed values), which the next engine run shows.
- `anim-live` and `anim-wpt`: `anim-live` owns `crates/animtimeline/**` (the two web-animations groups and the animation-type cases of several property groups); `anim-wpt` owns `scripts/verify/wpt_cases.py`, where the comment-stripping fix of the group *WPT case reader counts test calls that are commented out* belongs.
- `fonts-determinism`: the bundled fonts. The 35 reftests that fail by one pixel with the default serif font, and most font groups of the LayoutTests, must be re-run after it merges before anyone works on them.
- `g5-modern` and `boxlayout-2`: the layout and paint families; the layout groups below change the same files.
- `wpt-bun-harness` and `wpt-metrics`: they change how the WPT tests are run and counted, which can change the totals of this page, not the groups.

## Decisions made here

Decided for the groups below; the package that builds the group records each one in `docs/DECISIONS.md` and, where a feature is left out, in `docs/STUBS.md`:

1. **CSS flags that WebKit ships off.** The engine turns on a flag when the parser and the computed value are complete, and every flag whose layout or paint is not built goes in `docs/STUBS.md` (group *Turn on the CSS properties WebKit ships switched off*).
2. **Apple-only LayoutTests.** The 55 tests of Apple Pay buttons, `-webkit-named-image` and the `-apple-system` fonts are skipped with a reason, as WebKit's GTK expectations do; they are reported as skipped, never as passing.
3. **Reftests that need script.** The two reftests that change the page from an onload handler are listed as script-only (`tests/reftests/needs-script.tsv`) and left out of the totals, since the engine runs no script. Done 2026-12-22.
4. **Specification drafts.** The target is the pinned WPT revision: where its tests expect a newer draft than WebKit 2.54.3 (the `flow-start` and `flow-end` keywords of Align, 103 tests; the processing-instruction nodes of the HTML parser, 88 tests), the engine follows the tests.

Keep the lists true: `docs/plans/gaps/check-totals.py` checks that the lists in [gaps/tests/](gaps/tests/) hold each failing test of the latest engine result exactly once. After a group is built, run the engine job, then the script; move the tests that still fail to the group of their new cause, or open a new group.

## The groups

### 1. Turn on the CSS properties WebKit ships switched off

- **Tests:** 235 (234 WPT cases, 1 LayoutTest). List: [gaps/tests/settings-flags-off.txt](gaps/tests/settings-flags-off.txt).
- **Examples:**
  - WPT case: `css/css-display/parsing/display-computed.html \| Property display value 'block ruby'`
  - WPT case: `css/css-text/parsing/text-justify-computed.html \| Property text-justify value 'auto'`
  - LayoutTest: `fast/block/css-line-clamp-simple.html`
- **Cause:** These properties are in the tree but each is behind a Settings flag that defaults to false (the property parses as unknown), and Margen takes WebKit's defaults unchanged.
- **Crates:** `cssparse`, `cssstyle`, `animtimeline`
- **Files:** `webkit/Source/Margen/Engine.cpp`; `webkit/Source/Margen/WebKitDefaults.cpp`; `webkit/Source/WebCore/css/CSSProperties.json`
- **Stage:** style. **Effort:** 2 days; 117.5 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 0 of 1 LayoutTests.
- **Brief:** [gaps/settings-flags-off.md](gaps/settings-flags-off.md)
- **Status:** done (`gap-css-a`, 2026-12-22): seven flags on in `Engine.cpp`, 176 tests pass; `CSSLineClampEnabled` stays off. The 59 that still fail are in groups 90, 91 and 92, and the list is empty.

### 2. Apple system fonts (-apple-system, system-ui design variants, system-font-width)

- **Tests:** 35 (35 LayoutTests). List: [gaps/tests/lt-apple-system-fonts.txt](gaps/tests/lt-apple-system-fonts.txt).
- **Examples:**
  - LayoutTest: `fast/text/design-system-ui-11.html`
  - LayoutTest: `fast/text/variable-system-font.html`
  - LayoutTest: `fast/text/text-styles/-apple-system/-apple-system-title4.html`
- **Cause:** -apple-system-*, font-design and width variants and the variable system font are macOS and iOS system fonts; WebKit's GTK expectations skip them.
- **Crates:** none (the test runner or the test lists)
- **Files:** `docs/STUBS.md`; `tests/layouttests/`
- **Stage:** paint. **Effort:** 0.5 days; 70.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 33 of 35 LayoutTests.
- **Brief:** [gaps/lt-apple-system-fonts.md](gaps/lt-apple-system-fonts.md)

### 3. WPT case reader counts test calls that are commented out

- **Tests:** 32 (32 WPT cases). List: [gaps/tests/harness-commented-calls.txt](gaps/tests/harness-commented-calls.txt).
- **Examples:**
  - WPT case: `css/css-backgrounds/parsing/background-computed.html \| Property background value 'rgb(1, 2, 3) none 4px 5px ...`
  - WPT case: `css/css-flexbox/parsing/flex-valid.html \| e.style['flex'] = "content" should set the property value`
  - WPT case: `css/css-logical/parsing/min-inline-size-valid.html \| e.style['min-inline-size'] = "fit-content(100px)" shoul...`
- **Cause:** The reader that turns testharness calls into cases does not remove JavaScript comments, so lines such as // test_valid_value("float", "start") become cases that no browser runs and nothing can pass.
- **Crates:** none (the test runner or the test lists)
- **Files:** `scripts/verify/wpt_cases.py`
- **Stage:** harness issue. **Effort:** 0.5 days; 64.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22). The reader blanks comments before it reads the calls. Measured: 32 failing cases left the run, so did 2 passing ones that were commented out as well (34 in all, out of the baseline too), and 2 tests the reader had hidden after a comment ending in "function" came in (1 passes, 1 fails and belongs to group 8). WPT cases 16,146 to 16,114, failing 1,801 to 1,770 on the current main.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/harness-commented-calls.md](gaps/harness-commented-calls.md)

### 4. grid-template-columns and -rows: repeat(auto-fill or auto-fit) with intrinsic track sizes

- **Tests:** 106 (106 WPT cases). List: [gaps/tests/css-grid-repeat-intrinsic.txt](gaps/tests/css-grid-repeat-intrinsic.txt).
- **Examples:**
  - WPT case: `css/css-grid/parsing/grid-template-columns-intrinsic-auto-repeat-computed-nogrid.tentative.html \| Property g...`
  - WPT case: `css/css-grid/parsing/grid-template-rows-intrinsic-auto-repeat-computed-nogrid.tentative.html \| Property grid...`
  - WPT case: `css/css-grid/parsing/grid-template-rows-repeat-intrinsic-valid.tentative.html \| e.style['grid-template-rows'...`
- **Cause:** An auto-fill or auto-fit repeat whose track list contains min-content, max-content, auto or fit-content() sizes (for example repeat(auto-fill, minmax(min-content, max-content))) is rejected by the track-list parser, which only allows fixed sizes there.
- **Crates:** `cssparse`, `cssstyle`, `boxlayout`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Grid.cpp`; `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`; `webkit/Source/WebCore/css/CSSProperties.json`
- **Stage:** style. **Effort:** 2 days; 53.0 tests per day. **Cause is:** probable.
- **Status:** done (`gap-css-b`, 2026-12-22): 92 of 106 pass. The parser takes intrinsic sizes in an auto repeat when grid lanes are on, and outside a grid lanes container such a track list computes to `none`. The 14 cases that need the repetitions counted from the items' sizes moved to group 94, and the list is empty.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-grid-repeat-intrinsic.md](gaps/css-grid-repeat-intrinsic.md)

### 5. CSS Align 3: flow-start and flow-end replace flex-start and flex-end in the spec text

- **Tests:** 103 (103 WPT cases). List: [gaps/tests/css-align-flow-keywords.txt](gaps/tests/css-align-flow-keywords.txt).
- **Examples:**
  - WPT case: `css/css-align/parsing/align-content-computed.html \| Property align-content value 'flex-end'`
  - WPT case: `css/css-align/parsing/justify-self-computed.html \| Property justify-self value 'flex-end'`
  - WPT case: `web-animations/animation-model/animation-types/interpolation-per-property-001.html \| align-content uses disc...`
- **Cause:** The tests use the keywords flow-start and flow-end (unknown here) and expect flex-start/flex-end to serialize as flow-start/flow-end; the engine keeps flex-start and flex-end.
- **Crates:** `cssparse`, `cssstyle`, `boxlayout`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Align.cpp`; `webkit/Source/WebCore/css/CSSValueKeywords.in`; `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`; `webkit/Source/WebCore/css/CSSProperties.json`
- **Stage:** style. **Effort:** 2.5 days; 41.2 tests per day. **Cause is:** probable.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-align-flow-keywords.md](gaps/css-align-flow-keywords.md)
- **Status:** done (`gap-css-a`, 2026-12-22): 103 of 103 pass. The cause also needed the align value types and their conversions in `cssparse`, `svgdom` and `cssstyle` (listed in the brief).

### 6. Apple Pay buttons and -webkit-named-image

- **Tests:** 20 (20 LayoutTests). List: [gaps/tests/lt-apple-pay.txt](gaps/tests/lt-apple-pay.txt).
- **Examples:**
  - LayoutTest: `fast/css/appearance-apple-pay-button-border-radius-longhands.html`
  - LayoutTest: `fast/css/webkit-named-image/apple-pay-logo-black/container-larger-width.html`
  - LayoutTest: `fast/css/webkit-named-image/apple-pay-logo-white/offset.html`
- **Cause:** appearance: -apple-pay-button and the -webkit-named-image() values that draw the Apple Pay and Apple-only symbols exist only in Apple's port; the GTK port renders nothing, and WebKit's own GTK expectations skip these tests.
- **Crates:** none (the test runner or the test lists)
- **Files:** `docs/STUBS.md`; `tests/layouttests/`
- **Stage:** paint. **Effort:** 0.5 days; 40.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 20 of 20 LayoutTests.
- **Brief:** [gaps/lt-apple-pay.md](gaps/lt-apple-pay.md)

### 7. CSS Text 4: text-autospace values, text-spacing and text-autospace-size

- **Tests:** 79 (79 WPT cases). List: [gaps/tests/css-text-autospace-spacing.txt](gaps/tests/css-text-autospace-spacing.txt).
- **Examples:**
  - WPT case: `css/css-text/parsing/text-autospace-computed.html \| Property text-autospace value 'ideograph-alpha ideograph...`
  - WPT case: `css/css-text/parsing/text-autospace-valid.html \| e.style['text-autospace'] = "ideograph-alpha ideograph-nume...`
  - WPT case: `css/css-text/parsing/text-spacing-valid.html \| e.style['text-spacing'] = "auto" should set the property value`
- **Cause:** text-autospace has the older grammar (its comment in CSSProperties.json says the spec grammar is wider), so punctuation, insert and replace are rejected and the initial value serializes as no-autospace; the shorthand text-spacing and the property text-autospace-size do not exist.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `webkit/Source/WebCore/css/CSSValueKeywords.in`; `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- **Stage:** style. **Effort:** 2 days; 39.5 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-text-autospace-spacing.md](gaps/css-text-autospace-spacing.md)
- **Status:** done (`gap-text-spacing`, 2026-12-22): 77 of 79 pass. `text-autospace-size` reaches shaping and inline layout; `punctuation` and `replace` are kept for the computed value. The other 2 need the initial value `normal` and moved to group 102.

### 8. font-palette: palette-mix()

- **Tests:** 78 (78 WPT cases). List: [gaps/tests/css-palette-mix.txt](gaps/tests/css-palette-mix.txt).
- **Examples:**
  - WPT case: `css/css-fonts/parsing/palette-mix-computed.html \| Property font-palette value 'palette-mix(          light 3...`
  - WPT case: `css/css-fonts/parsing/palette-mix-computed.html \| Property font-palette value 'palette-mix(palette-mix(in sr...`
  - WPT case: `css/css-fonts/parsing/palette-mix-valid.html \| e.style['font-palette'] = "palette-mix(palette-mix(in srgb, l...`
- **Cause:** font-palette does not accept palette-mix(in &lt;color-space>, &lt;palette> &lt;percentage>?, &lt;palette> &lt;percentage>?), so every value with it is rejected, both when set and when asked for as a computed value.
- **Crates:** `cssparse`, `cssstyle`, `textshape`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Font.cpp`; `crates/internal/fontvalues/native/Source/WebCore/platform/graphics/FontPalette.h`; `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- **Stage:** style. **Effort:** 2 days; 39.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22): 78 of 78 pass in the engine job. The mixed colours are painted since 2026-12-24 (`gap-css-f`). The choices are in [DECISIONS.md](../DECISIONS.md#2026-12-22-palette-mix-is-a-function-value-a-computed-match-parent-carries-its-used-value-gap-css-d).
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-palette-mix.md](gaps/css-palette-mix.md)

### 9. Align: overflow-position keywords before normal

- **Tests:** 34 (34 WPT cases). List: [gaps/tests/css-align-overflow-position-normal.txt](gaps/tests/css-align-overflow-position-normal.txt).
- **Examples:**
  - WPT case: `css/css-align/parsing/align-items-computed.html \| Property align-items value 'safe normal'`
  - WPT case: `css/css-align/parsing/justify-self-computed.html \| Property justify-self value 'safe normal'`
  - WPT case: `css/css-align/parsing/place-self-valid.html \| e.style['place-self'] = "auto safe normal" should set the prop...`
- **Cause:** "safe normal", "unsafe normal" and the pair forms ("auto safe normal", "safe normal unsafe normal") are rejected: the grammar allows an overflow position only before a position keyword.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Align.cpp`
- **Stage:** style. **Effort:** 1 days; 34.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-align-overflow-position-normal.md](gaps/css-align-overflow-position-normal.md)
- **Status:** done (`gap-css-a`, 2026-12-22): 34 of 34 pass. The cause also needed the four self-alignment value types and their conversions (listed in the brief), not the parser alone.

### 10. display: multi-keyword forms of list-item

- **Tests:** 64 (64 WPT cases). List: [gaps/tests/display-list-item-keywords.txt](gaps/tests/display-list-item-keywords.txt).
- **Examples:**
  - WPT case: `css/css-display/parsing/display-computed.html \| Property display value 'block flow list-item'`
  - WPT case: `css/css-display/parsing/display-computed.html \| Property display value 'list-item inline'`
  - WPT case: `css/css-display/parsing/display-valid.html \| e.style['display'] = "list-item inline" should set the property...`
- **Cause:** display accepts only the single keyword list-item; the CSS Display 3 forms that combine it with an outside and an inside keyword ("block list-item", "flow-root list-item inline", in any order) are rejected, so neither parsing nor computed-value serialization exists.
- **Crates:** `cssparse`, `cssstyle`, `boxlayout`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Display.cpp`; `crates/cssstyle/native/Source/WebCore/style/StyleBuilderCustom.h`; `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`; `webkit/Source/WebCore/css/CSSProperties.json`
- **Stage:** style. **Effort:** 2 days; 32.0 tests per day. **Cause is:** checked.
- **Status:** done (`gap-css-b`, 2026-12-22): 64 of 64 pass, with the package's patch to files outside its paths (`Style::Display` keeps the keywords layout does not implement as flags). Three reftests outside the list pass too (see the brief).
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/display-list-item-keywords.md](gaps/display-list-item-keywords.md)

### 11. HTML parser: &lt;?...> makes a processing instruction, not a comment

- **Tests:** 88 (88 WPT cases). List: [gaps/tests/html-processing-instructions.txt](gaps/tests/html-processing-instructions.txt).
- **Examples:**
  - WPT case: `html/syntax/parsing/resources/html5test-com.dat \| <?import namespace="foo" implementation="#bar">`
  - WPT case: `html/syntax/parsing/resources/processing-instructions.dat \| <?something>`
  - WPT case: `html/syntax/parsing/resources/tests1.dat \| <?`
- **Cause:** The expected trees contain a processing-instruction node for markup such as "&lt;?something>" or "&lt;body>&lt;?a-b-c data>"; the engine turns it into a comment (a bogus comment), as the older HTML parsing algorithm does.
- **Crates:** `htmlparse`, `markdom`, `domtree`
- **Files:** `crates/htmlparse/native/Source/WebCore/html/parser/HTMLTokenizer.cpp`; `crates/htmlparse/native/Source/WebCore/html/parser/HTMLToken.h`; `crates/markdom/native/Source/WebCore/html/parser/HTMLTreeBuilder.cpp`; `crates/markdom/native/Source/WebCore/html/parser/HTMLConstructionSite.cpp`; `crates/domtree/native/Source/WebCore/dom/ProcessingInstruction.cpp`; `webkit/Source/Margen/wpt.cpp`; also needed, and outside the first attempt's paths: `crates/markdom/native/Source/WebCore/html/parser/AtomHTMLToken.h`, `crates/markdom/native/Source/WebCore/html/parser/HTMLConstructionSite.h`, `crates/htmlparse/shim/htmlparse_ffi.cpp`, `crates/htmlparse/src/lib.rs`
- **Stage:** document. **Effort:** 3 days; 29.3 tests per day. **Cause is:** checked. **Status:** done (2026-12-22). All 88 tests pass in the engine job: web-platform-tests 14,345 to 14,433 of 16,146 (+88), LayoutTests unchanged at 926 of 1,108, no regression. The rule is in the brief; the choice is in [DECISIONS.md](../DECISIONS.md#2026-12-22-html-processing-instructions-are-nodes-and-targets-starting-with-xml-stay-comments).
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/html-processing-instructions.md](gaps/html-processing-instructions.md)

### 12. display: run-in

- **Tests:** 54 (54 WPT cases). List: [gaps/tests/display-run-in.txt](gaps/tests/display-run-in.txt).
- **Examples:**
  - WPT case: `css/css-display/parsing/display-computed.html \| Property display value 'flex run-in'`
  - WPT case: `css/css-display/parsing/display-computed.html \| Property display value 'table run-in'`
  - WPT case: `css/css-display/parsing/display-valid.html \| e.style['display'] = "table run-in" should set the property val...`
- **Cause:** WebKit removed run-in, so the keyword is unknown; the tests only need it to parse and to serialize as a computed value, alone and combined with flow, flow-root, list-item, flex, grid, table and ruby.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Display.cpp`; `webkit/Source/WebCore/css/CSSValueKeywords.in`; `crates/cssstyle/native/Source/WebCore/style/StyleBuilderCustom.h`
- **Stage:** style. **Effort:** 2 days; 27.0 tests per day. **Cause is:** checked.
- **Status:** done (`gap-css-b`, 2026-12-22): 54 of 54 pass, with the same patch. `run-in` is kept for the computed value and laid out as block.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/display-run-in.md](gaps/display-run-in.md)

### 13. Element.animate() and updateTiming(): the argument checks that JavaScript bindings do

- **Tests:** 40 (40 WPT cases). List: [gaps/tests/wa-input-validation.txt](gaps/tests/wa-input-validation.txt).
- **Examples:**
  - WPT case: `web-animations/interfaces/Animatable/animate.html \| Element.animate() does not accept empty property-indexed...`
  - WPT case: `web-animations/interfaces/Animatable/animate.html \| Element.animate() does not accept invalid easing: 'steps...`
  - WPT case: `web-animations/interfaces/AnimationEffect/updateTiming.html \| Throws when setting the endDelay to negative i...`
- **Cause:** WebKit does the checks of finite numbers and composite names in its generated JavaScript bindings and Margen has no bindings. The C and Rust API did accept a NaN or infinite delay, endDelay and iterationStart and read an unknown fill, direction or composite value as its default (fixed). But the 40 tests do not go through that API: `margen_wpt` calls the engine's `bindingsUpdateTiming` and `setKeyframesFromHost`, and the engine already refused every invalid easing, the offsets out of order and the negative members. The causes were in the runner and the case reader: the finite checks were not on the runner's path (12 tests); the reader dropped the easing of a keyframes argument that has no property and sorted a property-indexed argument by offset (23 easing tests and 2 offset tests never sent the invalid value); `margen_wpt` read an unknown composite name as `auto` (3).
- **Crates:** `animtimeline`
- **Files:** `crates/animtimeline/src/web_animations.rs`; `crates/animtimeline/shim/animtimeline_ffi.cpp`; `crates/animtimeline/include/margen/animtimeline.h`; `webkit/Source/Margen/wpt.cpp`; `scripts/verify/wpt_animation_cases.py`; `crates/animtimeline/native/Source/WebCore/animation/AnimationEffect.cpp`; `crates/animtimeline/native/Source/WebCore/animation/KeyframeEffect.cpp`
- **Stage:** style. **Effort:** 1.5 days; 26.7 tests per day. **Cause is:** checked. **Status:** done (2026-12-22). All 40 tests pass in the engine job (WPT 14,432 to 14,472 of 16,114, no regression, LayoutTests unchanged). NaN is still refused by each host rather than by the engine, because `OptionalEffectTiming` cannot hold it; see the brief.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/wa-input-validation.md](gaps/wa-input-validation.md)

### 14. font-language-override

- **Tests:** 21 (21 WPT cases). List: [gaps/tests/css-font-language-override.txt](gaps/tests/css-font-language-override.txt).
- **Examples:**
  - WPT case: `css/css-fonts/parsing/font-language-override-computed.html \| Property font-language-override value '" en "'`
  - WPT case: `web-animations/animation-model/animation-types/accumulation-per-property-001.html \| font-language-override: ...`
  - WPT case: `web-animations/animation-model/animation-types/interpolation-per-property-001.html \| font-language-override ...`
- **Cause:** The property is not in the list.
- **Crates:** `cssparse`, `cssstyle`, `textshape`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`
- **Stage:** style. **Effort:** 1 days; 21.0 tests per day. **Cause is:** checked.
- **Status:** done (`gap-css-b`, 2026-12-22): 21 of 21 pass, with the package's patch (the parser function and the value type). Shaping does not read the value yet.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-font-language-override.md](gaps/css-font-language-override.md)

### 15. CSS Sizing 4: size, min-size and max-size

- **Tests:** 38 (38 WPT cases). List: [gaps/tests/css-size-shorthands.txt](gaps/tests/css-size-shorthands.txt).
- **Examples:**
  - WPT case: `css/css-sizing/parsing/max-size-valid.html \| e.style['max-size'] = "0" should set the property value`
  - WPT case: `css/css-sizing/parsing/min-size-valid.html \| e.style['min-size'] = "0" should set the property value`
  - WPT case: `css/css-sizing/parsing/size-valid.html \| e.style['size'] = "100px 100px" should set the property value`
- **Cause:** The shorthands size (width and height), min-size and max-size are not in the property list.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Box.cpp`
- **Stage:** style. **Effort:** 2 days; 19.0 tests per day. **Cause is:** checked.
- **Status:** done (`gap-css-b`, 2026-12-22): 28 of 38 pass (`min-size` and `max-size`). The 10 cases of `size` moved to group 95: the name is the `@page` descriptor's.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-size-shorthands.md](gaps/css-size-shorthands.md)

### 16. Inline content sits one pixel low with the default serif font

- **Tests:** 38 (38 WPT reftests). List: [gaps/tests/wpt-ref-default-font-strut.txt](gaps/tests/wpt-ref-default-font-strut.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/floats-clear/float-replaced-height-002.xht`
  - WPT reftest: `css/CSS2/text/white-space-processing-001.xht`
  - WPT reftest: `css/CSS2/text/white-space-processing-055.xht`
- **Cause:** In the 35 tests the blocks use the browser default font; on the CI machine its ascent is 17px where the tests were made with 16px or less, so every inline-block and image in the line lands one pixel lower than its reference (a 1px shift of a 32px square: 64 or 128 pixels differ). Three more tests, moved here from group 77 on 2026-12-22, show it from the other side: the CI machine's `serif` is Noto Serif, so the line box under an inline image is one or two pixel rows taller than the tests assume, and the green box ends that much too low.
- **Crates:** `boxlayout`, `textshape`
- **Files:** `crates/support/textshape/native/Source/WebCore/platform/graphics/`; `webkit/Source/WebCore/rendering/RenderBlockFlow.cpp`; `tests/wpt/README.md`
- **Stage:** layout. **Effort:** 2 days; 19.0 tests per day. **Cause is:** checked. **Status:** done (`gap-font-strut`, 2026-12-22). All 38 tests pass in the engine job: the default font and `serif` stay Noto Serif and are laid out with the ascent and descent of Times (the change is in `textshape`; `boxlayout` and `RenderBlockFlow.cpp` are unchanged). Web-platform-tests 17,567 to 17,613 of 19,302 with no regression; LayoutTests (non-blank passes) 1,135 to 1,162 of 1,385, 31 gained and 4 lost ([group 97](gaps/lt-default-font-metrics.md)). The choice and the measured alternatives are in [DECISIONS.md](../DECISIONS.md#2026-12-22-the-default-serif-has-the-vertical-metrics-of-times).
- **Also fails in WebKit:** 0 of 38 reftests.
- **Brief:** [gaps/wpt-ref-default-font-strut.md](gaps/wpt-ref-default-font-strut.md)

### 17. fit-content(&lt;length-percentage>) and stretch() as sizes

- **Tests:** 46 (46 WPT cases). List: [gaps/tests/css-fit-content-function.txt](gaps/tests/css-fit-content-function.txt).
- **Examples:**
  - WPT case: `css/css-flexbox/parsing/flex-basis-fit-content-function.html \| Property flex-basis value 'fit-content(10px)'`
  - WPT case: `css/css-sizing/parsing/max-width-valid.html \| e.style['max-width'] = "fit-content(0.5em)" should set the pro...`
  - WPT case: `css/css-sizing/parsing/width-valid.html \| e.style['width'] = "fit-content(0.5em)" should set the property va...`
- **Cause:** The size grammar has the keyword fit-content but not the function fit-content(&lt;length-percentage>), and flex-basis has neither it nor stretch(&lt;length-percentage>), so these values are rejected for width, height, min-/max-, the logical forms and flex-basis.
- **Crates:** `cssparse`, `cssstyle`, `boxlayout`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Box.cpp`; `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Primitives.cpp`; `webkit/Source/WebCore/css/CSSProperties.json`; `webkit/Source/WebCore/css/CSSValueKeywords.in`; `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- **Stage:** style. **Effort:** 3 days; 15.3 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Status:** done (`gap-css-c`, 2026-12-22): 46 of 46 pass, with the package's patch to files outside its paths. `fit-content()` parses in the width, height, min and max properties and in `flex-basis`, `stretch()` in `flex-basis`; the computed value keeps the argument. Layout does not use the argument yet: that is group 100.
- **Brief:** [gaps/css-fit-content-function.md](gaps/css-fit-content-function.md)

### 18. CSS Text 4: hyphenate-limit-chars and hyphenate-limit-lines

- **Tests:** 30 (30 WPT cases). List: [gaps/tests/css-hyphenate-limits.txt](gaps/tests/css-hyphenate-limits.txt).
- **Examples:**
  - WPT case: `css/css-text/parsing/hyphenate-limit-chars-computed.html \| Property hyphenate-limit-chars value '5 2 3'`
  - WPT case: `css/css-text/parsing/hyphenate-limit-lines-computed.html \| Property hyphenate-limit-lines value '0'`
  - WPT case: `css/css-text/parsing/hyphenate-limit-lines-valid.html \| e.style['hyphenate-limit-lines'] = "0" should set th...`
- **Cause:** The standard properties are not in the list; only the -webkit- prefixed forms exist.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `webkit/Source/WebCore/css/CSSValueKeywords.in`; `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- **Stage:** style. **Effort:** 2 days; 15.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Status:** done (`gap-css-c`, 2026-12-22): 30 of 30 pass, with the same patch. `hyphenate-limit-lines` is the standard name of `-webkit-hyphenate-limit-lines`, which is now an alias; `hyphenate-limit-chars` is kept for the computed value.
- **Brief:** [gaps/css-hyphenate-limits.md](gaps/css-hyphenate-limits.md)

### 19. font-synthesis: position and oblique-only

- **Tests:** 29 (29 WPT cases). List: [gaps/tests/css-font-synthesis-position.txt](gaps/tests/css-font-synthesis-position.txt).
- **Examples:**
  - WPT case: `css/css-fonts/parsing/font-synthesis-computed.html \| Property font-synthesis value 'oblique-only position'`
  - WPT case: `css/css-fonts/parsing/font-synthesis-style-valid.html \| e.style['font-synthesis-style'] = "oblique-only" sho...`
  - WPT case: `css/css-fonts/parsing/font-synthesis-valid.html \| e.style['font-synthesis'] = "oblique-only small-caps weigh...`
- **Cause:** The font-synthesis shorthand knows weight, style and small-caps but not position, font-synthesis-position does not exist, and font-synthesis-style does not take oblique-only.
- **Crates:** `cssparse`, `cssstyle`, `textshape`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Font.cpp`
- **Stage:** style. **Effort:** 2 days; 14.5 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Status:** done (`gap-css-c`, 2026-12-22): 29 of 29 pass, with the same patch. `font-synthesis-position` is kept for the computed value, and `font-synthesis-style: oblique-only` is turned on.
- **Brief:** [gaps/css-font-synthesis-position.md](gaps/css-font-synthesis-position.md)

### 20. Serialization details of five properties

- **Tests:** 29 (29 WPT cases). List: [gaps/tests/css-serialization-details.txt](gaps/tests/css-serialization-details.txt).
- **Examples:**
  - WPT case: `css/css-animations/parsing/animation-range-shorthand.html \| Property animation-range value 'entry normal'`
  - WPT case: `css/css-lists/parsing/list-style-valid.html \| e.style['list-style'] = "outside outside" should set the prope...`
  - WPT case: `web-animations/animation-model/animation-types/interpolation-per-property-002.html \| mask uses discrete anim...`
- **Cause:** Each of these differs in one way: list-style does not keep a repeated keyword ("outside outside") and writes "none" for the omitted parts of the computed value; grid-auto-flow prints "row dense" for "dense row"; grid-template drops the empty "[]" line names when it joins rows; font-feature-settings does not escape U+0022 and U+007D in a string as "\22" and "\7d"; filter: hue-rotate prints an angle converted from radians with six fractional digits where five significant digits are expected.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `crates/cssparse/native/Source/WebCore/css/StylePropertyShorthand.cpp`; `crates/cssparse/native/Source/WebCore/css/CSSStringValue.cpp`
- **Stage:** style. **Effort:** 2 days; 14.5 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-serialization-details.md](gaps/css-serialization-details.md)
- **Status:** partly done. `gap-selectors` (2026-12-22) fixed nine tests and `cssstyle-complete` (2026-12-29) twelve. Left are `mask` in the whole engine (7), which a check of the engine holds, and the digits of `hue-rotate` (1).

### 21. CSS Overflow 5: scroll-marker-group, scroll-target-group and scroll-axis-lock

- **Tests:** 42 (42 WPT cases). List: [gaps/tests/css-scroll-markers.txt](gaps/tests/css-scroll-markers.txt).
- **Examples:**
  - WPT case: `css/css-overflow/parsing/scroll-axis-lock-computed.html \| Property scroll-axis-lock value 'auto'`
  - WPT case: `css/css-overflow/parsing/scroll-markers-computed.tentative.html \| Property scroll-marker-group value 'after ...`
  - WPT case: `css/css-overflow/parsing/scroll-target-group-valid.html \| e.style['scroll-target-group'] = "auto" should set...`
- **Cause:** The three properties are not in WebKit 2.54.3's property list, so each is unknown to the parser and to getComputedStyle.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `webkit/Source/WebCore/css/CSSValueKeywords.in`; `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Overflow.cpp`; `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- **Stage:** style. **Effort:** 3 days; 14.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Status:** done (`gap-css-c`, 2026-12-22): 42 of 42 pass, with the same patch. Parsed and computed only, as the brief asks.
- **Brief:** [gaps/css-scroll-markers.md](gaps/css-scroll-markers.md)

### 22. Unprefixed box-decoration-break

- **Tests:** 7 (7 WPT cases). List: [gaps/tests/css-box-decoration-break-unprefixed.txt](gaps/tests/css-box-decoration-break-unprefixed.txt).
- **Examples:**
  - WPT case: `web-animations/animation-model/animation-types/accumulation-per-property-001.html \| box-decoration-break: "c...`
  - WPT case: `web-animations/animation-model/animation-types/addition-per-property-001.html \| box-decoration-break: "clone...`
  - WPT case: `web-animations/animation-model/animation-types/interpolation-per-property-001.html \| box-decoration-break us...`
- **Cause:** The standard name is missing; WebKit knows only the prefixed property.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`
- **Stage:** style. **Effort:** 0.5 days; 14.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22): 7 of 7 pass in the engine job.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-box-decoration-break-unprefixed.md](gaps/css-box-decoration-break-unprefixed.md)

### 23. ime-mode

- **Tests:** 7 (7 WPT cases). List: [gaps/tests/css-ime-mode.txt](gaps/tests/css-ime-mode.txt).
- **Examples:**
  - WPT case: `web-animations/animation-model/animation-types/accumulation-per-property-001.html \| ime-mode: "auto" onto "d...`
  - WPT case: `web-animations/animation-model/animation-types/addition-per-property-001.html \| ime-mode: "auto" onto "disab...`
  - WPT case: `web-animations/animation-model/animation-types/interpolation-per-property-001.html \| ime-mode uses discrete ...`
- **Cause:** The legacy property ime-mode is not in the list, and the animation tests list it.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`
- **Stage:** style. **Effort:** 0.5 days; 14.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22): 7 of 7 pass in the engine job with the package's patch to files outside its paths (`gap-css-e.needs-outside.patch`). The property has no effect.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-ime-mode.md](gaps/css-ime-mode.md)

### 24. Unprefixed initial-letter

- **Tests:** 7 (7 WPT cases). List: [gaps/tests/css-initial-letter-unprefixed.txt](gaps/tests/css-initial-letter-unprefixed.txt).
- **Examples:**
  - WPT case: `web-animations/animation-model/animation-types/accumulation-per-property-001.html \| initial-letter: "1 2" on...`
  - WPT case: `web-animations/animation-model/animation-types/addition-per-property-001.html \| initial-letter: "1 2" onto "...`
  - WPT case: `web-animations/animation-model/animation-types/interpolation-per-property-001.html \| initial-letter uses dis...`
- **Cause:** The standard name is missing.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`
- **Stage:** style. **Effort:** 0.5 days; 14.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22): 7 of 7 pass in the engine job. The keywords `drop` and `raise` are not read.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-initial-letter-unprefixed.md](gaps/css-initial-letter-unprefixed.md)

### 25. CSS Fonts 5: text-fit

- **Tests:** 20 (20 WPT cases). List: [gaps/tests/css-text-fit.txt](gaps/tests/css-text-fit.txt).
- **Examples:**
  - WPT case: `css/css-text/parsing/text-fit-computed.html \| Property text-fit value 'grow consistent 300%'`
  - WPT case: `css/css-text/parsing/text-fit-computed.html \| Property text-fit value 'shrink'`
  - WPT case: `css/css-text/parsing/text-fit-valid.html \| e.style['text-fit'] = "shrink" should set the property value`
- **Cause:** text-fit is not in the list.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `webkit/Source/WebCore/css/CSSValueKeywords.in`
- **Stage:** style. **Effort:** 1.5 days; 13.3 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Status:** done (`gap-css-c`, 2026-12-22): 20 of 20 pass, with the same patch. Parsed and computed only.
- **Brief:** [gaps/css-text-fit.md](gaps/css-text-fit.md)

### 26. Relative colour syntax: the alpha() function

- **Tests:** 25 (25 WPT cases). List: [gaps/tests/css-color-alpha-function.txt](gaps/tests/css-color-alpha-function.txt).
- **Examples:**
  - WPT case: `css/css-color/parsing/alpha-color-computed.html \| Property color value 'alpha(from alpha(from rebeccapurple ...`
  - WPT case: `css/css-color/parsing/alpha-color-computed.html \| Property color value 'alpha(from rgb(0 255 0 / none) / alp...`
  - WPT case: `css/css-color/parsing/alpha-color-parsing-invalid.html \| e.style['color'] = "alpha(from rgba(255, 0, 0, 0.3)...`
- **Cause:** the result of alpha() was kept as 8-bit sRGB when the origin was, so it serialized as rgb()/rgba() with the alpha rounded to 1/255 and could not hold "none"; and the forms without "/ &lt;alpha>" (alpha(from red)) were accepted.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Color.cpp`; `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- **Stage:** style. **Effort:** 2 days; 12.5 tests per day. **Cause is:** checked. **Status:** done (2026-12-22). All 25 tests pass in the engine job: web-platform-tests 14,436 to 14,469 of 16,112 (+33 with the cross-fade group), LayoutTests unchanged at 926 of 1,108, no regression. The choice is in [DECISIONS.md](../DECISIONS.md#2026-12-22-cross-fade-and-alpha-follow-the-current-drafts-the-paint-model-keeps-two-images-gap-css-values).
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-color-alpha-function.md](gaps/css-color-alpha-function.md)

### 27. CSS Text 4: word-space-transform

- **Tests:** 12 (12 WPT cases). List: [gaps/tests/css-word-space-transform.txt](gaps/tests/css-word-space-transform.txt).
- **Examples:**
  - WPT case: `css/css-text/parsing/word-space-transform-computed.html \| Property word-space-transform value 'ideographic-s...`
  - WPT case: `css/css-text/parsing/word-space-transform-valid.html \| e.style['word-space-transform'] = "auto-phrase space"...`
  - WPT case: `css/css-text/parsing/word-space-transform-valid.html \| e.style['word-space-transform'] = "space" should set ...`
- **Cause:** The property is not in the list.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `webkit/Source/WebCore/css/CSSValueKeywords.in`
- **Stage:** style. **Effort:** 1 days; 12.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Status:** done (`gap-css-c`, 2026-12-22): 12 of 12 pass, with the same patch. Parsed and computed only.
- **Brief:** [gaps/css-word-space-transform.md](gaps/css-word-space-transform.md)

### 28. CSS Multicol 2: column-height and column-wrap

- **Tests:** 20 (20 WPT cases). List: [gaps/tests/css-multicol-height-wrap.txt](gaps/tests/css-multicol-height-wrap.txt).
- **Examples:**
  - WPT case: `web-animations/animation-model/animation-types/accumulation-per-property-001.html \| column-height: "1px" ont...`
  - WPT case: `web-animations/animation-model/animation-types/addition-per-property-001.html \| column-height: "1px" onto "a...`
  - WPT case: `web-animations/animation-model/animation-types/interpolation-per-property-001.html \| column-height supports ...`
- **Cause:** Neither property is in the WebKit 2.54.3 property list, so the animation tests find an empty computed value.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `webkit/Source/WebCore/css/CSSValueKeywords.in`
- **Stage:** style. **Effort:** 2 days; 10.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Status:** done (`gap-css-c`, 2026-12-22): 20 of 20 pass, with the same patch. Parsed, computed and animated; multicolumn layout does not read them.
- **Brief:** [gaps/css-multicol-height-wrap.md](gaps/css-multicol-height-wrap.md)

### 29. symbols() as list-style-type

- **Tests:** 18 (18 WPT cases). List: [gaps/tests/css-symbols-function.txt](gaps/tests/css-symbols-function.txt).
- **Examples:**
  - WPT case: `css/css-lists/parsing/list-style-type-computed.html \| Property list-style-type value 'symbols("string")'`
  - WPT case: `css/css-lists/parsing/list-style-type-valid.html \| e.style['list-style-type'] = "symbols(alphabetic \"first\...`
  - WPT case: `css/css-lists/parsing/list-style-valid.html \| e.style['list-style'] = "inside symbols(\"a\")" should set the...`
- **Cause:** list-style-type and the list-style shorthand reject symbols(&lt;symbols-type>? &lt;string>+), the anonymous counter style.
- **Crates:** `cssparse`, `cssstyle`, `boxlayout`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Lists.cpp`; `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+CounterStyles.cpp`; `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- **Stage:** style. **Effort:** 2 days; 9.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22). All 18 tests pass in the engine job: web-platform-tests 14,433 to 14,456 of 16,114 together with group 63 (see there), LayoutTests unchanged at 926 of 1,108, no regression. `symbols()` is read, serialized, computed and rendered as a marker (an anonymous counter style); `symbols()` in `counter()` works since 2026-12-24 (`gap-css-f`), `<image>` symbols stay unsupported, see [STUBS.md](../STUBS.md#symbols-and-reversed-counters-2026-12-22). The choice is in [DECISIONS.md](../DECISIONS.md#2026-12-22-symbols-and-reversed-are-css-functions-with-their-own-keywords-a-computed-counter-style-may-carry-its-symbols).
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-symbols-function.md](gaps/css-symbols-function.md)

### 30. user-select (unprefixed) and interactivity

- **Tests:** 18 (18 WPT cases). List: [gaps/tests/css-ui-user-select-interactivity.txt](gaps/tests/css-ui-user-select-interactivity.txt).
- **Examples:**
  - WPT case: `css/css-ui/parsing/interactivity-computed.html \| Property interactivity value 'auto'`
  - WPT case: `css/css-ui/parsing/user-select-computed.html \| Property user-select value 'all'`
  - WPT case: `css/css-ui/parsing/user-select-valid.html \| e.style['user-select'] = "all" should set the property value`
- **Cause:** user-select is known only with the -webkit- prefix and interactivity does not exist.
- **Crates:** `cssparse`, `cssstyle`, `domtree`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `webkit/Source/WebCore/css/CSSValueKeywords.in`
- **Stage:** style. **Effort:** 2 days; 9.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Status:** done (`gap-css-c`, 2026-12-22): 18 of 18 pass, with the same patch. `-webkit-user-select` is an alias of `user-select`; `interactivity: inert` makes the box inert.
- **Brief:** [gaps/css-ui-user-select-interactivity.md](gaps/css-ui-user-select-interactivity.md)

### 31. Selectors: class-name prefix selectors (.foo-*)

- **Tests:** 24 (24 WPT cases). The list is empty now: all of them pass.
- **Examples:**
  - WPT case: `css/selectors/parsing/parse-class-prefix.tentative.html \| "*.foo-*" should be a valid selector`
  - WPT case: `css/selectors/parsing/parse-has-class-prefix.tentative.html \| ".foo-*:has(.a)" should be a valid selector`
  - WPT case: `css/selectors/parsing/parse-has-class-prefix.tentative.html \| ":not(:has(.foo-*))" should be a valid selector`
- **Cause:** The selector syntax ".foo-*" (a class whose name starts with foo-) is new in the Selectors specification drafts and WebKit does not parse it: querySelector throws and CSS.supports(selector(...)) is false.
- **Crates:** `cssparse`, `domtree`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSSelectorParser.cpp`; `crates/cssparse/native/Source/WebCore/css/CSSSelector.cpp`; `crates/domtree/native/Source/WebCore/dom/selectors/SelectorChecker.cpp`
- **Stage:** document. **Effort:** 3 days; 8.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/sel-class-prefix.md](gaps/sel-class-prefix.md)
- **Status:** done (`gap-selectors`, 2026-12-22): `.foo-*` is a selector kind of its own; 24 tests pass, and the list is empty. A class change restyles `.foo-*` rules since `gap-style-followups` (2026-12-22); the rules have no bucket of their own yet (`docs/STUBS.md`).

### 32. Align: baseline for content alignment, and anchor-center only for self-alignment

- **Tests:** 8 (8 WPT cases). List: [gaps/tests/css-align-baseline-and-anchor-center.txt](gaps/tests/css-align-baseline-and-anchor-center.txt).
- **Examples:**
  - WPT case: `css/css-align/parsing/align-items-invalid.html \| e.style['align-items'] = "anchor-center" should not set the...`
  - WPT case: `css/css-align/parsing/place-content-computed.html \| Property place-content value 'baseline'`
  - WPT case: `css/css-align/parsing/place-content-valid.html \| e.style['place-content'] = "baseline" should set the proper...`
- **Cause:** place-content rejects a single baseline value, because it copies the value to justify-content, which has no baseline values; it must fill in `start`. align-items and justify-items accept anchor-center, which only align-self and justify-self have.
- **Crates:** `cssparse`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Align.cpp`
- **Stage:** style. **Effort:** 1 days; 8.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22): 8 of 8 pass in the engine job, the two anchor-center cases and the six place-content cases.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-align-baseline-and-anchor-center.md](gaps/css-align-baseline-and-anchor-center.md)

### 33. CSS Text 4: text-align-all and text-align: justify-all

- **Tests:** 8 (8 WPT cases). List: [gaps/tests/css-text-align-all.txt](gaps/tests/css-text-align-all.txt).
- **Examples:**
  - WPT case: `css/css-text/parsing/text-align-all-valid.html \| e.style['text-align-all'] = "center" should set the propert...`
  - WPT case: `css/css-text/parsing/text-align-all-valid.html \| e.style['text-align-all'] = "left" should set the property ...`
  - WPT case: `css/css-text/parsing/text-align-all-valid.html \| e.style['text-align-all'] = "start" should set the property...`
- **Cause:** text-align-all is not in the list and text-align does not accept justify-all.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `webkit/Source/WebCore/css/CSSValueKeywords.in`
- **Stage:** style. **Effort:** 1 days; 8.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Status:** done (`gap-css-c`, 2026-12-22): 8 of 8 pass, with the same patch. `text-align-all` is a shorthand of `text-align`.
- **Brief:** [gaps/css-text-align-all.md](gaps/css-text-align-all.md)

### 34. Reftest runner: a chain of references that loops back counts as FAIL

- **Tests:** 4 (4 WPT reftests). List: [gaps/tests/wpt-ref-cyclic-references.txt](gaps/tests/wpt-ref-cyclic-references.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/floats/floats-placement-vertical-004.xht`
  - WPT reftest: `css/CSS2/text/text-indent-115-ref-inline-margin.xht`
  - WPT reftest: `css/CSS2/text/text-indent-115.xht`
- **Cause:** The four tests render pixel-identical to their references, but each reference lists the test itself or a sibling as its own match reference, and the runner treats any cycle as a failure.
- **Crates:** none (the test runner or the test lists)
- **Files:** `scripts/run-reftests.py`
- **Stage:** harness issue. **Effort:** 0.5 days; 8.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22): all 4 tests pass in the engine job; the WPT subset gains 4 passes. The list is emptied.
- **Also fails in WebKit:** 0 of 4 reftests.
- **Brief:** [gaps/wpt-ref-cyclic-references.md](gaps/wpt-ref-cyclic-references.md)

### 35. Legacy values that are no longer valid: margin-trim keyword pairs and line-break: after-white-space

- **Tests:** 7 (7 WPT cases). List: [gaps/tests/css-legacy-value-grammar.txt](gaps/tests/css-legacy-value-grammar.txt).
- **Examples:**
  - WPT case: `css/css-box/parsing/margin-trim.html \| e.style['margin-trim'] = "block inline" should not set the property v...`
  - WPT case: `css/css-box/parsing/margin-trim.html \| e.style['margin-trim'] = "inline" should not set the property value`
  - WPT case: `css/css-box/parsing/margin-trim.html \| e.style['margin-trim'] = "inline-start" should not set the property v...`
- **Cause:** margin-trim accepts "block inline", "inline", "block-start inline-start" and the inline keywords, which the current grammar (none | block | block-start | block-end) does not, and line-break still accepts after-white-space.
- **Crates:** `cssparse`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Box.cpp`; `webkit/Source/WebCore/css/CSSProperties.json`
- **Stage:** style. **Effort:** 1 days; 7.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22): 6 of 7 pass in the engine job. The `line-break` case contradicts LayoutTests of WebKit and moved to group 101.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-legacy-value-grammar.md](gaps/css-legacy-value-grammar.md)

### 36. HTML parser: U+0000 and U+FFFD handling and the frameset-ok flag

- **Tests:** 13 (13 WPT cases). The list is empty now: all of them pass.
- **Examples:**
  - WPT case: `html/syntax/parsing/resources/plain-text-unsafe.dat \| <!DOCTYPE html><body>a<\x00b: U+0000 NULL after a less...`
  - WPT case: `html/syntax/parsing/resources/plain-text-unsafe.dat \| \x00filler\x00text (innerHTML in textarea)`
  - WPT case: `html/syntax/parsing/resources/tests19.dat \| <!doctype html>�<frameset><frame>: U+FFFD character sets framese...`
- **Cause:** The tokenizer replaces a NUL it meets in the data state with U+FFFD where the standard emits NUL and lets the tree builder drop it ("a&lt;\0b" must give "a&lt;b"), drops NUL where the tests expect U+FFFD to be kept (innerHTML in style, title, textarea, xmp, svg path, MathML), and a character reference to U+0000 or a replacement character does not clear frameset-ok, so a following &lt;frameset> is accepted.
- **Crates:** `htmlparse`, `markdom`
- **Files:** `crates/htmlparse/native/Source/WebCore/html/parser/HTMLTokenizer.cpp`; `crates/markdom/native/Source/WebCore/html/parser/HTMLTreeBuilder.cpp`
- **Stage:** document. **Effort:** 2 days; 6.5 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/html-nul-and-frameset-ok.md](gaps/html-nul-and-frameset-ok.md)
- **Status:** done (`gap-parser-anim`, 2026-12-22): 13 tests pass, and the list is empty. The tokenizer lets NUL through in the data and CDATA states when the adjusted current node is foreign content, and drops it otherwise; a real U+FFFD clears frameset-ok; a fragment's context element (style, title, textarea, xmp, iframe, noembed, noframes) forces the replacement from the first token. The choice is in [DECISIONS.md](../DECISIONS.md).

### 37. Selectors: :has-slotted

- **Tests:** 19 (19 WPT cases). The list is empty now: all of them pass.
- **Examples:**
  - WPT case: `css/selectors/parsing/parse-has-slotted.tentative.html \| ":has-slotted" should be a valid selector`
  - WPT case: `css/selectors/parsing/parse-has-slotted.tentative.html \| ":has-slotted(bar)" should be a valid selector`
  - WPT case: `css/selectors/parsing/parse-has-slotted.tentative.html \| ":not(:has-slotted(foo))" should be a valid selector`
- **Cause:** :has-slotted (with and without an argument) is not a known pseudo-class, so every selector containing it is rejected.
- **Crates:** `cssparse`, `domtree`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSSelectorParser.cpp`; `crates/cssparse/native/Source/WebCore/css/CSSSelector.cpp`; `crates/domtree/native/Source/WebCore/dom/selectors/SelectorChecker.cpp`
- **Stage:** document. **Effort:** 3 days; 6.3 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/sel-has-slotted.md](gaps/sel-has-slotted.md)
- **Status:** done (`gap-selectors`, 2026-12-22): 19 tests pass, and the list is empty. The `has-slotted` entry of `CSSPseudoSelectors.json` is outside the package's paths and comes as a patch; without it the engine does not build.

### 38. Web animations: image values animate discretely, not as cross-fades

- **Tests:** 12 (12 WPT cases). All pass.
- **Examples:**
  - WPT case: `web-animations/animation-model/animation-types/interpolation-per-property-001.html \| background-image uses d...`
  - WPT case: `web-animations/animation-model/animation-types/interpolation-per-property-001.html \| border-image-source use...`
  - WPT case: `web-animations/animation-model/animation-types/interpolation-per-property-002.html \| list-style-image uses d...`
- **Cause:** background-image, border-image-source, list-style-image and list-style with url() values do not flip at the halfway point: the tests sample "test-1" and then "test-2" and get "test-2" first, because `crossfadeBlend` returns the second image whatever the progress when either image has no cached resource (nothing loads in these tests).
- **Crates:** `cssstyle`
- **Files:** `crates/cssstyle/native/Source/WebCore/style/values/images/StyleImageWrapper.cpp`
- **Stage:** style. **Effort:** 2 days; 6.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/wa-discrete-image.md](gaps/wa-discrete-image.md)
- **Status:** done. All 12 pass: `crossfadeBlend` in `cssstyle` flips at the halfway point when either image has no cached resource.

### 39. Computed values that keep a keyword or an angle

- **Tests:** 6 of the 9 first listed (6 WPT cases). List: [gaps/tests/css-computed-value-keywords.txt](gaps/tests/css-computed-value-keywords.txt).
- **Examples:**
  - WPT case: `css/css-backgrounds/parsing/background-position-x-computed.html \| Property background-position-x value 'x-end'`
  - WPT case: `css/css-fonts/parsing/font-style-computed.html \| Property font-style value 'oblique 14deg'`
  - WPT case: `css/css-text/parsing/text-align-last-computed.html \| Property text-align-last value 'match-parent'`
- **Cause:** The first reading (the extractor resolves four properties to the wrong form) was wrong for every case. The three `font-size-adjust: from-font` cases read the fallback font because the runner loads no web font (moved to group 93). The four `background-position-x` and `-y` cases with a lone logical keyword contradict the same file, which expects the same keyword in a list to resolve; the engine resolves it, so they stay failing. `font-style: oblique 14deg` computes to "oblique" because the value type does not remember that an angle was written, and `text-align-last: match-parent` is resolved against the parent when the style is built, where the test expects the keyword.
- **Crates:** `cssstyle`, `cssparse`, `fontvalues`, `boxlayout`
- **Files:** `crates/cssparse/native/Source/WebCore/style/values/fonts/StyleFontStyle.h`; `crates/cssstyle/native/Source/WebCore/style/conversion/StyleFontStyle+Conversion.cpp`; `crates/cssparse/native/Source/WebCore/style/values/text/StyleTextAlignLast.h`; `crates/cssstyle/native/Source/WebCore/style/values/text/StyleTextAlignLast.cpp`; `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- **Stage:** style. **Effort:** 1.5 days; 4.0 tests per day. **Cause is:** checked. **Status:** `font-style: oblique 14deg` and `text-align-last: match-parent` are done (`gap-css-d`, 2026-12-22): 2 of 6 pass in the engine job. The package that read the group first (`gap-style-builder`) did not change the engine. It moved the three `from-font` cases to group 93. The four background-position cases still fail. The choice for background-position is in [DECISIONS.md](../DECISIONS.md#2026-12-22-overflow-clip-stays-clip-next-to-a-scrolling-axis-and-what-three-computed-value-groups-turned-out-to-be-gap-style-builder).
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-computed-value-keywords.md](gaps/css-computed-value-keywords.md)

### 40. System font keywords (caption, icon, menu, message-box, small-caption, status-bar) and -webkit-*-control

- **Tests:** 9 (9 LayoutTests). List: [gaps/tests/lt-system-font-keywords.txt](gaps/tests/lt-system-font-keywords.txt).
- **Examples:**
  - LayoutTest: `fast/text/text-styles/-webkit-control.html`
  - LayoutTest: `fast/text/text-styles/icon.html`
  - LayoutTest: `fast/text/text-styles/status-bar.html`
- **Cause:** With no desktop font set, the font of these keywords was the standard family at 16px: the default serif. Each page checks that its text differs from text in the default font.
- **Crates:** `textshape`, `fontcore`, `fontvalues`
- **Files:** `crates/support/fontcore/native/Source/WebCore/platform/graphics/glib/SystemFontDatabaseGLib.cpp`; `crates/internal/fontvalues/native/Source/WebCore/platform/graphics/SystemFontDatabase.cpp`; `crates/support/textshape/native/Source/WebCore/platform/graphics/skia/SkiaFontSet.cpp`
- **Stage:** style. **Effort:** 1.5 days; 6.0 tests per day. **Cause is:** checked. **Status:** done (`gap-test-fonts`, 2026-12-22): 9 of 9 pass. The keywords answer `system-ui`, which is Noto Sans in the bundle. All have one size, 16px. See [DECISIONS.md](../DECISIONS.md#2026-12-22-the-reference-tests-use-the-bundled-fonts-and-the-system-font-is-sans-serif).
- **Also fails in WebKit:** 0 of 9 LayoutTests.
- **Brief:** [gaps/lt-system-font-keywords.md](gaps/lt-system-font-keywords.md)

### 41. overflow: clip with a scrolling axis stays clip

- **Tests:** 6 (6 WPT cases). List: [gaps/tests/css-overflow-clip-keyword.txt](gaps/tests/css-overflow-clip-keyword.txt).
- **Examples:**
  - WPT case: `css/css-overflow/parsing/overflow-computed.html \| Property overflow value 'auto clip'`
  - WPT case: `css/css-overflow/parsing/overflow-computed.html \| Property overflow value 'clip scroll'`
  - WPT case: `css/css-overflow/parsing/overflow-computed.html \| Property overflow value 'scroll clip'`
- **Cause:** The style adjuster turns clip into hidden when the other axis is scrollable; the test expects "auto clip", "clip scroll" and the like to keep both values (CSS Overflow 4 changed this).
- **Crates:** `cssstyle`
- **Files:** `crates/cssstyle/native/Source/WebCore/style/StyleBuilderCustom.h`; `crates/cssstyle/native/Source/WebCore/style/StyleAdjuster.cpp`
- **Stage:** style. **Effort:** 1 days; 6.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22). All 6 tests pass in the engine job: web-platform-tests 14,789 to 14,795 of 16,112 (+6), LayoutTests unchanged at 926 of 1,108, no regression. The style adjuster keeps `clip` next to a scrolling axis; the one reader that assumed otherwise (`RenderElement::hasPotentiallyScrollableOverflow`, in `svgdom`) tests both axes since `gap-style-followups` (2026-12-22). The choice is in [DECISIONS.md](../DECISIONS.md#2026-12-22-overflow-clip-stays-clip-next-to-a-scrolling-axis-and-what-three-computed-value-groups-turned-out-to-be-gap-style-builder). The list is emptied.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-overflow-clip-keyword.md](gaps/css-overflow-clip-keyword.md)

### 42. SVG pathLength as a CSS property

- **Tests:** 6 (6 WPT cases). List: [gaps/tests/svg-path-length.txt](gaps/tests/svg-path-length.txt).
- **Examples:**
  - WPT case: `web-animations/animation-model/animation-types/accumulation-per-property-002.html \| path-length: length`
  - WPT case: `web-animations/animation-model/animation-types/addition-per-property-002.html \| path-length: length`
  - WPT case: `web-animations/animation-model/animation-types/interpolation-per-property-002.html \| path-length supports an...`
- **Cause:** path-length is not a CSS property in this tree (only the pathLength attribute exists), so a keyframe on it is dropped.
- **Crates:** `cssparse`, `cssstyle`, `svgdom`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`
- **Stage:** style. **Effort:** 1 days; 6.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22): 6 of 6 pass in the engine job with the package's patch to files outside its paths (`gap-css-e.needs-outside.patch`). The value is a length, not a number.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/svg-path-length.md](gaps/svg-path-length.md)

### 43. getComputedTiming().startTime and endTime

- **Tests:** 6 (6 WPT cases). The list is empty now: all of them pass.
- **Examples:**
  - WPT case: `web-animations/interfaces/AnimationEffect/getComputedTiming.html \| getComputedTiming().startTime for a negat...`
  - WPT case: `web-animations/interfaces/AnimationEffect/getComputedTiming.html \| getComputedTiming().startTime for an empt...`
  - WPT case: `web-animations/interfaces/AnimationEffect/getComputedTiming.html \| values of getComputedTiming() when a Keyf...`
- **Cause:** The tests read startTime from getComputedTiming(); the computed timing the C API returns has no such member (the harness reports it as undefined).
- **Crates:** `animtimeline`
- **Files:** `crates/animtimeline/include/margen/animtimeline.h`; `crates/animtimeline/shim/animtimeline_ffi.cpp`; `webkit/Source/Margen/wpt.cpp`
- **Stage:** style. **Effort:** 1 days; 6.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/wa-computed-timing-start-time.md](gaps/wa-computed-timing-start-time.md)
- **Status:** done (`gap-parser-anim`, 2026-12-22): 6 tests pass, and the list is empty. `startTime` (always zero) is computed in `AnimationEffect::getComputedTiming`, carried by `margen_effect_timing` and read by the WPT runner. The IDL member and the Rust `ComputedTiming` field are left for later (docs/STUBS.md; the Rust field is in the package's patch).

### 44. Text after an inline-block or float is offset by a fraction of a pixel

- **Tests:** 14 (14 WPT reftests) at the start. The list holds 21: the 11 that still fail, 5 with the same cause from groups 110, 118 and 124 (`gap-layout-f`, 2026-12-23), and 5 from groups 177 and 204 of the [web-platform-tests plan](wpt-coverage.md) (`gap-css-f`, 2026-12-24). List: [gaps/tests/wpt-ref-subpixel-text-offset.txt](gaps/tests/wpt-ref-subpixel-text-offset.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/box-display/display-008.xht`
  - WPT reftest: `css/CSS2/linebox/vertical-align-super-001.xht`
  - WPT reftest: `css/CSS2/visudet/inline-block-baseline-006.xht`
- **Cause:** Checked: ten tests have the right layout and differ in the anti-aliasing of glyphs, four want another baseline than WebKit gives.
- **Status:** 0 of 14 pass (`gap-inline-floats`, 2026-12-22). The [brief](gaps/wpt-ref-subpixel-text-offset.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`, `textshape`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`; `webkit/Source/WebCore/rendering/RenderBlockFlow.cpp`
- **Stage:** layout. **Effort:** 2.5 days; 5.6 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 10 of 14 reftests.
- **Brief:** [gaps/wpt-ref-subpixel-text-offset.md](gaps/wpt-ref-subpixel-text-offset.md)

### 45. Selectors: forgiving lists, :is()/:where() edge cases and ::part() followed by pseudo-classes

- **Tests:** 8 (8 WPT cases). The list is empty now: all of them pass.
- **Examples:**
  - WPT case: `css/selectors/parsing/parse-has-forgiving-selector.html \| ":has(:is(.a, 123))" should be a valid selector`
  - WPT case: `css/selectors/parsing/parse-not.html \| ":host(:not(.a .b))" should be an invalid selector`
  - WPT case: `css/selectors/parsing/parse-part.html \| "::part(foo):has(li)" should be an invalid selector`
- **Cause:** Eight unrelated parser rules: a forgiving :has() argument with an invalid item (":has(:is(.a, 123))") must be invalid in CSS.supports, ::part(x):is(...) and ::part(x):where(...) must be valid and ::part(x):has(...) invalid, one garbage :is() argument must be rejected by querySelector, and :host(:not(.a .b)) must be rejected.
- **Crates:** `cssparse`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSSelectorParser.cpp`
- **Stage:** document. **Effort:** 1.5 days; 5.3 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/sel-grammar-edge-cases.md](gaps/sel-grammar-edge-cases.md)
- **Status:** done (`gap-selectors`, 2026-12-22): 8 tests pass, and the list is empty. The cause is five parser rules, not the eight the first triage guessed; the brief has them.

### 46. stroke-linejoin animates discretely, with miter-clip and arcs

- **Tests:** 5 (5 WPT cases). The list is empty now: all of them pass.
- **Examples:**
  - WPT case: `web-animations/animation-model/animation-types/accumulation-per-property-002.html \| stroke-linejoin: "round"...`
  - WPT case: `web-animations/animation-model/animation-types/addition-per-property-002.html \| stroke-linejoin: "round" ont...`
  - WPT case: `web-animations/animation-model/animation-types/interpolation-per-property-002.html \| stroke-linejoin uses di...`
- **Cause:** The WPT runner made SVG-namespace elements for the tags `rect` and `path`, where `createElement` in an HTML document makes an HTML element; an SVG element outside an `<svg>` root takes no part in animations here, so `stroke-linejoin` stayed at miter. The property itself is already discrete.
- **Crates:** none (the change is in the WPT runner)
- **Files:** `webkit/Source/Margen/wpt.cpp`
- **Stage:** style. **Effort:** 1 days; 5.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/svg-stroke-linejoin-animation.md](gaps/svg-stroke-linejoin-animation.md)
- **Status:** done (`gap-parser-anim`, 2026-12-22): 5 tests pass, and the list is empty. The runner now makes HTML elements ([DECISIONS.md](../DECISIONS.md)). The first triage's cause (the animation type of the property) was wrong.

### 47. background-clip: border-area

- **Tests:** 7 (7 WPT cases). List: [gaps/tests/css-background-clip-border-area.txt](gaps/tests/css-background-clip-border-area.txt).
- **Examples:**
  - WPT case: `css/css-backgrounds/parsing/background-clip-computed.html \| Property background-clip value 'border-area text'`
  - WPT case: `css/css-backgrounds/parsing/background-clip-valid.html \| e.style['background-clip'] = "border-area text" sho...`
  - WPT case: `css/css-backgrounds/parsing/background-computed.html \| Property background-clip value 'border-area text'`
- **Cause:** The keyword border-area (a clip to the border ring) is read alone, and rejected when it is combined with text.
- **Crates:** `cssparse`, `cssstyle`, `paintlist`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `webkit/Source/WebCore/css/CSSValueKeywords.in`
- **Stage:** style. **Effort:** 1.5 days; 4.7 tests per day. **Cause is:** checked. **Status:** done (2026-12-22): 7 of 7 pass in the engine job. Painting `border-area text` comes with the package's patch to files outside its paths (`gap-css-e.needs-outside.patch`).
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-background-clip-border-area.md](gaps/css-background-clip-border-area.md)

### 48. caret-color with two colours

- **Tests:** 7 (7 WPT cases). List: [gaps/tests/css-caret-color-pair.txt](gaps/tests/css-caret-color-pair.txt).
- **Examples:**
  - WPT case: `css/css-ui/parsing/caret-color-computed.html \| Property caret-color value 'red rgb(0, 255, 0)'`
  - WPT case: `css/css-ui/parsing/caret-color-computed.html \| Property caret-color value 'rgb(0, 255, 0) auto'`
  - WPT case: `css/css-ui/parsing/caret-color-valid.html \| e.style['caret-color'] = "transparent transparent" should set th...`
- **Cause:** caret-color takes one colour; the current spec allows two (the second for the text under an inserted caret) and the tests set pairs such as "red transparent" and "currentcolor auto".
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- **Stage:** style. **Effort:** 1.5 days; 4.7 tests per day. **Cause is:** checked. **Status:** done (2026-12-22): 7 of 7 pass in the engine job. The second colour is not painted.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-caret-color-pair.md](gaps/css-caret-color-pair.md)

### 49. Four small value additions: opacity: auto, outline-color: auto, word-break: auto-phrase and manual, cursor with gradients

- **Tests:** 9 (9 WPT cases). List: [gaps/tests/css-value-additions-misc.txt](gaps/tests/css-value-additions-misc.txt).
- **Examples:**
  - WPT case: `css/css-color/parsing/opacity-auto-computed.tentative.html \| Property opacity value 'auto'`
  - WPT case: `css/css-text/parsing/word-break-valid.html \| e.style['word-break'] = "auto-phrase" should set the property v...`
  - WPT case: `css/css-ui/parsing/outline-color-valid.html \| e.style['outline-color'] = "auto" should set the property value`
- **Cause:** Each of the four properties lacks one newer value the tests set: opacity: auto (tentative), outline-color: auto, word-break: auto-phrase and manual, and cursor with a gradient image.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Primitives.cpp`; `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+UI.cpp`; `webkit/Source/WebCore/css/CSSProperties.json`; `webkit/Source/WebCore/css/CSSValueKeywords.in`
- **Stage:** style. **Effort:** 2 days; 4.5 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Status:** done (`gap-css-c`, 2026-12-22): 4 of 9 pass (`word-break: auto-phrase` and `manual`, `outline-color: auto`), with the same patch. The other 5 need `cursor` gradients and `opacity: auto`, which other tests of the same WPT revision forbid; they moved to group 101, and the list is empty.
- **Brief:** [gaps/css-value-additions-misc.md](gaps/css-value-additions-misc.md)

### 50. Language-dependent font choice and shaping

- **Tests:** 12 (12 LayoutTests). List: [gaps/tests/lt-locale-fonts.txt](gaps/tests/lt-locale-fonts.txt).
- **Examples:**
  - LayoutTest: `fast/text/bulgarian-system-language-shaping.html`
  - LayoutTest: `fast/text/line-break-with-locale.html`
  - LayoutTest: `fast/text/international/system-language/jp-circled.html`
- **Cause:** Checked: the tests that are left need fonts with other glyphs for a language (Lithuanian, Bulgarian, Traditional Chinese), or the fonts and the system language of macOS. The engine passes the language to the font.
- **Status:** 4 of 12 pass (`gap-text-fonts-g`, 2026-12-23). Closed: nothing to build. The [brief](gaps/lt-locale-fonts.md#result) names the cause of every test that fails.
- **Crates:** `textshape`
- **Files:** `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- **Stage:** paint. **Effort:** 3 days; 4.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 9 of 12 LayoutTests.
- **Since the [test fonts](../../tests/fonts/README.md#what-changed-when-the-runners-stopped-using-the-machines-fonts) (2026-12-22):** `cursive-zh`, `fallback-language-han` and `font-cursive-italic-cjk` pass: the pages now find Chinese and Japanese fonts. With one that passed before, 8 are left.
- **Brief:** [gaps/lt-locale-fonts.md](gaps/lt-locale-fonts.md)

### 51. cross-fade() images

- **Tests:** 8 (8 WPT cases). List: [gaps/tests/css-cross-fade.txt](gaps/tests/css-cross-fade.txt).
- **Examples:**
  - WPT case: `css/css-backgrounds/parsing/background-image-invalid.html \| e.style['background-image'] = "image-set(light-d...`
  - WPT case: `css/css-backgrounds/parsing/background-image-valid.html \| e.style['background-image'] = "cross-fade(50% url(...`
  - WPT case: `css/css-backgrounds/parsing/background-image-valid.html \| e.style['background-image'] = "cross-fade(red 33%,...`
- **Cause:** background-image does not accept cross-fade(&lt;mix>? &lt;image> , &lt;mix>? &lt;image> ...) in the current syntax (percentages first, more than two images, nested), and image-set(light-dark(...)) is accepted where it must be rejected.
- **Crates:** `cssparse`, `cssstyle`, `pixpaint`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Image.cpp`; `crates/cssparse/native/Source/WebCore/css/CSSCrossfadeValue.cpp`
- **Stage:** style. **Effort:** 2 days; 4.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22). All 8 tests pass in the engine job: web-platform-tests 14,436 to 14,469 of 16,112 (+33 with the alpha() group), LayoutTests unchanged at 926 of 1,108, no regression. The choice is in [DECISIONS.md](../DECISIONS.md#2026-12-22-cross-fade-and-alpha-follow-the-current-drafts-the-paint-model-keeps-two-images-gap-css-values).
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-cross-fade.md](gaps/css-cross-fade.md)

### 52. Container query units in math functions with sign()

- **Tests:** 6 (6 WPT cases). List: [gaps/tests/css-math-container-units.txt](gaps/tests/css-math-container-units.txt).
- **Examples:**
  - WPT case: `css/css-color/parsing/color-computed-color-function.html \| Property color value 'color(srgb calc(0.5 + (sign...`
  - WPT case: `css/css-color/parsing/color-computed-hwb.html \| Property color value 'hwb(calc(110deg + (sign(2cqw - 10px) *...`
  - WPT case: `css/css-color/parsing/color-computed-lab.html \| Property color value 'lab(calc(50 + (sign(2cqw - 10px) * 10)...`
- **Cause:** the test runner, not the engine (confirmed 2026-12-22). The three files lay out `#container { container-type: inline-size }`, set its width to 1000px with a script, test one color, set it to 100px and test again; the six listed cases are the ones after the second assignment. The runner reads the `test_computed_value` calls without running scripts, so it never sets the width: the container stays as wide as the page, and the engine correctly gives the answer for a wide container (0.6, 60, 110deg + 10deg). The six cases before the second assignment, which expect that answer, pass in the same run.
- **Crates:** none (the test runner)
- **Files:** `scripts/verify/wpt_cases.py`; `webkit/Source/Margen/wpt.cpp`
- **Stage:** harness issue. **Effort:** 1.5 days as first estimated for an engine change; the runner change is about 0.5 day, and the row keeps its place in the list. **Cause is:** checked. **Status:** not fixed here: the files are outside the package that examined it ([the brief](gaps/css-math-container-units.md) says what the runner has to do).
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-math-container-units.md](gaps/css-math-container-units.md)

### 53. HTML parser: form element pointer inside template contents

- **Tests:** 2 (2 WPT cases). The list is empty now: all of them pass.
- **Examples:**
  - WPT case: `html/syntax/parsing/resources/template.dat \| <br>BC<form>D<div>E</form>F</div>G (innerHTML in template)`
  - WPT case: `html/syntax/parsing/resources/template.dat \| <form><form> (innerHTML in template)`
- **Cause:** Inside a template (innerHTML with a template context) a &lt;form> inside a &lt;form> must be kept as a child, and an end tag &lt;/form> must close only the form it opened; the engine uses the form element pointer, which the standard leaves unset while a template is in the stack of open elements, so the nested form is dropped and the end tag closes the wrong element (got "&lt;form>" where "&lt;form>&lt;form>" is expected, and "EF" in one text node where "E" and "FG" are expected).
- **Crates:** `markdom`
- **Files:** `crates/markdom/native/Source/WebCore/html/parser/HTMLTreeBuilder.cpp`; `crates/markdom/native/Source/WebCore/html/parser/HTMLConstructionSite.cpp`
- **Stage:** document. **Effort:** 0.5 days; 4.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/html-template-form-pointer.md](gaps/html-template-form-pointer.md)
- **Status:** done (`gap-parser-anim`, 2026-12-22): 2 tests pass, and the list is empty. The engine's `isParsingTemplateContents()` was false for a fragment parsed with a template context (no template on the stack of open elements); it is true there now, and the form start tag leaves the form element pointer as it was.

### 54. Floats: negative margins and image floats

- **Tests:** 7 (7 LayoutTests). List: [gaps/tests/lt-floats-legacy.txt](gaps/tests/lt-floats-legacy.txt).
- **Examples:**
  - LayoutTest: `fast/block/float/float-avoider-with-negative-margin.html`
  - LayoutTest: `fast/block/float/floats-offset-image-quirk.html`
  - LayoutTest: `fast/block/float/floats-wrap-inside-inline-007.html`
- **Cause:** Checked: four tests show the outline of an image without a source, one a block beside a float that `RenderBlockFlow` places, one the width of a word.
- **Status:** 6 of 7 pass (`gap-inline-floats` and `gap-block-floats`, 2026-12-22). The [brief](gaps/lt-floats-legacy.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/floats/`
- **Stage:** layout. **Effort:** 2 days; 3.5 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 5 of 7 LayoutTests.
- **Brief:** [gaps/lt-floats-legacy.md](gaps/lt-floats-legacy.md)

### 55. Floats that do not fit beside the line are placed too high or overlap

- **Tests:** 12 (12 WPT reftests). List: [gaps/tests/wpt-ref-float-does-not-fit.txt](gaps/tests/wpt-ref-float-does-not-fit.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/floats/float-nowrap-4.html`
  - WPT reftest: `css/CSS2/floats/floats-rule3-outside-left-002.xht`
  - WPT reftest: `css/CSS2/floats/zero-width-floats-positioning.tentative.html`
- **Cause:** Checked: lines treated a float as a place to break unbreakable content, and ignored floats without height. A negative margin pulled a box past a float without width.
- **Status:** 7 of 12 pass (`gap-inline-floats` and `gap-block-floats`, 2026-12-22). The [brief](gaps/wpt-ref-float-does-not-fit.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/floats/`; `webkit/Source/WebCore/rendering/RenderBlockFlow.cpp`
- **Stage:** layout. **Effort:** 4 days; 3.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 11 of 12 reftests.
- **Brief:** [gaps/wpt-ref-float-does-not-fit.md](gaps/wpt-ref-float-does-not-fit.md)

### 56. text-overflow with a string value

- **Tests:** 6 (6 WPT cases). List: [gaps/tests/css-text-overflow-string.txt](gaps/tests/css-text-overflow-string.txt).
- **Examples:**
  - WPT case: `css/css-overflow/parsing/text-overflow-computed.html \| Property text-overflow value '""'`
  - WPT case: `css/css-overflow/parsing/text-overflow-computed.html \| Property text-overflow value '"marker string"'`
  - WPT case: `css/css-overflow/parsing/text-overflow-valid.html \| e.style['text-overflow'] = "\"marker string\"" should se...`
- **Cause:** text-overflow takes only clip and ellipsis; the string form ("-", "") and the two-value form are rejected.
- **Crates:** `cssparse`, `cssstyle`, `boxlayout`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Overflow.cpp`
- **Stage:** style. **Effort:** 2 days; 3.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22): 6 of 6 pass in the engine job with the package's patch to files outside its paths (`gap-css-e.needs-outside.patch`). The two-value form is still rejected.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-text-overflow-string.md](gaps/css-text-overflow-string.md)

### 57. min-width and max-width on table-column-group

- **Tests:** 6 (6 WPT reftests). List: [gaps/tests/wpt-ref-table-column-width.txt](gaps/tests/wpt-ref-table-column-width.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/normal-flow/max-width-applies-to-005.xht`
  - WPT reftest: `css/CSS2/normal-flow/max-width-applies-to-014.xht`
  - WPT reftest: `css/CSS2/normal-flow/min-width-applies-to-006.xht`
- **Cause:** min-width and max-width apply to table-column and table-column-group in the tests (they act as a constraint on the column width), and the table layout ignores them.
- **Crates:** `boxlayout`
- **Files:** `webkit/Source/WebCore/rendering/RenderTable.cpp`; `webkit/Source/WebCore/rendering/AutoTableLayout.cpp`
- **Stage:** layout. **Effort:** 2 days; 3.0 tests per day. **Cause is:** probable.
- **Also fails in WebKit:** 6 of 6 reftests.
- **Brief:** [gaps/wpt-ref-table-column-width.md](gaps/wpt-ref-table-column-width.md)

### 58. Emoji presentation and colour emoji fonts

- **Tests:** 8 (8 LayoutTests). List: [gaps/tests/lt-emoji.txt](gaps/tests/lt-emoji.txt).
- **Examples:**
  - LayoutTest: `fast/text/emoji-gender-3.html`
  - LayoutTest: `fast/text/emoji-overlap.html`
  - LayoutTest: `fast/text/emoji-synthesis.html`
- **Cause:** Checked: the references have the drawings or the widths of Apple's emoji font.
- **Status:** 4 of 8 pass (`gap-text-fonts-g`, 2026-12-23). Closed: nothing to build. The [brief](gaps/lt-emoji.md#result) names the cause of every test that fails.
- **Crates:** `textshape`, `boxpaint`
- **Files:** `crates/support/textshape/native/Source/WebCore/platform/graphics/`; `crates/support/textshape/native/Source/WebCore/platform/text/`
- **Stage:** paint. **Effort:** 3 days; 2.7 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 4 of 8 LayoutTests.
- **Since the [test fonts](../../tests/fonts/README.md#what-changed-when-the-runners-stopped-using-the-machines-fonts) (2026-12-22):** `emoji-gender`, `emoji-single-parent-family-2`, `emoji-style` and `emoji-synthesis` pass: the pages now find a colour emoji font. `emoji-gender-5`, `-8` and `-9` are new here: they passed only while both pages were blank. 7 are left.
- **Brief:** [gaps/lt-emoji.md](gaps/lt-emoji.md)

### 59. Kerning, feature properties, synthetic bold, font collections, SVG-in-OpenType

- **Tests:** 8 (8 LayoutTests). List: [gaps/tests/lt-font-features-and-synthesis.txt](gaps/tests/lt-font-features-and-synthesis.txt).
- **Examples:**
  - LayoutTest: `fast/text/ch-unit-synthetic-bold.html`
  - LayoutTest: `fast/text/multiple-feature-properties.html`
  - LayoutTest: `fast/text/synthetic-bold-transformed.html`
- **Cause:** Checked: a separate one for each feature.
- **Status:** 6 of 8 pass (`gap-text-fonts-g`, 2026-12-23). The [brief](gaps/lt-font-features-and-synthesis.md#result) names the cause of every test that fails.
- **Crates:** `textshape`
- **Files:** `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- **Stage:** paint. **Effort:** 3 days; 2.7 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 4 of 8 LayoutTests.
- **Since the [test fonts](../../tests/fonts/README.md#what-changed-when-the-runners-stopped-using-the-machines-fonts) (2026-12-22):** `ch-unit-synthetic-bold` and `postscript-bold` pass. `international/synthesized-italic-vertical` is new here: it passed only while both pages were blank. 7 are left.
- **Brief:** [gaps/lt-font-features-and-synthesis.md](gaps/lt-font-features-and-synthesis.md)

### 60. inline-block with vertical-align: bottom and a bottom margin

- **Tests:** 4 (4 WPT reftests). List: [gaps/tests/wpt-ref-inline-block-valign-margin.txt](gaps/tests/wpt-ref-inline-block-valign-margin.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/margin-padding-clear/margin-bottom-applies-to-012.xht`
  - WPT reftest: `css/CSS2/margin-padding-clear/margin-bottom-applies-to-014.xht`
  - WPT reftest: `css/CSS2/margin-padding-clear/margin-bottom-applies-to-015.xht`
- **Cause:** Checked: the tests and their reference are different pages.
- **Status:** 0 of 4 pass (`gap-inline-floats`, 2026-12-22). The [brief](gaps/wpt-ref-inline-block-valign-margin.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- **Stage:** layout. **Effort:** 1.5 days; 2.7 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 0 of 4 reftests.
- **Brief:** [gaps/wpt-ref-inline-block-valign-margin.md](gaps/wpt-ref-inline-block-valign-margin.md)

### 61. :nth-last-child(An+B of S) matches nothing

- **Tests:** 4 (4 WPT reftests). The list is empty now: all of them pass.
- **Examples:**
  - WPT reftest: `css/selectors/nth-last-child-of-no-space-after-of.html`
  - WPT reftest: `css/selectors/nth-last-child-of-style-sharing-2.html`
  - WPT reftest: `css/selectors/nth-last-child-of-tagname.html`
- **Cause:** In these four pages the rule with the "of S" form is dropped or never matches, so the element is unstyled in the render (the match is against the wrong sibling list for :nth-last-child, or the selector list after "of" is lost when "of" has no space after it).
- **Crates:** `cssparse`, `domtree`
- **Files:** `crates/domtree/native/Source/WebCore/dom/selectors/SelectorChecker.cpp`; `crates/cssparse/native/Source/WebCore/css/parser/CSSSelectorParser.cpp`
- **Stage:** document. **Effort:** 1.5 days; 2.7 tests per day. **Cause is:** probable.
- **Also fails in WebKit:** 0 of 4 reftests.
- **Brief:** [gaps/wpt-ref-nth-child-of.md](gaps/wpt-ref-nth-child-of.md)
- **Status:** done (`gap-selectors`, 2026-12-22): 4 tests pass, and the list is empty. The cause was the matcher, not the parser: the root element skipped the `of S` check.

### 62. Text layout singletons

- **Tests:** 10 (10 LayoutTests). List: [gaps/tests/lt-text-layout-edge-cases.txt](gaps/tests/lt-text-layout-edge-cases.txt).
- **Examples:**
  - LayoutTest: `fast/text/all-small-caps-whitespace.html`
  - LayoutTest: `fast/text/image-alt-text-bidi.html`
  - LayoutTest: `fast/text/word-break-keep-all.html`
- **Cause:** Checked: glyphs and widths of fonts the machine does not have or that differ from the ones the tests were made with, and one difference of paint. None is in the inline layout code.
- **Status:** 4 of 10 pass: 3 since `gap-inline-floats`, and `space-width` since the runner uses the test fonts (2026-12-22). The [brief](gaps/lt-text-layout-edge-cases.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`, `textshape`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- **Stage:** layout. **Effort:** 4 days; 2.5 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 4 of 10 LayoutTests.
- **Brief:** [gaps/lt-text-layout-edge-cases.md](gaps/lt-text-layout-edge-cases.md)

### 63. counter-reset: reversed() counters

- **Tests:** 5 (5 WPT cases). List: [gaps/tests/css-counter-reversed.txt](gaps/tests/css-counter-reversed.txt).
- **Examples:**
  - WPT case: `css/css-lists/parsing/counter-reset-valid.html \| e.style['counter-reset'] = "chapter reversed(chapter)" shou...`
  - WPT case: `css/css-lists/parsing/counter-reset-valid.html \| e.style['counter-reset'] = "reversed(chapter)" should set t...`
  - WPT case: `css/css-lists/parsing/counter-reset-valid.html \| e.style['counter-reset'] = "reversed(section) -1" should se...`
- **Cause:** counter-reset does not accept reversed(&lt;name>) with an optional integer.
- **Crates:** `cssparse`, `cssstyle`, `boxlayout`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Lists.cpp`; `crates/cssstyle/native/Source/WebCore/style/`
- **Stage:** style. **Effort:** 2 days; 2.5 tests per day. **Cause is:** checked. **Status:** done for the 5 parsing tests (2026-12-22): `reversed()` is read, serialized and computed, and one more reftest passes (`counter-reset-reversed-not-list-item-start.html`, 24 gained with group 29; no regression). The count-down (the starting value of a reversed counter without an integer) is group 96.
- **Also fails in WebKit:** none of its test files are listed (WebKit imports an older copy of WPT).
- **Brief:** [gaps/css-counter-reversed.md](gaps/css-counter-reversed.md)

### 64. accent-color on form controls

- **Tests:** 5 (5 LayoutTests). List: [gaps/tests/lt-accent-color.txt](gaps/tests/lt-accent-color.txt).
- **Examples:**
  - LayoutTest: `fast/css/accent-color/button.html`
  - LayoutTest: `fast/css/accent-color/date.html`
  - LayoutTest: `fast/css/accent-color/submit.html`
- **Cause:** accentColorEnabled defaults to true only on the Cocoa and Adwaita ports; in Margen the property is unknown, and the form controls would not use it for painting anyway.
- **Crates:** `cssstyle`, `boxpaint`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `webkit/Source/Margen/Engine.cpp`; `webkit/Source/WebCore/rendering/RenderTheme.cpp`
- **Stage:** paint. **Effort:** 2 days; 2.5 tests per day. **Cause is:** probable.
- **Also fails in WebKit:** 5 of 5 LayoutTests.
- **Brief:** [gaps/lt-accent-color.md](gaps/lt-accent-color.md)

### 65. Outlines and focus rings on inlines, with radius and offset

- **Tests:** 7 (7 LayoutTests). List: [gaps/tests/lt-outline-painting.txt](gaps/tests/lt-outline-painting.txt).
- **Examples:**
  - LayoutTest: `fast/block/inside-inlines/hidpi-missing-hugging-outline.html`
  - LayoutTest: `fast/inline/inline-with-outline-offset.html`
  - LayoutTest: `fast/css/ignore-empty-focus-ring-rects.html`
- **Cause:** The outline of an inline with several line boxes, or with a border radius or an offset, is drawn as one rectangle or with different corners from the reference.
- **Crates:** `boxpaint`
- **Files:** `crates/boxpaint/native/Source/WebCore/rendering/`; `webkit/Source/WebCore/rendering/RenderInline.cpp`
- **Stage:** paint. **Effort:** 3 days; 2.3 tests per day. **Cause is:** probable.
- **Also fails in WebKit:** 4 of 7 LayoutTests.
- **Brief:** [gaps/lt-outline-painting.md](gaps/lt-outline-painting.md)

### 66. Hyphenation (hyphens: auto and soft hyphen rendering)

- **Tests:** 9 (9 LayoutTests). List: [gaps/tests/lt-hyphenation.txt](gaps/tests/lt-hyphenation.txt).
- **Examples:**
  - LayoutTest: `fast/inline/hyphenation-when-overflow-wrap-is-break-word.html`
  - LayoutTest: `fast/text/simple-line-hyphens-with-word-letter-spacing.html`
  - LayoutTest: `fast/text/simple-line-layout-hyphenation-constrains.html`
- **Cause:** Checked: there was no hyphenation. English text is hyphenated now; the tests that remain have the line breaks of another dictionary or font written into the reference.
- **Status:** 3 of 9 pass (`gap-inline-floats`, 2026-12-22). The [brief](gaps/lt-hyphenation.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`, `textshape`
- **Files:** `crates/boxlayout/native/Source/WebCore/platform/text/Hyphenation.cpp`; `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- **Stage:** layout. **Effort:** 4 days; 2.2 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 4 of 9 LayoutTests.
- **Brief:** [gaps/lt-hyphenation.md](gaps/lt-hyphenation.md)

### 67. Variable fonts, optical sizing and the trak table

- **Tests:** 6 (6 LayoutTests). List: [gaps/tests/lt-font-variations.txt](gaps/tests/lt-font-variations.txt).
- **Examples:**
  - LayoutTest: `fast/text/trak-optimizeLegibility.html`
  - LayoutTest: `fast/text/variations/optical-sizing-trak-2.html`
  - LayoutTest: `fast/text/variations/skia-postscript-name.html`
- **Cause:** Variation axes (wght, opsz, wdth) are not applied to the face in the shaper or the font used lacks them.
- **Crates:** `textshape`
- **Files:** `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- **Stage:** paint. **Effort:** 3 days; 2.0 tests per day. **Cause is:** unconfirmed.
- **Also fails in WebKit:** 6 of 6 LayoutTests.
- **Brief:** [gaps/lt-font-variations.md](gaps/lt-font-variations.md)

### 68. Vertical writing mode text

- **Tests:** 6 (6 LayoutTests). List: [gaps/tests/lt-vertical-text.txt](gaps/tests/lt-vertical-text.txt).
- **Examples:**
  - LayoutTest: `fast/inline/decorating-box-vertical-rl.html`
  - LayoutTest: `fast/text/multiple-codeunit-vertical-upright.html`
  - LayoutTest: `fast/text/international/synthesized-italic-vertical.html`
- **Cause:** Checked: a decoration line is snapped to device pixels along the text in vertical modes; the others need fonts or widths the machine does not have.
- **Status:** 1 of 6 passes (`gap-inline-floats`, 2026-12-22). `multiple-codeunit-vertical-upright` and `-2` moved to group 160. The [brief](gaps/lt-vertical-text.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`, `textshape`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- **Stage:** layout. **Effort:** 3 days; 2.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 4 of 6 LayoutTests.
- **Brief:** [gaps/lt-vertical-text.md](gaps/lt-vertical-text.md)

### 69. A box that makes its own formatting context next to a float: margins and size

- **Tests:** 6 (6 WPT reftests). List: [gaps/tests/wpt-ref-bfc-beside-float.txt](gaps/tests/wpt-ref-bfc-beside-float.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/floats/floats-wrap-bfc-006.xht`
  - WPT reftest: `css/CSS2/floats/floats-wrap-bfc-with-margin-008.tentative.html`
  - WPT reftest: `css/CSS2/floats/new-fc-beside-float-with-margin-rtl.html`
- **Cause:** Checked: negative margins beside a float were counted on the side of the float and ignored on the other side. One of the six tests is about the width of a table with a wide caption.
- **Status:** 3 of 6 pass (`gap-block-floats`, 2026-12-22). The [brief](gaps/wpt-ref-bfc-beside-float.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/floats/`; `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/block/`
- **Stage:** layout. **Effort:** 3 days; 2.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 6 of 6 reftests.
- **Brief:** [gaps/wpt-ref-bfc-beside-float.md](gaps/wpt-ref-bfc-beside-float.md)

### 70. Line box and intrinsic size details

- **Tests:** 6 (6 WPT reftests). List: [gaps/tests/wpt-ref-line-box-sizing.txt](gaps/tests/wpt-ref-line-box-sizing.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/linebox/inline-formatting-context-013.xht`
  - WPT reftest: `css/CSS2/text/text-indent-intrinsic-003.xht`
  - WPT reftest: `css/CSS2/visudet/line-height-205.html`
- **Cause:** Checked: three tests needed the metrics of group 16; the others disagree with their reference or with a test of WebKit.
- **Status:** 3 of 6 pass (`gap-inline-floats`, 2026-12-22). The [brief](gaps/wpt-ref-line-box-sizing.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`, `textshape`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- **Stage:** layout. **Effort:** 3 days; 2.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 0 of 6 reftests.
- **Brief:** [gaps/wpt-ref-line-box-sizing.md](gaps/wpt-ref-line-box-sizing.md)

### 71. Style singletons

- **Tests:** 4 (4 LayoutTests). List: [gaps/tests/lt-style-edge-cases.txt](gaps/tests/lt-style-edge-cases.txt).
- **Examples:**
  - LayoutTest: `fast/css/first-line-style-for-before-after-content.html`
  - LayoutTest: `fast/css/cascade/box-shadow-and-webkit-box-shadow-cascade-order.html`
  - LayoutTest: `fast/selectors/popover-open-disabled.html`
- **Cause:** First-line style for ::before and ::after content, style sharing with :focus-within, the cascade order of box-shadow against -webkit-box-shadow, and the open popover disabled state.
- **Crates:** `cssstyle`, `domtree`
- **Files:** `crates/cssstyle/native/Source/WebCore/style/`
- **Stage:** style. **Effort:** 2 days; 2.0 tests per day. **Cause is:** unconfirmed.
- **Also fails in WebKit:** 0 of 4 LayoutTests.
- **Brief:** [gaps/lt-style-edge-cases.md](gaps/lt-style-edge-cases.md)

### 72. text-overflow: ellipsis placement

- **Tests:** 4 (4 LayoutTests). List: [gaps/tests/lt-text-overflow.txt](gaps/tests/lt-text-overflow.txt).
- **Examples:**
  - LayoutTest: `fast/css/text-overflow-ellipsis-behind-floats.html`
  - LayoutTest: `fast/css/text-overflow-input-focus-placeholder.html`
  - LayoutTest: `fast/css/text-overflow-input-focus-value.html`
- **Cause:** Checked: the page does not focus the element with `autofocus`; the two float tests are rendered without a difference and fail because they ask for one.
- **Status:** 2 of 4 pass (`gap-inline-floats`, 2026-12-22). The [brief](gaps/lt-text-overflow.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- **Stage:** layout. **Effort:** 2 days; 2.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 2 of 4 LayoutTests.
- **Brief:** [gaps/lt-text-overflow.md](gaps/lt-text-overflow.md)

### 73. Clearance: when a cleared block gets no clearance

- **Tests:** 4 (4 WPT reftests). List: [gaps/tests/wpt-ref-clearance.txt](gaps/tests/wpt-ref-clearance.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/floats-clear/margin-collapse-134.xht`
  - WPT reftest: `css/CSS2/floats-clear/no-clearance-due-to-large-margin-after-left-right.html`
  - WPT reftest: `css/CSS2/normal-flow/clearance-covers-the-margin-of-a-collapsed-through-block-in-inline.html`
- **Cause:** Checked: clearance was decided before every margin that collapses was known. One of the four tests is about the baseline of an inline table with empty cells.
- **Status:** 3 of 4 pass (`gap-inline-floats` and `gap-block-floats`, 2026-12-22). The [brief](gaps/wpt-ref-clearance.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/block/`; `crates/boxlayout/native/Source/WebCore/layout/floats/`
- **Stage:** layout. **Effort:** 2 days; 2.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 0 of 4 reftests.
- **Brief:** [gaps/wpt-ref-clearance.md](gaps/wpt-ref-clearance.md)

### 74. Paint order of floats against overflow scrollers and positioned boxes

- **Tests:** 4 (4 WPT reftests). List: [gaps/tests/wpt-ref-float-paint-order.txt](gaps/tests/wpt-ref-float-paint-order.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/floats-clear/floats-154.xht`
  - WPT reftest: `css/CSS2/floats/overhanging-float-paint-order.html`
  - WPT reftest: `css/CSS2/normal-flow/overflow-scroll-paint-order.html`
- **Cause:** The tests check which of a float, a scroller and a relative box paints on top; the engine paints a float before the content of an overflow scroller (or the other way round) where the stacking-context rules say otherwise.
- **Crates:** `boxpaint`
- **Files:** `webkit/Source/WebCore/rendering/RenderLayer.cpp`; `crates/boxpaint/native/Source/WebCore/rendering/`
- **Stage:** paint. **Effort:** 2 days; 2.0 tests per day. **Cause is:** unconfirmed.
- **Also fails in WebKit:** 3 of 4 reftests.
- **Brief:** [gaps/wpt-ref-float-paint-order.md](gaps/wpt-ref-float-paint-order.md)

### 75. width: -webkit-fill-available and height: fill-available

- **Tests:** 3 (3 LayoutTests). List: [gaps/tests/lt-fill-available.txt](gaps/tests/lt-fill-available.txt).
- **Examples:**
  - LayoutTest: `fast/block/fill-available-with-absolute-position.html`
  - LayoutTest: `fast/block/fill-available-with-no-specified-containing-block-height.html`
  - LayoutTest: `fast/css/fill-available-with-percent-height-no-quirk.html`
- **Cause:** The tests rely on the old -webkit-fill-available keyword, or on fill-available with a percentage height in quirks mode; the keyword is now stretch and the engine treats it as auto.
- **Crates:** `cssparse`, `boxlayout`
- **Files:** `webkit/Source/WebCore/css/CSSValueKeywords.in`; `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/block/`
- **Stage:** layout. **Effort:** 1.5 days; 2.0 tests per day. **Cause is:** unconfirmed.
- **Also fails in WebKit:** 3 of 3 LayoutTests.
- **Brief:** [gaps/lt-fill-available.md](gaps/lt-fill-available.md)

### 76. Kana voiced sound marks and Vietnamese NFD

- **Tests:** 3 (3 LayoutTests). List: [gaps/tests/lt-text-normalization.txt](gaps/tests/lt-text-normalization.txt).
- **Examples:**
  - LayoutTest: `fast/text/international/kana-voiced-sound-marks-1.html`
  - LayoutTest: `fast/text/international/kana-voiced-sound-marks-2.html`
  - LayoutTest: `fast/text/international/vietnamese-nfd.html`
- **Cause:** Decomposed text (a base character plus a combining mark) is shaped as two glyphs because the font in the CI machine lacks the composed form or the shaper does not compose it.
- **Crates:** `textshape`
- **Files:** `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- **Stage:** paint. **Effort:** 1.5 days; 2.0 tests per day. **Cause is:** unconfirmed.
- **Also fails in WebKit:** 0 of 3 LayoutTests.
- **Since the [test fonts](../../tests/fonts/README.md#what-changed-when-the-runners-stopped-using-the-machines-fonts) (2026-12-22):** all 3 pass. The CI image had no font for the text, so the engine needed no change.
- **Brief:** [gaps/lt-text-normalization.md](gaps/lt-text-normalization.md)

### 77. em and percentage lengths inherited as computed values

- **Tests:** 3 (3 WPT reftests). List: [gaps/tests/wpt-ref-inherited-em-lengths.txt](gaps/tests/wpt-ref-inherited-em-lengths.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/margin-padding-clear/margin-em-inherit-001.xht`
  - WPT reftest: `css/CSS2/margin-padding-clear/margin-percentage-inherit-001.xht`
  - WPT reftest: `css/CSS2/margin-padding-clear/padding-em-inherit-001.xht`
- **Cause:** margin and padding in em, or in percent, set on a parent and inherited with the keyword inherit are resolved against the wrong font size or width in the child.
- **Crates:** `cssstyle`
- **Files:** `crates/cssstyle/native/Source/WebCore/style/StyleBuilderCustom.h`
- **Stage:** style. **Effort:** 1.5 days; 2.0 tests per day. **Cause is:** checked. **Status:** the cause above was wrong (2026-12-22). The inherited lengths are computed correctly and every edge of the boxes matches the references except the bottom one, which is one or two pixel rows too low because of the descent of the default serif font under an inline image. The three tests moved to group 16; the list is emptied, and a cssstyle test pins the inherited values.
- **Also fails in WebKit:** 0 of 3 reftests.
- **Brief:** [gaps/wpt-ref-inherited-em-lengths.md](gaps/wpt-ref-inherited-em-lengths.md)

### 78. Reftests that need script to reach their final state

- **Tests:** 2 (2 WPT reftests). List: [gaps/tests/wpt-ref-needs-script.txt](gaps/tests/wpt-ref-needs-script.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/text/letter-spacing-102.xht`
  - WPT reftest: `css/selectors/invalidation/any-link-attribute-removal.html`
- **Cause:** any-link-attribute-removal.html and letter-spacing-102.xht change the page from an onload handler; the engine has no JavaScript, so the page is rendered in its start state.
- **Crates:** none (the test runner or the test lists)
- **Files:** `scripts/run-reftests.py`; `webkit/Source/Margen/reftest.cpp`
- **Stage:** harness issue. **Effort:** 1 days; 2.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22): the 2 tests are left out of the totals as needing script (the first outcome the brief proposed); no pass is gained. The list is emptied.
- **Also fails in WebKit:** 0 of 2 reftests.
- **Brief:** [gaps/wpt-ref-needs-script.md](gaps/wpt-ref-needs-script.md)

### 79. Block and inline layout singletons

- **Tests:** 5 (5 LayoutTests). List: [gaps/tests/lt-block-inline-layout-edge-cases.txt](gaps/tests/lt-block-inline-layout-edge-cases.txt).
- **Examples:**
  - LayoutTest: `fast/block/positioning/border-change-relayout-test.html`
  - LayoutTest: `fast/inline/out-of-flow-with-static-position-in-ifc.html`
  - LayoutTest: `fast/css/vertical-align-baseline-rowspan-010.html`
- **Cause:** Checked: five unrelated cases. A list marker beside a flex container, a page that needs a script, the baseline of a row with a spanning cell, the metrics of the default font, and a static position that is right today.
- **Status:** 3 of 5 pass (`gap-block-floats`, 2026-12-22). The [brief](gaps/lt-block-inline-layout-edge-cases.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/`
- **Stage:** layout. **Effort:** 3 days; 1.7 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 2 of 5 LayoutTests.
- **Brief:** [gaps/lt-block-inline-layout-edge-cases.md](gaps/lt-block-inline-layout-edge-cases.md)

### 80. text-box-edge and text-box-trim

- **Tests:** 4 (4 LayoutTests). List: [gaps/tests/lt-text-box-trim.txt](gaps/tests/lt-text-box-trim.txt).
- **Examples:**
  - LayoutTest: `fast/inline/text-box-trim-with-underline3.html`
  - LayoutTest: `fast/text/text-box-edge-no-half-leading-with-line-height-simple.html`
  - LayoutTest: `fast/text/text-box-edge-with-margin-padding-border-simple.html`
- **Cause:** Checked: the trim is right. One reference has the metrics of a macOS font written into it; three tests want a difference that only an older draft or `line-fit-edge` gives.
- **Status:** 0 of 4 pass (`gap-block-floats`, 2026-12-22). The [brief](gaps/lt-text-box-trim.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`
- **Files:** `webkit/Source/WebCore/rendering/TextBoxTrimmer.h`; `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- **Stage:** layout. **Effort:** 2.5 days; 1.6 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 4 of 4 LayoutTests.
- **Brief:** [gaps/lt-text-box-trim.md](gaps/lt-text-box-trim.md)

### 81. Inline box decorations: box-decoration-break: clone, background-clip: text

- **Tests:** 3 (3 LayoutTests). List: [gaps/tests/lt-inline-decoration-painting.txt](gaps/tests/lt-inline-decoration-painting.txt).
- **Examples:**
  - LayoutTest: `fast/inline/box-decoration-clone-with-padding-end.html`
  - LayoutTest: `fast/inline/decorating-box-style-with-anon-block-container.html`
  - LayoutTest: `fast/inline/inline-background-clip-text-multiline.html`
- **Cause:** Painting of the box decoration of a split inline differs by padding at the end of the fragment or the clip text across lines.
- **Crates:** `boxpaint`
- **Files:** `crates/boxpaint/native/Source/WebCore/rendering/`
- **Stage:** paint. **Effort:** 2 days; 1.5 tests per day. **Cause is:** unconfirmed.
- **Also fails in WebKit:** 1 of 3 LayoutTests.
- **Since the [test fonts](../../tests/fonts/README.md#what-changed-when-the-runners-stopped-using-the-machines-fonts) (2026-12-22):** `decorating-box-style-with-anon-block-container` passes.
- **Brief:** [gaps/lt-inline-decoration-painting.md](gaps/lt-inline-decoration-painting.md)

### 82. white-space: mixed collapse and preserve in one block

- **Tests:** 3 (3 WPT reftests). List: [gaps/tests/wpt-ref-white-space-mixed.txt](gaps/tests/wpt-ref-white-space-mixed.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/text/white-space-mixed-001.xht`
  - WPT reftest: `css/CSS2/text/white-space-mixed-002.xht`
  - WPT reftest: `css/CSS2/text/white-space-processing-048.xht`
- **Cause:** Checked: one stray pixel of paint, the metrics of group 16, and one conflict with a test of WebKit.
- **Status:** 2 of 3 pass (`gap-inline-floats`, 2026-12-22). The [brief](gaps/wpt-ref-white-space-mixed.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`; `webkit/Source/WebCore/rendering/`
- **Stage:** layout. **Effort:** 2 days; 1.5 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 0 of 3 reftests.
- **Brief:** [gaps/wpt-ref-white-space-mixed.md](gaps/wpt-ref-white-space-mixed.md)

### 83. A block inside an inline together with floats or a relative position

- **Tests:** 4 (4 WPT reftests). List: [gaps/tests/wpt-ref-block-in-inline.txt](gaps/tests/wpt-ref-block-in-inline.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/box-display/block-in-inline-relpos-002.xht`
  - WPT reftest: `css/CSS2/normal-flow/block-in-inline-float-in-layer-001.html`
  - WPT reftest: `css/CSS2/visuren/float-inside-inline-between-blocks-1.html`
- **Cause:** Checked: the layout is right. A float in an inline box with a relative offset or a layer is painted by its containing block, without the offset or the layer.
- **Status:** 2 of 4 pass (`gap-block-floats`, 2026-12-22). The [brief](gaps/wpt-ref-block-in-inline.md#result) names the cause of every test that fails.
- **Crates:** `paintcompose`
- **Files:** `crates/paintcompose/native/Source/WebCore/paint/g5/b4/RenderBlockFlowPaint.cpp`
- **Stage:** paint. **Effort:** 3 days; 1.3 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 3 of 4 reftests.
- **Brief:** [gaps/wpt-ref-block-in-inline.md](gaps/wpt-ref-block-in-inline.md)

### 84. Paint singletons

- **Tests:** 2 (2 LayoutTests). List: [gaps/tests/lt-paint-edge-cases.txt](gaps/tests/lt-paint-edge-cases.txt).
- **Examples:**
  - LayoutTest: `fast/css/paint-order-shadow.html`
  - LayoutTest: `fast/css/object-fit/object-fit-img-svg2.html`
- **Cause:** paint-order with a text shadow and object-fit on an SVG image with a viewBox.
- **Crates:** `boxpaint`
- **Files:** `crates/boxpaint/native/Source/WebCore/rendering/`
- **Stage:** paint. **Effort:** 1.5 days; 1.3 tests per day. **Cause is:** unconfirmed.
- **Also fails in WebKit:** 1 of 2 LayoutTests.
- **Brief:** [gaps/lt-paint-edge-cases.md](gaps/lt-paint-edge-cases.md)

### 85. Auto margins on a block box, and max-height separating margins

- **Tests:** 2 (2 WPT reftests). List: [gaps/tests/wpt-ref-block-width-margin-edge.txt](gaps/tests/wpt-ref-block-width-margin-edge.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/margin-padding-clear/margin-auto-on-block-box.html`
  - WPT reftest: `css/CSS2/normal-flow/max-height-separates-margin.html`
- **Cause:** Checked: an auto start margin became negative when the box did not fit its container. The `max-height` test contradicts another web-platform-test that passes.
- **Status:** 1 of 2 passes (`gap-block-floats`, 2026-12-22). The [brief](gaps/wpt-ref-block-width-margin-edge.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/block/`
- **Stage:** layout. **Effort:** 1.5 days; 1.3 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 1 of 2 reftests.
- **Brief:** [gaps/wpt-ref-block-width-margin-edge.md](gaps/wpt-ref-block-width-margin-edge.md)

### 86. Root element: display none on html, and margin collapsing through the root

- **Tests:** 2 (2 WPT reftests). List: [gaps/tests/wpt-ref-root-element.txt](gaps/tests/wpt-ref-root-element.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/box-display/root-box-003.xht`
  - WPT reftest: `css/CSS2/margin-padding-clear/margin-collapse-020.xht`
- **Cause:** Checked: the background image of the root element was placed from the corner of the canvas instead of the root element's box. The `display: none` test contradicts CSS Backgrounds 3.
- **Status:** 1 of 2 passes (`gap-block-floats`, 2026-12-22). The [brief](gaps/wpt-ref-root-element.md#result) names the cause of every test that fails.
- **Crates:** `paintcompose`
- **Files:** `crates/paintcompose/native/Source/WebCore/rendering/BackgroundPainter.cpp`
- **Stage:** paint. **Effort:** 1.5 days; 1.3 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 1 of 2 reftests.
- **Brief:** [gaps/wpt-ref-root-element.md](gaps/wpt-ref-root-element.md)

### 87. Bidirectional text in lines with inline boxes

- **Tests:** 2 (2 WPT reftests). List: [gaps/tests/wpt-ref-bidi-lines.txt](gaps/tests/wpt-ref-bidi-lines.txt).
- **Examples:**
  - WPT reftest: `css/CSS2/linebox/inline-formatting-context-023.xht`
  - WPT reftest: `css/CSS2/text/white-space-collapsing-bidi-001.xht`
- **Cause:** Checked: white space did not collapse across bidi control characters; the other test has the right layout.
- **Status:** 1 of 2 passes (`gap-inline-floats`, 2026-12-22). The [brief](gaps/wpt-ref-bidi-lines.md#result) names the cause of every test that fails.
- **Crates:** `boxlayout`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- **Stage:** layout. **Effort:** 2 days; 1.0 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 1 of 2 reftests.
- **Brief:** [gaps/wpt-ref-bidi-lines.md](gaps/wpt-ref-bidi-lines.md)

### 88. :host inside :is()/:not() in declarative shadow DOM, and :visited inside :is()/:where()

- **Tests:** 2 (2 WPT reftests). List: [gaps/tests/wpt-ref-shadow-and-visited-selectors.txt](gaps/tests/wpt-ref-shadow-and-visited-selectors.txt).
- **Examples:**
  - WPT reftest: `css/selectors/featureless-004.html`
  - WPT reftest: `css/selectors/is-where-visited.html`
- **Cause:** Two selectors. featureless-004: `:not(:not(:host))` could not match a shadow host, because the matcher dropped every `:not()` before looking inside it (fixed). is-where-visited: the reference expects `:visited` inside `:is()` to apply to visited links, so the first triage's "never matching" was wrong; one rule with a visited branch and an unvisited branch cannot be split by the style system's single link-match mask (fixed: such a rule is matched once per link state).
- **Crates:** `domtree`, `cssparse`
- **Files:** `crates/domtree/native/Source/WebCore/dom/selectors/SelectorChecker.cpp`
- **Stage:** document. **Effort:** 2 days; 1.0 tests per day. **Cause is:** unconfirmed.
- **Also fails in WebKit:** 2 of 2 reftests.
- **Brief:** [gaps/wpt-ref-shadow-and-visited-selectors.md](gaps/wpt-ref-shadow-and-visited-selectors.md)
- **Status:** done, 2 of 2 pass; the list is empty. `featureless-004` with `gap-selectors`, `is-where-visited` with `gap-visited-is` (both 2026-12-22).

### 89. @keyframes in a tree scope with var() and anchor positioning

- **Tests:** 1 (1 WPT reftest). List: [gaps/tests/wpt-ref-anchor-positioning.txt](gaps/tests/wpt-ref-anchor-positioning.txt).
- **Examples:**
  - WPT reftest: `css/css-animations/keyframes-tree-scoped-property-with-var.html`
- **Cause:** The test animates a custom property that feeds a position-try fallback; the page needs anchor positioning (not built) in addition to keyframe scoping.
- **Crates:** `animtimeline`, `cssstyle`
- **Files:** `crates/animtimeline/native/Source/WebCore/animation/`
- **Stage:** style. **Effort:** 3 days; 0.3 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 0 of 1 reftests.
- **Brief:** [gaps/wpt-ref-anchor-positioning.md](gaps/wpt-ref-anchor-positioning.md)
- **Status:** still fails (`gap-parser-anim`, 2026-12-22). The page puts `anchor-name`, `position-anchor`, `position-area` (with an `@position-try` fallback taken from a keyframed `var()`) inside a declarative shadow root; the engine does no anchor positioning, so the anchored box is painted over its anchor at the top left (green over red) instead of beside it. Nothing about the keyframe scoping was reached. It passes when anchor positioning exists.

### 90. line-clamp, max-lines, block-ellipsis and continue: the current draft

- **Tests:** 38 (37 WPT cases, 1 LayoutTest). List: [gaps/tests/css-line-clamp-current-draft.txt](gaps/tests/css-line-clamp-current-draft.txt). Opened 2026-12-22 from group 1.
- **Examples:**
  - WPT case: `css/css-overflow/parsing/line-clamp-valid.html \| e.style['line-clamp'] = "auto" should set the property value`
  - WPT case: `css/css-overflow/parsing/continue-valid.html \| e.style['continue'] = "normal" should set the property value`
  - LayoutTest: `fast/block/css-line-clamp-simple.html`
- **Cause:** The four properties are behind `CSSLineClampEnabled`, which stays off because WebKit's longhands follow an older draft: turned on, they accept `block-ellipsis: auto`, `continue: auto` and `max-lines: none`, which three passing tests reject, and they reject the current values.
- **Crates:** `cssparse`, `cssstyle`, `svgdom`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `crates/cssparse/native/Source/WebCore/style/values/RenderStyleConstants.h`; `crates/svgdom/native/Source/WebCore/style/values/overflow/`; `webkit/Source/Margen/Engine.cpp`
- **Stage:** style. **Effort:** 2 days; 19.0 tests per day. **Cause is:** checked.
- **Status:** done (`gap-css-c`, 2026-12-22): 38 of 38 pass, with the same patch. The longhands follow the current draft and `CSSLineClampEnabled` is on.
- **Brief:** [gaps/css-line-clamp-current-draft.md](gaps/css-line-clamp-current-draft.md)

### 91. overflow-clip-margin: negative lengths

- **Tests:** 8 (8 WPT cases). List: [gaps/tests/css-overflow-clip-margin-negative.txt](gaps/tests/css-overflow-clip-margin-negative.txt). Opened 2026-12-22 from group 1.
- **Examples:**
  - WPT case: `css/css-overflow/parsing/overflow-clip-margin.html \| e.style['overflow-clip-margin'] = "-10px" should set the property value`
  - WPT case: `css/css-overflow/parsing/overflow-clip-margin-computed.html \| Property overflow-clip-margin value 'calc(100px - 150px)'`
- **Cause:** The parser takes `<length [0,inf]>` and the computed value stores a non-negative length; the tests accept negative lengths.
- **Crates:** `cssparse`, `svgdom`
- **Files:** `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Overflow.cpp`; `crates/svgdom/native/Source/WebCore/style/values/overflow/StyleOverflowClipMargin.h`
- **Stage:** style. **Effort:** 0.5 days; 16.0 tests per day. **Cause is:** checked.
- **Status:** done (`gap-css-c`, 2026-12-22): 8 of 8 pass, with the same patch. No renderer reads the property yet.
- **Brief:** [gaps/css-overflow-clip-margin-negative.md](gaps/css-overflow-clip-margin-negative.md)

### 92. text-spacing-trim: normal, space-first, trim-start and trim-both

- **Tests:** 13 (13 WPT cases). List: [gaps/tests/css-text-spacing-trim-values.txt](gaps/tests/css-text-spacing-trim-values.txt). Opened 2026-12-22 from group 1.
- **Examples:**
  - WPT case: `css/css-text/parsing/text-spacing-trim-valid.html \| e.style['text-spacing-trim'] = "normal" should set the property value`
  - WPT case: `web-animations/animation-model/animation-types/interpolation-per-property-002.html \| text-spacing-trim uses discrete animati...`
- **Cause:** The four values are marked unimplemented in `CSSProperties.json`, and `TextSpacingTrim` in `textshape` has no value for them.
- **Crates:** `cssparse`, `cssstyle`, `textshape`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `crates/support/textshape/native/Source/WebCore/platform/text/TextSpacing.h`
- **Stage:** style. **Effort:** 1.5 days; 8.7 tests per day. **Cause is:** checked.
- **Status:** done (`gap-text-spacing`, 2026-12-22): 13 of 13 pass. Shaping treats the four values as `space-all`.
- **Brief:** [gaps/css-text-spacing-trim-values.md](gaps/css-text-spacing-trim-values.md)

### 93. font-size-adjust: from-font reads the fallback font in the WPT runner

- **Tests:** 3 (3 WPT cases). List: [gaps/tests/wpt-web-font-in-runner.txt](gaps/tests/wpt-web-font-in-runner.txt). Opened 2026-12-22 from group 39.
- **Examples:**
  - WPT case: `css/css-fonts/parsing/font-size-adjust-computed.html \| Property font-size-adjust value 'from-font'`
  - WPT case: `css/css-fonts/parsing/font-size-adjust-computed.html \| Property font-size-adjust value 'cap-height from-font'`
- **Cause:** The test declares a web font (`ahem-ex-500.otf`, ex-height and cap-height 0.5em) and expects `from-font` to compute to its metrics. `margen_wpt` starts no font load, so the default font answers: "0.536" where the test expects "0.5", "cap-height 0.714" where it expects "cap-height 0.5". The engine's resolution of `from-font` is right.
- **Crates:** none (the test runner or the test lists)
- **Files:** `webkit/Source/Margen/wpt.cpp`; `scripts/verify/wpt_cases.py`
- **Stage:** harness issue. **Effort:** 1.5 days; 2.0 tests per day. **Cause is:** checked. **Status:** done (`gap-test-fonts`, 2026-12-22): 3 of 3 pass. The runner loads the fonts a page asks for with `document.fonts.load()` before it checks anything.
- **Brief:** [gaps/wpt-web-font-in-runner.md](gaps/wpt-web-font-in-runner.md)

### 94. Grid lanes: how many times an intrinsic auto repeat repeats

- **Tests:** 14 (14 WPT cases). List: [gaps/tests/grid-lanes-intrinsic-auto-repeat-count.txt](gaps/tests/grid-lanes-intrinsic-auto-repeat-count.txt). Opened 2026-12-22 from group 4.
- **Examples:**
  - WPT case: `css/css-grid/parsing/grid-template-columns-intrinsic-auto-repeat-computed-withcontent.tentative.html \| Property grid-template-columns value 'repeat(auto-fill, auto)'`
  - WPT case: `css/css-grid/parsing/grid-template-rows-intrinsic-auto-repeat-computed-withcontent.tentative.html \| Property grid-template-rows value 'repeat(auto-fit, [one] auto)'`
- **Cause:** In a grid lanes container an intrinsic auto repeat is laid out once: the repetition count is worked out from fixed track sizes, and CSS Grid 3 sizes the intrinsic tracks from the items to find it.
- **Crates:** `boxlayout`
- **Files:** `webkit/Source/WebCore/layout/algorithms/g5/g/RenderGridLayout.cpp`
- **Stage:** layout. **Effort:** 3 days; 4.7 tests per day. **Cause is:** checked.
- **Status:** done (`gap-grid-lanes`, 2026-12-22): 12 of 14 pass, and the list is empty. The tracks are sized as if every item were placed automatically, and the count comes from those sizes. The two that remain moved to group 114.
- **Brief:** [gaps/grid-lanes-intrinsic-auto-repeat-count.md](gaps/grid-lanes-intrinsic-auto-repeat-count.md)

### 95. size as a shorthand of width and height: the name is the @page descriptor

- **Tests:** 10 (10 WPT cases). List: [gaps/tests/css-size-shorthand-name.txt](gaps/tests/css-size-shorthand-name.txt). Opened 2026-12-22 from group 15.
- **Examples:**
  - WPT case: `css/css-sizing/parsing/size-valid.html \| e.style['size'] = "100px 100px" should set the property value`
  - WPT case: `css/css-sizing/parsing/size-valid.html \| e.style['size'] = "auto" should set the property value`
- **Cause:** `size` is the `@page` descriptor's property ID, which the page cascade applies as a longhand; a shorthand of the same name cannot be in the cascade, so the descriptor needs an ID of its own first.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `webkit/Source/WebCore/css/scripts/process-css-properties.py`; `crates/cssstyle/native/Source/WebCore/style/StyleBuilder.cpp`
- **Stage:** style. **Effort:** 2 days; 5.0 tests per day. **Cause is:** checked. **Status:** done (2026-12-22): 10 of 10 pass in the engine job with the package's patch to files outside its paths (`gap-css-e.needs-outside.patch`). The `@page` descriptor has an ID of its own. The choices are in [DECISIONS.md](../DECISIONS.md#2026-12-22-second-names-second-colours-and-a-size-that-is-not-the-page-size-gap-css-e).
- **Brief:** [gaps/css-size-shorthand-name.md](gaps/css-size-shorthand-name.md)

### 96. Reversed counters count down: counter-reset: reversed(name) without an integer

- **Tests:** 62 (62 WPT reftests). List: [gaps/tests/css-counter-reversed-count-down.txt](gaps/tests/css-counter-reversed-count-down.txt). Opened 2026-12-22 from group 63.
- **Examples:**
  - WPT reftest: `css/css-lists/counter-reset-reversed-list-item.html`
  - WPT reftest: `css/css-lists/li-value-reversed-016.html`
  - WPT reftest: `css/css-lists/foo-counter-reversed-008a.html`
- **Cause:** A reversed counter without an integer starts at 0 instead of a value calculated from its scope, and `RenderListItem` numbers lists with its own code.
- **Crates:** `rendertree`
- **Files:** `crates/rendertree/native/Source/WebCore/rendering/RenderCounter.cpp`; `crates/rendertree/native/Source/WebCore/rendering/CounterNode.cpp`; `crates/rendertree/native/Source/WebCore/rendering/RenderListItem.cpp`
- **Stage:** layout. **Effort:** 3 days; 20.7 tests per day. **Cause is:** checked. **Status:** done for 56 of 62 (2026-12-22): web-platform-tests 17,567 of 19,302 cases pass after the change (56 more than the baseline for this change; the rest of the difference to the baseline comes from other merged changes), no regression against `tests/wpt/baseline.tsv`. 6 reftests still fail (`foo-counter-reversed-007a`, `007b`, `009a`, `009b`, `li-value-reversed-009a`, `009b`, all with an `<ol>` directly inside an `<ol>`); the brief says why each fails. LayoutTests: 925 of 1,108, `fast/css/counters/counter-list-item.html` no longer passes (it expects two numbers for one counter) and was removed from the baseline by hand. See [DECISIONS.md](../DECISIONS.md#2026-12-22-the-list-item-number-comes-from-the-counter-tree) and [STUBS.md](../STUBS.md#reversed-counters-count-down-2026-12-22).
- **Brief:** [gaps/css-counter-reversed-count-down.md](gaps/css-counter-reversed-count-down.md)

### 97. Pages that need the default font to match another font

- **Tests:** 4 (4 LayoutTests). List: [gaps/tests/lt-default-font-metrics.txt](gaps/tests/lt-default-font-metrics.txt). Opened 2026-12-22 from group 16.
- **Examples:**
  - LayoutTest: `fast/text/system-font-fallback.html`
  - LayoutTest: `fast/multicol/multicol-intrusive-float-orphan.html`
- **Cause:** Three tests name macOS fonts and fell back to the default font. The fourth has a line break written into its reference that needs the text widths of Times.
- **Crates:** none (the test fonts)
- **Files:** `tests/layouttests/fonts.conf`; `tests/fonts/fonts.conf`
- **Stage:** harness issue. **Effort:** 1 day; 4.0 tests per day. **Cause is:** checked. **Status:** 1 of 4 passes (`gap-test-fonts`, 2026-12-22): `system-font-fallback`. WebKit's own Linux ports fail `complex-small-caps-non-bmp-capitalize` and `combining-character-sequence-vertical`; `multicol-intrusive-float-orphan` needs a default font as narrow as Times. The brief says why for each. The list also holds `css/css-flexbox/css-flexbox-test1.html`, which the bundled fonts moved here.
- **Brief:** [gaps/lt-default-font-metrics.md](gaps/lt-default-font-metrics.md)

### 100. fit-content() and stretch(): the argument in layout

- **Tests:** 2 (2 WPT reftests). List: [gaps/tests/fit-content-function-layout.txt](gaps/tests/fit-content-function-layout.txt). Opened 2026-12-22 from group 17.
- **Examples:**
  - WPT reftest: `css/css-flexbox/flex-basis-fit-content-function-001.html`
  - WPT reftest: `css/css-flexbox/flex-basis-stretch-function-001.html`
- **Cause:** The computed value keeps the argument of `fit-content(<length-percentage>)` and `stretch(<length-percentage>)`, and layout sizes the box as the keywords `fit-content` and `stretch`, against the available space.
- **Crates:** `boxlayout`, `svgdom`
- **Files:** `crates/cssparse/native/Source/WebCore/style/values/primitives/StylePrimitiveNumericOrKeyword.h`; the callers of `isFitContent()` in the box, flex and positioned layout
- **Stage:** layout. **Effort:** 2 days; 1.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/fit-content-function-layout.md](gaps/fit-content-function-layout.md)

### 101. Values one test requires and another forbids: cursor with gradients, opacity: auto, line-break: after-white-space

- **Tests:** 6 (6 WPT cases). List: [gaps/tests/wpt-contradicting-value-tests.txt](gaps/tests/wpt-contradicting-value-tests.txt). Opened 2026-12-22 from group 49.
- **Examples:**
  - WPT case: `css/css-ui/parsing/cursor-computed.html \| Property cursor value 'radial-gradient(farthest-side at calc(5px + 10%), red, blue), pointer'`
  - WPT case: `css/css-color/parsing/opacity-auto-valid.tentative.html \| e.style['opacity'] = "auto" should set the property value`
- **Cause:** The pinned WPT revision contradicts itself. `cursor-invalid.html` rejects gradients in `cursor` and `opacity-invalid.html` rejects `auto`, and both pass; accepting the values makes these cases pass and those fail. `line-break-invalid.html` rejects `after-white-space`, which LayoutTests of WebKit that pass need.
- **Crates:** none (the test runner or the test lists)
- **Files:** `tests/wpt/`; `scripts/verify/wpt_cases.py`
- **Stage:** harness issue. **Effort:** 0.5 days; 12.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/wpt-contradicting-value-tests.md](gaps/wpt-contradicting-value-tests.md)

### 102. text-autospace and text-spacing-trim: the initial value normal

- **Tests:** 2 (2 WPT cases). List: [gaps/tests/css-text-spacing-initial-values.txt](gaps/tests/css-text-spacing-initial-values.txt). Opened 2026-12-22 from group 7.
- **Examples:**
  - WPT case: `css/css-text/parsing/text-autospace-computed.html \| Property text-autospace value 'initial'`
  - WPT case: `css/css-text/parsing/text-spacing-computed.html \| Property text-spacing value 'initial'`
- **Cause:** Margen keeps WebKit's initial values `no-autospace` and `space-all`. The draft's `normal` breaks a LayoutTest for the first and needs punctuation trimming in shaping and inline layout for the second.
- **Crates:** `cssparse`, `fontvalues`, `fontcore`, `boxlayout`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `crates/internal/fontvalues/native/Source/WebCore/platform/text/TextSpacing.cpp`; `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- **Stage:** layout. **Effort:** 3 days; 0.7 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-text-spacing-initial-values.md](gaps/css-text-spacing-initial-values.md)

### 103. Columns: a box that cannot be split goes past the end of the column

- **Tests:** 20 (20 WPT reftests). List: [gaps/tests/css-multicol-unsplittable-boxes.txt](gaps/tests/css-multicol-unsplittable-boxes.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Examples:**
  - WPT reftest: `css/css-multicol/column-height-023.html`
  - WPT reftest: `css/css-multicol/multicol-fill-balance-032.html`
- **Cause:** WebKit lays the content of the columns out in one long flow and shows a piece of it in each column. A box that cannot be split (`contain: size`, a scroller, a line, `break-inside: avoid` content) and is taller than the column is cut at the end of the column and goes on in the next one. The specification lets it overflow the column in one piece, and what comes after it goes on in the next column. For floats there is a second cause: `RenderBlockFlow::adjustForUnsplittableChild` reports the height of a block that cannot be split to the balancing (`updateMinimumPageHeight`), and the path that places a float in columns does not, so the balanced columns are shorter than the float (`multicol-fill-balance-034` to `-036`), or they count margins of the float that end at a break (`-038`, `-039`).
- **Crates:** `rendertree`, `boxlayout`
- **Files:** `crates/rendertree/native/Source/WebCore/rendering/RenderMultiColumnSet.*`; `webkit/Source/WebCore/layout/algorithms/g5/m/`; `webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`
- **Stage:** layout. **Effort:** 8 days; 2.5 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-multicol-unsplittable-boxes.md](gaps/css-multicol-unsplittable-boxes.md)

### 104. Columns: which break to take when every break is one to avoid

- **Tests:** 6 (6 WPT reftests). List: [gaps/tests/css-multicol-break-priorities.txt](gaps/tests/css-multicol-break-priorities.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Examples:**
  - WPT reftest: `css/css-multicol/balance-break-avoidance-001.html`
  - WPT reftest: `css/css-multicol/balance-break-avoidance-002.html`
- **Cause:** CSS Fragmentation says in which order the rules for breaks are given up (`orphans`, `widows`, `break-inside: avoid`, `break-before: avoid`) when the content has no better place to break. WebKit decides each break alone, at the box that does not fit, and never goes back to an earlier place. The balancing also takes such a break as one that can be made, so it stops at a column height with which a rule is broken, where a taller column keeps all rules.
- **Crates:** `rendertree`, `boxlayout`
- **Files:** `webkit/Source/WebCore/layout/algorithms/g5/m/RenderMultiColumnSetLayout.cpp`; `webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`; `webkit/Source/WebCore/layout/integration/inline/LayoutIntegrationPagination.cpp`
- **Stage:** layout. **Effort:** 5 days; 1.2 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-multicol-break-priorities.md](gaps/css-multicol-break-priorities.md)

### 105. Columns: spanners that move, overlap or leave a box with a height

- **Tests:** 15 (15 WPT reftests). List: [gaps/tests/css-multicol-nested-spanners.txt](gaps/tests/css-multicol-nested-spanners.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Examples:**
  - WPT reftest: `css/css-multicol/multicol-nested-017.html`
  - WPT reftest: `css/css-multicol/multicol-span-all-014.html`
- **Cause:** WebKit takes a spanner out of its parent and lays it out between two sets of columns. The parent is not split there: its height, margins, opacity and forced breaks belong to the flow in the columns. So the content after a spanner does not count the height that the parent already used (`multicol-span-all-children-height-*`, `spanner-in-child-after-parallel-flow-004`), margins do not collapse through the parent (`multicol-span-all-margin-*`), a negative margin does not reach back over the spanner (`multicol-span-all-014`, `-015`), an opacity on the parent does not apply (`spanner-in-opacity`), and `break-before: column` on a spanner does nothing in enclosing columns (`spanner-fragmentation-009`, `-011`).
- **Crates:** `rendertree`, `boxlayout`
- **Files:** `crates/rendertree/native/Source/WebCore/rendering/RenderMultiColumn*`; `crates/rendertree/native/Source/WebCore/rendering/updating/RenderTreeBuilderMultiColumn.cpp`; `webkit/Source/WebCore/layout/algorithms/g5/m/`; `webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`
- **Stage:** layout. **Effort:** 7 days; 2.1 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-multicol-nested-spanners.md](gaps/css-multicol-nested-spanners.md)

### 106. columns: the column height in the shorthand

- **Tests:** 2 (2 WPT reftests). List: [gaps/tests/css-multicol-columns-shorthand-height.txt](gaps/tests/css-multicol-columns-shorthand-height.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Examples:**
  - WPT reftest: `css/css-multicol/column-height-021.html`
  - WPT reftest: `css/css-multicol/column-height-022.html`
- **Cause:** CSS Multicol 2 lets the shorthand set the height of the columns (`columns: 2 / 0`) and resets `column-height` and `column-wrap` with it. The entry of `columns` in `CSSProperties.json` still has only `column-width` and `column-count`, so the declaration is dropped. The layout of rows of columns is built, so the tests should pass once the value parses.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `crates/cssparse/`; `crates/cssstyle/`
- **Stage:** style. **Effort:** 1 days; 2.0 tests per day. **Cause is:** checked.
- **Status:** done, 2 of 2 pass since `gap-decorations` (2026-12-24).
- **Brief:** [gaps/css-multicol-columns-shorthand-height.md](gaps/css-multicol-columns-shorthand-height.md)

### 107. box-decoration-break: clone on a box that is split between columns

- **Tests:** 3 (3 WPT reftests). List: [gaps/tests/css-multicol-decoration-clone.txt](gaps/tests/css-multicol-decoration-clone.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Examples:**
  - WPT reftest: `css/css-multicol/multicol-breaking-004.html`
  - WPT reftest: `css/css-multicol/multicol-breaking-nobackground-004.html`
- **Cause:** `box-decoration-break: clone` is only used for inline boxes (`InlineLineBuilder.cpp`, `InlineBoxPainter.cpp`). A block that is split between columns always has its borders and padding cut at the break, as with `slice`.
- **Crates:** `rendertree`, `boxpaint`
- **Files:** `webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`; `webkit/Source/WebCore/paint/g5/b3/`
- **Stage:** layout. **Effort:** 3 days; 1.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-multicol-decoration-clone.md](gaps/css-multicol-decoration-clone.md)

### 108. Multi-column: seven separate causes

- **Tests:** 7 (7 WPT reftests). List: [gaps/tests/css-multicol-other.txt](gaps/tests/css-multicol-other.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Examples:**
  - WPT reftest: `css/css-multicol/column-pseudo-background-color.html`
  - WPT reftest: `css/css-multicol/fixed-in-multicol-with-transform-container.html`
- **Cause:** Each test has its own cause; the brief names it for each test.
- **Crates:** `rendertree`, `boxlayout`, `cssparse`
- **Files:** `crates/rendertree/native/Source/WebCore/rendering/RenderMultiColumn*`; `webkit/Source/WebCore/layout/algorithms/g5/m/`; `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`
- **Stage:** layout. **Effort:** 6 days; 1.2 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-multicol-other.md](gaps/css-multicol-other.md)

### 109. Sticky positioning tests that scroll from a script

- **Tests:** 9 (9 WPT reftests). List: [gaps/tests/css-position-sticky-scripted-scroll.txt](gaps/tests/css-position-sticky-scripted-scroll.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Examples:**
  - WPT reftest: `css/css-position/sticky/position-sticky-bottom-002.html`
  - WPT reftest: `css/css-position/sticky/position-sticky-bottom-003.html`
- **Cause:** The pages set `scrollTop` or `scrollLeft` in an `onload` handler. The engine runs no scripts, so the page stays at the start. The layout at the start is right, and the sticky tests that do not scroll pass. This is the same cause as [group 78](gaps/wpt-ref-needs-script.md).
- **Crates:** none (the test runner or the test lists)
- **Files:** `tests/reftests/needs-script.tsv`, `tests/reftests/excluded.tsv`, `tests/wpt/baseline.tsv`
- **Stage:** harness issue. **Effort:** 0.5 days; 18.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-position-sticky-scripted-scroll.md](gaps/css-position-sticky-scripted-scroll.md)

### 110. Baseline content alignment in grid items: align-content: baseline

- **Tests:** 12 (12 WPT reftests). List: [gaps/tests/grid-baseline-content-alignment.txt](gaps/tests/grid-baseline-content-alignment.txt). Opened 2026-12-22 by `gap-grid-lanes`.
- **Status:** 3 of 12 pass; the others moved to groups 114 (7), 44 (1) and 217 (1). The list holds the 3 that pass (`gap-layout-f`, 2026-12-23).
- **Examples:**
  - WPT reftest: `css/css-grid/alignment/grid-baseline-align-001.html`
  - WPT reftest: `css/css-grid/alignment/grid-baseline-align-cycles-001.html`
- **Cause:** WebKit does not implement baseline *content* alignment: `align-content: baseline` and `last baseline` on a grid item behave as `start`.
- **Crates:** `rendertree`, `boxlayout`
- **Files:** `webkit/Source/WebCore/layout/algorithms/g5/g/RenderGridLayout.cpp`; `webkit/Source/WebCore/rendering/GridBaselineAlignment.cpp`; the block layout of an item that aligns its content (`RenderBlockFlow`)
- **Stage:** layout. **Effort:** 4 days; 3.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/grid-baseline-content-alignment.md](gaps/grid-baseline-content-alignment.md)

### 111. The baselines and heights of multi-column containers

- **Tests:** 9 (9 WPT reftests). List: [gaps/tests/multicol-container-baselines.txt](gaps/tests/multicol-container-baselines.txt). Opened 2026-12-22 by `gap-grid-lanes`.
- **Status:** 9 of 9 pass, 7 since `gap-flex-table-columns` (2026-12-22) and the last 2 since `gap-layout-f` (2026-12-23). The list holds these 2.
- **Examples:**
  - WPT reftest: `css/css-grid/grid-lanes/alignment/grid-lanes-align-content-001.html`
  - WPT reftest: `css/css-grid/grid-lanes/baseline/column-grid-lanes-container-baseline-008.html`
- **Cause:** The references of these grid lanes tests are multi-column containers, and ours get the baseline and the breaks between columns wrong. The grid lanes pages look as they should.
- **Crates:** `boxlayout`
- **Files:** `webkit/Source/WebCore/layout/algorithms/g5/m/`; `RenderBlockFlow`, where the baselines of a block container are read
- **Stage:** layout. **Effort:** 2 days; 4.5 tests per day. **Cause is:** checked.
- **Brief:** [gaps/multicol-container-baselines.md](gaps/multicol-container-baselines.md)

### 112. Form controls as grid and flex items: fixed theme sizes, button text colour, overflow of text fields

- **Tests:** 9 (9 WPT reftests). List: [gaps/tests/grid-form-control-items.txt](gaps/tests/grid-form-control-items.txt). Opened 2026-12-22 by `gap-grid-lanes`; 3 joined from group 117 (`gap-layout-f`, 2026-12-23).
- **Examples:**
  - WPT reftest: `css/css-grid/grid-lanes/subgrid/grid-subgridded-to-grid-lanes/column-subgrid-button.html`
  - WPT reftest: `css/css-grid/grid-lanes/subgrid/grid-subgridded-to-grid-lanes/row-subgrid-button.html`
- **Cause:** The built-in theme writes a fixed size into the style of a check box, so it cannot stretch; its button text is dark grey where the tests expect black; and text fields still honour `overflow`.
- **Crates:** `cssstyle`
- **Files:** `crates/cssstyle/native/Source/WebCore/style/theme/StyleThemeAdwaita.cpp`; the user agent style sheet, `webkit/Source/WebCore/css/html.css`
- **Stage:** style. **Effort:** 2 days; 4.5 tests per day. **Cause is:** checked.
- **Brief:** [gaps/grid-form-control-items.md](gaps/grid-form-control-items.md)

### 113. Grid: sizes that depend on each other across the two axes

- **Tests:** 9 (9 WPT reftests). List: [gaps/tests/grid-track-sizing-cycles.txt](gaps/tests/grid-track-sizing-cycles.txt). Opened 2026-12-22 by `gap-grid-lanes`.
- **Status:** 3 of 9 pass; 3 moved to group 114. The list holds the 3 that pass and the 3 that are left (`gap-layout-f`, 2026-12-23).
- **Examples:**
  - WPT reftest: `css/css-grid/grid-lanes/subgrid/grid-lanes-subgridded-to-grid-lanes/track-sizing/column-auto-placed-subgrid-standalone-rows-004.html`
  - WPT reftest: `css/css-grid/grid-lanes/subgrid/grid-lanes-subgridded-to-grid-lanes/track-sizing/row-auto-placed-subgrid-standalone-columns-005.html`
- **Cause:** A width that depends on a height that depends on the same width. What is left: an item with an aspect ratio, three subgrids deep in a grid lanes container that places the subgrids itself. Its size in one axis is measured before the tracks of the other axis are final, and is not measured again.
- **Crates:** `rendertree`, `boxlayout`
- **Files:** `webkit/Source/WebCore/rendering/GridTrackSizingAlgorithm.cpp`; `webkit/Source/WebCore/rendering/GridMasonryLayout.cpp`
- **Stage:** layout. **Effort:** 5 days; 1.8 tests per day. **Cause is:** checked.
- **Brief:** [gaps/grid-track-sizing-cycles.md](gaps/grid-track-sizing-cycles.md)

### 114. Grid and flexbox tests whose reference does not follow the specification or needs another font

- **Tests:** 35 (2 WPT cases and 33 WPT reftests). List: [gaps/tests/grid-tests-against-reference.txt](gaps/tests/grid-tests-against-reference.txt). Opened 2026-12-22 by `gap-grid-lanes`; 12 joined from groups 110, 113 and 118 (`gap-layout-f`, 2026-12-23); one passes since `gap-decorations` (2026-12-24).
- **Examples:**
  - WPT reftest: `css/css-grid/abspos/grid-abspos-staticpos-align-self-safe-outer-cb-001.tentative.html`
  - WPT reftest: `css/css-grid/grid-lanes/alignment/column-grid-lanes-justify-self-003.html`
- **Cause:** The test page has the layout the specification asks for; the reference has another one, contradicts another test that passes, or differs only in the width of a font.
- **Crates:** none (the test lists)
- **Files:** `tests/wpt/`
- **Stage:** harness issue. **Effort:** 1 days; 36.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/grid-tests-against-reference.md](gaps/grid-tests-against-reference.md)

### 115. Tables: collapsed borders of spanning cells and groups

- **Tests:** 4 (4 WPT reftests). List: [gaps/tests/css-tables-collapsed-borders.txt](gaps/tests/css-tables-collapsed-borders.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Examples:**
  - WPT reftest: `css/css-tables/collapsed-border-background-inset-spanning-and-missing-cells.html`
  - WPT reftest: `css/css-tables/collapsed-border-large-rowgroup-001.html`
- **Cause:** Collapsed borders are computed per cell: each edge of a cell gets one border, chosen from the neighbour at its first row or column. A cell that spans has several neighbours at one edge, so part of the edge gets the wrong width or colour. A `rowspan` that goes past the last row also counts a row that is not there, and a missing cell at the end of a row does not get the border of the group (`rules-groups`).
- **Crates:** `rendertree`, `boxpaint`
- **Files:** `crates/rendertree/native/Source/WebCore/rendering/RenderTable*`; `webkit/Source/WebCore/layout/algorithms/g5/t/`; `webkit/Source/WebCore/paint/g5/t/`
- **Stage:** layout. **Effort:** 3 days; 1.3 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-tables-collapsed-borders.md](gaps/css-tables-collapsed-borders.md)

### 116. Tables: white space, collapsed tracks and overflow

- **Tests:** 7 (7 WPT reftests). List: [gaps/tests/css-tables-other.txt](gaps/tests/css-tables-other.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Examples:**
  - WPT reftest: `css/css-tables/absolute-tables-011.tentative.html`
  - WPT reftest: `css/css-tables/anonymous-table-ws-001.html`
- **Cause:** Four causes; the brief names it for each test.
- **Crates:** `rendertree`
- **Files:** the render tree updater in `crates/rendertree/`; `crates/rendertree/native/Source/WebCore/rendering/RenderTable*`; `webkit/Source/WebCore/layout/algorithms/g5/t/`
- **Stage:** layout. **Effort:** 4 days; 1.8 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-tables-other.md](gaps/css-tables-other.md)

### 117. Flexbox: aspect ratios, form controls and intrinsic sizes of items

- **Tests:** 12 (12 WPT reftests). List: [gaps/tests/css-flexbox-form-controls-and-intrinsic-sizes.txt](gaps/tests/css-flexbox-form-controls-and-intrinsic-sizes.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Status:** 6 of 12 pass; the others moved to groups 112 (3), 150 (2) and 151 (1). The list holds the 6 that pass (`gap-layout-f`, 2026-12-23).
- **Examples:**
  - WPT reftest: `css/css-flexbox/align-self-016.html`
  - WPT reftest: `css/css-flexbox/aspect-ratio-intrinsic-size-009.html`
- **Cause:** The size of a flex item comes from a width or height that is not the one of the specification; the brief names it for each test.
- **Crates:** `boxlayout`, `rendertree`
- **Files:** `webkit/Source/WebCore/layout/formattingContexts/flex/`; `webkit/Source/WebCore/layout/algorithms/g5/f/`; `crates/rendertree/native/Source/WebCore/rendering/RenderFlexibleBox*`
- **Stage:** layout. **Effort:** 6 days; 2.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-flexbox-form-controls-and-intrinsic-sizes.md](gaps/css-flexbox-form-controls-and-intrinsic-sizes.md)

### 118. Flexbox: safe alignment, paint order, vertical -webkit-box and text at fractions of a pixel

- **Tests:** 9 (9 WPT reftests). List: [gaps/tests/css-flexbox-other.txt](gaps/tests/css-flexbox-other.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Status:** 3 of 9 pass; the others moved to groups 44 (3), 114 (2) and 152 (1). The list holds the 3 that pass (`gap-layout-f`, 2026-12-23).
- **Examples:**
  - WPT reftest: `css/css-flexbox/abspos/flex-abspos-align-self-safe-outer-cb-001.tentative.html`
  - WPT reftest: `css/css-flexbox/abspos/flex-abspos-align-self-safe-outer-cb-002.tentative.html`
- **Cause:** Four causes; the brief names it for each test.
- **Crates:** `boxlayout`, `boxpaint`
- **Files:** `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`; `crates/rendertree/native/Source/WebCore/rendering/RenderLayer.cpp`
- **Stage:** layout. **Effort:** 4 days; 2.2 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-flexbox-other.md](gaps/css-flexbox-other.md)

### 119. Two tests that a render tree dump of WebKit contradicts

- **Tests:** 2 (2 WPT reftests). List: [gaps/tests/wpt-against-render-tree-dumps.txt](gaps/tests/wpt-against-render-tree-dumps.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Examples:**
  - WPT reftest: `css/css-multicol/column-break-ink-overflow-after-spanner-001.html`
  - WPT reftest: `css/css-tables/fixed-table-layout-collapsed-border-rtl-001.html`
- **Cause:** For each test the change was built and run. It makes the web-platform-test pass, and a dump test of `tests/layouttests/dumps/pass.txt` that passes today would fail; the brief names it for each test.
- **Crates:** none (the test runner or the test lists)
- **Files:** `webkit/Source/WebCore/rendering/FixedTableLayout.*`; `tests/layouttests/dumps/`
- **Stage:** layout. **Effort:** 0.5 days; 4.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/wpt-against-render-tree-dumps.md](gaps/wpt-against-render-tree-dumps.md)

### 120. flex-wrap: balance and flex-line-count

- **Tests:** 29 (29 WPT reftests). List: [gaps/tests/css-flex-wrap-balance.txt](gaps/tests/css-flex-wrap-balance.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Examples:**
  - WPT reftest: `css/css-flexbox/balance/balance-001.html`
  - WPT reftest: `css/css-flexbox/balance/balance-002.html`
- **Cause:** `flex-wrap: balance` and `flex-line-count` (CSS Flexbox 2) do not parse, so the containers wrap as with `flex-wrap: nowrap` or their declaration is dropped. The property table has no `balance` keyword and no `flex-line-count`, and the flex layout has no step that chooses the line breaks.
- **Crates:** `cssparse`, `svgdom`, `boxlayout`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`, `crates/cssparse/`, `crates/svgdom/` (the style members); `webkit/Source/WebCore/layout/formattingContexts/flex/`; `webkit/Source/WebCore/layout/algorithms/g5/f/`
- **Stage:** style. **Effort:** 4 days; 7.2 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-flex-wrap-balance.md](gaps/css-flex-wrap-balance.md)

### 121. Static position in text that runs in the other direction

- **Tests:** 19 (19 WPT reftests). List: [gaps/tests/css-position-static-position-rtl.txt](gaps/tests/css-position-static-position-rtl.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Status:** 19 of 19 pass (`gap-layout-f`, 2026-12-23).
- **Examples:**
  - WPT reftest: `css/css-position/multicol/static-position/vlr-ltr-rtl-in-multicol.tentative.html`
  - WPT reftest: `css/css-position/multicol/static-position/vlr-rtl-ltr-in-multicol.tentative.html`
- **Cause:** An absolutely positioned box without `left` and `right` goes where it would have been in the text. In these tests the text around it and its container have different directions. The inline layout gives the position of the box at the edge of the line that belongs to the direction of the container, without the direction of the run that the box is in. The tests are the same nine cases alone, in columns and in nested columns, so one change should fix all. In browsers only Chrome passes them, and most are marked tentative.
- **Crates:** `boxlayout`, `rendertree`
- **Files:** `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/display/`; `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`
- **Stage:** layout. **Effort:** 3 days; 6.3 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-position-static-position-rtl.md](gaps/css-position-static-position-rtl.md)

### 122. Absolute positioning in an inline box that is split over lines

- **Tests:** 11 (11 WPT reftests). List: [gaps/tests/css-position-inline-containing-block.txt](gaps/tests/css-position-inline-containing-block.txt). Opened 2026-12-22 by `gap-flex-table-columns`; one test added by `gap-paint-2`.
- **Status:** done: 11 of 11 pass (`gap-layout-f`, 2026-12-23; the last one `gap-css-f`, 2026-12-24).
- **Examples:**
  - WPT reftest: `css/css-position/position-absolute-in-inline-005.html`
  - WPT reftest: `css/css-position/position-absolute-in-inline-006.html`
- **Cause:** The containing block of an absolutely positioned box in a relatively positioned inline goes from the start of its first line box to the end of its last one. WebKit uses the box around all lines, so the edges are wrong when the inline is split over lines, in right-to-left text, or over columns.
- **Crates:** `rendertree`
- **Files:** `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`; `crates/rendertree/native/Source/WebCore/rendering/RenderInline.*`
- **Stage:** layout. **Effort:** 3 days; 3.3 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-position-inline-containing-block.md](gaps/css-position-inline-containing-block.md)

### 123. Relative positioning of table rows with a percentage

- **Tests:** 3 (3 WPT reftests). List: [gaps/tests/css-position-relative-table-parts.txt](gaps/tests/css-position-relative-table-parts.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Status:** 3 of 3 pass (`gap-layout-f`, 2026-12-23).
- **Examples:**
  - WPT reftest: `css/css-position/position-relative-011.html`
  - WPT reftest: `css/css-position/position-relative-012.html`
- **Cause:** A percentage in `top` or `bottom` of a relatively positioned box counts only when the height of the containing block is specified. For a table row, a row group or a cell, `RenderBoxModelObject::relativePositionOffset` resolves it against the height that the table gave them.
- **Crates:** `rendertree`
- **Files:** the implementation of `relativePositionOffset` in `webkit/Source/WebCore/layout/algorithms/g5/`
- **Stage:** layout. **Effort:** 1 days; 3.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-position-relative-table-parts.md](gaps/css-position-relative-table-parts.md)

### 124. Positioning: fractions of a pixel, and sticky boxes in right-to-left scrollers

- **Tests:** 5 (5 WPT reftests). List: [gaps/tests/css-position-other.txt](gaps/tests/css-position-other.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Status:** 4 of 5 pass; the fifth moved to group 44 (`gap-layout-f`, 2026-12-23).
- **Examples:**
  - WPT reftest: `css/css-position/position-absolute-center-001.html`
  - WPT reftest: `css/css-position/position-absolute-center-002.html`
- **Cause:** Three causes; the brief names it for each test.
- **Crates:** `rendertree`, `boxpaint`
- **Files:** `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`; `crates/rendertree/native/Source/WebCore/rendering/RenderBoxModelObject.cpp`
- **Stage:** layout. **Effort:** 3 days; 1.7 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-position-other.md](gaps/css-position-other.md)

### 125. Tables: background images of rows and columns behind cells that span

- **Tests:** 4 (4 WPT reftests). List: [gaps/tests/css-tables-track-backgrounds.txt](gaps/tests/css-tables-track-backgrounds.txt). Opened 2026-12-22 by `gap-flex-table-columns`.
- **Examples:**
  - WPT reftest: `css/css-tables/tentative/paint/background-image-column-collapsed.html`
  - WPT reftest: `css/css-tables/tentative/paint/background-image-column.html`
- **Cause:** The background of a row or a column is painted cell by cell (`RenderTableCell::paintBackgroundsBehindCell`), clipped to the area of each cell. A cell that spans gets only the background of the row and the column where it starts, positioned as if that track were as large as the cell.
- **Crates:** `boxpaint`
- **Files:** `webkit/Source/WebCore/paint/g5/t/RenderTableSectionPaint.cpp`, `RenderTableCellPaint.cpp`, `RenderTableRowPaint.cpp`
- **Stage:** paint. **Effort:** 2 days; 2.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-tables-track-backgrounds.md](gaps/css-tables-track-backgrounds.md)

### 126. 3D transforms: perspective, preserve-3d, depth order and hidden back faces

- **Tests:** 82 (82 WPT reftests). List: [gaps/tests/paint-3d-rendering-contexts.txt](gaps/tests/paint-3d-rendering-contexts.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/compositing/mix-blend-mode/mix-blend-mode-blended-with-transform-and-perspective.html`
  - WPT reftest: `css/compositing/mix-blend-mode/mix-blend-mode-sibling-with-3D-transform.html`
- **Cause:** WebKit draws 3D scenes in its compositor, which the engine does not have, and its software painter flattens every transform to a 2D one: no perspective, no shared space, no depth order, and back faces that stay visible. The backgrounds of transformed root elements were also transformed.
- **Status:** Partly done. 80 of 82 pass with the package's changes outside its paths, 77 without them; the causes of the other 2 are in the [brief](gaps/paint-3d-rendering-contexts.md).
- **Crates:** `paintcompose`, `paintlist`, `pixpaint`
- **Files:** `crates/paintcompose/native/Source/WebCore/paint/g5/h/RenderLayerPaint.cpp`; `DepthSortedPlanes.h`; `GraphicsContext::concatProjection`
- **Stage:** paint. **Effort:** 4 days; 20.5 tests per day. **Cause is:** checked.
- **Brief:** [gaps/paint-3d-rendering-contexts.md](gaps/paint-3d-rendering-contexts.md)

### 127. Backgrounds: sizes of images without a ratio, the canvas background, fixed and local attachment

- **Tests:** 36 (36 WPT reftests). List: [gaps/tests/paint-background-images.txt](gaps/tests/paint-background-images.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/css-backgrounds/background-attachment-fixed-inside-transform-1.html`
  - WPT reftest: `css/css-backgrounds/background-attachment-local-hidden.html`
- **Cause:** The size of an image that has only a width, only a height or an extreme ratio was computed with a made-up ratio, tiles could become smaller than a pixel, and the background that the root element gives to the canvas started at the canvas and not at the element.
- **Status:** Partly done. 29 of 36 pass; the causes of the other 7 are in the [brief](gaps/paint-background-images.md).
- **Crates:** `paintcompose`, `rendertree`
- **Files:** `crates/paintcompose/native/Source/WebCore/rendering/BackgroundPainter.cpp`
- **Stage:** paint. **Effort:** 2 days; 18.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/paint-background-images.md](gaps/paint-background-images.md)

### 128. Masks: <mask> elements as layers, mask-clip: no-clip, one mask per fragment

- **Tests:** 9 (9 WPT reftests). List: [gaps/tests/paint-mask-layers.txt](gaps/tests/paint-mask-layers.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/css-masking/mask-image/backdrop-filter-good-and-bad-mask-image.html`
  - WPT reftest: `css/css-masking/mask-image/mask-clip-1.html`
- **Cause:** A mask layer that refers to a `<mask>` element was drawn like an image, shape by shape and always by its luminance; a mask with `no-clip` was still cut at the border box.
- **Status:** Partly done. 5 of 9 pass, one of them since backdrop filters are drawn; the causes of the other 4 are in the [brief](gaps/paint-mask-layers.md).
- **Crates:** `paintcompose`, `cssstyle`
- **Files:** `crates/paintcompose/native/Source/WebCore/rendering/BackgroundPainter.cpp` (`paintMaskElement`); `LegacyRenderSVGResourceMaskerPaint.cpp`
- **Stage:** paint. **Effort:** 2 days; 4.5 tests per day. **Cause is:** checked.
- **Brief:** [gaps/paint-mask-layers.md](gaps/paint-mask-layers.md)

### 129. Masks, clip paths, reference boxes and 3D transforms of SVG elements

- **Tests:** 40 (39 WPT reftests and 1 LayoutTest). List: [gaps/tests/svg-mask-and-clip-path.txt](gaps/tests/svg-mask-and-clip-path.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/css-masking/clip-path-svg-content/clip-path-shape-circle-003.svg`
  - WPT reftest: `css/css-masking/clip-path-svg-content/clip-path-shape-circle-004.svg`
- **Cause:** WebKit's default SVG engine takes only the first mask layer, and only when it is a `<mask>` element: images, `mask-repeat`, `mask-position`, `mask-clip` and `mask-composite` have no effect on SVG elements. The basic shapes of `clip-path` ignore the transform and the `viewBox` of the element they clip, and 3D transforms are drawn flat.
- **Crates:** `paintcompose`, `rendertree`, `svgdom`
- **Status:** 3 of 40 pass since `gap-paint-2` (2026-12-24): a backdrop filter with a clip path, and two clip paths from another file.
- **Files:** `crates/rendertree/native/Source/WebCore/rendering/svg/SVGRenderSupport.cpp`; `crates/paintcompose/native/Source/WebCore/paint/g5/svg-geo/`
- **Stage:** paint. **Effort:** 6 days; 6.7 tests per day. **Cause is:** checked.
- **Brief:** [gaps/svg-mask-and-clip-path.md](gaps/svg-mask-and-clip-path.md)

### 130. clip-path on inlines and with reference boxes

- **Tests:** 17 (17 WPT reftests). List: [gaps/tests/paint-clip-path-boxes.txt](gaps/tests/paint-clip-path-boxes.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/css-masking/clip-path/clip-path-element-userSpaceOnUse-003.html`
  - WPT reftest: `css/css-masking/clip-path/clip-path-element-userSpaceOnUse-004.html`
- **Cause:** `clip-path` did nothing on an inline element, and a reference box without a shape ignored the corners of the box.
- **Status:** Partly done. 3 of 17 pass; the causes of the other 14 are in the [brief](gaps/paint-clip-path-boxes.md).
- **Crates:** `paintcompose`, `rendertree`
- **Files:** `crates/paintcompose/native/Source/WebCore/paint/g5/h/RenderLayerPaint.cpp` (`clipPathReferenceShape`, `setupClipPath`)
- **Stage:** paint. **Effort:** 2 days; 8.5 tests per day. **Cause is:** checked.
- **Brief:** [gaps/paint-clip-path-boxes.md](gaps/paint-clip-path-boxes.md)

### 131. border-shape (CSS Borders 4)

- **Tests:** 35 (35 WPT reftests). List: [gaps/tests/css-border-shape.txt](gaps/tests/css-border-shape.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/css-backgrounds/background-clip/clip-border-shape-table-part-background.html`
  - WPT reftest: `css/css-borders/border-shape-absolute-coords-shape.tentative.html`
- **Cause:** The property is not in WebKit 2.54.3: it is not parsed, so the boxes keep their rectangular borders.
- **Crates:** `cssparse`, `cssstyle`, `rendertree`, `paintcompose`
- **Files:** `webkit/Source/WebCore/css/CSSProperties.json`; `crates/rendertree/native/Source/WebCore/rendering/BorderShape.cpp`
- **Stage:** style. **Effort:** 8 days; 4.4 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-border-shape.md](gaps/css-border-shape.md)

### 132. corner-shape (CSS Borders 4)

- **Tests:** 56 (56 WPT reftests). List: [gaps/tests/css-corner-shape.txt](gaps/tests/css-corner-shape.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/css-borders/corner-shape/corner-shape-backdrop-filter-overflow.html`
  - WPT reftest: `css/css-borders/corner-shape/corner-shape-backdrop-filter.html`
- **Cause:** The property was behind a setting that is off. With the setting on, the shapes of shadows, outlines and inner edges are not those of the current draft.
- **Status:** Partly done. 26 of 56 pass, two of them since backdrop filters are drawn; the causes of the other 30 are in the [brief](gaps/css-corner-shape.md).
- **Crates:** `rendertree`, `paintcompose`, `paintlist`
- **Files:** `webkit/Source/Margen/Engine.cpp`; `crates/rendertree/native/Source/WebCore/rendering/BorderShape.cpp`; `CornerShapeUtilities.cpp`
- **Stage:** paint. **Effort:** 4 days; 14.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-corner-shape.md](gaps/css-corner-shape.md)

### 133. Equal images fail where a test's fuzzy range starts above zero for one of its two numbers

- **Tests:** 8 (8 WPT reftests). List: [gaps/tests/wpt-fuzzy-zero-range.txt](gaps/tests/wpt-fuzzy-zero-range.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/css-images/gradient/gradient-eval-001.html`
  - WPT reftest: `css/css-images/gradient/gradient-eval-002.html`
- **Cause:** The tests allow, for example, 0 to 1 levels of difference on 100 to 1,000 pixels. The runner asks for both ranges, so a page that equals its reference exactly fails.
- **Status:** Done. 8 of 8 pass with the package's changes outside its paths, 0 without them.
- **Crates:** none (the test runner)
- **Files:** `webkit/Source/Margen/reftest.cpp`
- **Stage:** harness issue. **Effort:** 0.2 days; 40.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/wpt-fuzzy-zero-range.md](gaps/wpt-fuzzy-zero-range.md)

### 134. Gradients: wide colours, none components, hue interpolation, a single stop

- **Tests:** 14 (14 WPT reftests). List: [gaps/tests/paint-gradients.txt](gaps/tests/paint-gradients.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/css-images/gradient/display-p3-linear-gradient.html`
  - WPT reftest: `css/css-images/gradient/gradient-decreasing-hue-lch.html`
- **Cause:** Stops outside of sRGB were clipped before they were interpolated, `none` counted as 0, and gradients that are linear in Display P3 were interpolated in another space.
- **Status:** Partly done. 12 of 14 pass; the causes of the other 2 are in the [brief](gaps/paint-gradients.md).
- **Crates:** `pixpaint`
- **Files:** `crates/pixpaint/native/Source/WebCore/platform/graphics/skia/GradientSkia.cpp`
- **Stage:** paint. **Effort:** 2 days; 7.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/paint-gradients.md](gaps/paint-gradients.md)

### 135. Newer CSS values that painting tests use

- **Tests:** 28 (28 WPT reftests). List: [gaps/tests/css-values-in-painting-tests.txt](gaps/tests/css-values-in-painting-tests.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/css-backgrounds/background-clip/clip-border-area-text.html`
  - WPT reftest: `css/css-borders/tentative/border-radius-side-shorthands/border-radius-side-shorthands-001.html`
- **Cause:** The declarations are not parsed, or their computed value is the old one, so the pages are painted without them.
- **Crates:** `cssparse`, `cssstyle`
- **Files:** `crates/cssparse/`; `crates/cssstyle/`; `webkit/Source/WebCore/css/CSSProperties.json`
- **Stage:** style. **Effort:** 9 days; 3.1 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-values-in-painting-tests.md](gaps/css-values-in-painting-tests.md)

### 136. Colours: rec2020 with gamma 2.4, and Lab colours as light as white

- **Tests:** 18 (18 WPT reftests). List: [gaps/tests/gfx-colour-conversions.txt](gaps/tests/gfx-colour-conversions.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/css-color/lch-009.html`
  - WPT reftest: `css/css-color/lch-010.html`
- **Cause:** CSS Color 4 changed the transfer function of `rec2020` to a plain gamma of 2.4, and a Lab, LCH, Oklab or Oklch colour with a lightness of 100% or more is white, whatever its hue.
- **Status:** Done. 18 of 18 pass with the package's changes outside its paths, 0 without them.
- **Crates:** `gfxtypes`
- **Files:** `crates/internal/gfxtypes/native/Source/WebCore/platform/graphics/ColorTransferFunctions.h`; `ColorConversion.h`
- **Stage:** paint. **Effort:** 0.5 days; 36.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/gfx-colour-conversions.md](gaps/gfx-colour-conversions.md)

### 137. image-orientation on backgrounds and borders, and in PNG files

- **Tests:** 10 (10 WPT reftests). List: [gaps/tests/paint-image-orientation.txt](gaps/tests/paint-image-orientation.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/css-images/image-orientation/image-orientation-background-position.html`
  - WPT reftest: `css/css-images/image-orientation/image-orientation-border-image.html`
- **Cause:** Backgrounds, border images and scaled content images used the size and the source rectangle of the unrotated image, and Exif data was read from JPEG files only.
- **Status:** Partly done. 8 of 10 pass with the package's changes outside its paths, 5 without them; the causes of the other 2 are in the [brief](gaps/paint-image-orientation.md).
- **Crates:** `paintcompose`, `pixpaint`, `imgcodec`
- **Files:** `BackgroundPainter::orientedImageSize`; `BitmapImage.cpp`; `GraphicsContextSkia.cpp`; `crates/support/imgcodec/native/Source/WebCore/platform/image-decoders/png/PNGImageDecoder.cpp`
- **Stage:** paint. **Effort:** 1.5 days; 6.7 tests per day. **Cause is:** checked.
- **Brief:** [gaps/paint-image-orientation.md](gaps/paint-image-orientation.md)

### 138. background-clip: text and border-area

- **Tests:** 9 (9 WPT reftests). List: [gaps/tests/paint-background-clip-text.txt](gaps/tests/paint-background-clip-text.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/css-backgrounds/background-clip/clip-border-area-complex-color.html`
  - WPT reftest: `css/css-backgrounds/background-clip/clip-text-blend-mode.html`
- **Cause:** The text of descendants that have a layer of their own (positioned, translucent or transformed ones) was missing from the mask that `background-clip: text` makes.
- **Status:** Partly done. 3 of 9 pass; the causes of the other 6 are in the [brief](gaps/paint-background-clip-text.md).
- **Crates:** `paintcompose`, `pixpaint`
- **Files:** `crates/paintcompose/native/Source/WebCore/paint/g5/b2/RenderBoxModelPaint.cpp` (`paintTextOfDescendantLayers`)
- **Stage:** paint. **Effort:** 2 days; 4.5 tests per day. **Cause is:** checked.
- **Brief:** [gaps/paint-background-clip-text.md](gaps/paint-background-clip-text.md)

### 139. Shadows, rounded corners and border images: spread radii, fragments, whole tiles

- **Tests:** 14 (14 WPT reftests). List: [gaps/tests/paint-shadows-and-borders.txt](gaps/tests/paint-shadows-and-borders.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/css-backgrounds/box-shadow-radius-000.html`
  - WPT reftest: `css/css-backgrounds/box-shadow-radius-001.html`
- **Cause:** A shadow with spread had corners that were too round, an inset shadow that fills its box painted over the border, a fragment of an inline shrank its corners for the ones it does not have, and `border-image-repeat: round` rounded the number of tiles up.
- **Status:** Partly done. 6 of 14 pass with the package's changes outside its paths, 5 without them; the causes of the other 8 are in the [brief](gaps/paint-shadows-and-borders.md).
- **Crates:** `paintcompose`, `paintlist`, `rendertree`
- **Files:** `crates/paintcompose/native/Source/WebCore/rendering/BackgroundPainter.cpp`; `crates/paintlist/native/Source/WebCore/platform/graphics/Image.cpp`; `crates/rendertree/native/Source/WebCore/rendering/BorderShape.cpp`
- **Stage:** paint. **Effort:** 3 days; 4.7 tests per day. **Cause is:** checked.
- **Brief:** [gaps/paint-shadows-and-borders.md](gaps/paint-shadows-and-borders.md)

### 140. Pages that differ from their reference by rounding or edge antialiasing

- **Tests:** 17 (17 WPT reftests). List: [gaps/tests/paint-rounding-differences.txt](gaps/tests/paint-rounding-differences.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/compositing/mix-blend-mode/mix-blend-mode-blended-element-overflow-hidden-and-border-radius.html`
  - WPT reftest: `css/compositing/mix-blend-mode/mix-blend-mode-filter.html`
- **Cause:** The page and its reference reach the same picture in two ways, and 8-bit layers or antialiased edges round differently: most differ by one or two levels.
- **Crates:** `pixpaint`
- **Files:** `crates/pixpaint/native/Source/WebCore/platform/graphics/skia/`
- **Stage:** paint. **Effort:** 4 days; 4.2 tests per day. **Cause is:** checked.
- **Brief:** [gaps/paint-rounding-differences.md](gaps/paint-rounding-differences.md)

### 141. Painting tests that fail before painting: style, layout and SVG images

- **Tests:** 9 (9 WPT reftests). List: [gaps/tests/style-and-layout-in-painting-tests.txt](gaps/tests/style-and-layout-in-painting-tests.txt). Opened 2026-12-22 by `gap-paint`.
- **Examples:**
  - WPT reftest: `css/compositing/svg/mix-blend-mode-in-svg-image.html`
  - WPT reftest: `css/css-backgrounds/first-letter-space-not-selected.html`
- **Cause:** Singletons whose cause is in style, layout or the document of an SVG image.
- **Crates:** `rendertree`, `cssstyle`
- **Files:** `crates/rendertree/native/`; `crates/cssstyle/native/`; `webkit/Source/WebCore/svg/graphics/SVGImage.cpp`
- **Stage:** layout. **Effort:** 4 days; 2.2 tests per day. **Cause is:** probable.
- **Brief:** [gaps/style-and-layout-in-painting-tests.md](gaps/style-and-layout-in-painting-tests.md)

### 160. Upright vertical text: origin, advance and vertical forms

- **Tests:** 4 (2 WPT reftests and 2 LayoutTests). List: [gaps/tests/lt-upright-vertical-origin.txt](gaps/tests/lt-upright-vertical-origin.txt). Opened 2026-12-23 by `gap-text-fonts-g`.
- **Examples:**
  - LayoutTest: `fast/text/multiple-codeunit-vertical-upright.html`
  - LayoutTest: `fast/text/multiple-codeunit-vertical-upright-2.html`
- **Cause:** Glyphs that stand upright in vertical text are placed and advanced with the metrics of horizontal text, and the vertical forms of the font are not used in text that needs no shaping. WebKit's code for it is compiled only with `ENABLE(OPENTYPE_VERTICAL)`, which the Skia port does not set.
- **Crates:** `textshape`, `fontcore`
- **Files:** `crates/support/textshape/native/Source/WebCore/platform/graphics/skia/`; `crates/support/fontcore/native/Source/WebCore/platform/graphics/`
- **Stage:** paint. **Effort:** 3 days; 1.3 tests per day. **Cause is:** checked.
- **Also fails in WebKit:** 2 of 2 LayoutTests.
- **Brief:** [gaps/lt-upright-vertical-origin.md](gaps/lt-upright-vertical-origin.md)

### 150. Flexbox: an item with a small width counts with its content in the size of its container

- **Tests:** 2 (2 WPT reftests). List: [gaps/tests/css-flexbox-content-contributions.txt](gaps/tests/css-flexbox-content-contributions.txt). Opened 2026-12-23 by `gap-layout-f`, from group 117.
- **Examples:**
  - WPT reftest: `css/css-flexbox/flex-container-max-content-001.html`
  - WPT reftest: `css/css-flexbox/flex-container-min-content-001.html`
- **Cause:** The specification counts an item that can grow or shrink with the larger of its content and its set width; WebKit and Chrome use the set width, and both fail the two tests with the same boxes. [Decided](../DECISIONS.md) to stay with them.
- **Crates:** `boxlayout`
- **Files:** `webkit/Source/WebCore/layout/algorithms/g5/f/RenderFlexibleBoxLayout.cpp`
- **Stage:** layout. **Effort:** 2 days; 1.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-flexbox-content-contributions.md](gaps/css-flexbox-content-contributions.md)

### 151. Tests that need scroll bars that take up space

- **Tests:** 1 (1 WPT reftest). List: [gaps/tests/tests-with-classic-scrollbars.txt](gaps/tests/tests-with-classic-scrollbars.txt). Opened 2026-12-23 by `gap-layout-f`, from group 117.
- **Examples:**
  - WPT reftest: `css/css-flexbox/content-height-with-scrollbars.html`
- **Cause:** The reference is right only when `overflow: scroll` leaves less room for the content. Margen has overlay scroll bars, as WebKitGTK has.
- **Crates:** none (the test runner)
- **Files:** the reftest program and `scripts/verify/wpt.py`
- **Stage:** harness issue. **Effort:** 1 day; 1.0 tests per day. **Cause is:** checked.
- **Brief:** [gaps/tests-with-classic-scrollbars.md](gaps/tests-with-classic-scrollbars.md)

### 152. -webkit-box in a vertical writing mode

- **Tests:** 1 (1 WPT reftest). List: [gaps/tests/css-webkit-box-vertical.txt](gaps/tests/css-webkit-box-vertical.txt). Opened 2026-12-23 by `gap-layout-f`, from group 118.
- **Examples:**
  - WPT reftest: `css/css-flexbox/webkit-box-vertical-writing-mode.html`
- **Cause:** `-webkit-box` has an old layout of its own that knows only horizontal text, so the style of such a box is set back to horizontal text.
- **Crates:** `cssstyle`, `boxlayout`
- **Files:** `crates/cssstyle/native/Source/WebCore/style/StyleAdjuster.cpp`
- **Stage:** style. **Effort:** 3 days; 0.3 tests per day. **Cause is:** checked.
- **Brief:** [gaps/css-webkit-box-vertical.md](gaps/css-webkit-box-vertical.md)
