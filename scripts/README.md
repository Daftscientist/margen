# scripts/

The tools used to build, check and split Margen. There are a lot of them because the project has gone through three stages, and each stage left its tools behind:

1. **Phase 1 (finished):** WebKit's WebCore was stripped down to HTML and CSS and built as one library with CMake. Phase 1 had its own milestones, M1 to M9; Phase 1 milestone 7 ("M7") was the strip itself. The CMake build and its test suites still exist and are the **reference build**: the thing the crates must eventually match.
2. **The cut (in progress):** the engine is being split into separate components (the [architecture](../docs/ARCHITECTURE.md) calls this *the split*). Seven "gates" (G1 to G7) measure how far each split has got. See [docs/cut/README.md](../docs/cut/README.md).
3. **The crates (current work):** each component becomes a Rust crate under [`crates/`](../crates/). A crate's `native/` directory holds the WebKit C++ it owns; that is the only copy of those files, and `webkit/` keeps only the code no crate has claimed yet.

If you are new, you probably need only the first two sections below.

All commands are run from the repository root.

## Words used on this page

| Word | Meaning |
|---|---|
| Owner, owning crate | The one crate whose `native/` holds a file. A crate that needs a file owned by a crate below it reaches it through that crate's include directories, never through a copy. |
| Vendor, vendored (history) | How crates got their files before 2026-12-16: copied from `webkit/` and regenerated after every change. Retired; see [Retired tools](#retired-tools). |
| TU | Translation unit: one `.cpp` file and everything it includes, compiled to one object file. |
| Reference build | The whole engine built as one CMake project (`build/htmlcss`). Its test results are the standard the crates are held to. The engine workflow builds and tests it on GitHub's runners. See [Testing](../docs/TESTING.md). |
| Reftest | A web-platform-tests reference test: a test page and a reference page that must render to identical pixels. |
| Golden list, ratchet | A committed list of tests that pass (in [`tests/golden/`](../tests/golden/)). The ratchet check fails if a test on that list stops passing. The list may only grow. |
| Gate | A check for one step of the cut (G1 to G7). It measures whether a component still reaches code it must not depend on. `--report-only` prints the measurement without failing. |
| Closure | Everything that gets linked in when you start from a given function: the set of code a component really drags along. Measured in bytes. |
| Seam | One call or reference from a component into code it is not allowed to reach. A component is cleanly separated when it has zero seams. |
| Parity build | A full engine build tree used by the gates (`build/cut` or `build/g1`), kept separate from the everyday `build/htmlcss` tree. |
| Isolation check | Build and test a crate from a copy of the workspace that contains only that crate and its dependencies, with no `webkit/` tree. |

## Everyday crate work

What you use when working on the crates in [`crates/`](../crates/).

| Script | What it does | When to run it |
|---|---|---|
| [margen-build](margen-build) | Builds and tests the named crates remotely, on GitHub's runners, and prints one result line per crate (`scripts/margen-build cssparse htmlparse`). Setup is in [CONTRIBUTING.md](../CONTRIBUTING.md#building-and-testing-a-crate). | For every crate change; it is the normal way to build. |
| [margen-bindings](margen-bindings) | Runs the language bindings against the real engine on the [optional remote builder](../docs/BUILDING.md#depot-optional): builds `libmargen` (the `margen` crate), runs `cargo test -p margen` (Rust's conformance runner among its tests), a second time with the C++ under AddressSanitizer, then the shared conformance suite in every language against the library (`bindings/conformance/run-engine.sh`), and checks that every supported language reported every case. One line per step; reports and logs in `build/.margen-bindings/`. The bindings workflow's engine job runs the same steps ([gha-build/bindings.sh](gha-build/bindings.sh)) on a GitHub-hosted runner. | After changing the bindings, the C ABI runtime, the generator or the `Window`. |
| [margen-vendor](margen-vendor) | Syntax-checks engine sources on the [optional remote builder](../docs/BUILDING.md#depot-optional) against a configured engine tree that it rebuilds by copying every crate's `native/Source` back over `webkit/Source` (`scripts/margen-vendor --syntax-check crates/domtree/native/Source/WebCore/dom/Node.cpp`; `--syntax-check-built DIR`; `--bundles`). Known failures are in [`native/syntax-baseline.txt`](native/syntax-baseline.txt), the only file left in `scripts/native/`. It checks that files compile; it does not link or run tests, and it does not regenerate anything. | For edits to engine files, above all those in `webkit/` that no crate builds yet. |
| [margen-engine](margen-engine) | Builds the whole engine from the crates and `webkit/` on GitHub's runners (CMake and Ninja), links its programs and runs them: the plumbing programs, the feature tests, the web-platform-tests subset and the LayoutTests reftests (`--steps`, `--exec 'CMD'` to debug on the builder, `--update-baselines`). Results in `build/.margen-engine/result/`. The engine workflow runs it on every pull request; [docs/TESTING.md](../docs/TESTING.md). | Before review, for changes to engine code that the crate builds do not cover; CI runs it anyway. |
| [verify/wpt.py](verify/wpt.py) | Runs the web-platform-tests subset against a whole-engine build and compares it with `tests/wpt/baseline.tsv` ([tests/wpt/README.md](../tests/wpt/README.md)); `verify/wpt_cases.py` and `verify/jsliteral.py` read the script-based tests' data without running them. | Called by `margen-engine`. |
| [verify/wpt-bun/margen-wpt-bun](verify/wpt-bun/margen-wpt-bun) | Runs the web-platform-tests that are scripts under Bun on `libmargen`, compares them with `tests/wpt/script/` ([`verify/wpt_script_baseline.py`](verify/wpt_script_baseline.py)), and replays their calls in Python, Rust, C and C++, on the [optional remote builder](../docs/BUILDING.md#depot-optional) ([docs/TESTING.md](../docs/TESTING.md#one-test-suite-five-languages)). `verify/wpt-bun/ci.sh` runs the same steps in the engine workflow, on GitHub's runners. | After changing the C ABI, the bindings or an engine crate; CI runs it on every pull request. |
| [verify/layouttests.py](verify/layouttests.py) | Chooses (`--select`) and runs the WebKit LayoutTests: reftests compared as pixels ([tests/layouttests/README.md](../tests/layouttests/README.md)), and render tree dumps compared as text, through `verify/layouttest_dumps.py` ([tests/layouttests/dumps/README.md](../tests/layouttests/dumps/README.md)). | Called by `margen-engine`; `--select` after changing the pinned revision. |
| [verify/fetch-suites.sh](verify/fetch-suites.sh) | Fetches the test suites at their pinned revisions into `third_party/`: web-platform-tests (with `fetch-wpt.sh`) and a sparse LayoutTests checkout. | Called by `margen-engine`; once, before running the suites locally. |
| [verify/wpt-readme.py](verify/wpt-readme.py) | Writes the web-platform-tests results (badges and per-area table) into the README: the engine tests from a run's `areas.json`, the script tests from `tests/wpt/script/` (`--write`, `--check`, `--markdown`). | Run by the engine workflow after a merge to `main`. |
| [margen-sanitize](margen-sanitize) | Builds the named crates with AddressSanitizer and UndefinedBehaviorSanitizer and runs their tests on the [optional remote builder](../docs/BUILDING.md#depot-optional), with one result line per crate (`scripts/margen-sanitize htmlparse cssparse`). `SANITIZE_DISCOVER=1` lists every undefined-behaviour site instead of stopping at the first. Known harmless reports are in [`.depot/ubsan.supp`](../.depot/ubsan.supp). | After changing C++ that reads untrusted input; nightly in CI. |
| [margen-fuzz](margen-fuzz) | Runs the libFuzzer targets of [`fuzz/`](../fuzz/README.md) on the [optional remote builder](../docs/BUILDING.md#depot-optional) for a fixed time each (`FUZZ_SECONDS=600 scripts/margen-fuzz css_stylesheet`), after replaying the corpus and the regression inputs. `--keep` adds what a run found to the corpus. | After changing a parser, selector matching or style computation; nightly in CI. |
| [upstream-sync.py](upstream-sync.py) | Carries WebKit's upstream changes into the crates: given a range of commits of a WebKit clone, finds where each changed file lives in Margen (also through `PROVENANCE.tsv` for moved files), reports whether the change applies, and with `--apply` applies it to the working tree. `--security-only` picks the commits whose messages name a security fix. `--selftest` proves it on a fixture. Documented in [SECURITY.md](../SECURITY.md). | When bringing in WebKit's security fixes; the self-test runs in CI. |
| [depot-env.sh](depot-env.sh) | Finds the Depot CLI, project, token and organisation for `margen-sanitize`, `margen-fuzz` and `margen-bindings`; sourced, not run. | Never directly. |
| [rust-env.sh](rust-env.sh) | Puts the project's Rust toolchain on `PATH` (`third_party/rust`, or your own rustup install as a fallback). Source it: `. scripts/rust-env.sh`. | Before running `cargo` by hand in a fresh shell. |
| [check-one-owner.py](check-one-owner.py) | Checks that every file under `crates/*/native/` exists in exactly one crate, that each crate's `sources.txt` and `forwarding.tsv` name only its own files, and that no crate file still has its original in `webkit/`. Two copies of a header drift apart, and two crates compiling the same `.cpp` define the same symbols twice and cannot be linked together. `--selftest` proves the check catches each kind of error. | After adding, moving or removing a file in any crate's `native/`. |
| [crate-licence.py](crate-licence.py) | Keeps the licence records in step with the files: reads each file's tag or notice, and writes (`--write`) or checks (default) [`REUSE.toml`](../REUSE.toml), [`docs/licences.tsv`](../docs/licences.tsv), every crate's `license` field and the crate table in [docs/LICENSING.md](../docs/LICENSING.md). `--crate NAME` prints one crate's expression and what its files are made of; `--selftest` proves it on a small repository. | After adding a file that carries a licence notice, or moving files between crates; CI runs it next to `reuse lint`. |
| [check-core-portable.py](check-core-portable.py) | Checks that the core crates (everything under `crates/` except the hosts in `crates/hosts/` and the tools) use no operating-system header, no C++ standard-library facility that needs an operating system (threads, mutexes, system clocks, files), no Rust `std` and no operating-system `cfg`: they take those from `margen-platform`. What is left is recorded per file in [core-portable-baseline.tsv](core-portable-baseline.tsv); the check fails when a count rises, and when one falls until you lower the baseline with `--update`. `margen-platform` must have none. `--summary` prints the counts per crate, `--selftest` checks the scanner. | After any change to a core crate; CI runs it. |
| [check-deps.py](check-deps.py) | Reads the table of allowed dependencies in [docs/ARCHITECTURE.md](../docs/ARCHITECTURE.md#crate-dependencies) and checks the workspace against it with `cargo metadata`: no crate depends on a crate its row does not allow, none reaches what it must never reach (Skia, the paint crates and fontconfig, for parsing, the DOM, style and layout), through any dependency, including one listed as not yet cut, and every dependency listed as not yet cut is still there. `--self-test` proves it catches each kind of error. | After changing a crate's dependencies in `Cargo.toml` or adding a crate. |
| [check-isolation.sh](check-isolation.sh) | Isolation check for one crate: builds and tests it from a stripped copy of the workspace, then scans the test binary for symbols from subsystems the crate must not contain. | Before claiming a crate stands on its own. |
| [check-assertion-state.sh](check-assertion-state.sh) | Compiles and runs a tiny probe with assertions on, to show that one DOM-level header works without any rendering code linked. | Runs in `check-quick.sh`; rarely by hand. |

Building a crate locally needs no script: `cargo test -p cssparse`. `margen-build` runs the same build remotely; its build image is in [`.depot/`](../.depot/).

How a file gets into a crate, and how to move one between crates, is in [ARCHITECTURE.md](../docs/ARCHITECTURE.md#how-code-reaches-a-crate).

## The reference build (whole engine, CMake)

[margen-engine](margen-engine) assembles the crate-owned C++ and the remaining `webkit/` sources, then builds and tests the full engine on GitHub's runners. The engine workflow runs it for pull requests to `main` and pushes to `main`. See [Testing](../docs/TESTING.md) for the job and how to run it.

| Script | What it does | When to run it |
|---|---|---|
| [preflight.sh](preflight.sh) | Checks that the machine has enough memory and disk, and all required tools (clang 20, cmake, ninja, ruby, gperf...). | Once, on a new machine. |
| [env.sh](env.sh) | Sets compiler, linker, ccache and a job count that fits in memory. Source it: `. scripts/env.sh`. The other build scripts do this themselves. | When running cmake or ninja by hand. |
| [configure.sh](configure.sh) | Configures the CMake build in `build/htmlcss`. `--profile core` for the smaller profile without GPU code (`build/profile-core`); `--sanitize` for an ASan/UBSan build (`build/asan`); `--fuzz` adds the fuzzers. | Once per build tree; `build.sh` calls it if needed. |
| [build.sh](build.sh) | Builds the given targets under a memory cap, one build per tree at a time, logging memory use. | Whenever you need the engine binaries. |
| [syntax-check.sh](syntax-check.sh) | Compiles single WebCore files with `-fsyntax-only` using the real flags. Much faster than a build for checking an edit. | While editing WebCore files. |
| [fetch-wpt.sh](fetch-wpt.sh) | Downloads the pinned subset of web-platform-tests into `third_party/wpt` (about 285 MB). | Once; `run-reftests.sh` calls it if missing. |
| [reftest-manifest.py](reftest-manifest.py) | Finds every reftest in the WPT checkout, applies the exclusion rules, and writes the manifest and the quick sample list. | Automatically from `run-reftests.sh`; by hand after changing the rules. |
| [run-reftests.sh](run-reftests.sh) | Runs the reftests (`--tier quick` for a 585-test sample, `--tier full` for all), preparing WPT and the manifest first. | To check rendering correctness. |
| [run-reftests.py](run-reftests.py) | The reftest driver behind `run-reftests.sh`. Writes pass lists and per-test results to `build/reftests/runs/<name>/`. | Through `run-reftests.sh`. |
| [run-features.sh](run-features.sh) | Runs the feature tests (`margen_features`) and checks them against the golden list. `--grow` adds new passes. | To check non-rendering behaviour (events, forms, images...). |
| [ratchet.py](ratchet.py) | Compares a pass list with a golden list (`check`), or adds new passes to the golden list (`grow`). | Used by the check scripts; `grow` by hand when tests start passing. |
| [run-fuzz.sh](run-fuzz.sh) | Runs the HTML and CSS fuzzers for a fixed time (default 20 minutes each). Needs a `--sanitize --fuzz` build. See [docs/FUZZING.md](../docs/FUZZING.md). | Before a release or after risky parser changes. |
| [check-fuzz-regressions.sh](check-fuzz-regressions.sh) | Renders every saved fuzz crash reproducer in [`tests/fuzz/regressions/`](../tests/fuzz/regressions/) and fails on any crash or timeout. | After fixing a fuzz crash. |
| [fetch-clang-rt.sh](fetch-clang-rt.sh) | Downloads clang's sanitizer runtimes into `third_party/clang-rt` without installing system packages. | Only if a sanitizer build fails for lack of them. |

### Generators

These write committed files. Run them only when the input changes.

| Script | What it generates | When to run it |
|---|---|---|
| [gen-webkit-defaults.py](gen-webkit-defaults.py) | `webkit/Source/Margen/WebKitDefaults.cpp`: WebKit's shipping default settings, from WebKit's preferences YAML. Skips the names in [webkit-defaults-skip.txt](webkit-defaults-skip.txt). | After updating WebKit. |
| [webkit-defaults-skip.txt](webkit-defaults-skip.txt) | (Data) settings the generator must leave out, each with a reason. | Edit when a default turns out to be wrong for Margen. |
| [bisect-defaults.py](bisect-defaults.py) | Finds which of those default settings make given reftests fail, by bisection. | When changing defaults costs reftests. |
| [gen-snapshot-schema.sh](gen-snapshot-schema.sh) | The C++ header for the snapshot format (needs `flatc`). `--check` fails if it is out of date. | After changing `snapshot.fbs`. |
| [check-snapshot-doc.py](check-snapshot-doc.py) | Checks that [docs/SNAPSHOT-SCHEMA.md](../docs/SNAPSHOT-SCHEMA.md) mentions every name in the schema. | After changing `snapshot.fbs`. |
| [gen-feature-images.py](gen-feature-images.py) | `webkit/Source/Margen/feature_images.h`: tiny test images in four formats (needs Pillow). | Only to change those test images. |

## Whole-engine checks

These all need the reference build. The normal checks before asking for review are the short list in [CONTRIBUTING.md](../CONTRIBUTING.md#changing-engine-code); the scripts here are for changes to `webkit/` that affect rendering.

`check-quick.sh`, `check-full.sh` and [`check-phase1.sh`](check-phase1.sh) configure CMake on `webkit/` alone, which no longer holds the whole engine. So they build only the tree as it was before the crates ([CONTRIBUTING.md](../CONTRIBUTING.md#checks)); on today's tree the engine job runs the tests.

| Script | What it checks | When to run it |
|---|---|---|
| [check-quick.sh](check-quick.sh) | The reference-build check: conflict markers, the reference build itself, the G1 to G3 gates, the one-owner check, the quick reftest sample and the feature tests, all against the golden lists. | For changes to `webkit/` that affect rendering. |
| [check-full.sh](check-full.sh) | Build, every reftest (about 18,000 selected, checked against the ~14,900 golden passes) and the feature tests against the golden lists. Much slower than the quick check. | Before merging large changes to `webkit/`. |
| [check-profiles.sh](check-profiles.sh) | Builds the `full` and `core` profiles, runs each one's tests, checks that `core` has no GPU code, and records binary sizes. | After changing build options or what a profile contains. |
| [check-network.sh](check-network.sh) | Runs the tests under `strace` and fails if anything opens a socket. Margen must never touch the network. | After changes near loading or platform code. |
| [check-removed.sh](check-removed.sh) | Checks that JavaScript and the dropped subsystems (workers, WebGPU, storage...) are gone from the tree, the build and the binaries. | After updating WebKit, or if something dropped may have come back. |
| [check-viewer.sh](check-viewer.sh) | Checks the demo viewer `margen-view`: screenshots and scripted window sessions must give identical frames on every run. Needs SDL2. | After changing the viewer or input handling. |

## Measuring the cut (gates G1 to G7)

These measure how cleanly each component is separated from the rest of the engine. They need a full parity build (`build/cut` or `build/g1`) and write reports under `build/closure/`. The design behind each gate is in [docs/cut/](../docs/cut/) (`G1-design.md` to `G7-design.md`). Most people never run these by hand; `check-quick.sh` runs G1 to G3.

### General measurement tools

| Script | What it does |
|---|---|
| [symbol-closure.py](symbol-closure.py) | The core tool. Builds a graph of every function and data item in the built engine and what it references, then reports what is reachable from given entry points (the closure) and, with `--seams`, which references cross into forbidden code. Most gates use it. |
| [seams.sh](seams.sh) | Shortcut: list the seams of one component given its entry points and its forbidden code. |
| [closure-ladder.sh](closure-ladder.sh) | Measures the closure size of a fixed list of candidate entry points (CSS tokenizer, HTML parser, style resolution...). Useful for deciding where crate boundaries should go. |
| [engine_tree.py](engine_tree.py) | (Library, not a command.) Finds engine files by their upstream path, whether they are in a crate's `native/Source` or in `webkit/Source`: for example Skia is in `crates/internal/margen-skia/native/Source/ThirdParty/skia`. [symbol-closure.py](symbol-closure.py) and [g6-paint-includes.py](g6-paint-includes.py) use it to attribute code to source directories without a reassembled tree. Import it from a script that reads engine sources. |
| [dir-deps.py](dir-deps.py) | Directory-to-directory dependency weights from the closure graph, and every edge that points up the intended layering ([docs/layers.txt](../docs/layers.txt)). |
| [link-closure.py](link-closure.py) | An older, coarser version of the closure: which whole object files a linker would pull in. |

### Gates, one per cut step

Each gate script is run as `scripts/gN-gate.sh [--report-only]`. The other files are helpers or one-off reports for that gate. The gates record how the split was checked and use a configured whole-engine build tree. Their lists of lower crates are current (`scripts/g3-gate.sh` reads `crates/*/native/sources.txt`). See [Testing](../docs/TESTING.md) for the current engine job.

| Gate | What it separates | Scripts |
|---|---|---|
| G1 | DOM, style and rendering no longer reach the page runtime (Page, Frame, loader, editor). | [g1-gate.sh](g1-gate.sh); [check-layer-includes.py](check-layer-includes.py) (include check, in `check-quick.sh`) with its allowlist [layer-includes-allow.txt](layer-includes-allow.txt); [g1-include-entries.py](g1-include-entries.py) (report: which `#include` lines cause each violation) |
| G2 | The CSS model as its own crate (`cssparse`), and the resource cache (`resload`). | [g2-gate.sh](g2-gate.sh); [g2-model-includes.py](g2-model-includes.py) (per-file include scan) |
| G3 | The DOM crates (`domtree`, `markdom`, `svgdom`) without style, rendering or the page runtime. | [g3-gate.sh](g3-gate.sh); [g3-dom-includes.py](g3-dom-includes.py) (include scan); [g3-isolation.sh](g3-isolation.sh) (isolation check of the three crates); [g3-classify.py](g3-classify.py) (sorts seams into kinds); [g3-svgdom-upper-headers.py](g3-svgdom-upper-headers.py) (keeps the table of upper-layer headers `svgdom` still holds up to date); [g3-rewrite-calls.py](g3-rewrite-calls.py) (one-off refactoring aid: turns member calls into free-function calls from compiler errors) |
| G4 | Style (`cssstyle`) separated from rendering. | [g4-gate.sh](g4-gate.sh); [g4-style-includes.py](g4-style-includes.py) (include scan); [g4-p5-roots.py](g4-p5-roots.py), [g4-p8-report.py](g4-p8-report.py) (one-off diagnostic reports for two work packages, not part of the gate) |
| G5 | Render tree and layout (`rendertree`, `boxlayout`) separated from the page runtime and painting. | [g5-gate.sh](g5-gate.sh); [g5-native-includes.py](g5-native-includes.py) (include and ownership scan); [g5-audit-isolation.py](g5-audit-isolation.py) (isolation check of the two crates); [g5-list-deps.sh](g5-list-deps.sh) (lists the native dependencies of a built binary) |
| G6 | Painting split into display lists (`paintlist`), Skia raster (`pixpaint`), text and images. | [g6-gate.sh](g6-gate.sh); [g6-paint-includes.py](g6-paint-includes.py) (include scan) |
| G7 | The top layers: page runtime, accessibility, snapshot, compositing. | [g7-gate.sh](g7-gate.sh); [g7-closure.py](g7-closure.py) (link check); [g7-includes.py](g7-includes.py) (include scan); [g7-partition.py](g7-partition.py) (every file owned by exactly one component); [g7_build.py](g7_build.py) (shared helper module); [g7-selftest.py](g7-selftest.py) (tests for the G7 scripts, no build needed) |

## History: Phase 1 and its M7 strip

These did their job and are kept for the record. They describe the single-library design that the crates replace. You should not need them.

| Script | What it did |
|---|---|
| [check-phase1.sh](check-phase1.sh) | The Phase 1 acceptance check: one PASS/FAIL line per criterion in [docs/PHASE1-GOAL.md](../docs/PHASE1-GOAL.md). |
| [gen-report.py](gen-report.py) | Generated [docs/PHASE1-REPORT.md](../docs/PHASE1-REPORT.md) from test results. |
| [strip-lists.py](strip-lists.py) | M7 step 1: removed the dropped directories from WebCore's CMake source lists. Also the shared list of what was dropped, read by the next three. |
| [m7-mechanical.py](m7-mechanical.py) | M7: the mechanical edits (removed JavaScript wrapper base classes and includes of dropped headers). |
| [m7-lint.sh](m7-lint.sh) | M7 progress meter: counted the JavaScript-layer names left in the kept WebCore files. |
| [find-dropped-includes.py](find-dropped-includes.py) | M7: listed includes of headers that existed only in dropped directories. |
| [m7lib.py](m7lib.py), [m7/](m7/) | M7: a small text-editing library, and the one hand-written edit script that used it (`01-event-target.py`). |
| [build-errors.py](build-errors.py) | M7: summarizes compiler errors from a build log by file and kind. Still handy for any large broken build. |

## Other

| Script | What it does |
|---|---|
| [render-transcript.sh](render-transcript.sh) | Turns a Claude Code session log (`.jsonl`) into readable Markdown. Used to publish planning sessions. Not part of the build. |

## Retired tools

Removed on 2026-12-16, when the crates became the source of their code. They copied files from `webkit/` into the crates and checked that the copies stayed current; with one copy of each file, in its crate, there is nothing left to copy or compare. Their last version is in git history (commit `dc60d8a6`).

| Tool | What it did |
|---|---|
| `vendor-crates.sh` | Regenerated `crates/<crate>/native/` from `webkit/`, by calling `extract-native.py` with the per-crate lists in `native/`. Needed a configured reference build. |
| `extract-native.py` | Copied the `.cpp` files of one crate and every header the compiler said they include, and wrote the crate's `MANIFEST.tsv`, `MODIFIED.tsv` and `UPSTREAM.md`. Each crate's `native/PROVENANCE.tsv` keeps that record as it stood when the copies became the source. |
| `check-vendored-snapshots.py` | Failed when a copy no longer matched its `webkit/` original. [check-one-owner.py](check-one-owner.py) now fails when a crate file has an original in `webkit/` at all. |
| `native/` (all but `syntax-baseline.txt`) | Per crate, the `.cpp` files it compiled (`*.sources`, now each crate's `native/sources.txt`) and the compiler flags for the include scan (`*.flags`; the crates' flags are in `crates/internal/margen-build`), plus the build configuration header that `margen-wtf` copied (now `crates/internal/margen-wtf/native/config/cmakeconfig.h`). |

## Candidates to retire

These look obsolete now that the engine is being split into crates. Nothing has been deleted; each needs a maintainer's decision.

| Script | Why it may no longer be needed |
|---|---|
| [check-phase1.sh](check-phase1.sh), [gen-report.py](gen-report.py) | Phase 1 is finished and its report is written. |
| [strip-lists.py](strip-lists.py), [m7-mechanical.py](m7-mechanical.py), [m7-lint.sh](m7-lint.sh), [find-dropped-includes.py](find-dropped-includes.py), [m7lib.py](m7lib.py), [m7/](m7/) | The M7 strip is done; these edit or measure a tree state that no longer exists. Only the other M7 scripts import `strip-lists.py`, so they can go together. |
| [g3-rewrite-calls.py](g3-rewrite-calls.py) | A one-off refactoring aid for a finished G3 work package. |
| [g4-p5-roots.py](g4-p5-roots.py), [g4-p8-report.py](g4-p8-report.py) | One-off diagnostic reports for finished work packages; their own headers say they are not part of any gate. |
| [link-closure.py](link-closure.py) | Superseded by the finer-grained [symbol-closure.py](symbol-closure.py). |
| [render-transcript.sh](render-transcript.sh) | Not project tooling; it belongs with personal or agent tooling rather than in the repository. |
| [syntax-check.sh](syntax-check.sh) | Not a candidate while `margen-vendor` exists: `margen-vendor` runs it inside its Depot container. Running it by hand requires a configured whole-engine build tree. See [Testing](../docs/TESTING.md). |
| The gate scripts (G1 to G7) as a whole | They measure the split inside the monolithic build. Once every component is a crate that passes its isolation check and [check-one-owner.py](check-one-owner.py), the gates repeat what those checks prove. Keep them until then. |

`verify/wpt-scope.py` lists which WPT directories count towards coverage (`tests/wpt/scope.tsv`) and counts their test files at the pinned revision; `verify/wpt-readme.py` writes the README's conformance and coverage badges and table, and `--check-committed` fails CI when they are stale. See [docs/TESTING.md](../docs/TESTING.md).
