# Contributing

How to build, test and change Margen. Read the [README](README.md) for what the project is and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for how it is put together.

Contents: [Ways to help](#ways-to-help) · [Setup](#setup) · [Building and testing a crate](#building-and-testing-a-crate) · [Changing engine code](#changing-engine-code) · [Checks](#checks) · [Licensing of your contribution](#licensing-of-your-contribution) · [Branches and pull requests](#branches-and-pull-requests) · [The README's pictures and numbers](#the-readmes-pictures-and-numbers) · [Repository map](#repository-map)

## Ways to help

- **Report a bug or ask a question.** Open an [issue](https://github.com/Daftscientist/margen/issues/new/choose); the forms ask for what we need to reproduce a problem. [SUPPORT.md](SUPPORT.md) says where each kind of question goes.
- **Suggest a feature.** Check the [roadmap](docs/ROADMAP.md) first, then open a feature request.
- **Change something.** Small fixes can go straight to a pull request. For a larger change, open an issue first so the approach can be agreed before you do the work.
- **Report a security problem in private.** See [SECURITY.md](SECURITY.md); do not open a public issue with the details.

Everyone taking part is expected to follow the [code of conduct](CODE_OF_CONDUCT.md).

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

Compiling a crate's C++ takes a while and a lot of memory. To build remotely instead, use [`scripts/margen-build`](scripts/margen-build), which runs the same `cargo build` and `cargo test` on a remote machine with a shared compiler cache, on what is in your working tree:

```bash
scripts/margen-build cssparse htmlparse
```

It has two backends, which give the same results ([docs/BUILDING.md](docs/BUILDING.md)):

- **Depot**: a 16-core [Depot](https://depot.dev) builder. Needs the Depot CLI, `depot login`, and `depot init` in the repo root once (this writes `depot.json`, which is not committed).
- **GitHub Actions**: a GitHub-hosted runner, free for this public repository. Needs only the [GitHub CLI](https://cli.github.com), logged in with `gh auth login`. It pushes your commits and changes to the repository, where anyone can see them, possibly also after the build ([what becomes public](docs/BUILDING.md#what-becomes-public)).

By default it uses Depot when you have a Depot login, and GitHub Actions only when you do not or when Depot gives no result; set `MARGEN_BUILDER=depot` or `MARGEN_BUILDER=gha` to choose.

## Changing engine code

- Edit engine code where it lives. Each C++ file exists exactly once: in `crates/<crate>/native/` of the crate that owns it, or in [`webkit/`](webkit/) while no crate has claimed it yet. There are no copies to regenerate.
- To start a crate or give a crate more code, move the files out of `webkit/` with `git mv` (keep their `Source/...` paths under `native/`) and list the `.cpp` files in the crate's `native/sources.txt`. Headers of lower crates stay where they are: depend on that crate instead. [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md#how-code-reaches-a-crate) has the details.
- Keep dependencies pointing down. If lower-layer code reaches into a higher layer, cut the reach (an interface in the lower layer, or move the code); do not add a dependency upward.
- Never add placeholder definitions just to make something link, and never weaken or skip a test. If a feature is removed on purpose, record it in [docs/STUBS.md](docs/STUBS.md).
- Record design decisions in [docs/DECISIONS.md](docs/DECISIONS.md) (append only).

### Checks

Run these before asking for review:

```bash
python3 scripts/check-one-owner.py   # every file is in one crate only, and gone from webkit/
python3 scripts/check-deps.py        # each crate depends only on what docs/ARCHITECTURE.md allows it
scripts/margen-build <the crates you touched and the crates above them>
python3 scripts/check-doc-links.py   # if you changed any Markdown: links and anchors resolve
python3 scripts/crate-licence.py     # licences: REUSE.toml, docs/licences.tsv and each crate's `license` are current
```

Every push and every pull request also runs the [Checks workflow](.github/workflows/checks.yml) on GitHub: the one-owner check, the licence checks (`reuse lint` and `scripts/crate-licence.py`), the link check, the Cargo workspace against its lock file, and the self-tests of the checking tools (including the one of the tool that carries WebKit's upstream fixes into the crates, [`scripts/upstream-sync.py`](scripts/upstream-sync.py)). It does not build or test the crates, because compiling the engine's C++ takes too long there; `scripts/margen-build` does that.

If you changed a parser, selector matching or style computation, also run the sanitizers and the fuzzers on the crates concerned. On GitHub, for a branch you pushed:

```bash
gh workflow run security.yml --ref <branch> -f crates="htmlparse cssparse" -f fuzz_seconds=60
```

Or on Depot, set up as for `scripts/margen-build`:

```bash
scripts/margen-sanitize htmlparse cssparse        # the crates' tests under AddressSanitizer and UndefinedBehaviorSanitizer
scripts/margen-fuzz css_stylesheet css_values     # the libFuzzer targets in fuzz/, 60 seconds each
```

[SECURITY.md](SECURITY.md) and [fuzz/README.md](fuzz/README.md) say what they cover. On `main` they run every night ([Security workflow](.github/workflows/security.yml)).

Every pull request to `main` also runs the [engine workflow](.github/workflows/engine.yml): it builds the whole engine from the crates (on Depot when the repository has Depot credentials, otherwise on a GitHub-hosted runner), runs the plumbing programs, the feature tests, the web-platform-tests subset and the WebKit LayoutTests reftests, and fails if a test that passed stops passing. `scripts/margen-engine` runs the same job from your checkout, with the same two backends as `scripts/margen-build`. What it runs, the current results and how to update a baseline are in [docs/TESTING.md](docs/TESTING.md).

To check that an edited engine file still compiles, especially one in `webkit/` that no crate builds yet, run `scripts/margen-vendor --syntax-check <file>`. It runs `-fsyntax-only` on Depot against a tree rebuilt from the crates and `webkit/`; it does not regenerate or copy anything into the crates. Files that already fail are listed in `scripts/native/syntax-baseline.txt`.

The reference-build check, [`scripts/check-quick.sh`](scripts/check-quick.sh), builds the whole engine with CMake and runs the quick reftest sample. Since the crates hold their own code, the whole engine is no longer in `webkit/`, so that check runs only on the tree as it was before (see [scripts/README.md](scripts/README.md#the-reference-build-whole-engine-cmake)).

## Licensing of your contribution

Margen is licensed file by file ([LICENSE.md](LICENSE.md), [docs/LICENSING.md](docs/LICENSING.md)). What you write is licensed the way the file you add or change already is:

- **New files that you write** (Rust, scripts, tests, documents, C headers and glue) are **`MIT OR Apache-2.0`**, the project's licence for its own code. Start the file with
  a comment holding `MIT OR Apache-2.0` as the `SPDX-License-Identifier` and `<year> Margen contributors` as the `SPDX-FileCopyrightText` (the first lines of any script show how) (a Markdown file or a data file needs no header: [`REUSE.toml`](REUSE.toml) covers it).
- **Changes to a file that came from WebKit or another project** stay under that file's licence, and its header and copyright notices stay as they are. Say in your pull request which file you changed.
- **Do not copy code into a new file** from WebKit, a browser engine or any other project unless its licence allows it and you keep its notice. Code written from the specifications, without reading a copyleft implementation, is how a crate stays free of the LGPL ([docs/DECISIONS.md](docs/DECISIONS.md), "when a crate may be rewritten in Rust, and how the licence stays clean").
- **A new file with a licence notice of its own** (code taken from elsewhere) needs its row in the licence files: run `python3 scripts/crate-licence.py --write` and commit what it changes.

**Inbound is outbound.** By contributing, you agree that your contribution is licensed under the licence of the file it goes into, and, for a new file, under `MIT OR Apache-2.0`. You keep your copyright. There is no separate contributor agreement; instead each commit carries a sign-off, the [Developer Certificate of Origin](https://developercertificate.org/): you add the line `Signed-off-by: Your Name <you@example.com>` with `git commit -s`, and by it you state that you wrote the change or have the right to submit it under that licence. Reviewers check for the sign-off; there is no automated check yet. Work that the maintainers do, or have their coding agents do, is contributed on the same terms.

## Branches and pull requests

- `main` is the only long-lived branch and is always kept building.
- Work on a short-lived branch (`<topic>`, or `agent/<work item>` for work done by an agent), and open a pull request into `main`.
- Fill in the [pull request template](.github/PULL_REQUEST_TEMPLATE.md): what changed and why, how it was checked, and the checklist.
- Each pull request gets an independent review against its work item's acceptance criteria before it merges. (Older documents call a work item a "package"; it is not a Cargo package.) Pull requests are squash-merged, so `main` has one commit per change.
- Write commit messages as a short summary line, a blank line, then what changed and why.
- Commit a changed `Cargo.lock` on its own, as the last commit of the branch.

## The README's pictures and numbers

- The [README](README.md) is the short, friendly front page. Put detail in the page it links to: what works in [docs/STATUS.md](docs/STATUS.md), the crates in [docs/CRATES.md](docs/CRATES.md). When a crate is added or a part starts working, update that page, and the README's short status table if its line changes. Its pictures are drawn by a script: see [docs/assets/README.md](docs/assets/README.md).
- The crate, test and line counts in the README's badges are made by [`scripts/readme-stats.py`](scripts/readme-stats.py). `python3 scripts/readme-stats.py --write` refreshes them, with the date they were counted. They are not refreshed on every change; the Checks workflow prints the current counts and warns when the README is behind.

## Repository map

| Path | What |
|---|---|
| [`crates/`](crates/) | The crates; each has its own README |
| [`bindings/`](bindings/) | The language packages over the C ABI, their templates and test double ([guide](bindings/README.md)) |
| [`webkit/`](webkit/) | The part of the WebKit fork that no crate has claimed yet; it shrinks as crates take their files |
| [`docs/`](docs/) | Architecture, roadmap, plans and decisions ([index](docs/README.md)) |
| [`scripts/`](scripts/) | Build and check tools ([guide](scripts/README.md)) |
| [`tests/`](tests/) | Reference tests, golden lists, samples, fuzzing ([guide](tests/README.md)) |
| `.github/` | The workflows (checks, the engine, the remote builds), and the issue and pull request templates |
| `.depot/` | The remote build images, used by both backends of `scripts/margen-build` and `scripts/margen-engine` |
| `.cargo/` | Cargo settings (compiler choice, linker flags) |
