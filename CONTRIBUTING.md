# Contributing

How to build, test and change Margen. Read the [README](README.md) for what the project is and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for how it is put together.

## Setup

You need Linux, Rust (stable), clang 20 and the development packages for GLib, ICU, HarfBuzz and libxml2:

```bash
sudo apt install clang-20 lld-20 pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev
```

`.cargo/config.toml` points Cargo at `clang-20`; set `CC` and `CXX` to override.

## Building and testing a crate

```bash
cargo test -p cssparse
```

Compiling a crate's C++ takes a while and a lot of memory. To build remotely instead, use [`scripts/margen-build`](scripts/margen-build), which runs the same `cargo build` and `cargo test` on a 16-core [Depot](https://depot.dev) machine with a shared compiler cache:

```bash
scripts/margen-build cssparse htmlparse
```

It needs the Depot CLI, `depot login`, and `depot init` in the repo root once (this writes `depot.json`, which is not committed).

## Changing engine code

- Edit engine code where it lives. Each C++ file exists exactly once: in `crates/<crate>/native/` of the crate that owns it, or in [`webkit/`](webkit/) while no crate has claimed it yet. There are no copies to regenerate.
- To start a crate or give a crate more code, move the files out of `webkit/` with `git mv` (keep their `Source/...` paths under `native/`) and list the `.cpp` files in the crate's `native/sources.txt`. Headers of lower crates stay where they are: depend on that crate instead. [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md#how-code-reaches-a-crate) has the details.
- Keep dependencies pointing down. If lower-layer code reaches into a higher layer, cut the reach (an interface in the lower layer, or move the code); do not add a dependency upward.
- Never add placeholder definitions just to make something link, and never weaken or skip a test. If a feature is removed on purpose, record it in [docs/STUBS.md](docs/STUBS.md).
- Record design decisions in [docs/DECISIONS.md](docs/DECISIONS.md) (append only).

Checks to run before asking for review:

```bash
python3 scripts/check-one-owner.py   # every file is in one crate only, and gone from webkit/
scripts/margen-build <the crates you touched and the crates above them>
python3 scripts/check-doc-links.py   # if you changed any Markdown: links and anchors resolve
```

To check that an edited engine file still compiles, especially one in `webkit/` that no crate builds yet, run `scripts/margen-vendor --syntax-check <file>`. It runs `-fsyntax-only` on Depot against a tree rebuilt from the crates and `webkit/`; it does not regenerate or copy anything into the crates. Files that already fail are listed in `scripts/native/syntax-baseline.txt`.

The reference-build check, [`scripts/check-quick.sh`](scripts/check-quick.sh), builds the whole engine with CMake and runs the quick reftest sample. Since the crates hold their own code, the whole engine is no longer in `webkit/`, so that check runs only on the tree as it was before (see [scripts/README.md](scripts/README.md#the-reference-build-whole-engine-cmake)).

## Branches and pull requests

- `main` is the only long-lived branch and is always kept building.
- Work on a short-lived branch (`<topic>`, or `agent/<work item>` for work done by an agent), and open a pull request into `main`.
- Each pull request gets an independent review against its work item's acceptance criteria before it merges. (Older documents call a work item a "package"; it is not a Cargo package.) Pull requests are squash-merged, so `main` has one commit per change.
- Write commit messages as a short summary line, a blank line, then what changed and why.

## Repository map

| Path | What |
|---|---|
| [`crates/`](crates/) | The crates; each has its own README |
| [`webkit/`](webkit/) | The part of the WebKit fork that no crate has claimed yet; it shrinks as crates take their files |
| [`docs/`](docs/) | Architecture, roadmap, plans and decisions ([index](docs/README.md)) |
| [`scripts/`](scripts/) | Build and check tools ([guide](scripts/README.md)) |
| [`tests/`](tests/) | Reference tests, golden lists, samples, fuzzing ([guide](tests/README.md)) |
| `.depot/` | Remote build image used by `scripts/margen-build` |
| `.cargo/` | Cargo settings (compiler choice, linker flags) |
