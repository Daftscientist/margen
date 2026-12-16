# Margen: notes for coding agents

Humans: see [CONTRIBUTING.md](CONTRIBUTING.md). Everything here applies on top of it.

Orient from, in order: [README.md](README.md) (what Margen is), [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) (crates and rules), [docs/ROADMAP.md](docs/ROADMAP.md) (current work), then the plan for your crate in [docs/plans/](docs/plans/).

Rules:

- Edit engine code only in `webkit/`; `crates/*/native/` is generated. Commit regenerated `native/` and `Cargo.lock` as a separate final commit.
- Every C++ file has exactly one owning crate (`scripts/check-one-owner.py`). Never vendor a lower crate's code into your crate to make it link.
- Never add placeholder definitions to satisfy the linker, and never weaken, skip or delete tests. Cut wrong-direction dependencies properly; record deliberate scope removals in `docs/STUBS.md` and decisions in `docs/DECISIONS.md` (both append only).
- Build and test with `scripts/margen-build <crate...>` (remote). Do not run the whole-engine CMake build or compile WebKit C++ locally unless asked.
- Work on your own branch, edit only the paths your task owns, commit after each green step, push, and open a pull request into `main`. Do not merge.
- Machine-specific details (hosts, accounts, tokens) never go into tracked files.
