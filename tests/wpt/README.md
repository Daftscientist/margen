# The web-platform-tests subset

The part of [web-platform-tests](https://web-platform-tests.org/) (WPT) that Margen runs, with the expected result of each test. It has two halves, both run on every pull request and each with a result of its own: the engine tests, which the integrated engine runs, and the script tests, which run as written under Bun. The results are the table in the [README](../../README.md#web-platform-tests-results); how it fits with the other checks is in [docs/TESTING.md](../../docs/TESTING.md).

| File | What it is |
|---|---|
| [`baseline.tsv`](baseline.tsv) | Every engine test and its expected status (`PASS`, `FAIL`, `ERROR`, `CRASH`, `TIMEOUT`), sorted. Generated, then reviewed like code |
| [`script/`](script) | The expected results of the script tests, one file per directory of `scope.tsv`, in [a compact form](#the-expected-results-of-the-script-tests). Generated, then reviewed like code |
| [`script-causes.tsv`](script-causes.tsv) | Why script tests do not pass, counted by their messages. Written with `script/` |
| [`scope.tsv`](scope.tsv) | The directories of WPT, whether each is in Margen's scope, and why |
| [`left-out.tsv`](left-out.tsv) | How many applicable tests of each directory in scope are not enrolled, and why. Written by `scripts/verify/wpt.py --write-left-out` |
| [`needs-script.tsv`](needs-script.tsv) | Pages without a `<script>` whose event handler decides what they show, so they are left out. Written by hand |
| [`replay-summary.json`](replay-summary.json) | The totals per language of the last recorded [replay](../../docs/TESTING.md#one-test-suite-five-languages) of the script tests' calls. Written by [`replay-readme.py`](../../scripts/verify/wpt-bun/replay-readme.py) `--record` |
| [`replay-known.tsv`](replay-known.tsv) | Differences between Bun and a replay that are not a fault of the language's binding, each with its reason. Written by hand |

The WPT revision is the one the reftests use, [`tests/reftests/WPT_REV`](../reftests/WPT_REV). [`scripts/verify/fetch-suites.sh`](../../scripts/verify/fetch-suites.sh) checks it out into `third_party/wpt`.

## What is in it

Two kinds of engine test come from every directory that [`scope.tsv`](scope.tsv) marks `in`: the **reference tests** and the **crash tests** that the engine can run without a script, a browser layer or a server. A reference test compares a page with another one. A crash test is a page that once crashed a browser; it passes when Margen loads it, lays it out and paints it without stopping. Which ones are enrolled is decided by rules that read the files ([docs/TESTING.md](../../docs/TESTING.md#which-engine-tests-are-enrolled)); `left-out.tsv` counts the others.

The third kind is tests that call `testharness.js` and whose data can be read without running them. The table groups all the tests by subject and says where they come from. The subjects are not the rows of the [README's table](../../README.md#web-platform-tests-results), which go by directory: `scope.tsv` names the row of each directory. `css/css-pseudo/`, for example, is counted under CSS selectors, and `css/css-position/` under block and inline layout.

| Subject | Tests | Where they come from |
|---|---|---|
| HTML parsing | The html5lib tree-construction tests: input, then the expected DOM tree | `html/syntax/parsing/resources/*.dat`, the files `html5lib_url.html` lists |
| DOM | `querySelector` and `querySelectorAll` in a document, an element in it, a detached element, a fragment and an empty element, for every selector of the Selectors API suite | `dom/nodes/ParentNode-querySelector-All.html` and its data, `dom/nodes/selectors.js` |
| CSSOM | A value set through `element.style` is accepted and serialized as expected, or rejected | `test_valid_value` and `test_invalid_value` calls in `css/<module>/parsing/` |
| Selectors | A selector is accepted (with its serialization, in `querySelector` and `insertRule`) or rejected; and the selector reftests | `test_valid_selector` and `test_invalid_selector` calls in `css/selectors/parsing/`; reftests in `css/selectors/` |
| Cascade and computed style | `getComputedStyle` gives the expected computed value; and the cascade reftests | `test_computed_value` calls in `css/<module>/parsing/`; reftests in `css/css-cascade/` and `css/css-variables/` |
| Conditional rules and media queries | Reftests of `@media`, `@supports` and media queries | reftests in `css/css-conditional/` and `css/mediaqueries/` |
| Block and inline layout | Reftests: normal flow, line boxes, floats and clearance, margins and padding, visual formatting details, `display`; sizes, alignment, anchor positioning, shapes, overflow and `line-clamp`, containment, breaks between columns | `css/CSS2/`, `css/css-sizing/`, `css/css-align/`, `css/css-anchor-position/`, `css/css-shapes/`, `css/css-overflow/`, `css/css-contain/`, `css/css-break/` and others |
| Text and fonts | Reftests: line breaking, white space, hyphens, spacing, decorations, emphasis marks, ruby, writing modes, font features and descriptors | `css/css-text/`, `css/css-text-decor/`, `css/css-inline/`, `css/css-ruby/`, `css/css-writing-modes/`, `css/css-fonts/`, `css/css-counter-styles/`, `html-ruby-extensions/` |
| HTML elements | Reftests of how elements are drawn: form controls, tables, fieldsets, details, quirks mode | `html/rendering/`, `html/semantics/`, `quirks/` |
| Animations and transitions | Parsing and computed values of the animation and transition properties, and the reftests of the two CSS modules; and the web-animations tests: the value an animation gives at a time for every property (interpolation, addition, accumulation), `updateTiming()`, `getComputedTiming()`, `Element.animate()` and the timing model (`play`, `pause`, `reverse`, `finish`, the current time) | `test_valid_value`, `test_computed_value` calls in `css/css-animations/parsing/` and `css/css-transitions/parsing/`; reftests in `css/css-animations/` and `css/css-transitions/`; the tests of `web-animations/` that are `test()` calls, read from their scripts as described below |
| Generated content and the box tree | Reftests of what the style composer ([`stylecompose`](../../crates/stylecompose/README.md)) builds into the box tree: generated content (`::before`, `::after`, `content`, counters, quotes), the other pseudo-elements, list markers and the values of `display` | `css/css-content/`, `css/css-pseudo/`, `css/css-lists/`, `css/css-display/`, `css/CSS2/generated-content/`, `css/CSS2/lists/` |
| Flex, grid, tables, columns and positioning | Reftests of the layout modes beyond block and inline layout: flexbox, grid, tables, multi-column layout and positioned boxes (`position: absolute`, `fixed`, `sticky`, `relative`) | `css/css-flexbox/`, `css/css-grid/`, `css/css-tables/`, `css/css-multicol/`, `css/css-position/` |
| Painting and effects | Reftests of what WebKit's painters ([`paintcompose`](../../crates/paintcompose/README.md)) draw: backgrounds, borders and border images, shadows, colours, gradients and other images, transforms, blending, filters and masks; gaps between items; PNG images | `css/css-backgrounds/`, `css/css-borders/`, `css/css-color/`, `css/css-images/`, `css/css-transforms/`, `css/compositing/`, `css/css-masking/`, `css/filter-effects/`, `css/css-gaps/`, `css/css-ui/`, `png/`, `apng/` |
| SVG | Reftests of SVG drawing: shapes, paths, text, gradients and patterns, markers, clipping and masks, coordinate systems, `use`, `<foreignObject>`, SVG as an image; and the values of SVG's own properties | reftests in `svg/`; `test_valid_value`, `test_invalid_value` and `test_computed_value` calls in `svg/{geometry,interact,painting,path,pservers,text}/parsing/`, in `.svg` files too |
| Loading | Which style sheets, fonts and images a page loads, and what it hears about it: the `load` and `error` events of `<link>`, `<style>` and `<img>`, the page's Content-Security-Policy, CORS settings | testharness.js pages of `html/semantics/document-metadata/the-link-element/` and `the-style-element/`, `html/semantics/embedded-content/the-img-element/`, `html/infrastructure/fetching-resources/` and the directories of `content-security-policy/` about styles, fonts and images. They run under Bun too ([how](#pages-that-load-files)) |
| Script tests run under Bun | Every other testharness.js page of the directories in scope, run as written | the directories that [`scope.tsv`](scope.tsv) marks `in`, less the pages the areas above read and the `.sub.` pages that WPT's server must fill in (but for the pages about loading, where the runner does it) |

The CSS modules read for the CSSOM, computed-style and animation areas are listed in `CSS_PARSING_MODULES` in [`scripts/verify/wpt_cases.py`](../../scripts/verify/wpt_cases.py); the area of a result is the one `scope.tsv` gives its directory, as in the README's table.

## The script tests run under Bun

[`scripts/verify/wpt-bun/run.py`](../../scripts/verify/wpt-bun/run.py) runs each page in its own Bun process, with a Margen window and document as the globals of its scripts. [docs/TESTING.md](../../docs/TESTING.md#running-a-page-under-bun) explains how. They need Bun and `libmargen.so`, which the integrated engine's job does not have, so they have jobs of their own in the [engine workflow](../../.github/workflows/engine.yml), on GitHub's runners. From a checkout, this command runs the same steps, but only with a [Depot](../../docs/BUILDING.md#depot-optional) account:

```bash
scripts/verify/wpt-bun/margen-wpt-bun                       # compares with the baseline, and replays the calls in each language
scripts/verify/wpt-bun/margen-wpt-bun --update-baseline     # also brings back new expected results
```

To take the new expected results over:

```bash
rm -r tests/wpt/script && cp -r build/.margen-wpt-bun/expected/* tests/wpt/
scripts/verify/wpt-readme.py --baseline --write
```

A page is enrolled when it tested Margen: at least one of its tests came to a result, `PASS` or `FAIL`, and its scripts called the engine. Its other tests are then listed too, with testharness.js's status (`TIMEOUT`, `NOTRUN`, `PRECONDITION_FAILED`), and the page itself is listed as `ERROR`, `TIMEOUT` or `CRASH` when its harness did not finish cleanly. Any other page is left out, and so are the pages about something Bun or the test layer supplies in place of the engine (`dom/abort/` and `css/css-font-loading/`); the run lists each in `wpt/bun-not-run.tsv` with the reason.

### Pages that load files

The windows of most script tests load nothing. The pages about loading, listed in `LOADING` in [`run.py`](../../scripts/verify/wpt-bun/run.py), get a window with the [`Load`](../../docs/LOADING.md) engine. Its hook answers from the checkout, as the static part of WPT's server does ([`files.js`](../../scripts/verify/wpt-bun/files.js)): every host name of the test server serves the same files, a `.headers` file gives a file its headers, and `.sub.` pages are filled in.

What needs more than that is not tested:

- requests to the server's Python handlers and to URLs with `?pipe=` fail, as when a server is down;
- a page that WPT sends with a Content-Security-Policy *header* is left out, because a window takes the page's text only. Policies in `<meta>` are tested;
- `fetch()`, `XMLHttpRequest`, frames and navigation are a browser's, so the tests of `fetch/`, `xhr/` and `cors/` do not apply ([`scope.tsv`](scope.tsv)).

A replay has no files to give to its window. So these pages run a second time, in a window that loads nothing, and the calls of that run are replayed in the other languages.

Five pages about images that wait until they are scrolled into view still run without files (`WAITS_FOR_SCROLLING` in `run.py`), as they did before `Load` existed. A window is never scrolled, so with `Load` it asks for `loading=lazy` images at once, and these pages say that it must not. The other pages about lazy images do run with files, and the baseline lists what fails.

### The expected results of the script tests

There are over 300,000 cases, so `script/` does not list them all by name; as rows of `baseline.tsv` they took 44 MB, and here they take 4. [`wpt_script_baseline.py`](../../scripts/verify/wpt_script_baseline.py) reads and writes the files and describes the format. For each page a file has:

- the number of cases that pass, and of all cases;
- a key of four characters for each passing case, made from its name;
- a line for each case that does not pass, with its status and its name (a long name is shortened and ends in its key). A page where nothing passes has the keys of its cases instead.

That is enough to find every loss. A run fails when a case that passed does not, which it names; when a case that was listed is gone, passing or not, even if another one is new; and when a whole page is gone. The tool's self-test covers each, and the [Checks workflow](../../.github/workflows/checks.yml) runs it. What the files do not have is the names of the passing cases: when one of those is gone, the run says how many and on which page, not which.

A page that is no longer a script test, because WPT removed it or the engine tests read it now, counts as gone. This takes it out, after a run of every page:

```bash
scripts/verify/wpt_script_baseline.py --take build/.margen-wpt-bun/wpt PAGE...
```

## How the other tests run without JavaScript

No script runs in the engine tests, so only the reference tests and the crash tests run as WPT wrote them, through `margen_reftest`. The others are testharness.js tests. For them, [`scripts/verify/wpt_cases.py`](../../scripts/verify/wpt_cases.py) reads the data each test passes to its helper functions, without running the test, and `margen_wpt` ([`webkit/Source/Margen/wpt.cpp`](../../webkit/Source/Margen/wpt.cpp)) does what the helper does, with the engine's own DOM and CSSOM:

- **HTML parsing.** Each `.dat` entry is parsed as a document (or, for `#document-fragment` entries, through `innerHTML` of the context element) and the tree is printed in the html5lib format, as the WPT runner `resources/test.js` prints it. Parsing runs with scripting disabled, as it does in the engine, so the entries marked `#script-off` are run and those marked `#script-on` are left out. (WPT in a browser does the opposite.)
- **DOM.** The content page is loaded and prepared as the test prepares it (the `null`, `undefined` and namespaced elements it adds, `#target` as the URL fragment, the marked copy of `#root` in the body for the element scope). One case checks both `querySelectorAll` and `querySelector` for one selector in one scope, where WPT counts two subtests.
- **CSSOM, selectors, computed style.** The test page itself is loaded (its scripts do not run), and each helper call whose arguments are literals becomes a case, named as WPT names the subtest. A call inside a JavaScript comment is not read: it is not a test. A call whose arguments are variables, expressions or a comparison function cannot be read without JavaScript and is left out; the count of those is in the run's `areas.json` (`left_out_not_literal`).
- **Web animations.** The scripts of a `web-animations/` page are run by a small interpreter, [`scripts/verify/wpt_animation_cases.py`](../../scripts/verify/wpt_animation_cases.py), that knows only what those scripts use (literals, templates, functions, `const`, `if`, `for ... of`). It runs the page's scripts and the data files they load (`property-list.js` and `property-types.js` for the animation-types tests, `testcommon.js` and the keyframe and timing tables for the others), but it replaces the browser: `createDiv()` makes a record of an element, `element.animate()` and `new KeyframeEffect()` a record of an effect, and an assertion that reads something from the engine (`effect.getComputedTiming().progress`, `animation.currentTime`, a computed style) becomes a check. Each `test()` that does something with the engine and reads something back becomes one case, a list of steps. A test that uses anything else (promises, events, frames, `getAnimations()`, or a name the interpreter does not know) is left out, and counted. `margen_wpt` performs the steps in order on the loaded page (kind `program`, documented at the top of `wpt.cpp`). The page has a window, so its animations run on the window's clock; as the tests do, a case sets the current time of the animation it examines, which then holds that time. The cases that expect a `TypeError` from `Element.animate()` or `updateTiming()` (a non-finite delay, an easing that is not an `<easing-function>`, a composite name that does not exist, offsets that go back) reach the engine with the arguments as the test wrote them, and the engine does the refusing, as it does for the C and Rust API; the reader does not drop an easing because no keyframe carries it, and does not sort keyframes whose offsets were given. Two checks are the runner's own, because they are what a script engine's bindings do when they convert an argument: an unknown composite name, and a NaN delay, endDelay or iterationStart (the engine cannot see a NaN there, see [docs/STUBS.md](../../docs/STUBS.md)).

In every area a case's id is the test file, ` | `, and the subtest name (for html5lib entries, the `.dat` file instead of the wrapper page).

## The baseline of the engine tests

`baseline.tsv` is the result of a run with the [test fonts](../fonts/README.md#whole-engine-reference-tests): Margen's bundled fonts, a few more faces in the repository and WPT's own. The machine's fonts are not used, so a run elsewhere gives the same results. The default font and `serif` are Noto Serif with the vertical metrics of Times, which the CSS tests are made with ([margen-fonts](../../crates/support/margen-fonts/README.md#the-default-font)). A web font is loaded before the first check of a page when the page asks for it with a literal `document.fonts.load("...")`. [`scripts/verify/wpt.py`](../../scripts/verify/wpt.py) compares every run with it:

- A test listed as `PASS` that does not pass, or a listed test missing from the run, is a **regression** and fails the run.
- A test that passes but is not listed as `PASS` is reported as a new pass. It does not fail the run; add it with `scripts/margen-engine --update-baselines`, which rewrites the file from a fresh run.

For both halves: never update the expected results to accept a regression. Fix it, or record why it is expected in [docs/KNOWN-ISSUES.md](../../docs/KNOWN-ISSUES.md) and change it in the same commit: the line in `baseline.tsv` by hand, a script test's page with `--take`, as above.
