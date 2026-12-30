# Distribution: getting Margen without compiling WebKit

Margen's engine is WebKit's C++. Compiling it takes a long time and a large toolchain, so nobody should have to do that to use it. This document is how a release is made and why it is made that way. How to install what it makes: [INSTALL.md](INSTALL.md).

**Status (2026-12-30).** The tooling is written and rehearsed ([the last run](https://github.com/Daftscientist/margen/actions/runs/52658664173)): one command builds the library, packs every package, and installs each one in a clean machine where it runs the conformance suite ([how to rehearse](#rehearsing-a-release)). **No release has been published yet.** The first needs the registry accounts listed at the [end](#what-a-release-needs). Linux on x86-64 is the only platform.

## The shape

The engine is built into one shared library, `libmargen`, by the [`margen`](../crates/margen/README.md) crate. Every supported language loads that library: C and C++ include its headers, Python calls it through a compiled module and `ctypes`, Bun through `bun:ffi`, and the Rust crate links it. So a release is **one library per platform, packed once for each language**, and every package carries exactly the library that passed the conformance suite.

```
cargo build --release -p margen          one commit, built once
        │  target/release/libmargen.so
        ▼
distribution/package.py
  sdk         margen-0.0.1-x86_64-unknown-linux-gnu.tar.gz   C and C++: lib/, include/, CMake, pkg-config, licences
  wheel       margen_engine-0.0.1-py3-none-manylinux_2_38_x86_64.whl   Python
  npm-native  @margen/margen-linux-x64-0.0.1.tgz             the library for Bun, one package per operating system and CPU
  npm         margen-0.0.1.tgz                                the JavaScript, which depends on the one above
  rust        margen-abi-0.0.1.crate, margen-0.0.1.crate     Rust, with no C++ in them
  sums        SHA256SUMS
        │
        ▼
one clean image per language installs its package and runs the 34-case conformance suite through it
```

| Language | What is published | Where | Carries the library? |
|---|---|---|---|
| Rust | the crates `margen-abi` and `margen` | crates.io | No: the build script downloads the SDK of its own release, checks its SHA-256 and links it |
| C, C++ | the SDK archive | the release page on GitHub | Yes |
| Python | the wheel `margen-engine` (`import margen`) | PyPI | Yes, with the system libraries it needs |
| Bun | the npm package `margen` and `@margen/margen-linux-x64` | npm | Yes, in the second package, which npm installs for the machine it runs on |

Node, Go, C# and Swift are not distributed: they are not supported languages ([BINDINGS.md](BINDINGS.md#supported-languages-decided-2026-12-21)). Their bindings stay in the repository and are tested against a stand-in library.

There is one package per language, not one per crate. The crates are how the source is divided; the library, the Python package and the npm package are one thing, because `libmargen` is a single file that holds the web API of all of them. A user who wants only the DOM from Rust links the crates from the repository ([INSTALL.md](INSTALL.md#from-source)). See [DECISIONS.md](DECISIONS.md), "2026-12-22: distribution".

## The Rust crates: no C++, no WebKit

The published `margen` crate is the same Rust as the workspace's, with the engine taken out. `distribution/package.py rust` stages two crates from the workspace's files, with a few exact text replacements (each one checked to occur once, so a change to the source that moves it breaks the release build instead of publishing a crate that no longer matches):

- `margen-abi` keeps the C ABI conventions in Rust (strings, handles, errors, callbacks, the document thread). Its build script, [`distribution/rust/build.rs`](../distribution/rust/build.rs), replaces the workspace's C++ build and gets `libmargen` in three ways, in this order:
  1. `MARGEN_SDK_DIR` names an unpacked SDK, which is used as it is.
  2. The SDK archive of this release for the target is downloaded from the release page, and its SHA-256 is compared with the digest that was written into the crate when it was published (`release.txt`). A different digest stops the build. The file is never used and the source build is not tried, because a file that does not match is an attack or a broken mirror, not a missing file.
  3. When nothing can be downloaded (no network, no archive for the target) or `MARGEN_BUILD_FROM_SOURCE=1`, the engine is **built from source**: the repository is cloned at the commit the release was made from, and `cargo build --release -p margen` makes the library. This is the slow path and needs git, Python 3, clang and the engine's system libraries.
- `margen` keeps the `Window` and the generated web API and links the library `margen-abi` found.

Sizes. crates.io accepts crates under 10 MB; the packager fails the release if either crate is that large. The two crates are 85 KB (`margen-abi`) and 313 KB (`margen`). The SDK, which they download, is 14 MB. The Python wheel is 33 MB and the npm package with the library 32 MB, because both also carry [the system libraries](#the-system-libraries). The npm package with the JavaScript is 230 KB.

The crates are published after the release page, because building them downloads from it. The crate embeds the digests of the archives of every target, so a crate for a version can only ever use that version's library.

## Checksums and what is verified

- Every archive is written deterministically (sorted entries, no owners, time 0), so a rebuilt file has the same SHA-256.
- `SHA256SUMS` lists every file of the release, and the publish job checks it before it uploads anything.
- The Rust crates check the SDK against the digest inside the crate (above). The wheel carries a `RECORD` of its files, as wheels do. npm and PyPI check what they store.
- The release is built once. What is installed in the clean images is the file that is published, not a rebuild.

## Licences travel with the library

`libmargen` contains WebKit-derived code under the LGPL, Margen's own code under `MIT OR Apache-2.0`, and the third-party code the crates compile in. Every package carries `LICENSE.md`, `LICENSE-MIT`, `LICENSE-APACHE`, `COPYING.LGPL-2.1`, `NOTICE.md`, the text of every licence named ([`LICENSES/`](../LICENSES)) and [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md).

`THIRD_PARTY_NOTICES.md` is written by [`distribution/notices.py`](../distribution/notices.py) from Cargo's list of the crates that are compiled into the library and from [licences.tsv](licences.tsv), and a check fails when it is out of date (`python3 distribution/notices.py --check`, in the [Distribution workflow](../.github/workflows/distribution.yml)). The wheel's and the npm package's `license` is the expression that covers the library and what the package bundles.

A lawyer has not reviewed any of this ([LICENSING.md](LICENSING.md#open-questions-for-the-legal-review)).

### The system libraries

`libmargen` links libraries of Ubuntu 24.04: FreeType, HarfBuzz, ICU, libxml2, Expat, libpng, libjpeg-turbo, libwebp and Little CMS. These need eight more: brotli, bzip2, GLib, Graphite2, PCRE2, libsharpyuv, xz and zlib. What each is for, and its licence: [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md#system-libraries). Why none is left out: [DECISIONS.md](DECISIONS.md), "2026-12-29: the system libraries of a release".

- **The wheel and the npm package carry all of them**, so that nothing has to be installed first. Each file has a name of its own (a hash of its contents is added), so that another package's copy of the same library, loaded into the same process, is not mistaken for it.
- **The SDK and the Rust crates carry none.** The user installs them ([INSTALL.md](INSTALL.md#system-libraries)), since a C, C++ or Rust program is built for one system.
- **The SDK, the wheel and the npm package with the library have their notices** in a folder `system/` (the crates hold no library, and get the SDK's folder with the download): the copyright file of each Ubuntu package, the licence files of ICU and FreeType themselves, and the licence texts that those files point to. `system/libraries.json` lists each library with its version, its licence and the address of its source.
- **They are separate files that a user can replace**, GLib with its LGPL among them: put your own build in the place of the file, under the same name.

The list is `bundled_libraries` in [`release.json`](../distribution/release.json). [`distribution/libraries.py`](../distribution/libraries.py) compares it with what is linked, and stops on a library that is missing from the list, or on the list and no longer linked:

| Where | What it looks at | When |
|---|---|---|
| [Distribution workflow](../.github/workflows/distribution.yml) | The libraries that the crates' build scripts ask for. Nothing is compiled, so it takes about a minute | Every push, and pull requests from forks that change a crate or the release |
| [Bindings workflow](../.github/workflows/bindings.yml) | The `libmargen` it has built | Every pull request |
| A release or a rehearsal | The `libmargen` it packs, and then the finished packages: every library in them is listed and has its notice | Every run |

When a new library is linked, the check fails and names it. Read the licence file of the version Ubuntu ships, add an entry with the licence of the code that is in the library's file, run `python3 distribution/notices.py --write`, and add its package to [INSTALL.md](INSTALL.md#system-libraries) and [`docker/release.Dockerfile`](../docker/release.Dockerfile) if `libmargen` calls it itself. A test compares those two with the list.

## Platforms

Linux on x86-64 with glibc 2.38 or newer (the wheel is tagged `manylinux_2_38_x86_64`, because the engine is built on Ubuntu 24.04). The tooling is written per target: `distribution/release.json` lists the targets, each with its library name, runner, wheel tag and npm platform. Adding one is a new entry and a runner that builds it, but it also needs the engine to build there, which is not the case yet ([STUBS.md](STUBS.md#distribution-2026-12-22)).

## A release, step by step

The release workflow ([`.github/workflows/release.yml`](../.github/workflows/release.yml)) runs on a pushed version tag.

1. **Tag.** `vX.Y.Z`, where `X.Y.Z` is the version in the workspace's `Cargo.toml`. The planner refuses a tag that disagrees, so the crates, the wheel and the npm packages can never carry different numbers.
2. **Build and try.** One job on a GitHub-hosted runner ([`scripts/gha-build/release.sh`](../scripts/gha-build/release.sh)) builds `libmargen`, packs everything, then installs each package in a fresh image ([`docker/release.Dockerfile`](../docker/release.Dockerfile)) that has none of Margen's tools and none of the libraries the engine needs, and runs the conformance suite through it: `pip install` of the wheel and the Python suite, `bun install` of the npm packages and the Bun suite, the SDK with pkg-config and CMake for C and C++, and the crates against a local copy of the release page (a download, a tampered download that must be refused, and a build from source with nothing to download). The job ends by checking that every file a release publishes is there and matches `SHA256SUMS`, and that every library in the packages is listed with its licence and has its notice.
3. **Publish**, only if a release tag was pushed and the build passed, in an environment named `release` that can require a person's approval: the GitHub release (the archives and `SHA256SUMS`), then PyPI, npm and crates.io.

A tag of the form `test-vX.Y.Z` is a **rehearsal**: steps 1 and 2 and nothing else. So is a manual run of the workflow, which creates no tag, and does not publish even when it is started on a release tag.

### Rehearsing a release

On GitHub, with no secret: start the Release workflow by hand on `main` or any other pushed branch.

```bash
gh workflow run release.yml --ref <branch>
```

The run's summary has one line per step, and its `release` artifact holds the files a release would publish. The job may read the repository but not write to it, and it logs in to no registry that packages are published to.

The run passes only if every step passed. The checks that need no build run in the [Distribution workflow](../.github/workflows/distribution.yml) on every push: the packaging tool's tests, the notices file, [the list of the system libraries](#the-system-libraries), and that the two published crates compile.

## What a release needs

These are settings and accounts that cannot be put in the repository. Until they exist the workflow can rehearse but not publish. The build itself needs none of them.

| What | Where | For |
|---|---|---|
| An environment named `release` | repository settings | holds the credentials below, and may require approval |
| A trusted publisher for the project `margen-engine` on PyPI: this repository, workflow `release.yml`, environment `release` | pypi.org | publishing the wheel without a token |
| The npm organisation `@margen`, and a secret `NPM_TOKEN` that can publish to it and to the package `margen` | npmjs.com | the two npm packages, with provenance |
| A secret `CARGO_REGISTRY_TOKEN` that may publish `margen` and `margen-abi` | crates.io | the crates |

Names checked on 2026-12-22: `margen` and `margen-abi` are free on crates.io and `margen` is free on npm, but **`margen` on PyPI belongs to another project**, so the wheel is the project `margen-engine`, imported as `margen` ([DECISIONS.md](DECISIONS.md), "2026-12-22: distribution"). The npm scope `@margen` still has to be created.
