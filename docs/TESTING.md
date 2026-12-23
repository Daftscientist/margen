# Testing

How Margen is tested, what runs on a pull request, and where the results stand. For writing and running a single crate's tests, see [CONTRIBUTING.md](../CONTRIBUTING.md#checks); for the test files themselves, [tests/README.md](../tests/README.md).

## What runs, and when

| Check | Runs on | What it checks |
|---|---|---|
| [Checks workflow](../.github/workflows/checks.yml) | Every push and pull request, on GitHub's runners | Every file has one owner, Markdown links resolve, the Cargo workspace matches its lock file, the checking tools pass their self-tests, the README's web-platform-tests numbers and replay table match the result files |
| Crate tests, [`scripts/margen-build`](../scripts/margen-build) | By hand, on Depot or GitHub Actions ([BUILDING.md](BUILDING.md)) | Each crate builds on its own and passes its Rust tests |
| [Engine workflow](../.github/workflows/engine.yml), [`scripts/margen-engine`](../scripts/margen-engine) | Every pull request to `main`, every push to `main`, on GitHub's runners. From a checkout, on Depot or GitHub Actions | The whole engine: built, linked and tested end to end, as described below |
| Script tests, [`margen-wpt-bun`](../scripts/verify/wpt-bun/margen-wpt-bun) | Every pull request to `main`, every push to `main`, on GitHub's runners, as jobs of the [engine workflow](../.github/workflows/engine.yml). From a checkout, on Depot | The web-platform-tests that are scripts, run under Bun on the engine, and their calls replayed in Python, Rust, C and C++ ([below](#one-test-suite-five-languages)) |
| [Examples workflow](../.github/workflows/examples.yml) | Every pull request, every push to `main`, on GitHub's runners | Every example in Rust, C, C++, Python and Bun runs against the engine, and prints what the documents show |
| [Security workflow](../.github/workflows/security.yml) | Every night and by hand, on GitHub's runners; a short form on pull requests that change the fuzzers or their tools | The crates' tests under AddressSanitizer and UndefinedBehaviorSanitizer, and the fuzzers ([FUZZING.md](FUZZING.md#on-github-the-security-workflow)) |
| [Release workflow](../.github/workflows/release.yml) | By hand, as a rehearsal that publishes nothing, and on a version tag | Every package of a release is built, installed in a clean image and run through the conformance suite ([DISTRIBUTION.md](DISTRIBUTION.md#rehearsing-a-release)) |

The engine workflow with its script tests, and the bindings workflow's engine job, build C++ on GitHub's own runners, because the repository has no Depot credentials ([BUILDING.md](BUILDING.md#the-engine-workflow)). So do the examples, the fuzzers and the sanitizer runs, which need no secret either. Only the size measurements build on Depot and do not run on GitHub; [`scripts/size-report.py`](../scripts/size-report.py) runs them by hand.

## The engine job

The crates hold the engine's C++ (each file in the one crate that owns it, the rest still in `webkit/`). The engine job puts it back together as one tree (as [`scripts/margen-vendor`](../scripts/margen-vendor) does), configures it with [`scripts/configure.sh`](../scripts/configure.sh) and builds it with CMake and Ninja in the image of [`.depot/engine.Dockerfile`](../.depot/engine.Dockerfile). A Depot builder keeps the build tree and the compiler cache; a GitHub runner starts without a build tree and gets the compiler cache back. Either way only what changed is compiled again. Then it runs, in order:

| Step | What it runs | Passes when |
|---|---|---|
| `build` | The test programs (`margen_smoke`, `margen_render`, `margen_reftest`, `margen_snapshot`, `margen_features`, `margen_wpt`, `margen_treedump`) and every plumbing program (`margen_*_plumbing`, `margen_g4_p7_theme`), built and linked | Everything compiles and links |
| `plumbing` | Each plumbing program. They check how the split pieces are wired together, for example that each renderer's layout and paint operations go through its stage families and that the stages attach and detach in the right order | Every program exits 0 |
| `features` | [`scripts/run-features.sh`](../scripts/run-features.sh): the feature tests F01 to F29 (images, SVG, forms, scrolling, selection and more) | Every test in `tests/golden/features-pass.txt` passes |
| `wpt` | [`scripts/verify/wpt.py`](../scripts/verify/wpt.py): the web-platform-tests subset ([tests/wpt/README.md](../tests/wpt/README.md)) | No test listed as passing in `tests/wpt/baseline.tsv` fails. The script tests run in [jobs of their own](#one-test-suite-five-languages) |
| `layouttests` | [`scripts/verify/layouttests.py`](../scripts/verify/layouttests.py): WebKit LayoutTests: the reftests, compared by pixels ([tests/layouttests/README.md](../tests/layouttests/README.md)), then the render tree dump tests, compared as text ([tests/layouttests/dumps/README.md](../tests/layouttests/dumps/README.md)) | No test in `tests/layouttests/pass.txt` or in the two baselines of `tests/layouttests/dumps/` fails, and every dump test gives a dump |

A failed step fails the job; the steps after a failed build are skipped. Results are kept as the workflow's `engine-results` artifact and summarized on the workflow run's page. After a merge to `main`, the workflow writes the two web-platform-tests metrics, [conformance and coverage](#web-platform-tests-conformance-and-coverage), into the [README](../README.md#web-platform-tests-results) ([`scripts/verify/wpt-readme.py`](../scripts/verify/wpt-readme.py)) and commits them.

### On every pull request, not nightly

The job is fast enough for every pull request. [BUILDING.md](BUILDING.md#times) has its times on GitHub's runners, where a pull request runs it. On Depot's 64-core builder, compiling the whole engine from an empty cache takes about 4 minutes. A typical pull request recompiles a few hundred files: the run measured on 2026-12-21 rebuilt 149 targets in 53 seconds and finished every step in 95 seconds. A run that changes nothing takes about 40 seconds. The LayoutTests take about 6 seconds: 2 for the reftests, 2 for the render tree dumps, 2 for the test of their runner. The web-platform-tests subset is the longest test step: 92 to 132 seconds in three runs on GitHub's runners on 2026-12-23, 46 seconds before the tests of that day joined.

## Results

Measured on 2026-12-22 by the engine job (the web-platform-tests on 2026-12-23), except the script tests, which run on `libmargen` in jobs of their own ([`margen-wpt-bun`](../scripts/verify/wpt-bun/margen-wpt-bun) from a checkout). The web-platform-tests figures are the README's. The engine workflow rewrites the engine tests' there after every merge. The other rows are from the same run, with the [test fonts](../tests/fonts/README.md#whole-engine-reference-tests).

| Step | Result |
|---|---|
| Build | The whole engine and its 23 programs build and link |
| Plumbing | 17 of 17 programs pass |
| Feature tests | 29 of 29 pass |
| Web-platform-tests, engine tests | 31,711 of 35,268 pass (89.9%). It was 96.2% before 12,448 harder tests joined on 2026-12-23 ([why](#which-engine-tests-are-enrolled)) |
| Web-platform-tests, script tests under Bun | 206,498 of 322,804 pass (64.0%). A result of its own, [not added to the other](#web-platform-tests-conformance-and-coverage) |
| Web-platform-tests, coverage | 32,525 of 41,488 applicable test files are enrolled (78.4%): 22,934 by the engine tests, and 9,591 more by the script tests |
| LayoutTests reftests | 1,902 of 2,133 tests pass (89.2%) |
| LayoutTests render tree dumps | 1,990 of 2,070 tests are exact (96.1%). 64 more have the same tree with a different position, size or line of text, which is not a pass, and 16 fail |

### Web-platform-tests subset, by area

The [README's table](../README.md#web-platform-tests-results) is the current one, rewritten after every merge: it groups the subset's tests by the directory of web-platform-tests they are in, so that conformance and coverage describe the same part of the suite. This section says what the tests are about, by subject, and why some fail. The subjects are those of [tests/wpt/README.md](../tests/wpt/README.md#what-is-in-it) and are not the README's rows: a row can hold several subjects, and a subject's directories can be in several rows. No counts are given here, because they would be out of date after the next merge: [`tests/wpt/baseline.tsv`](../tests/wpt/baseline.tsv) has the result of every test.

The animations area covers `css/css-animations/`, `css/css-transitions/` and `web-animations/`: the parsing and computed-value tests and the reftests of the two CSS modules, and the web-animations tests that are plain `test()` calls (the interpolation, addition and accumulation of every property, the timing and effect interfaces, the timing model). Most of them are the animation-types tests, which animate every property. Their failures are properties or values the engine does not support yet or supports only in part (for example `mask`, `initial-letter`). The argument checks that WebKit's script bindings make (an infinite delay, an invalid easing string, keyframe offsets out of order) are done in the engine, so the timing tests pass. The tests that need promises, events, frames or a script engine's objects (`promise_test`, `animation.finished`, `getAnimations()`) are left out and counted in `left_out_not_literal`.

The conditional rules and media queries area is the reftests of `css/css-conditional/` and `css/mediaqueries/` (the `css-conditional` and `mediaqueries` parsing tests are read like the other modules', and none of them is a literal helper call yet). `css/css-variables/` is part of the cascade area.

The generated content area (added 2026-12-22 with the `stylecompose` crate) holds the reftests of `css/css-content/`, `css/css-pseudo/`, `css/css-lists/`, `css/css-display/`, `css/CSS2/generated-content/` and `css/CSS2/lists/`: the boxes of `::before` and `::after`, counters and quotes, list markers, the other pseudo-elements and the values of `display`, which the style composer builds into the box tree. The web-platform-tests of restyling after a change are script tests and are not in it; the plumbing program `margen_stylecompose_plumbing` checks that ground.

The flex, grid, tables, columns and positioning area (added 2026-12-22 with the second part of `boxlayout`) holds the tests of `css/css-flexbox/`, `css/css-grid/`, `css/css-tables/`, `css/css-multicol/` and `css/css-position/`: the reftests of each layout mode and their parsing and computed-value tests. The README's table counts `css/css-position/` under block and inline layout, where its directory falls.

The painting area (added 2026-12-22 with the `paintcompose` crate) holds the reftests of `css/css-backgrounds/`, `css/css-borders/`, `css/css-color/`, `css/css-images/`, `css/css-transforms/`, `css/compositing/` and `css/css-masking/`: backgrounds, borders and their images, shadows, colours, gradients, transforms, blending and masks, as WebKit's own painters draw them. What still fails, by cause, is groups 126 to 141 of [plans/conformance-gaps.md](plans/conformance-gaps.md). The plumbing program `margen_paintcompose_plumbing` checks the display list the painters record against the engine's own picture.

The SVG area (added 2026-12-22 with the `svg-render` package) holds the reftests of `svg/` and the parsing and computed-value tests of SVG's own properties (`svg/*/parsing/`), SVG files among them. What fails, by feature, is in [plans/svgdom.md](plans/svgdom.md#what-does-not-work); the largest groups are features WebKit does not have or has switched off (`link-parameters`, the CSS property `d`).

Most failures are the engine's: WebKitGTK 2.54.3 is older than the tests at the pinned WPT revision, and some features are missing. A few are not. The test program reads every page as UTF-8, which fails the ten pages in other encodings, the only HTML parsing tests that still fail ([group 176](plans/gaps/wpt-runner-page-encoding.md)). It stops when an address names a directory ([group 221](plans/gaps/wpt-runner-directory-address.md)). And the test fonts have no face of their own for some generic families and languages ([group 181](plans/gaps/css-fonts-generic-and-language.md)). The failures are grouped by cause, with a brief for each group, in two lists: [plans/conformance-gaps.md](plans/conformance-gaps.md), and [plans/wpt-coverage.md](plans/wpt-coverage.md) for the tests that joined on 2026-12-23 (from group 170 on).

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
| `fast/css` | 301 | 335 |
| `fast/css-generated-content` | 9 | 17 |
| `fast/css-grid-layout` | 40 | 41 |
| `fast/flexbox` | 20 | 21 |
| `fast/gradients` | 26 | 27 |
| `fast/images` | 19 | 33 |
| `fast/inline` | 194 | 198 |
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

**Which directories.** The script names the directories it scans: 39 modules of `css/`, `html/rendering/`, `svg/` and `web-animations/`. Since 2026-12-22 [`scripts/fetch-wpt.sh`](../scripts/fetch-wpt.sh) also fetches every other directory in the [scope](#the-scope), 35 of them in `css/`, for the script tests that run under Bun. Their reftests are not in the full tier, which would otherwise have grown without anyone deciding so. The list includes `css-borders` and `compositing` (286 reftests), which the engine job's painting area already ran and `fetch-suites.sh` fetched; with a checkout made by `fetch-wpt.sh` alone they are new to the full tier. A directory joins by being added to the script's list, with its rows of `excluded.tsv`. This list is for the full tier, which is run by hand. The engine job's subset uses the same rules on every directory in scope ([below](#which-engine-tests-are-enrolled)).

**The quick sample.** [`tests/reftests/quick.txt`](../tests/reftests/quick.txt) is a fixed sample. When the manifest is regenerated it keeps the sample and drops only the tests that are no longer selected; `--resample-quick` draws it again.

The runner's judging and the list are tested without the engine or a WPT checkout: `python3 -I tests/reftests/test_run_reftests.py` (chains and loops, on synthetic graphs) and `python3 -I tests/reftests/test_reftest_manifest.py` (the list).

## Web-platform-tests: conformance and coverage

Three numbers say where Margen stands on web-platform-tests (WPT). They answer different questions, so they are reported separately, as three badges at the top of the [README](../README.md) and in its [per-area table](../README.md#web-platform-tests-results).

Two are results. An *enrolled* test is one Margen runs and has an expected result for: a reftest, or one check inside a testharness.js file. The count is of these tests, so a file with a thousand checks counts a thousand times.

| | Conformance: the engine tests | The script tests |
|---|---|---|
| What they are | Reftests, and testharness.js tests of parsing, computed values, selectors and timing whose data is read without running a script | Every other testharness.js page of the scope that runs in Margen's window, as written, under Bun |
| What they run on | The whole engine, with layout and painting | `libmargen`, through the C interface that all languages use. The pages' window runs the `Style` engine only, without layout, and has no running animations yet |
| What the result says | How much of the CSS, HTML and SVG that Margen implements renders and computes as the tests expect | How much of the web API works for a program that uses Margen today |
| Result | 21,595 of 22,821 (94.6%) | 206,498 of 322,804 (64.0%) |
| Expected results | [`tests/wpt/baseline.tsv`](../tests/wpt/baseline.tsv) | [`tests/wpt/script/`](../tests/wpt/script) |
| Run by | [The engine job](#the-engine-job) | [Jobs of their own](#one-test-suite-five-languages) |

**The two are never added together.** There are about 14 times as many script tests, and they run on a smaller build. A sum would mostly say how far the `Window` has got, and would hide a change in the engine. Why script tests fail is [counted below](#running-a-page-under-bun). A page that cannot run at all in Margen's window is not enrolled, and so does not lower the result; coverage is what shows it.

**Coverage** is how much of WPT Margen runs: the enrolled test files, divided by the applicable test files. It is one figure for both kinds of test: a file counts once, when at least one of its tests is enrolled in either. The *applicable* files are the tests of WPT in the directories that Margen implements, or will implement in the first goal and painting. The results can be raised by fixing the engine or by letting the `Window` reach more of it, and coverage by enrolling more tests; a run that passes everything it has still has a low coverage when it has little.

The units differ, deliberately. WPT does not say how many checks a testharness.js file makes until the file runs, and not every applicable file runs in Margen's window yet, so the applicable total can only be counted in files, as WPT's own manifest counts tests. Coverage therefore counts files on both sides. Two things follow, and the table shows both counts so that neither hides: a file with many tests (the html5lib page has 1,941 enrolled tests) counts once, so a row can have high conformance and a coverage near zero; and a file the subset enrolls only in part counts as enrolled whole.

### The scope

[`tests/wpt/scope.tsv`](../tests/wpt/scope.tsv) lists the directories of WPT, every top-level one and the subdirectories whose status differs from their parent's, each with a status and a reason that follows from a decision in [DECISIONS.md](DECISIONS.md):

| Status | Meaning | Counted in coverage |
|---|---|---|
| `in` | Margen implements it, or will in the first goal and painting: HTML parsing and rendering, the DOM, CSS, SVG, web animations, selection, events and observers, and what the bindings expose | Yes. The file also names the README row the directory's tests are counted under |
| `later` | Not decided, or held for the owner: the browsing hooks, the loader's policies (CORS, CSP), scrolling, editing and focus, paged media, accessibility | No, until it is decided and moved to `in` |
| `out` | Margen will not do it: the JavaScript language, media, WebGL, WebGPU, WebRTC, service workers, the network stack, device hardware; or the directory holds only support files | No |

A directory that moves from `later` to `in` lowers coverage on the day it moves, because the applicable total grows. That is the point of the number.

### Which engine tests are enrolled

[`scripts/verify/wpt.py`](../scripts/verify/wpt.py) takes the engine tests from the directories marked `in`. It never looks at a result to choose one:

- **Reference tests:** every one, except those a rule leaves out. The rules are those of [`scripts/reftest-manifest.py`](#reftests-which-are-run-and-how-one-is-judged) (a script, a frame, media, a canvas, another host, a printed page) and one more: a page that WPT's own server has to fill in. A page whose event handler decides what it shows is left out by name, in [`tests/wpt/needs-script.tsv`](../tests/wpt/needs-script.tsv) or the full tier's list. One page is kept by name although the server fills in an address in it, `svg/embedded/image-embedding-nested-http-url.sub.html`: it tests that the address is not loaded, so the result is the same without the server (`SERVER_FILLED_ENROLLED` in `wpt.py`).
- **Crash tests:** every one without a script, by the same rules. The page is loaded, laid out and painted, and passes when the program does not stop. Twenty pages share a process. When a process stops, its pages run again one by one, so only the page at fault fails.
- **Tests whose data can be read without a script:** [`wpt_cases.py`](../scripts/verify/wpt_cases.py) reads them, as [tests/wpt/README.md](../tests/wpt/README.md#how-the-other-tests-run-without-javascript) describes.

Until 2026-12-23 the reference tests came from a list of directories, added one by one as Margen worked on them. The list made conformance look better than it was, because the directories with whole features missing were not on it. Taking every directory in scope added 12,448 tests. Coverage rose from 48.4% to 78.4%, and conformance fell from 96.2% to 89.9%. No test that passed before fails. [plans/wpt-coverage.md](plans/wpt-coverage.md) groups the new failures by cause.

[`tests/wpt/left-out.tsv`](../tests/wpt/left-out.tsv) says for every directory how many applicable tests are not enrolled and why. After a change of the scope, the rules or the pinned revision, write it again (it needs the checkout and no engine):

```bash
scripts/verify/wpt.py --write-left-out
```

### What counts as one test

[`scripts/verify/wpt-scope.py`](../scripts/verify/wpt-scope.py) counts the tests in the `in` directories of the pinned checkout (the revision in [`tests/reftests/WPT_REV`](../tests/reftests/WPT_REV)) by the rule WPT's manifest uses, one test per file:

- a reference test: an `.html`, `.htm`, `.xhtml`, `.xht` or `.svg` file with a `<link rel=match>` or `<link rel=mismatch>`, with or without a namespace prefix (`<h:link rel="match">`, as SVG files write it);
- a testharness.js test: such a file that loads `testharness.js`, and a `.any.js` or `.window.js` file;
- a crash test: a file in a `crashtests` directory, or named `*-crash.*`.

Not counted: manual tests (`*-manual.*`), visual tests with no automatic result, reference files, and everything in a directory named `resources`, `support`, `reference`, `references` or `tools`. A file counts once: WPT's manifest also makes one test of each `<meta name=variant>` and of each global a `.any.js` file runs in, and these are not multiplied, because the subset enrolls a file and not its variants. A `.any.js` file counts as its window variant, as Margen has no workers; one that names only other globals (`// META: global=worker`) is not counted. A test the subset enrolls from a data file (the html5lib `.dat` files) counts as the page that runs it, `html/syntax/parsing/html5lib_url.html`.

The counts per directory are in `scope.tsv`, so the README and its check need no checkout of WPT. After a change of the pinned revision or of the scope, refresh them:

```bash
scripts/verify/fetch-suites.sh                        # the pinned checkout, in third_party/wpt
scripts/verify/wpt-scope.py --fetch                   # adds the other directories that are in scope
scripts/verify/wpt-scope.py --write                   # recounts and updates scope.tsv
scripts/verify/wpt-scope.py --check                   # exits 1 if scope.tsv differs from the checkout
scripts/verify/wpt-readme.py --baseline --write       # updates the README's badges and table
```

### Keeping the README right

The engine workflow writes the engine tests' numbers into the README from a run's `areas.json` and `results.tsv` after each merge to `main`, unless `main` has moved on to newer engine or test changes, whose own run then writes them. The script tests' numbers come from the repository: `tests/wpt/script/`, which the script test jobs check, and `tests/wpt/script-causes.tsv`. The [Checks workflow](../.github/workflows/checks.yml) checks, without an engine, that they have not gone stale, with `scripts/verify/wpt-readme.py --check-committed`. It reads the README's table and fails when:

- a row's applicable count differs from `scope.tsv`, or a row is missing or extra;
- a row has fewer engine tests, passing engine tests or enrolled files than the expected results have (they are newer than the README);
- a row's script tests are not those of `tests/wpt/script/`, or `script-causes.tsv` does not account for every one that does not pass;
- a percentage does not follow from its counts, the total row is not the sum of the rows, or a badge or the text above the table differs from the total row;
- the revision the README names is not the pinned one.

A README that is higher than the baseline is not stale: a run that gained passes does not change the baseline until `scripts/margen-engine --update-baselines` is run and committed. The same step, `scripts/verify/wpt-scope.py --lint`, checks the format of `scope.tsv` and that every enrolled test lies in an `in` directory. When a pull request changes the expected results, run `scripts/verify/wpt-readme.py --baseline --write` in it, so that the check passes.

## One test suite, five languages

Most of web-platform-tests is scripts: pages that load `testharness.js` and check the platform from JavaScript. Margen has no JavaScript engine of its own, and its API is offered in five languages. So those pages are used twice. They **run once**, as written, in [Bun](https://bun.sh) on Margen's window and document, which tests the engine. Then the calls they made are **replayed** through the Python, Rust, C and C++ APIs, which tests the bindings: each language must get what the page got.

```bash
scripts/verify/wpt-bun/margen-wpt-bun                          # everything: every page, then every replay
scripts/verify/wpt-bun/margen-wpt-bun --pages dom/nodes/Node-cloneNode.html     # one page, or several with commas
scripts/verify/wpt-bun/margen-wpt-bun --keep                   # also bring back the library and every trace
scripts/verify/wpt-bun/margen-wpt-bun --update-baseline        # also bring back new expected results (tests/wpt/README.md)
```

That command builds on [Depot](BUILDING.md#depot), also when `MARGEN_BUILDER` is not set. It builds `libmargen.so` from the crates, not the whole engine, and takes about 7 to 9 minutes with a warm cache. It fails when a test that passed does not, when a listed test or page is missing, or when a language differs from Bun.

**On GitHub** the [engine workflow](../.github/workflows/engine.yml) runs the same steps ([`ci.sh`](../scripts/verify/wpt-bun/ci.sh), [`job.sh`](../scripts/verify/wpt-bun/job.sh)) on every pull request to `main` and every push to `main`, on GitHub's own runners and without any secret. A runner has 4 cores where the Depot builder has 64, so the work is divided. One job builds the library and the replayers, with the compiler's output kept in the GitHub Actions cache. Six jobs side by side each run and replay every sixth page. A last job, [`combine.py`](../scripts/verify/wpt-bun/combine.py), checks that no part, page or language is missing and compares the whole with the expected results. To run it on a branch that has no pull request: `gh workflow run engine.yml --ref BRANCH`. `MARGEN_BUILDER=gha` does not start it from a checkout, as it does for `margen-build` and `margen-engine`: the command says so and stops.

The engine job has no Bun. It says that it does not check the script tests, and compares the engine tests only.

### Running a page under Bun

[`run.py`](../scripts/verify/wpt-bun/run.py) takes every testharness.js page of the directories that [`scope.tsv`](../tests/wpt/scope.tsv) marks `in`, except those the subset already reads without running them, and those WPT's own server must fill in (`.sub.` files). Each page runs in its own Bun process:

- [`gen.py`](../scripts/verify/wpt-bun/gen.py) reads libmargen's C headers and writes a table of the whole C interface, and small C functions that Bun can call. [`runtime.js`](../scripts/verify/wpt-bun/runtime.js) builds the web API's classes from that table: `Element`, `Range`, `CSSStyleSheet` and the others, with the prototypes, conversions and exceptions WebIDL gives them. This layer exists for the tests. It is not the `margen` package for Bun, whose classes still cover [a sample of the API](STUBS.md#bindings-on-the-real-engine-2026-12-22).
- [`page.js`](../scripts/verify/wpt-bun/page.js) parses the page in a Margen `Window`, makes that window and its document the globals of the page's scripts, and runs `testharness.js` and the page's own scripts in document order. Timers, `requestAnimationFrame` and the harness's timeout use a virtual clock, so a page that waits a second does not take one.
- The harness reports each test's result, and each becomes a case of the [expected results](../tests/wpt/README.md#the-expected-results-of-the-script-tests).

**Which pages are enrolled.** A page is enrolled when it tested Margen. Two kinds of page did not:

- **No test came to a result**, `PASS` or `FAIL`. The page needs something the window does not have before its first test (`customElements`, for example), or waits for a mouse.
- **The engine was not under test.** The page's scripts never called it, so JavaScript alone gave the answers: whether a name exists, or what a class of Bun's does. Or the page is about something that Bun or the test layer supplies in place of the engine: `AbortController` and `AbortSignal` (`dom/abort/`), which `testharness.js` needs and which the C interface has only in part, and `document.fonts` (`css/css-font-loading/`), a stand-in with nothing to load.

Such a page counts neither as passing, nor as failing, nor as covered. The run lists those pages, with the reason for each, in `wpt/bun-not-run.tsv`.

In the run of 2026-12-22, 12,037 pages were run and 9,591 enrolled, with 322,804 cases, of which 206,498 pass. Of the other pages, 1,760 came to no result and 686 did not test the engine. The run sorts the 116,306 cases that do not pass by their messages, into groups that say what is missing (`wpt/bun-causes.tsv`, kept in [`tests/wpt/script-causes.tsv`](../tests/wpt/script-causes.tsv)):

| Why cases do not pass | Cases | Share | Pages |
|---|---:|---:|---:|
| Animations and transitions do not run in the window | 46,217 | 39.7% | 958 |
| The window has no layout, so no positions and sizes | 21,633 | 18.6% | 2,169 |
| The engine gave another answer than the test expects | 21,313 | 18.3% | 2,381 |
| An interface or member is not in the C interface yet | 20,885 | 18.0% | 1,687 |
| Timed out, or never started because an earlier test did not end | 3,519 | 3.0% | 201 |
| Needs a document in a frame or another window | 1,356 | 1.2% | 61 |
| Switched off by a setting of the engine | 1,083 | 0.9% | 62 |
| The page itself ended with an error or ran out of time | 300 | 0.3% | 300 |

Running animations are a part of the engine that the `Window` of `libmargen` does not reach yet. Layout it does reach, with the `Layout` engine in its list, but the script tests still run with `Style` only ([STUBS.md](STUBS.md#the-layout-engine-on-the-window-2026-12-22)). The whole engine has both, and the engine job's reftests measure them there. In the group of missing interfaces, four stop almost a third of the tests: `getSelection()`, `customElements`, `DOMParser` and `matchMedia()`. The groups follow the tests' messages. They do not say which of the missing parts Margen will add and which it leaves out for good, and that is not measured. The tests where the engine gave another answer are the place to look for faults, of the engine and of the test layer.

### The trace

While a page runs, every step is written down, one JSON line each, with one of three tags:

| Tag | What it is | In a replay |
|---|---|---|
| `engine` | A call into the C interface: the function, its arguments as the C function received them (after JavaScript's conversions), the result, and the error if there was one | Translated into the language's own call, and compared |
| `callback` | A call of a function the page gave the engine, with its arguments: an event listener or a node filter, which the engine calls, or a mutation observer's callback, which the page's event loop calls (see below) | The replay registers a callback of its own in that language. It must be called at the same point with the same arguments; then the page's steps inside it are replayed |
| `js-only` | What only JavaScript has: `instanceof`, prototype chains, listing and describing properties, converting a value of the wrong type | Never translated. Counted as skipped |

Objects are numbered in the order the page first saw them, so the trace says when two calls gave the same node.

**Mutation observers.** The engine queues an observer's records, but delivering them is the work of an event loop, and Margen's is the host's: the C interface has no call for it yet. Under Bun the test layer does that work after each script, timer and promise reaction: it takes the records (`takeRecords()`) and calls the page's callback with them. A replay does the same with the language's own objects. It takes the records through the language's API, compares them with the trace, and calls the callback it registered with them and the observer. So the records, their order and what the page did with them are checked in each language. That the engine can call the registered function is not, because it never does.

**Promise reactions** are not callbacks here. The C interface has no promises, and those of a page are JavaScript's own. What a reaction calls in the engine is in the trace at the point it happened, and is replayed like any other step.

### The replay

[`replay.py`](../scripts/verify/wpt-bun/replay.py) sends the trace to one small program per language ([Python](../bindings/python/tests/replay/replay.py), [Rust](../bindings/rust/tests/replay/), [C](../bindings/c/tests/replay/replay.c), [C++](../bindings/cpp/tests/replay/replay.cpp)), step by step, and compares each answer with the trace. The programs use the API a user of that language has: `element.set_attribute(name, value)` in Python, `element.set_attribute(name, value)?` in Rust, the class's method in C++. For C, the C interface is the public API. The tables of calls for Rust, C and C++ are written by [`replaygen.py`](../scripts/verify/wpt-bun/replaygen.py) from the same headers the languages are used through.

What must be the same:

- **Results.** Strings exactly, whatever characters are in them. Numbers exactly, with NaN, the infinities and -0. Null as the language's none (`None`, `Option`, `std::optional`, `NULL`). Sequences item by item.
- **Errors.** The same `DOMException` name, raised as the language raises errors.
- **Identity.** A node that comes back a second time is the same object in the language, and two different nodes never are. In Python the wrappers' own equality and hash decide that, and in C the address, which is the C interface's rule. In Rust and C++ objects are found by address, and `==` must agree: equal to the object kept from before, and not equal to the last other one.
- **Callbacks.** The same calls, in the same order, with the same arguments.

A step the language's API does not have cannot be made. If it might have changed the document, the rest of that test cannot be compared either, so the replay of the test stops there. The table counts both as steps beyond the API. **Python is the open item.** The `margen` package for Python holds only a sample of the API, 7 interfaces, so it can make 0.5% of the calls. No page has been replayed to its end in Python, and its "0 mismatches" speaks only for the few calls it could make: it does not say that Python passes these tests. The full API for Python is planned ([STUBS.md](STUBS.md#bindings-on-the-real-engine-2026-12-22)), and the replay covers more of it by itself as the package grows.

<!-- replay-results:begin -->
| Language | Test pages replayed | Replayed to the end | Calls translated | Callbacks checked | JavaScript-only steps, skipped | Calls beyond its API | Known differences | Mismatches |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Python | 9,591 | 0 | 47,343 | 33 | 917,692 | 9,036,830 | 0 | 0 |
| Rust | 9,591 | 9,591 | 9,084,173 | 1,517 | 917,692 | 0 | 1,682 | 0 |
| C | 9,591 | 9,591 | 9,084,173 | 1,517 | 917,692 | 0 | 1,422 | 0 |
| C++ | 9,591 | 9,591 | 9,084,173 | 1,517 | 917,692 | 0 | 1,842 | 0 |

Replayed on 2026-12-23 at commit [`682e9d6b`](https://github.com/Daftscientist/margen/commit/682e9d6b46e4ec4b3a69fd6ed86d0ad916f152d6) by [`margen-wpt-bun`](../scripts/verify/wpt-bun/margen-wpt-bun). A mismatch is a result, an error, a callback or an object that differs from what the page got. Not counted as mismatches: up to 1,842 differences per language that are not the binding's fault, [listed with their reasons](../tests/wpt/replay-known.tsv).
Not in the callbacks column: up to 145 deliveries of mutation records per language, where the replay called the function itself, as a host's event loop does.
**Python is only sampled.** Its package holds a small part of the API, so it can make 0.5% of the calls, and none of its replays reach the end of their page; its mismatches count only the calls it made. The full API is planned.
<!-- replay-results:end -->

The table is written by [`replay-readme.py`](../scripts/verify/wpt-bun/replay-readme.py) from [`tests/wpt/replay-summary.json`](../tests/wpt/replay-summary.json), the totals of the last recorded run, and its `--check-committed` fails when the two differ. The counts for each test are in the run's `replay/replay.tsv`, and the functions each language lacks in `replay/not-in-api.tsv`. To record a run:

```bash
scripts/verify/wpt-bun/replay-readme.py --record build/.margen-wpt-bun/replay/summary.json
scripts/verify/wpt-bun/replay-readme.py --write
```

### Known differences

Three kinds of difference are understood and are not a fault of a language's binding. They are listed in [`tests/wpt/replay-known.tsv`](../tests/wpt/replay-known.tsv) with their reasons, counted in a column of their own, and do not fail the run:

- **CSS `random()`** gives another number on every run, as its specification asks, so each language's engine makes its own. On the four pages that read such values, two answers may differ in their numbers and in nothing else.
- **The order of nodes in different trees.** For two such nodes the DOM asks `compareDocumentPosition()` only for a consistent answer. The engine orders them by address, which differs from one process to the next.
- **An abort when the program ends.** When the main thread has measured a font (a `getComputedStyle` with a length in `lh` does), libmargen aborts after `main` returns, while it destroys the thread's data. Every step was compared before that. It is a fault of the engine, and any program that uses the library this way meets it. The C program shows it, with no wrapper in between; the pages it happens on are listed one by one, and a new one fails the run. For another language the replay accepts the abort only on a page where C ended the same way, so that a binding that corrupts memory is not mistaken for it.

### What a replay cannot test

A replay can only make the calls in the trace, with values that a script passed. What a language can get wrong in its own way is tested elsewhere:

| Not tested by the replay | Where it is tested |
|---|---|
| Releasing objects and strings, leaks, releasing from another thread | The shared conformance suite, run in every language ([bindings/conformance](../bindings/conformance/README.md)) |
| Arguments of the wrong type, which the language's compiler or its checks refuse | The conformance suite's cases, and each package's own tests ([bindings/README.md](../bindings/README.md#what-is-tested)) |
| A lone surrogate, which UTF-8 cannot hold. Bun's side replaces it with U+FFFD before the C call, so the trace has none | The conformance suite's case `strings.an-unpaired-surrogate-does-not-fail`, in the languages that can build one |
| The engine calling a mutation observer's callback | Nowhere yet: the engine has no call that delivers the records. The function the language registers for it has not been called by the engine |
| Members a language's API does not have yet | Nowhere until they exist. [STUBS.md](STUBS.md#bindings-on-the-real-engine-2026-12-22) lists them |
| The `margen` package for Bun | The conformance suite and the package's own tests. The pages under Bun use the test layer described above |
| JavaScript-only steps | The page itself, under Bun |

## Baselines and regressions

Each suite has a baseline in the repository, and a run fails when a test of the baseline stops passing:

| Suite | Baseline | What a regression is |
|---|---|---|
| Feature tests | `tests/golden/features-pass.txt` | A listed test fails |
| Web-platform-tests, engine tests | `tests/wpt/baseline.tsv`, every test with its status | A test listed as `PASS` does not pass, or a listed test is missing from the run |
| Web-platform-tests, script tests | `tests/wpt/script/`, per page the counts, a key for each passing case and the names of the others | A case that passed does not, or a listed case or page is missing from the run |
| LayoutTests reftests | `tests/layouttests/pass.txt`, the passing tests | A listed test does not pass |
| LayoutTests render tree dumps | `tests/layouttests/dumps/pass.txt`, the exact tests, and `same-tree.txt`, those with the same tree only | A listed test is not exact, or has lost its tree |

A test that newly passes is reported but does not fail the run. To record it, run `scripts/margen-engine --update-baselines`, which copies the run's baselines into the checkout, and commit them with the change that made the test pass. It refuses to write the web-platform-tests baseline from a run with regressions, and the LayoutTests list only grows. The baselines of the render tree dumps are not copied by it: [`layouttest_dumps.py --accept`](../tests/layouttests/dumps/README.md#accepting-new-results) adds a run's results to them. A regression is fixed, not accepted. If one is expected (a deliberate change of behaviour), record why in [KNOWN-ISSUES.md](KNOWN-ISSUES.md) and change the line by hand in the same commit.

The reference tests do not depend on the fonts installed: the runners use Margen's bundled fonts, a few more faces in the repository and the fonts of each suite ([tests/fonts/README.md](../tests/fonts/README.md#whole-engine-reference-tests)). The render tree dumps use only the fonts of WebKit's own test runner, with which their expected results were made. The feature tests still use the fonts of the CI image.

## Running it yourself

`scripts/margen-engine` runs the same job from a checkout. It runs on Depot or on GitHub Actions ([BUILDING.md](BUILDING.md)), and writes the results to `build/.margen-engine/result/`.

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
