# Building remotely

Compiling Margen's C++ takes more CPU, memory and disk than a laptop comfortably has. There is one way to build it remotely: on GitHub's runners. Two tools start such a build from your working tree and bring back only the results:

- [`scripts/margen-build`](../scripts/margen-build) builds and tests crates, each on its own, on Linux, macOS or Windows, or builds them for a target with no operating system.
- [`scripts/margen-engine`](../scripts/margen-engine) builds the whole engine and runs its checks: the plumbing programs, the feature tests, the web-platform-tests subset and the WebKit LayoutTests reftests ([TESTING.md](TESTING.md)).

Contents: [How a build runs](#how-a-build-runs) · [Other systems](#other-systems) · [What a build writes](#what-a-build-writes) · [Caches](#caches) · [Times](#times) · [The engine workflow](#the-engine-workflow) · [Workflows you start by hand](#workflows-you-start-by-hand) · [The Platforms and Size workflows](#the-platforms-and-size-workflows) · [Troubleshooting](#troubleshooting)

## How a build runs

```bash
scripts/margen-build cssparse htmlparse
scripts/margen-engine --steps build,plumbing
```

Both build what is in your working tree, including changes you have not committed. That means pushing it to the repository, where [others can see it](#what-becomes-public).

Setup, once: install the [GitHub CLI](https://cli.github.com) and run `gh auth login`, with the `repo` and `workflow` scopes (the defaults). Nothing else: no other account and no repository secret.

The repository is public, so GitHub's standard runners cost nothing: four cores, 16 GB of memory, about 14 GB of disk guaranteed (the job frees more), up to 20 jobs at once and six hours per job.

A run goes like this ([`scripts/gha-build/client.sh`](../scripts/gha-build/client.sh)):

1. Your changes are written as one commit on top of your `HEAD`, through a temporary index. Your branch, index and `HEAD` are not touched. Uncommitted and untracked files are included where the build reads them ([below](#what-becomes-public)); files that git ignores are not.
2. The commit is pushed to a throwaway ref, `refs/margen-build/<mode>-<checkout>-<hash>-<time>-<random>`. It is not a branch, so the push starts none of the repository's other workflows (GitHub runs push workflows for branches and tags only).
3. The [remote build workflow](../.github/workflows/remote-build.yml) is started on `main` with that commit and the request. It runs on `main` whichever branch asked, so that every run uses the same caches.
4. The tool waits for the run, cancelling it only if it takes longer than the time limit (after a network or API error it goes back to waiting), downloads its results and deletes the throwaway ref. The ref is also deleted when the build fails or the tool is interrupted (which cancels the run too), and a ref left behind by a run that was killed is deleted at the start of the next run from the same checkout. If the ref cannot be deleted, the tool prints the command that does it.

The tool prints the run's address on standard error when the run starts, so you can follow it while you wait.

On the runner, the workflow builds in a container: the toolchain stage of a Dockerfile in [`docker/`](../docker/), built once per version of the Dockerfile and kept in the repository's packages on `ghcr.io`. It then runs the same steps in a container of that image:

- **crates**: [`scripts/gha-build/crates.sh`](../scripts/gha-build/crates.sh), the build-and-test loop (`cargo build --release -p <crate>`, then `cargo test --release -p <crate>`).
- **engine**: `scripts/margen-engine --stage`, with the context (`webkit/`, `scripts/`, `tests/`, `crates/`) and the same baselines. No build tree is kept between runs, so when `--steps` leaves out `build` the tool adds it and says so: `--steps wpt` runs `build,wpt`.

[`scripts/gha-build/runner.sh`](../scripts/gha-build/runner.sh) holds the runner's side of these steps. The other workflows that build C++ work the same way, each with a script that holds its steps:

| Workflow | Script | Runs |
|---|---|---|
| [Bindings](../.github/workflows/bindings.yml), engine job | [`bindings.sh`](../scripts/gha-build/bindings.sh) | On pull requests and `main` |
| [Examples](../.github/workflows/examples.yml) | [`examples.sh`](../scripts/gha-build/examples.sh) | On pull requests, on `main`, by hand |
| [Security](../.github/workflows/security.yml) | [`security.sh`](../scripts/gha-build/security.sh) | Every night, by hand; a short form on pull requests that change it ([FUZZING.md](FUZZING.md#on-github-the-security-workflow)) |
| [Release](../.github/workflows/release.yml) | [`release.sh`](../scripts/gha-build/release.sh) | By hand, on version tags ([DISTRIBUTION.md](DISTRIBUTION.md)) |

| Setting | Default |
|---|---|
| `MARGEN_GHA_REMOTE` | `origin`: the git remote the throwaway commit is pushed to |
| `MARGEN_GHA_REPO` | the GitHub repository of that remote |
| `MARGEN_GHA_WORKFLOW_REF` | `main`: the branch whose version of the workflow runs. Set it to your branch to try a change to the workflow; runs on another branch share caches only with each other. |
| `MARGEN_GHA_TIMEOUT` | 360 minutes for crates, 400 for the engine, queueing included |
| `MARGEN_GHA_POLL` | 60 seconds between progress checks. Each is one call of the 5,000 an hour that GitHub allows an account. |
| `MARGEN_GHA_CACHE` | `shared`: the name of the set of caches the run uses. Another name starts with empty caches and keeps its own, to measure a cold build or to try a change to the build without filling the shared caches. |

To use it from a fork, enable Actions on the fork and keep its `main` up to date with this repository; the tool pushes to your fork's `origin` and runs the fork's workflow.

### Other systems

`MARGEN_BUILD_SYSTEM` chooses what `margen-build` builds for. The default is `linux`:

| Value | What happens | Runner |
|---|---|---|
| `linux` | Builds and tests the crates | Ubuntu 24.04, in the toolchain image |
| `macos` | Builds and tests them | macOS 15 on Apple silicon |
| `windows` | Builds and tests them, with [the linker option they need there](PLATFORMS.md#the-linker-option-on-windows) | Windows Server 2022, x86-64 |
| `thumbv7em-none-eabihf`, `wasm32-unknown-unknown` | Builds them for a target with no operating system, C++ included, without the ready-made platform host. Nothing can run the tests, so the result line says `test=NONE`, and the exit status is 0 when every crate built | Ubuntu 24.04 |

```bash
MARGEN_BUILD_SYSTEM=windows scripts/margen-build cssparse htmlparse
```

macOS and Windows have no container image to build in, so [`scripts/gha-build/system.sh`](../scripts/gha-build/system.sh) installs the compiler and the libraries on the runner first, and the same [`crates.sh`](../scripts/gha-build/crates.sh) runs after it. What works on each system is in [PLATFORMS.md](PLATFORMS.md).

### What becomes public

Everyone who can read the repository can see what a build pushes, and this repository is public. What is pushed:

- the commits of your branch, also those you have not pushed yet;
- your uncommitted changes and untracked files, only in the places the build reads. For `margen-build` these are `Cargo.toml`, `Cargo.lock`, `.cargo/`, `crates/`, `examples/`, `bindings/conformance/cases.json`, `geometry.json` and `animations.json`, `docker/` and `scripts/gha-build/`; for `margen-engine` they are `webkit/`, `scripts/`, `tests/`, `crates/` and `docker/`.

Deleting the throwaway ref does not erase the commit. GitHub can go on serving it to anyone who has its id, which the run's log shows, and the run's logs and results stay on the run's page until they expire. Keep secrets, and code you do not want to publish, out of those places, or build with Cargo on your own machine.

## What a build writes

| Tool | Directory | Files |
|---|---|---|
| `margen-build` | `.margen-build/` | `<crate>.build.log`, `<crate>.test.log`, `results.txt` (the result lines printed at the end), `sizes.tsv` (the size of what each crate built, in bytes), `sccache.txt` (compiler cache statistics), and `gha.log`, the remote run's log with its address |
| `margen-engine` | `build/.margen-engine/` | `result/` with `summary.txt` (one line per step, then `result: PASS` or `FAIL`) and the step logs and results that [TESTING.md](TESTING.md#running-it-yourself) lists, and `gha.log` |

Exit codes: `margen-build` gives 0 when every crate built and passed its tests, 1 when one did not or the remote build did not finish, 2 for a usage or setup error. `margen-engine` gives 0 when every step passed, 1 when a step failed, 2 for a usage or infrastructure error.

## Caches

| Cache | How it is kept |
|---|---|
| Crates' compiler cache (sccache, Rust and C++) | GitHub Actions cache (`SCCACHE_GHA_ENABLED`) |
| The same for the [other systems](#other-systems) | GitHub Actions cache: one archive per system (150 to 500 MB), restored at the start, saved at the end, older entries deleted |
| Cargo registry | GitHub Actions cache, keyed by `Cargo.lock` |
| Crates' `target/` | Not kept: a fresh checkout's file times make Cargo rebuild the workspace crates anyway |
| Engine build tree | Not kept: each run configures afresh |
| Engine compiler cache (ccache) | GitHub Actions cache: restored at the start, saved at the end, older entries deleted |
| Sanitizer and fuzzer builds' compiler cache (sccache) | GitHub Actions cache: one archive for each of the three jobs, at most 1 GB, restored at the start and saved at the end, the older one deleted |
| Test-suite checkouts (WPT, LayoutTests) | GitHub Actions cache, keyed by the pinned revisions and saved only once completely fetched |
| Toolchain images | `ghcr.io/<owner>/<repository>-<cargo, engine, bindings...>-toolchain:<hash of the Dockerfile>` |

A GitHub Actions cache entry written on one branch can be read only on that branch, and entries written on `main` everywhere. That is why the tools start the workflow on `main`. A pull request reads `main`'s caches. Its crate builds add nothing to them, because only its own later runs could use what they add. The repository's cache space is limited (10 GB) and the oldest entries go first, so the engine job keeps only the two newest of its compiler caches.

Every cache on GitHub Actions belongs to a named set, `shared` unless `MARGEN_GHA_CACHE` names another. A new name starts with empty caches; that is how the cold times below were measured.

## Times

Measured on 2026-12-22 on standard GitHub-hosted runners (four cores). Cold means empty caches; warm means that the caches held a build of the same tree. The time is the whole command, including the upload, queueing and the download of results.

| Command | Cold | Warm |
|---|---:|---:|
| `margen-build htmlparse domtree cssstyle boxlayout` | 70 min 26 s | 14 min 22 s |
| `margen-engine` (every step) | 87 min 36 s | 3 min 52 s |

Per crate, building and testing:

| Crate | Cold | Warm |
|---|---:|---:|
| `htmlparse` | 203 s | 34 s |
| `domtree` | 1,812 s | 219 s |
| `cssstyle` | 1,470 s | 232 s |
| `boxlayout` | 666 s | 297 s |

The crates are built in that order in one run, so each also uses what the ones before it compiled. In the warm run every compile came from the cache (4,037 hits, no misses); what remains is fetching the objects one by one from GitHub's cache service, linking, and running the tests. The engine is the other way round: its compiler cache arrives as one archive, so a warm engine run is much faster than a warm run of the crates. How much a run saves depends on how much changed since the cached one: after seven pull requests had been merged to `main`, among them changes to widely included style headers, the same two commands took 51 min 45 s (crates, 72% of the compiles from the cache) and 60 min 4 s (engine, 80%).

## The engine workflow

The [engine workflow](../.github/workflows/engine.yml) runs on every pull request to `main` and every push to `main`. It runs the engine job of the remote build workflow on a GitHub-hosted runner, with the shared caches of `main`. A failed step fails the workflow. The results are kept as the `engine-results` artifact, shown in the job summary and, after a push to `main`, written into the README.

## Workflows you start by hand

`margen-build` and `margen-engine` are for crates and the engine. The other checks that build C++ run as workflows. A pull request starts most of them by itself. To run one on a branch you pushed:

| To check | Command |
|---|---|
| The language bindings against the real engine | `gh workflow run bindings.yml --ref <branch>` |
| Some crates with AddressSanitizer and UndefinedBehaviorSanitizer | `gh workflow run security.yml --ref <branch> -f run=sanitizers -f crates="htmlparse cssparse"` |
| The fuzz targets, ten minutes each | `gh workflow run security.yml --ref <branch> -f run=fuzzers -f fuzz_seconds=600` |
| The script tests under Bun, and the whole engine | `gh workflow run engine.yml --ref <branch>` |
| The examples | `gh workflow run examples.yml --ref <branch>` |
| A release, without publishing anything | `gh workflow run release.yml --ref <branch>` |

`gh run watch` follows a run, and `gh run download <run> -D <directory>` fetches its results. A run on a branch reads the caches of `main` and keeps its own for the next run on that branch.

## The Platforms and Size workflows

Both build through the same remote build workflow, on GitHub-hosted runners with no secret, on every pull request and every push to `main`:

- The [Platforms workflow](../.github/workflows/platforms.yml) builds the core crates on all five [systems](#other-systems) and tests them on the three that can run them. A pull request builds the crates its changes can affect: those with a changed file and every crate that uses one of them ([`core-crates.py`](../scripts/gha-build/core-crates.py)). A change to something all crates share, such as `Cargo.lock` or the build scripts, builds all of them. To run it by hand on any commit: `gh workflow run platforms.yml -f sha=<commit>`.
- The [Size workflow](../.github/workflows/size.yml) builds every package and compares its size with the [budget](SIZE.md). The engine is measured on `main` and in manual runs only. To measure any commit by hand: `gh workflow run size.yml -f sha=<commit>`.

## Troubleshooting

- **The run's progress**: `gha.log` has the address of the run on GitHub; the job's log there shows every step.
- **"could not start .github/workflows/remote-build.yml"**: the workflow must exist on the branch named by `MARGEN_GHA_WORKFLOW_REF` (`main` by default), and GitHub must know it, which it does once the file is on the default branch.
- **Left-over throwaway refs**: `git ls-remote origin 'refs/margen-build/*'` lists them and `git push origin --delete <ref>` deletes one. The next run from the same checkout deletes its own.
- **No result on GitHub Actions**: the run may have hit the time limit or a runner problem; `gha.log` says which, and the run's page has the details. A run that stopped part of the way keeps the crates it finished: `margen-build` prints their lines, names each crate that has no result, and exits with 1.
