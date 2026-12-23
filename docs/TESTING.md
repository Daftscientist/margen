# Testing

How Margen is tested, what runs on a pull request, and where the results stand. For writing and running a single crate's tests, see [CONTRIBUTING.md](../CONTRIBUTING.md#checks); for the test files themselves, [tests/README.md](../tests/README.md).

## What runs, and when

| Check | Runs on | What it checks |
|---|---|---|
| [Checks workflow](../.github/workflows/checks.yml) | Every push and pull request, on GitHub's runners | Every file has one owner, Markdown links resolve, the Cargo workspace matches its lock file, the checking tools pass their self-tests, the README's web-platform-tests numbers match the result files |
| Crate tests, [`scripts/margen-build`](../scripts/margen-build) | By hand, on Depot | Each crate builds on its own and passes its Rust tests |
| [Engine workflow](../.github/workflows/engine.yml), [`scripts/margen-engine`](../scripts/margen-engine) | Every pull request to `main`, every push to `main`, on GitHub's runners | The whole engine: built, linked and tested end to end, as described below |

The engine workflow and the bindings workflow's engine job build C++ on GitHub's own runners, because the repository has no Depot credentials ([BUILDING.md](BUILDING.md#the-engine-workflow)). The size, security and examples workflows build on Depot only, so on GitHub the fuzz, sanitizer and examples jobs skip themselves and the size measurements do not run; the same scripts run them by hand.

## The engine job

The crates hold the engine's C++ (each file in the one crate that owns it, the rest still in `webkit/`). The engine job puts it back together as one tree (as [`scripts/margen-vendor`](../scripts/margen-vendor) does), configures it with [`scripts/configure.sh`](../scripts/configure.sh) and builds it with CMake and Ninja on a Depot builder ([`.depot/engine.Dockerfile`](../.depot/engine.Dockerfile)). The builder keeps the build tree and the compiler cache, so a pull request recompiles only what it changed. Then it runs, in order:

| Step | What it runs | Passes when |
|---|---|---|
| `build` | The test programs (`margen_smoke`, `margen_render`, `margen_reftest`, `margen_snapshot`, `margen_features`, `margen_wpt`, `margen_treedump`) and every plumbing program (`margen_*_plumbing`, `margen_g4_p7_theme`), built and linked | Everything compiles and links |
| `plumbing` | Each plumbing program. They check how the split pieces are wired together, for example that each renderer's layout and paint operations go through its stage families and that the stages attach and detach in the right order | Every program exits 0 |
| `features` | [`scripts/run-features.sh`](../scripts/run-features.sh): the feature tests F01 to F29 (images, SVG, forms, scrolling, selection and more) | Every test in `tests/golden/features-pass.txt` passes |
| `wpt` | [`scripts/verify/wpt.py`](../scripts/verify/wpt.py): the web-platform-tests subset ([tests/wpt/README.md](../tests/wpt/README.md)) | No test listed as passing in `tests/wpt/baseline.tsv` fails |
| `layouttests` | [`scripts/verify/layouttests.py`](../scripts/verify/layouttests.py): WebKit LayoutTests: the reftests, compared by pixels ([tests/layouttests/README.md](../tests/layouttests/README.md)), then the render tree dump tests, compared as text ([tests/layouttests/dumps/README.md](../tests/layouttests/dumps/README.md)) | No test in `tests/layouttests/pass.txt` or in the two baselines of `tests/layouttests/dumps/` fails, and every dump test gives a dump |

A failed step fails the job; the steps after a failed build are skipped. Results are kept as the workflow's `engine-results` artifact and summarized on the workflow run's page. After a merge to `main`, the workflow writes the two web-platform-tests metrics, [conformance and coverage](#web-platform-tests-conformance-and-coverage), into the [README](../README.md#web-platform-tests-results) ([`scripts/verify/wpt-readme.py`](../scripts/verify/wpt-readme.py)) and commits them.

### On every pull request, not nightly

The job is fast enough for every pull request. On the 64-core builder, compiling the whole engine from an empty cache takes about 4 minutes. A typical pull request recompiles a few hundred files: the run measured on 2026-12-21 rebuilt 149 targets in 53 seconds and finished every step in 95 seconds. A run that changes nothing takes about 40 seconds. The test steps take seconds: the web-platform-tests subset about 3 seconds and the LayoutTests about 6: 2 for the reftests, 2 for the render tree dumps, 2 for the test of their runner.

## Results

Measured on 2026-12-22 by the engine job: the web-platform-tests figures are the README's, which the workflow rewrites after every merge; the other rows were measured the same day, with the [test fonts](../tests/fonts/README.md#whole-engine-reference-tests).

| Step | Result |
|---|---|
| Build | The whole engine and its 23 programs build and link |
| Plumbing | 17 of 17 programs pass |
| Feature tests | 29 of 29 pass |
| Web-platform-tests subset | Conformance 96.2%: 21,957 of 22,820 enrolled tests pass. Coverage 25.6%: 10,486 of 41,030 applicable test files are enrolled |
| LayoutTests reftests | 1,879 of 2,133 tests pass (88.1%) |
| LayoutTests render tree dumps | 1,990 of 2,070 tests are exact (96.1%). 64 more have the same tree with a different position, size or line of text, which is not a pass, and 16 fail |

### Web-platform-tests subset, by area

The [README's table](../README.md#web-platform-tests-results) is the current one, rewritten after every merge: it groups the subset's tests by the directory of web-platform-tests they are in, so that conformance and coverage describe the same part of the suite. This section says what the subset's areas contain, and why some tests fail. (The areas below are those of [tests/wpt/README.md](../tests/wpt/README.md); the README's rows regroup them by directory.)

The animations area covers `css/css-animations/`, `css/css-transitions/` and `web-animations/`: the parsing and computed-value tests and the reftests of the two CSS modules, and the web-animations tests that are plain `test()` calls (the interpolation, addition and accumulation of every property, the timing and effect interfaces, the timing model). Of its 2,710 tests, 1,923 are the animation-types tests, 194 other web-animations tests and 593 the two CSS modules. The animation-types failures are properties or values the engine does not support yet or supports only in part (for example `mask`, `initial-letter`). The argument checks that WebKit's script bindings make (an infinite delay, an invalid easing string, keyframe offsets out of order) are done in the engine, so the timing tests pass. The tests that need promises, events, frames or a script engine's objects (`promise_test`, `animation.finished`, `getAnimations()`) are left out and counted in `left_out_not_literal`.

The conditional rules and media queries area is the reftests of `css/css-conditional/` and `css/mediaqueries/` (the `css-conditional` and `mediaqueries` parsing tests are read like the other modules', and none of them is a literal helper call yet). `css/cssom/` is part of the CSSOM area and has no reftest in the selection. `css/css-variables/` is part of the cascade area.

The generated content area (added 2026-12-22 with the `stylecompose` crate) holds the reftests of `css/css-content/`, `css/css-pseudo/`, `css/css-lists/`, `css/css-display/`, `css/CSS2/generate/` and `css/CSS2/lists/`: the boxes of `::before` and `::after`, counters and quotes, list markers, the other pseudo-elements and the values of `display`, which the style composer builds into the box tree. The web-platform-tests of restyling after a change are script tests and are not in it; the plumbing program `margen_stylecompose_plumbing` checks that ground.

The flex, grid, tables, columns and positioning area (added 2026-12-22 with the second part of `boxlayout`) holds the tests of `css/css-flexbox/`, `css/css-grid/`, `css/css-tables/`, `css/css-multicol/` and `css/css-position/`: the reftests of each layout mode and their parsing and computed-value tests. 2,816 of its 3,190 tests pass in the baseline (flexbox 854 of 931, grid 1,532 of 1,590, columns 246 of 400, positioning 71 of 129, tables 113 of 140). The README's table counts `css/css-position/` under block and inline layout, where its directory falls.

The painting area (added 2026-12-22 with the `paintcompose` crate) holds the reftests of `css/css-backgrounds/`, `css/css-borders/`, `css/css-color/`, `css/css-images/`, `css/css-transforms/`, `css/compositing/` and `css/css-masking/`: backgrounds, borders and their images, shadows, colours, gradients, transforms, blending and masks, as WebKit's own painters draw them. Of its 2,454 tests, 2,248 pass: `css-backgrounds` 464 of 486, `css-borders` 163 of 238, `css-color` 300 of 309, `css-images` 249 of 278, `css-transforms` 697 of 706, `compositing` 40 of 48, `css-masking` 335 of 389. The causes of the rest are groups 126 to 141 of [plans/conformance-gaps.md](plans/conformance-gaps.md). The plumbing program `margen_paintcompose_plumbing` checks the display list the painters record against the engine's own picture.

The SVG area (added 2026-12-22 with the `svg-render` package) holds the reftests of `svg/` and the parsing and computed-value tests of SVG's own properties (`svg/*/parsing/`), SVG files among them. Of its 1,064 tests, 913 pass. What fails, by feature, is in [plans/svgdom.md](plans/svgdom.md#what-does-not-work); the largest groups are features WebKit does not have or has switched off (`link-parameters`, the CSS property `d`).

The failures are the engine's, not the harness's: WebKitGTK 2.54.3 is older than the tests at the pinned WPT revision. The rest of the HTML parsing failures are mostly NULL characters in foreign content (the group of processing instructions, 88 tests, was fixed on 2026-12-22). What is left, grouped by cause and with a brief for each, is in [plans/conformance-gaps.md](plans/conformance-gaps.md).

### LayoutTests, by directory

| Directory | Passed | Total |
|---|---:|---:|
| `css3/background` | 5 | 5 |
| `css3/blending` | 34 | 34 |
| `css3/color` | 5 | 5 |
| `css3/filters` | 52 | 58 |
| `css3/images` | 2 | 4 |
| `css3/masking` | 50 | 52 |
| `css3/text-decoration` | 2 | 2 |
| `fast/backgrounds` | 22 | 24 |
| `fast/block` | 116 | 121 |
| `fast/borders` | 14 | 18 |
| `fast/box-decoration-break` | 3 | 3 |
| `fast/box-shadow` | 17 | 18 |
| `fast/clip` | 3 | 4 |
| `fast/css` | 300 | 335 |
| `fast/css-generated-content` | 9 | 17 |
| `fast/css-grid-layout` | 40 | 41 |
| `fast/flexbox` | 20 | 21 |
| `fast/gradients` | 26 | 27 |
| `fast/images` | 19 | 33 |
| `fast/inline` | 193 | 198 |
| `fast/layers` | 4 | 4 |
| `fast/lists` | 16 | 17 |
| `fast/masking` | 2 | 2 |
| `fast/multicol` | 122 | 137 |
| `fast/replaced` | 1 | 3 |
| `fast/selectors` | 14 | 15 |
| `fast/table` | 73 | 75 |
| `fast/text` | 322 | 405 |
| `fast/transforms` | 4 | 4 |
| `svg` | 410 | 451 |

Many `fast/text` failures are pages about fonts of macOS that no Linux port has. `fast/dynamic` is scanned too, and every reftest in it is left out because it changes the page from a script. The painting directories (`fast/backgrounds` to `fast/transforms` in the list of [tests/layouttests/README.md](../tests/layouttests/README.md), and those under `css3/`, added 2026-12-22 with the `paintcompose` crate) are 297 tests, of which 264 pass; `fast/reflections` is scanned and has no reftest that runs without a script.

## Reftests: which are run and how one is judged

A reftest is a page with a reference page that must look the same (`rel=match`) or different (`rel=mismatch`). [`scripts/reftest-manifest.py`](../scripts/reftest-manifest.py) finds them in the pinned WPT checkout and writes [`tests/reftests/excluded.tsv`](../tests/reftests/excluded.tsv), a row for each one it leaves out and why. [`scripts/run-reftests.py`](../scripts/run-reftests.py) runs the rest through `margen_reftest` (800 by 600 pixels, scripting off, an exact comparison unless the test says `<meta name=fuzzy>`).

**Left out by a rule.** The test or one of its references has a `<script>` element, `reftest-wait`, an iframe, object, embed, video, audio or canvas, a remote URL, or is a print test. The rules read the files, never the results.

**Left out by a list.** Scripting is off, so an inline event handler never runs. A page that only reaches its final state when one runs would be compared in its start state against a reference that shows the final one, and the test would count as an engine failure that the engine cannot fix. The rule for `<script>` does not see those pages, and a rule for every inline handler would also drop reftests that pass without the handler running, so [`tests/reftests/needs-script.tsv`](../tests/reftests/needs-script.tsv) names each page and what its handler does. Two are listed: `css/CSS2/text/letter-spacing-102.xht` (onload sets `letter-spacing` on a span) and `css/selectors/invalidation/any-link-attribute-removal.html` (onload removes the `href` of a link). They are in `excluded.tsv` with the reason `needs-script`. They are left out of the totals, not counted as passes, and the reason is in [STUBS.md](STUBS.md). An entry is added only when the handler decides what the page shows; a test that fails for another reason does not go on the list.

**A pass.** A test passes when every `rel=mismatch` reference differs and at least one `rel=match` reference is equal and, if that reference has references of its own, they hold too. References may loop back: `text-indent-115.xht` matches a reference that matches a second one that matches the first again. Reaching a file that is already on the chain ends the chain there, so a loop passes when every comparison in it passes, and a failing comparison or a mismatch that holds the wrong way inside a loop still fails the test.

**The quick sample.** [`tests/reftests/quick.txt`](../tests/reftests/quick.txt) is a fixed sample. When the manifest is regenerated it keeps the sample and drops only the tests that are no longer selected; `--resample-quick` draws it again.

The runner's judging and the list are tested without the engine or a WPT checkout: `python3 -I tests/reftests/test_run_reftests.py` (chains and loops, on synthetic graphs) and `python3 -I tests/reftests/test_reftest_manifest.py` (the list).

## Web-platform-tests: conformance and coverage

Two numbers say where Margen stands on web-platform-tests (WPT). They answer different questions, so they are reported separately, as the two badges at the top of the [README](../README.md) and in its [per-area table](../README.md#web-platform-tests-results).

**Conformance** is how well the tests Margen runs pass: the enrolled tests that pass, divided by the enrolled tests. An *enrolled* test is one the subset ([tests/wpt/README.md](../tests/wpt/README.md)) runs and lists in [`tests/wpt/baseline.tsv`](../tests/wpt/baseline.tsv): a reftest, or one check inside a testharness.js file (a parsing case, a selector, a property value, a point of a timing model). The count is of these tests, so a file with a thousand checks counts a thousand times. It is measured on the engine, on every pull request and merge. A test that the subset cannot read without a JavaScript engine is not enrolled, and so does not lower conformance; coverage is what shows it.

**Coverage** is how much of WPT the subset takes in: the enrolled test files, divided by the applicable test files. A file counts as enrolled when at least one of its tests is. The *applicable* files are the tests of WPT in the directories that Margen implements, or will implement in the first goal and painting. Conformance can be raised by fixing the engine, and coverage by enrolling more tests; a run that passes everything it has still has a low coverage when it has little.

The units differ, deliberately. WPT does not say how many checks a testharness.js file makes until the file runs, and Margen runs no JavaScript, so the applicable total can only be counted in files, as WPT's own manifest counts tests. Coverage therefore counts files on both sides. Two things follow, and the table shows both counts so that neither hides: a file with many tests (the html5lib page has 1,941 enrolled tests) counts once, so a row can have high conformance and a coverage near zero; and a file the subset enrolls only in part counts as enrolled whole.

### The scope

[`tests/wpt/scope.tsv`](../tests/wpt/scope.tsv) lists the directories of WPT, every top-level one and the subdirectories whose status differs from their parent's, each with a status and a reason that follows from a decision in [DECISIONS.md](DECISIONS.md):

| Status | Meaning | Counted in coverage |
|---|---|---|
| `in` | Margen implements it, or will in the first goal and painting: HTML parsing and rendering, the DOM, CSS, SVG, web animations, selection, events and observers, and what the bindings expose | Yes. The file also names the README row the directory's tests are counted under |
| `later` | Not decided, or held for the owner: the browsing hooks, the loader's policies (CORS, CSP), scrolling, editing and focus, paged media, accessibility | No, until it is decided and moved to `in` |
| `out` | Margen will not do it: the JavaScript language, media, WebGL, WebGPU, WebRTC, service workers, the network stack, device hardware; or the directory holds only support files | No |

A directory that moves from `later` to `in` lowers coverage on the day it moves, because the applicable total grows. That is the point of the number.

### What counts as one test

[`scripts/verify/wpt-scope.py`](../scripts/verify/wpt-scope.py) counts the tests in the `in` directories of the pinned checkout (the revision in [`tests/reftests/WPT_REV`](../tests/reftests/WPT_REV)) by the rule WPT's manifest uses, one test per file:

- a reference test: an `.html`, `.htm`, `.xhtml`, `.xht` or `.svg` file with a `<link rel=match>` or `<link rel=mismatch>`;
- a testharness.js test: such a file that loads `testharness.js`, and a `.any.js` or `.window.js` file;
- a crash test: a file in a `crashtests` directory, or named `*-crash.*`.

Not counted: manual tests (`*-manual.*`), visual tests with no automatic result, reference files, and everything in a directory named `resources`, `support`, `reference`, `references` or `tools`. A file counts once: WPT's manifest also makes one test of each `<meta name=variant>` and of each global a `.any.js` file runs in, and these are not multiplied, because the subset enrolls a file and not its variants. A `.any.js` file counts as its window variant, as Margen has no workers; one that names only other globals (`// META: global=worker`) is not counted. A test the subset enrolls from a data file (the html5lib `.dat` files) counts as the page that runs it, `html/syntax/parsing/html5lib_url.html`.

The counts per directory are in `scope.tsv`, so the README and its check need no checkout of WPT. After a change of the pinned revision or of the scope, refresh them:

```bash
scripts/verify/fetch-suites.sh                        # the pinned checkout, in third_party/wpt
scripts/verify/wpt-scope.py --fetch                   # adds the other directories that are in scope (some GB)
scripts/verify/wpt-scope.py --write                   # recounts and updates scope.tsv
scripts/verify/wpt-scope.py --check                   # exits 1 if scope.tsv differs from the checkout
scripts/verify/wpt-readme.py --baseline --write       # updates the README's badges and table
```

### Keeping the README right

The engine workflow writes the README's numbers from a run's `areas.json` and `results.tsv` after each merge to `main`. The [Checks workflow](../.github/workflows/checks.yml) checks, without an engine, that they have not gone stale, with `scripts/verify/wpt-readme.py --check-committed`. It reads the README's table and fails when:

- a row's applicable count differs from `scope.tsv`, or a row is missing or extra;
- a row has fewer enrolled tests, passing tests or enrolled files than `tests/wpt/baseline.tsv` has (the baseline is newer than the README);
- a percentage does not follow from its counts, the total row is not the sum of the rows, or a badge differs from the total row;
- the revision the README names is not the pinned one.

A README that is higher than the baseline is not stale: a run that gained passes does not change the baseline until `scripts/margen-engine --update-baselines` is run and committed. The same step, `scripts/verify/wpt-scope.py --lint`, checks the format of `scope.tsv` and that every test in the baseline lies in an `in` directory. When a pull request changes the baseline, run `scripts/verify/wpt-readme.py --baseline --write` in it, so that the check passes.

## Baselines and regressions

Each suite has a baseline in the repository, and a run fails when a test of the baseline stops passing:

| Suite | Baseline | What a regression is |
|---|---|---|
| Feature tests | `tests/golden/features-pass.txt` | A listed test fails |
| Web-platform-tests subset | `tests/wpt/baseline.tsv`, every test with its status | A test listed as `PASS` does not pass, or a listed test is missing from the run |
| LayoutTests reftests | `tests/layouttests/pass.txt`, the passing tests | A listed test does not pass |
| LayoutTests render tree dumps | `tests/layouttests/dumps/pass.txt`, the exact tests, and `same-tree.txt`, those with the same tree only | A listed test is not exact, or has lost its tree |

A test that newly passes is reported but does not fail the run. To record it, run `scripts/margen-engine --update-baselines`, which copies the run's baselines into the checkout, and commit them with the change that made the test pass. It refuses to write the web-platform-tests baseline from a run with regressions, and the LayoutTests list only grows. The baselines of the render tree dumps are not copied by it: [`layouttest_dumps.py --accept`](../tests/layouttests/dumps/README.md#accepting-new-results) adds a run's results to them. A regression is fixed, not accepted. If one is expected (a deliberate change of behaviour), record why in [KNOWN-ISSUES.md](KNOWN-ISSUES.md) and change the line by hand in the same commit.

The reference tests do not depend on the fonts installed: the runners use Margen's bundled fonts, a few more faces in the repository and the fonts of each suite ([tests/fonts/README.md](../tests/fonts/README.md#whole-engine-reference-tests)). The render tree dumps use only the fonts of WebKit's own test runner, with which their expected results were made. The feature tests still use the fonts of the CI image.

## Running it yourself

`scripts/margen-engine` runs the same job from a checkout. It needs the Depot CLI, a Depot token and a Depot project (`DEPOT_TOKEN`, `DEPOT_PROJECT`), and writes the results to `build/.margen-engine/result/`.

```bash
scripts/margen-engine                              # every step, as CI runs it
scripts/margen-engine --steps build,plumbing       # some steps only
scripts/margen-engine --exec 'gdb -batch -ex run -ex bt $B/bin/margen_g5_plumbing'   # debug one program on the builder
scripts/margen-engine --update-baselines           # also copy the new baselines into the checkout
```

| Result file | What it holds |
|---|---|
| `summary.txt` | One line per step, then `result: PASS` or `FAIL` |
| `build.log`, `build-errors.txt` | The build, and its errors only |
| `plumbing.tsv`, `plumbing/<program>.log` | Each plumbing program's exit status, time and output |
| `features.log` | The feature tests |
| `wpt/` | `results.tsv` (test, area, status), `details.tsv` (what failed), `areas.json` (the per-area counts the README is made from), `compare.txt` (against the baseline) |
| `layouttests/` | `results.tsv` (test, status, comparison details), `pass.txt`, `summary.txt`; `dumps/` holds the render tree dump tests: `summary.txt` (the numbers, and what fails grouped by cause), `differences.diff`, `results.tsv`, `actual.tsv` |

With a whole-engine build of your own, the suites also run locally: `scripts/verify/fetch-suites.sh` fetches the test suites at their pinned revisions into `third_party/`, then `BUILD_DIR=<build tree> scripts/verify/wpt.py --out <dir>` or `scripts/verify/layouttests.py`.
