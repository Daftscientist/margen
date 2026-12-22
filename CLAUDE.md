# Margen: notes for coding agents

Humans: see [CONTRIBUTING.md](CONTRIBUTING.md). Everything here applies on top of it.

Orient from, in order: [README.md](README.md) (what Margen is), [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) (crates and rules), [docs/ROADMAP.md](docs/ROADMAP.md) (current work), then the plan for your crate in [docs/plans/](docs/plans/).

Rules:

- The crates are the source of truth. Each C++ file exists once: in the `native/` of the crate that owns it, or in `webkit/` while no crate owns it. Edit it where it lives; nothing is regenerated. Commit a changed `Cargo.lock` as a separate final commit.
- To create a crate, `git mv` its files from `webkit/` into `crates/<crate>/native/` (keeping their `Source/...` paths); never copy. Reach lower crates' headers through their include roots (a dependency on that crate), never through a copy. `scripts/check-one-owner.py` fails on a file in two crates or a crate file still in `webkit/`.
- Never add placeholder definitions to satisfy the linker, and never weaken, skip or delete tests. Cut wrong-direction dependencies properly; record deliberate scope removals in `docs/STUBS.md` and decisions in `docs/DECISIONS.md` (both append only).
- Build and test with `scripts/margen-build <crate...>` (remote). Do not run the whole-engine CMake build or compile WebKit C++ locally unless asked.
- Work on your own branch, edit only the paths your task owns, commit after each green step, push, and open a pull request into `main`. Do not merge.
- New files you write start with a comment holding `MIT OR Apache-2.0` as the `SPDX-License-Identifier` and `2026 Margen contributors` as the `SPDX-FileCopyrightText` (copy the first lines of any script) (documents and data files need none). A file you take from WebKit or another project keeps its own notice and licence. After adding such a file, or moving files between crates, run `python3 scripts/crate-licence.py --write` and commit what it changes ([docs/LICENSING.md](docs/LICENSING.md)).
- Machine-specific details (hosts, accounts, tokens) never go into tracked files.
