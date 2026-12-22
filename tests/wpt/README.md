# The web-platform-tests subset

The part of [web-platform-tests](https://web-platform-tests.org/) (WPT) that Margen runs, with a pass/fail baseline. It has two halves, both run on every pull request: the areas the integrated engine runs, and the script tests that run as written under Bun. Its results are the table in the [README](../../README.md#web-platform-tests-results); how it fits with the other checks is in [docs/TESTING.md](../../docs/TESTING.md).

| File | What it is |
|---|---|
| [`baseline.tsv`](baseline.tsv) | Every test of the subset and its expected status (`PASS`, `FAIL`, `ERROR`, `CRASH`, `TIMEOUT`), sorted. Generated, then reviewed like code |
| [`scope.tsv`](scope.tsv) | The directories of WPT, whether each is in Margen's scope, and why |
| [`replay-summary.json`](replay-summary.json) | The totals per language of the last recorded [replay](../../docs/TESTING.md#one-test-suite-five-languages) of the script tests' calls. Written by [`replay-readme.py`](../../scripts/verify/wpt-bun/replay-readme.py) `--record` |
| [`replay-known.tsv`](replay-known.tsv) | Differences between Bun and a replay that are not a fault of the language's binding, each with its reason. Written by hand |

The WPT revision is the one the reftests use, [`tests/reftests/WPT_REV`](../reftests/WPT_REV). [`scripts/verify/fetch-suites.sh`](../../scripts/verify/fetch-suites.sh) checks it out into `third_party/wpt`.

## What is in it

| Area | Tests | Where they come from |
|---|---|---|
| HTML parsing | The html5lib tree-construction tests: input, then the expected DOM tree | `html/syntax/parsing/resources/*.dat`, the files `html5lib_url.html` lists |
| DOM | `querySelector` and `querySelectorAll` in a document, an element in it, a detached element, a fragment and an empty element, for every selector of the Selectors API suite | `dom/nodes/ParentNode-querySelector-All.html` and its data, `dom/nodes/selectors.js` |
| CSSOM | A value set through `element.style` is accepted and serialized as expected, or rejected | `test_valid_value` and `test_invalid_value` calls in `css/<module>/parsing/` (`css/cssom/` is listed for its reftests, none of which is in the selection yet) |
| Selectors | A selector is accepted (with its serialization, in `querySelector` and `insertRule`) or rejected; and the selector reftests | `test_valid_selector` and `test_invalid_selector` calls in `css/selectors/parsing/`; reftests in `css/selectors/` |
| Cascade and computed style | `getComputedStyle` gives the expected computed value; and the cascade reftests | `test_computed_value` calls in `css/<module>/parsing/`; reftests in `css/css-cascade/` and `css/css-variables/` |
| Conditional rules and media queries | Reftests of `@media`, `@supports` and media queries | reftests in `css/css-conditional/` and `css/mediaqueries/` |
| Block and inline layout | Reftests: normal flow, line boxes, floats and clearance, margins and padding, visual formatting details, `display` | `css/CSS2/{normal-flow,linebox,floats,floats-clear,margin-padding-clear,visudet,visuren,box-display,text}/` |
| Animations and transitions | Parsing and computed values of the animation and transition properties, and the reftests of the two CSS modules; and the web-animations tests: the value an animation gives at a time for every property (interpolation, addition, accumulation), `updateTiming()`, `getComputedTiming()`, `Element.animate()` and the timing model (`play`, `pause`, `reverse`, `finish`, the current time) | `test_valid_value`, `test_computed_value` calls in `css/css-animations/parsing/` and `css/css-transitions/parsing/`; reftests in `css/css-animations/` and `css/css-transitions/`; the tests of `web-animations/` that are `test()` calls, read from their scripts as described below |
| Generated content and the box tree | Reftests of what the style composer ([`stylecompose`](../../crates/stylecompose/README.md)) builds into the box tree: generated content (`::before`, `::after`, `content`, counters, quotes), the other pseudo-elements, list markers and the values of `display` | `css/css-content/`, `css/css-pseudo/`, `css/css-lists/`, `css/css-display/`, `css/CSS2/generate/`, `css/CSS2/lists/` |
| Flex, grid, tables, columns and positioning | Reftests of the layout modes beyond block and inline layout: flexbox, grid, tables, multi-column layout and positioned boxes (`position: absolute`, `fixed`, `sticky`, `relative`) | `css/css-flexbox/`, `css/css-grid/`, `css/css-tables/`, `css/css-multicol/`, `css/css-position/` |
| Painting and effects | Reftests of what WebKit's painters ([`paintcompose`](../../crates/paintcompose/README.md)) draw: backgrounds, borders and border images, shadows, colours, gradients and other images, transforms, blending and masks | `css/css-backgrounds/`, `css/css-borders/`, `css/css-color/`, `css/css-images/`, `css/css-transforms/`, `css/compositing/`, `css/css-masking/` |
| Script tests run under Bun | Every other testharness.js page of the directories in scope, run as written | the directories that [`scope.tsv`](scope.tsv) marks `in`, less the pages the areas above read and the `.sub.` pages that WPT's server must fill in |

The CSS modules read for the CSSOM, computed-style and animation areas are listed in `CSS_PARSING_MODULES` in [`scripts/verify/wpt_cases.py`](../../scripts/verify/wpt_cases.py); the reftest directories and the prefixes of every area in `AREAS` in [`scripts/verify/wpt.py`](../../scripts/verify/wpt.py).

## The script tests run under Bun

[`scripts/verify/wpt-bun/run.py`](../../scripts/verify/wpt-bun/run.py) runs each page in its own Bun process, with a Margen window and document as the globals of its scripts. [docs/TESTING.md](../../docs/TESTING.md#running-a-page-under-bun) explains how. They need Bun and `libmargen.so`, which the integrated engine's job does not have, so they have jobs of their own in the [engine workflow](../../.github/workflows/engine.yml), on GitHub's runners. From a checkout, this command runs the same steps on Depot:

```bash
scripts/verify/wpt-bun/margen-wpt-bun                       # compares with the baseline, and replays the calls in each language
scripts/verify/wpt-bun/margen-wpt-bun --update-baseline     # also writes build/.margen-wpt-bun/baseline.tsv
```

These tests make `baseline.tsv` 46 MB, close to the 50 MB at which GitHub warns about a file. Before more pages are enrolled, it has to be split, one file per area.

A page is enrolled when it tested Margen: at least one of its tests came to a result, `PASS` or `FAIL`, and its scripts called the engine. Its other tests are then listed too, with testharness.js's status (`TIMEOUT`, `NOTRUN`, `PRECONDITION_FAILED`), and the page itself is listed as `ERROR`, `TIMEOUT` or `CRASH` when its harness did not finish cleanly. Any other page is left out, and so are the pages about something Bun or the test layer supplies in place of the engine (`dom/abort/` and `css/css-font-loading/`); the run lists each in `wpt/bun-not-run.tsv` with the reason.

## How the other tests run without JavaScript

In the other areas no script runs, so only the reftests run as WPT wrote them (through `margen_reftest`, with the selection and exclusion rules of [`scripts/reftest-manifest.py`](../../scripts/reftest-manifest.py), like every Margen reftest). The other areas are testharness.js tests. For them, [`scripts/verify/wpt_cases.py`](../../scripts/verify/wpt_cases.py) reads the data each test passes to its helper functions, without running the test, and `margen_wpt` ([`webkit/Source/Margen/wpt.cpp`](../../webkit/Source/Margen/wpt.cpp)) does what the helper does, with the engine's own DOM and CSSOM:

- **HTML parsing.** Each `.dat` entry is parsed as a document (or, for `#document-fragment` entries, through `innerHTML` of the context element) and the tree is printed in the html5lib format, as the WPT runner `resources/test.js` prints it. Parsing runs with scripting disabled, as it does in the engine, so the entries marked `#script-off` are run and those marked `#script-on` are left out. (WPT in a browser does the opposite.)
- **DOM.** The content page is loaded and prepared as the test prepares it (the `null`, `undefined` and namespaced elements it adds, `#target` as the URL fragment, the marked copy of `#root` in the body for the element scope). One case checks both `querySelectorAll` and `querySelector` for one selector in one scope, where WPT counts two subtests.
- **CSSOM, selectors, computed style.** The test page itself is loaded (its scripts do not run), and each helper call whose arguments are literals becomes a case, named as WPT names the subtest. A call inside a JavaScript comment is not read: it is not a test. A call whose arguments are variables, expressions or a comparison function cannot be read without JavaScript and is left out; the count of those is in the run's `areas.json` (`left_out_not_literal`).
- **Web animations.** The scripts of a `web-animations/` page are run by a small interpreter, [`scripts/verify/wpt_animation_cases.py`](../../scripts/verify/wpt_animation_cases.py), that knows only what those scripts use (literals, templates, functions, `const`, `if`, `for ... of`). It runs the page's scripts and the data files they load (`property-list.js` and `property-types.js` for the animation-types tests, `testcommon.js` and the keyframe and timing tables for the others), but it replaces the browser: `createDiv()` makes a record of an element, `element.animate()` and `new KeyframeEffect()` a record of an effect, and an assertion that reads something from the engine (`effect.getComputedTiming().progress`, `animation.currentTime`, a computed style) becomes a check. Each `test()` that does something with the engine and reads something back becomes one case, a list of steps. A test that uses anything else (promises, events, frames, `getAnimations()`, or a name the interpreter does not know) is left out, and counted. `margen_wpt` performs the steps in order on the loaded page (kind `program`, documented at the top of `wpt.cpp`). The page has a window, so its animations run on the window's clock; as the tests do, a case sets the current time of the animation it examines, which then holds that time. The cases that expect a `TypeError` from `Element.animate()` or `updateTiming()` (a non-finite delay, an easing that is not an `<easing-function>`, a composite name that does not exist, offsets that go back) reach the engine with the arguments as the test wrote them, and the engine does the refusing, as it does for the C and Rust API; the reader does not drop an easing because no keyframe carries it, and does not sort keyframes whose offsets were given. Two checks are the runner's own, because they are what a script engine's bindings do when they convert an argument: an unknown composite name, and a NaN delay, endDelay or iterationStart (the engine cannot see a NaN there, see [docs/STUBS.md](../../docs/STUBS.md)).

In every area a case's id is the test file, ` | `, and the subtest name (for html5lib entries, the `.dat` file instead of the wrapper page).

## The baseline

`baseline.tsv` is the result of a run in the CI environment (fonts included), so a run elsewhere may differ where fonts matter. The default font and `serif` are Noto Serif with the vertical metrics of Times, which the CSS tests are made with ([margen-fonts](../../crates/support/margen-fonts/README.md#the-default-font)); the CI image installs Noto Serif (`fonts-noto-core`). On a machine without it the engine uses fontconfig's `serif` with that font's own metrics, which can move default-font reftests by a pixel or more. [`scripts/verify/wpt.py`](../../scripts/verify/wpt.py) compares every run with it:

- A test listed as `PASS` that does not pass, or a listed test missing from the run, is a **regression** and fails the run.
- The areas and the script tests are compared separately, each by the job that runs it. A run without Bun says how many tests of the baseline it did not check.
- A test that passes but is not listed as `PASS` is reported as a new pass. It does not fail the run; add it with `scripts/margen-engine --update-baselines`, which rewrites the areas' rows from a fresh run, or, for a script test, with the command above. Neither changes the other's rows.

Never update the baseline to accept a regression: fix it, or record why it is expected in [docs/KNOWN-ISSUES.md](../../docs/KNOWN-ISSUES.md) and change the line by hand in the same commit.
