# Platforms

Which systems Margen's core runs on, what it needs from them, and how that is checked. The core is the 32 crates that hold the engine: everything in [`crates/`](../crates/) except the platform hosts, the load adapter and the build, generator and test tools.

## What works

| System | Core crates build | Their tests pass | Notes |
|---|---|---|---|
| Linux, x86-64 | yes | yes | The reference. The only system with [prebuilt packages](INSTALL.md) |
| macOS 15, Apple silicon | yes | yes | Homebrew's clang 20 and libraries, the system's C++ library |
| Windows, x86-64 | yes | yes | MSYS2's clang and libraries, with Rust's `x86_64-pc-windows-gnullvm` target ([why not MSVC](#windows)). Every program and library that links the crates, `libmargen` included, needs [a linker option](#the-linker-option-on-windows) |
| `thumbv7em-none-eabihf` (Arm Cortex-M4 and M7, no operating system) | yes, as libraries | cannot run there | [What a program still needs](#targets-with-no-operating-system) |
| `wasm32-unknown-unknown` (WebAssembly, no operating system) | yes, as libraries | cannot run there | The same |

"Core crates" means all 32, C++ included. `paintcompose` is among them, but its own build compiles no C++ yet on any system; the engine workflow builds that C++, on Linux ([STATUS.md](STATUS.md)).

The [Platforms workflow](../.github/workflows/platforms.yml) checks every row. On `main` it builds all 32 crates on all five; on a pull request, the crates that the change can affect, which is all of them when something they share changes. A failure on any system fails the run: no job is allowed to fail. It runs on GitHub's own runners and needs no secret, so it also runs for pull requests from forks.

## What is not there yet

- **No program runs without an operating system yet.** The two targets are checked by building the libraries. Nothing has been linked into a program for them, so nobody has seen a page laid out on a microcontroller or in a browser's WebAssembly.
- **Only the crates run on macOS and Windows.** The whole-engine test build (web-platform-tests, WebKit's reference tests), the language packages, the examples and the prebuilt `libmargen` are Linux on x86-64 only.
- **On Windows the crates do not link without an option** that lets the linker go on when a function is missing ([below](#the-linker-option-on-windows)).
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
- **Whatever links the crates needs the linker option `/force:unresolved`**: your program, the crates' test programs, and `libmargen` when you build it from the `margen` crate.

### The linker option on Windows

Set it before you build. `margen-build` and CI do it for you ([`system.sh`](../scripts/gha-build/system.sh)); on your own machine it is yours to set, also for a project of your own that uses the crates, because a crate cannot set it for the program that uses it:

```bash
export CARGO_TARGET_X86_64_PC_WINDOWS_GNULLVM_RUSTFLAGS="-Clink-arg=-Wl,-Xlink=/force:unresolved"
export CARGO_TARGET_X86_64_PC_WINDOWS_GNULLVM_RUSTDOCFLAGS="-Clink-arg=-Wl,-Xlink=/force:unresolved"
```

(In PowerShell: `$env:NAME = "value"`.) The second line is for the examples in the documentation, which `cargo test` builds as programs. A program that only loads a finished `margen.dll` through its C API needs neither.

**Why.** The crates contain functions that call C++ which is in no crate they are linked with: a crate above them, or a part of WebKit that no crate compiles. Nothing is expected to call those functions. On Linux and macOS the linker drops them first and then has nothing to look for. The Windows linker looks first, and without the option it stops with "undefined symbol" errors.

**What it means for you.**

- The link of `margen.dll` names 45 missing functions (December 2026), among them the pasteboard's, the drag image's and those that measure SVG text. The linker reports them as warnings and leaves the calls to them pointing at nothing. **A program that did reach such a call would crash.**
- We expect that none can be reached: the same code on Linux links with every missing function an error. On Windows nothing checks it except the tests, which pass.
- A function that is missing by mistake does not fail the Windows build either. The Linux and macOS builds are the ones that catch it. When something crashes on Windows only, look for "undefined symbol" in the build's output first.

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
