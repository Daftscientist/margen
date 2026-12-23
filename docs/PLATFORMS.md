# Platforms

Which systems Margen's core runs on, what it needs from them, and how that is checked. The core is the 32 crates that hold the engine: everything in [`crates/`](../crates/) except the platform hosts, the load adapter and the build, generator and test tools.

## What works

| System | Core crates build | Their tests pass | Notes |
|---|---|---|---|
| Linux, x86-64 | yes | yes | The reference. The only system with [prebuilt packages](INSTALL.md) |
| macOS 15, Apple silicon | yes | yes | Homebrew's clang 20 and libraries, the system's C++ library |
| Windows, x86-64 | yes | yes | MSYS2's clang and libraries, with Rust's `x86_64-pc-windows-gnullvm` target ([why not MSVC](#windows)) |
| `thumbv7em-none-eabihf` (Arm Cortex-M4 and M7, no operating system) | yes, as libraries | cannot run there | [What a program still needs](#targets-with-no-operating-system) |
| `wasm32-unknown-unknown` (WebAssembly, no operating system) | yes, as libraries | cannot run there | The same |

"Core crates" means all 32, C++ included. `stylecompose` and `paintcompose` are among them, but their own build compiles no C++ yet on any system; the engine workflow builds theirs, on Linux ([STATUS.md](STATUS.md)).

The [Platforms workflow](../.github/workflows/platforms.yml) checks every row. On `main` it builds all 32 crates on all five; on a pull request, the crates that the change can affect, which is all of them when something they share changes. A failure on any system fails the run: no job is allowed to fail. It runs on GitHub's own runners and needs no secret, so it also runs for pull requests from forks.

## What is not there yet

- **No program runs without an operating system yet.** The two targets are checked by building the libraries. Nothing has been linked into a program for them, so nobody has seen a page laid out on a microcontroller or in a browser's WebAssembly.
- **Only the crates run on macOS and Windows.** The whole-engine test build (web-platform-tests, WebKit's reference tests), the language packages, the examples and the prebuilt `libmargen` are Linux on x86-64 only.
- **Other processors**: Linux on Arm, Intel Macs and Windows on Arm have not been tried.
- **Some code still asks the operating system.** The core has 1,112 recorded places, most of them conditions in WebKit's and Skia's headers. The list may only shrink ([below](#keeping-the-core-independent)).

## What a system has to provide

The engine asks one interface, [`margen-platform`](../crates/internal/margen-platform/README.md), for everything outside it. A *host* answers. Only the first group is required:

| Group | What | If the host leaves it out |
|---|---|---|
| Required | clocks, random bytes, memory pages, the bounds of the stack, waiting | |
| Threads | threads, locks, thread-local storage | the engine runs on the program's one thread |
| Fonts | installed fonts | the [bundled fonts](FONTS.md) are used |
| Files | files that a document names: a file chosen in a form, a `file:` URL | every file is missing |
| Local time | the time zone's offset from UTC | local time is UTC |
| The machine | how much memory there is, the number of processors, the process number | the engine does not think it is short of memory; one processor |

[`margen-host-std`](../crates/hosts/margen-host-std/README.md) answers all of it on Linux, macOS and Windows, with Rust's standard library. The crates use it unless you turn off their default features. [`margen-host-test`](../crates/hosts/margen-host-test/README.md) answers it with no operating system at all. To support another system, write one host; the engine does not change ([ARCHITECTURE.md](ARCHITECTURE.md#the-platform-what-the-engine-takes-from-outside)).

## Build for a system yourself

`scripts/margen-build` takes the system from `MARGEN_BUILD_SYSTEM`. All but `linux` build on GitHub Actions, which [publishes the code you build](BUILDING.md#what-becomes-public):

```bash
MARGEN_BUILD_SYSTEM=macos scripts/margen-build cssparse
MARGEN_BUILD_SYSTEM=windows scripts/margen-build cssparse
MARGEN_BUILD_SYSTEM=thumbv7em-none-eabihf scripts/margen-build cssparse
MARGEN_BUILD_SYSTEM=wasm32-unknown-unknown scripts/margen-build cssparse
```

On your own Mac or Windows machine, [`scripts/gha-build/system.sh`](../scripts/gha-build/system.sh) has the packages and settings that work. It is written for GitHub's runners, so read it rather than run it.

## macOS

The compiler is Homebrew's LLVM 20, the version used on Linux, because Xcode's clang is a different one. The libraries (ICU, HarfBuzz, FreeType, fontconfig, libxml2 and the image codecs) are Homebrew's. A program links macOS's own C++ library.

## Windows

- **The target is `x86_64-pc-windows-gnullvm`, not MSVC.** Its C++ follows the same rules (the Itanium ABI) and the same C++ library as on every other system. Margen's copy of WebKit has no branches for Microsoft's compiler: they were removed with the other ports' code. A Rust program built for the MSVC target cannot link the crates.
- **Structures are laid out as on Linux** (`-mno-ms-bitfields`). WebKit checks the size of its style data when it compiles, and Microsoft's rules for bit fields make it larger.
- **A crate's test programs are linked with `/force:unresolved`.** Some of a crate's functions call C++ of crates above it, and its own tests never reach them. On Linux and macOS the linker drops those functions first and then has nothing to look for; the Windows linker looks first. With the option it goes on, and a test that did call one would crash. This hides a function that is really missing until a test calls it, so the Linux and macOS builds are the ones that catch it. When a test crashes on Windows only, look for "undefined symbol" in its log first.

## Targets with no operating system

The crates are built with `--no-default-features`, so with no ready-made host, and with a C++ toolchain made of parts that exist already:

| Part | Where it comes from |
|---|---|
| Compiler | clang 20, which can build for any target |
| C++ library | libc++'s own headers, with a configuration for a target that has no system: [`crates/internal/margen-build/no-os/`](../crates/internal/margen-build/no-os/). Its threads and locks are the platform host's |
| C library headers | [picolibc](https://github.com/picolibc/picolibc), a C library for small devices |
| Library headers | ICU, HarfBuzz, FreeType, fontconfig, libxml2 and the image codecs, from Ubuntu's packages |

CI checks that every object in each library is code for the target. It builds libraries and not programs, so **a program for such a target has to bring**:

1. A platform host. `margen-host-test` shows the smallest one.
2. The C library, and libc++ built with the configuration above, for the target.
3. The libraries whose headers are used, built for the target: ICU always, the others for the crates that use them. ICU also needs its data (22 to 31 MB, [SIZE.md](SIZE.md#icu-data)).
4. A memory allocator and a panic handler, as every Rust program without `std` does.

The libraries are large for a microcontroller. The Cortex-M target is here because it is the strictest check that the core needs no system: it has no threads, no files and 32-bit pointers.

## Keeping the core independent

[`scripts/check-core-portable.py`](../scripts/check-core-portable.py) looks for system headers, conditions on an operating system and the C++ library's threads and files in the core crates. What was there when the check started is recorded per file in [`scripts/core-portable-baseline.tsv`](../scripts/core-portable-baseline.tsv); anything new fails the check. The list has 1,112 occurrences, from 2,922 at the start. What is left and why is in [STUBS.md](STUBS.md) ("platforms" and the parts after it).
