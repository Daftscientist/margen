# Documentation

Start with the [README](../README.md) for what Margen is.

## Read these first

| Doc | What it covers |
|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | How Margen is built: the fork, the crates, the rules that keep them independent, the language bindings |
| [ROADMAP.md](ROADMAP.md) | What works today, what is being worked on, the stages ahead, open questions |
| [BINDINGS.md](BINDINGS.md) | The web APIs as a C ABI and the language packages on top of it: the design, the supported languages, the public API |
| [../CONTRIBUTING.md](../CONTRIBUTING.md) | Setup, building, testing, changing engine code, branches and reviews |

## Reference

| Doc | What it covers |
|---|---|
| [plans/](plans/) | One implementation plan per crate (built or still to be built) |
| [cut/](cut/README.md) | The split of WebCore into layers (called *the cut* in those records): design notes per step (G1 to G7) and the lists of which crate owns which file |
| [reference/](reference/README.md) | The descriptions of the web API's interfaces, written once in our own words; the API documentation is generated from them and from the WebIDL |
| [site/](site/README.md) | The guides and the theme of the [API documentation site](https://daftscientist.github.io/margen/), which the docs workflow publishes from `main` |
| [DECISIONS.md](DECISIONS.md) | Every implementation decision, with the reasons (append only) |
| [STUBS.md](STUBS.md) | Features removed or stubbed on purpose, and why |
| [SNAPSHOT-SCHEMA.md](SNAPSHOT-SCHEMA.md) | Format of the layout snapshot |
| [TESTING.md](TESTING.md) | What is tested where, the engine job and its results (web-platform-tests subset, reference tests) |
| [FUZZING.md](FUZZING.md) | Fuzzing and sanitizer runs: what runs, what was found, what is not covered |
| [SIZE.md](SIZE.md) | Release size: measurements, budgets and how the check works |
| [LICENSING.md](LICENSING.md) | How each file is licensed, what the LGPL asks of a program that uses the crates, which crates are free of it, and the release checklist. [licences.tsv](licences.tsv) lists the licence of every file that is not under Margen's own licence |
| [assets/](assets/README.md) | The brand pack (logos, colours, fonts) and the crate diagram the README shows, and the script that draws the diagram |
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
| [KNOWN-ISSUES.md](KNOWN-ISSUES.md), [ki/](ki/) | Phase 1's known issues and their analyses; all closed |
