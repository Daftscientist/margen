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

- Edit WebKit code only in [`webkit/`](webkit/). Never edit `crates/*/native/`; it is generated. After changing a file in `webkit/` that a crate uses, regenerate that crate with [`scripts/vendor-crates.sh`](scripts/vendor-crates.sh) and commit the result separately. This needs a configured reference build first (`scripts/configure.sh`); the vendor-stage work item will remove this requirement.
- Keep dependencies pointing down. If lower-layer code reaches into a higher layer, cut the reach (an interface in the lower layer, or move the code); do not add a dependency upward.
- Never add placeholder definitions just to make something link, and never weaken or skip a test. If a feature is removed on purpose, record it in [docs/STUBS.md](docs/STUBS.md).
- Record design decisions in [docs/DECISIONS.md](docs/DECISIONS.md) (append only).

Checks to run before asking for review:

```bash
python3 scripts/check-one-owner.py           # every C++ file has one owning crate
python3 scripts/check-vendored-snapshots.py  # native/ copies match webkit/
scripts/margen-build <the crates you touched and the crates above them>
python3 scripts/check-doc-links.py           # if you changed any Markdown: links and anchors resolve
```

Changes to `webkit/` that affect rendering should also pass the reference-build check, [`scripts/check-quick.sh`](scripts/check-quick.sh). It builds the whole engine with CMake and runs the quick reftest sample, so it needs a large machine; see [scripts/README.md](scripts/README.md#whole-engine-checks).

## Branches and pull requests

- `main` is the only long-lived branch and is always kept building.
- Work on a short-lived branch (`<topic>`, or `agent/<work item>` for work done by an agent), and open a pull request into `main`.
- Each pull request gets an independent review against its work item's acceptance criteria before it merges. (Older documents call a work item a "package"; it is not a Cargo package.) Pull requests are squash-merged, so `main` has one commit per change.
- Write commit messages as a short summary line, a blank line, then what changed and why.

## Repository map

| Path | What |
|---|---|
| [`crates/`](crates/) | The crates; each has its own README |
| [`webkit/`](webkit/) | The WebKit fork (source of truth for engine code) |
| [`docs/`](docs/) | Architecture, roadmap, plans and decisions ([index](docs/README.md)) |
| [`scripts/`](scripts/) | Build, vendoring and check tools ([guide](scripts/README.md)) |
| [`tests/`](tests/) | Reference tests, golden lists, samples, fuzzing ([guide](tests/README.md)) |
| `.depot/` | Remote build image used by `scripts/margen-build` |
| `.cargo/` | Cargo settings (compiler choice, linker flags) |
