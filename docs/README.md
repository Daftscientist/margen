# Margen docs

Start with the [top-level README](../README.md) for what Margen is and what each crate does.

## Current

| Doc | What it is |
|---|---|
| [PROJECT.md](PROJECT.md) | Scope, goals and decisions; the long-form reference |
| [CUT-PLAN.md](CUT-PLAN.md) | How WebCore is being split into separate components |
| [cut/plans/](cut/plans/) | One implementation plan per crate still to build, plus the build order (`_wave1.json`) |
| [cut/](cut/) | Per-gate design and work-package docs (G1 to G7) and the source lists that say which crate owns which file |
| [DECISIONS.md](DECISIONS.md) | Decisions made during implementation |
| [STUBS.md](STUBS.md) | Features deliberately removed or stubbed, and why |
| [KNOWN-ISSUES.md](KNOWN-ISSUES.md), [ki/](ki/) | Known issues |
| [SNAPSHOT-SCHEMA.md](SNAPSHOT-SCHEMA.md) | Format of the layout snapshot (`docshot`) |
| [FUZZING.md](FUZZING.md) | Fuzzing setup |
| [LICENSING.md](LICENSING.md) | Licence obligations and release checklist |

## History

Kept for reference; they describe the earlier single-library design, which the crate split replaces.

| Doc | What it was |
|---|---|
| [PHASE1-GOAL.md](PHASE1-GOAL.md), [PHASE1-PROGRESS.md](PHASE1-PROGRESS.md), [PHASE1-REPORT.md](PHASE1-REPORT.md) | Phase 1: stripping WebCore down to HTML and CSS |
| [M7-PLAN.md](M7-PLAN.md), [M7-SPEC.md](M7-SPEC.md) | The strip itself (milestone 7) |
| [API-PHASE1.md](API-PHASE1.md) | The Phase 1 C++ embedding API (`margen.h`) |
| [ARCHITECTURE-PHASE2.md](ARCHITECTURE-PHASE2.md) | First design for separate components composed by Rust |
