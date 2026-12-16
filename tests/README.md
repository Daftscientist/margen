# Tests

This directory holds the tests that check the engine as a whole: does it render real web pages the way WebKit does, and does it keep doing so as code is removed and split into crates.

Tests for a single crate do not live here. They sit next to the crate, in `crates/<name>/tests/`, and run with `cargo test -p <name>` (see [Per-crate tests](#per-crate-tests) below).

## What is here

| Directory | What it is | Run by |
|---|---|---|
| [`reftests/`](reftests/) | Which web-platform-tests reference tests to run, and at which revision | [`scripts/run-reftests.sh`](../scripts/run-reftests.sh) |
| [`golden/`](golden/) | The lists of tests that are known to pass. A run fails if any of them stops passing. | [`scripts/ratchet.py`](../scripts/ratchet.py), called by the check scripts |
| [`samples/`](samples/) | Small hand-written pages and scripted input sessions for the demo viewer | [`scripts/check-viewer.sh`](../scripts/check-viewer.sh) |
| [`fuzz/`](fuzz/) | Inputs found by fuzzing that once crashed or hung the engine | [`scripts/check-fuzz-regressions.sh`](../scripts/check-fuzz-regressions.sh) |
| [`standalone/`](standalone/) | Tiny C++ programs that compile one header on its own | [`scripts/check-assertion-state.sh`](../scripts/check-assertion-state.sh) |

Everything in this directory runs against the **whole-engine build**: the single CMake build of the trimmed WebKit tree (`scripts/configure.sh`, then `scripts/build.sh`). Its programs land in `build/htmlcss/bin/` by default; set `BUILD_DIR` to use another build tree. That build is the correctness reference while the crates are being split out (see the [README](../README.md#status)). It needs a large machine and no shared machine runs it any more, so for most changes the checks in [CONTRIBUTING.md](../CONTRIBUTING.md#changing-engine-code) are the ones to run; the scripts here are for changes to `webkit/` that affect rendering.

## Reference tests (`reftests/`)

A reference test, or reftest, is a pair of pages: a test page that uses some feature, and a reference page that should look exactly the same but is built in a simpler way. The engine renders both and compares the pixels. If they match, the test passes. Some tests are "mismatch" tests instead, where the two pages must look different.

The tests come from [web-platform-tests](https://github.com/web-platform-tests/wpt) (WPT), the shared test suite that browser vendors use. Margen does not copy WPT into the repository. It records which revision to use and which tests to skip, and fetches WPT on demand.

### Files

| File | What it holds |
|---|---|
| [`WPT_REV`](reftests/WPT_REV) | The WPT commit the suite is pinned to. Every pass list in `golden/` was captured at this revision. |
| [`excluded.tsv`](reftests/excluded.tsv) | Tests that are skipped, one per line, with the reason. About 3,900 tests. |
| [`quick.txt`](reftests/quick.txt) | A fixed sample of 585 tests for the quick reference-build check. |

### Why tests are excluded

Exclusion is mechanical: [`scripts/reftest-manifest.py`](../scripts/reftest-manifest.py) looks only at the text and names of each test and its references, never at whether it passes. A test is excluded if it, or any page it is compared against, uses something Margen does not have.

| Reason | Meaning | Count |
|---|---|---|
| `script` | Uses `<script>`. Margen has no JavaScript. | 3,287 |
| `iframe`, `object`, `embed` | Embeds another document; not supported | 253 |
| `canvas`, `video`, `audio` | Uses elements removed from Margen | 168 |
| `print` | A print-layout test | 88 |
| `ref:<reason>` | The test itself is fine but one of its reference pages hits one of the reasons above | 34 |
| `remote-url`, `remote-ref` | Loads something from an `http(s)://` address. Margen never touches the network. | 31 |
| `reftest-wait`, `testharness` | Needs script-driven timing or the script test harness | 3 |
| `missing-ref:<path>` | A reference page that does not exist in the pinned WPT checkout | 5 |

Counts are from the current `excluded.tsv` and will move if WPT is re-pinned.

### Quick and full tiers

| Tier | Tests | Used by |
|---|---|---|
| Quick | The 585 in `quick.txt`: every Nth test of the selected list, so every directory is represented | [`scripts/check-quick.sh`](../scripts/check-quick.sh), the reference-build check for changes to `webkit/` that affect rendering |
| Full | Every selected test, about 18,000 (about 14,900 of them are on the golden list) | [`scripts/check-full.sh`](../scripts/check-full.sh) and [`scripts/check-phase1.sh`](../scripts/check-phase1.sh) |

### Running them

```bash
scripts/run-reftests.sh --tier quick            # or --tier full
scripts/run-reftests.sh --tier full --repeat 3  # check that results are identical across runs
```

On first use the script fetches a sparse WPT checkout at the pinned revision into `third_party/wpt/` (about 285 MB, not tracked by git; [`scripts/fetch-wpt.sh`](../scripts/fetch-wpt.sh)) and builds the manifest of tests and references in `build/reftests/`. It then runs [`scripts/run-reftests.py`](../scripts/run-reftests.py), which drives the `margen_reftest` program from the whole-engine build.

Every run uses the same fixed conditions:

- an 800x600 viewport at device pixel ratio 1;
- exact pixel comparison, unless the test declares an allowed difference with `<meta name=fuzzy>`;
- the system fonts plus WPT's Ahem test font, installed through a generated fontconfig file.

A crash or hang affects only the comparison that was running; the run carries on. Results are written to `build/reftests/runs/<name>/`, including `pass.txt`, the sorted list of passing tests.

Because the system fonts are part of the setup, results depend on the fonts installed on the machine. [`golden/FONTS_FINGERPRINT`](golden/FONTS_FINGERPRINT) records the font set the pass lists were captured with.

## Pass lists that only grow (`golden/`)

The files in `golden/` say which tests are known to pass. Checks compare each run against them with [`scripts/ratchet.py`](../scripts/ratchet.py). It is called a ratchet because it only turns one way:

- `ratchet.py check GOLDEN CURRENT` fails if any test in the list did not pass in this run. Tests that newly pass are reported but do not fail the check.
- `ratchet.py grow GOLDEN CURRENT` adds newly passing tests to the list. It never removes anything.

So a change can make more tests pass, but it cannot quietly make one stop passing. Removing a test from a list is a deliberate, documented decision; each time it has happened is written up in [`golden/README.md`](golden/README.md).

| File | What it is |
|---|---|
| [`reftest-pass.txt`](golden/reftest-pass.txt) | Reftests that pass, one WPT path per line |
| [`features-pass.txt`](golden/features-pass.txt) | Feature tests (F01 to F29) that pass in the default build |
| [`features-core.txt`](golden/features-core.txt) | Feature tests that pass in the smaller "core" build, which has no interaction support |
| [`dropped-m4.txt`](golden/dropped-m4.txt), [`dropped-m8.txt`](golden/dropped-m8.txt) | Tests that were removed from the reftest list, kept as a record |
| [`superseded/`](golden/superseded/) | Older versions of the reftest list, kept as a record |
| [`FONTS_FINGERPRINT`](golden/FONTS_FINGERPRINT) | A hash of the font set the lists were captured with |

Feature tests are small checks written for Margen itself (images, SVG, forms, scrolling, selection and so on), built into the `margen_features` program from `webkit/Source/Margen/features.cpp`. They are listed in [`docs/PHASE1-GOAL.md`](../docs/PHASE1-GOAL.md). [`scripts/run-features.sh`](../scripts/run-features.sh) runs them and checks the result against the feature lists.

## Samples (`samples/`)

Hand-written pages used to check the demo viewer, `margen-view`.

| Path | What it is |
|---|---|
| `hello.html` | Headings, wrapped text, flex cards, rounded corners and gradients |
| `forms.html` | Form controls |
| `interactive.html`, `interactive-next.html` | A page for hover, typing, scrolling and links, and the second page its link leads to |
| `resources/` | Two pages that load images, a stylesheet, an SVG and a font, with those files |
| `scripts/*.events` | Scripted input sessions for the viewer: mouse moves, clicks, typing, scrolling, and when to take screenshots |
| `chooser/` | A small directory the viewer's file picker lists during the file-chooser session |

[`scripts/check-viewer.sh`](../scripts/check-viewer.sh) renders every sample page and replays every scripted session twice; the screenshots must be identical each time. It needs SDL2.

## Fuzz reproducers (`fuzz/`)

Fuzzing feeds the HTML and CSS parsers large amounts of generated input to find crashes and hangs ([`docs/FUZZING.md`](../docs/FUZZING.md); [`scripts/run-fuzz.sh`](../scripts/run-fuzz.sh) runs it, with a separate sanitizer build). When it finds a problem, the input that triggered it is kept here.

| Directory | What it holds |
|---|---|
| [`fuzz/regressions/`](fuzz/regressions/) | Inputs for problems that are fixed. [`scripts/check-fuzz-regressions.sh`](../scripts/check-fuzz-regressions.sh) renders each one under a time limit and fails on any crash or timeout. |
| [`fuzz/regressions-open/`](fuzz/regressions-open/) | Inputs for problems that are not fixed yet. Nothing runs them automatically. The one there now is a slow nested multi-column layout, described in `docs/FUZZING.md`. |

## Standalone probes (`standalone/`)

Single-file C++ programs that compile one engine header with nothing else linked, to prove that header does not secretly depend on higher-level code. The one there now, `layout_disallowed_scope_probe.cpp`, checks that a DOM-level header works with debug assertions turned on and no rendering code present. [`scripts/check-assertion-state.sh`](../scripts/check-assertion-state.sh) builds and runs it as part of the quick check.

## Which script runs what

| Script | Reftests | Feature tests | Other |
|---|---|---|---|
| [`check-quick.sh`](../scripts/check-quick.sh), for changes to `webkit/` that affect rendering | Quick tier, checked against the golden tests that are in the quick sample | Yes | Build, the standalone probe, and several build-structure checks |
| [`check-full.sh`](../scripts/check-full.sh) | Full tier, checked against the whole golden list | Yes | Build |
| [`check-phase1.sh`](../scripts/check-phase1.sh) | Full tier three times; results must be identical | Yes | The rest of the Phase 1 acceptance checks, including fuzzing and the viewer |
| [`check-viewer.sh`](../scripts/check-viewer.sh) | | | Samples |
| [`check-fuzz-regressions.sh`](../scripts/check-fuzz-regressions.sh) | | | Fuzz reproducers; run by hand after fixing a fuzz finding |

[`scripts/README.md`](../scripts/README.md) describes every script.

## Per-crate tests

Each crate under `crates/` has its own tests in `crates/<name>/tests/`, written in Rust and run with Cargo:

```bash
cargo test -p cssparse
```

These test one crate on its own, without the rest of the engine. Today `margen-build`, `cssparse` and `htmlparse` pass their tests; `margen-wtf` has no tests of its own and is exercised by the `cssparse` and `htmlparse` tests; `domtree`, `markdom` and `svgdom` have tests that do not link yet, because the crates below them are not built yet (see the [README](../README.md#status)).

## What changes as the crates take over

For now the whole-engine build is the only thing that can render a page, so it is the only thing the reftests and feature tests can check. As crates are split out:

- New tests for a piece of the engine go in that crate's `tests/` directory, not here.
- The whole-engine build and its golden lists stay as the reference. A crate's output can be compared against what the whole-engine build produces for the same input.
- Once the crates together can render a page, the reftests, feature tests and samples in this directory become the end-to-end check for the crates: the same pages, the same pass lists, the same ratchet. The crates are done when they pass everything the whole-engine build passes.

None of the end-to-end wiring for crates exists yet.
