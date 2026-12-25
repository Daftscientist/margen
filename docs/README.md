# Documentation

These documents are for people who work on Margen. To use it, read [the docs site](https://daftscientist.github.io/margen/): guides, examples and a reference for each language. The [README](../README.md) says what Margen is, and shows that [CSS animations and transitions run](../README.md#it-moves) in a `Window`.

## Read these first

| Doc | What it covers |
|---|---|
| [STATUS.md](STATUS.md) | What works today, part by part |
| [CRATES.md](CRATES.md) | Every crate: what goes in, what comes out, and which to combine for a job |
| [ARCHITECTURE.md](ARCHITECTURE.md) | How Margen is built: the fork, the crates, the rules that keep them independent, the language bindings |
| [ROADMAP.md](ROADMAP.md) | What works today, what is being worked on, the stages ahead, open questions |
| [INSTALL.md](INSTALL.md) | The packages for each language (none is published yet), and building from source |
| [EXAMPLES.md](EXAMPLES.md) | The same five programs in every language, side by side |
| [LOADING.md](LOADING.md) | How a page gets its style sheets, fonts and images from your program |
| [BINDINGS.md](BINDINGS.md) | The web APIs as a C ABI and the language packages on top of it: the design, the supported languages, the public API |
| [../CONTRIBUTING.md](../CONTRIBUTING.md) | Setup, building, testing, changing engine code, branches and reviews |
| [BUILDING.md](BUILDING.md) | Building on GitHub's runners from your checkout, and how long it takes |
| [PLATFORMS.md](PLATFORMS.md) | Which systems the crates build and run on, what a system has to provide, building for one with no operating system |
| [DISTRIBUTION.md](DISTRIBUTION.md) | How a release is made |

## Reference

| Doc | What it covers |
|---|---|
| [plans/](plans/) | One implementation plan per crate (built or still to be built) |
| [cut/](cut/README.md) | The split of WebCore into layers (called *the cut* in those records): design notes per step (G1 to G7) and the lists of which crate owns which file |
| [reference/](reference/README.md) | The descriptions of the web API's interfaces, written once in our own words; the API documentation is generated from them and from the WebIDL |
| [site/](site/README.md) | The guides and the theme of the [API documentation site](https://daftscientist.github.io/margen/), which the docs workflow publishes from `main` |
| [DECISIONS.md](DECISIONS.md) | Every implementation decision, with the reasons (append only) |
| [STUBS.md](STUBS.md) | Features removed or stubbed on purpose, and why |
| [KNOWN-ISSUES.md](KNOWN-ISSUES.md), [ki/](ki/) | Faults that were found, and tests that changed from passing to failing, each with its cause. The older entries are from Phase 1 |
| [SNAPSHOT-SCHEMA.md](SNAPSHOT-SCHEMA.md) | Format of the layout snapshot |
| [FONTS.md](FONTS.md) | The bundled fonts, and how text finds one |
| [TESTING.md](TESTING.md) | What is tested where, the engine job and its results (web-platform-tests subset, reference tests) |
| [FUZZING.md](FUZZING.md) | Fuzzing and sanitizer runs: what runs, what was found, what is not covered |
| [SIZE.md](SIZE.md) | Release size: measurements, budgets and how the check works |
| [LICENSING.md](LICENSING.md) | How each file is licensed, what the LGPL asks of a program that uses the crates, which crates are free of it, and the release checklist. [licences.tsv](licences.tsv) lists the licence of every file that is not under Margen's own licence |
| [assets/](assets/README.md) | The brand pack (logos, colours, fonts) and the README's pictures, with the script that draws them |
| [layers.txt](layers.txt) | The directory layering `scripts/dir-deps.py` uses to find wrong-way dependencies in the whole-engine build. Not the crate order (that is in [ARCHITECTURE.md](ARCHITECTURE.md#layers)) |

## History

These describe earlier stages. They are kept because the reasoning behind many decisions is in them, but they are not instructions for current work.

| Doc | What it was |
|---|---|
| [PROJECT.md](PROJECT.md) | The original project reference: scope, the first design (one library in four layers), and the decision log from planning |
| [PHASE1-GOAL.md](PHASE1-GOAL.md), [PHASE1-PROGRESS.md](PHASE1-PROGRESS.md), [PHASE1-REPORT.md](PHASE1-REPORT.md) | Phase 1: stripping WebCore down to HTML and CSS, and its results |
| [M7-PLAN.md](M7-PLAN.md), [M7-SPEC.md](M7-SPEC.md) | The strip itself (Phase 1 milestone 7) |
| [API-PHASE1.md](API-PHASE1.md) | The C++ embedding API of the single-library design (`margen.h`), still used by the reference build |
| [ARCHITECTURE-PHASE2.md](ARCHITECTURE-PHASE2.md) | The first design for separate components |
| [CUT-PLAN.md](CUT-PLAN.md) | The original plan for splitting WebCore into layers |

## Repository layout

| Path | What |
|---|---|
| [`crates/`](../crates/) | The crates you use. [`crates/support/`](../crates/support/README.md) holds the shared helpers, [`crates/internal/`](../crates/internal/README.md) the plumbing and [`crates/hosts/`](../crates/hosts/README.md) the platform hosts. Each C++ crate has `native/`, the C++ it owns; each file exists in one crate only, and is edited there |
| [`examples/`](../examples/) | Programs that join the crates. [`html-to-png`](../examples/html-to-png/README.md) takes a page through every step to a picture |
| [`bindings/`](../bindings/README.md) | The language packages over the C ABI (JavaScript on Bun and Node, Python, Go, C#, Swift; Bun and Python are the supported ones, with C and C++ through the headers), the shared conformance suite and its runners, their templates, and the test double the unsupported ones are tested against. Rust is the [`margen`](../crates/margen/README.md) crate |
| [`fuzz/`](../fuzz/README.md) | The fuzz targets for the parsers and the style engine, their seed inputs and the inputs of past bugs ([docs/FUZZING.md](FUZZING.md)) |
| [`webkit/`](../webkit/) | The WebKit code no crate has claimed yet; it shrinks as crates take their files. Tag `webkitgtk-2.54.3-pristine` is the untouched import |
| [`scripts/`](../scripts/) | Build and check tooling: `margen-build` (remote builds), `margen-vendor` (syntax checks), `check-one-owner.py`, and the old CMake-build tools ([guide](../scripts/README.md)) |
| [`tests/`](../tests/) | Reference tests, golden lists, samples, fuzzing ([guide](../tests/README.md)) |
| `docs/` | [Architecture](ARCHITECTURE.md), [roadmap](ROADMAP.md), plans and decisions; [index](README.md). [`docs/reference/`](reference/README.md) and [`docs/site/`](site/README.md) are the sources of the [API documentation](https://daftscientist.github.io/margen/) |
