# Language bindings

Margen's web APIs (DOM, CSSOM, events and the rest) for six runtimes, over one C ABI described in [`docs/BINDINGS.md`](../docs/BINDINGS.md). In each language the classes have the names and behaviour of the web platform: a `Document`, an `Element`, `element.appendChild(node)`.

**Supported languages.** Margen supports Rust, C, C++, Python and Bun ([decided 2026-12-21](../docs/BINDINGS.md#supported-languages-decided-2026-12-21)). Of the packages here, Python and Bun are supported. Node, Go, C# and Swift are kept building and tested, but are not released or promised until they join that list. Rust and C come from the generator (`margen-bindgen`), not from a package here, and the C++ layer is designed but not written yet.

| Language | Folder | How it calls the library |
|---|---|---|
| JavaScript on **Bun** (first) | [js](js/README.md) | `bun:ffi`: no addon to compile, works in a `bun build --compile` executable |
| JavaScript on Node.js | [js](js/README.md) | a Node-API addon written in C |
| Python | [python](python/README.md) | `ctypes` |
| Go | [go](go/README.md) | cgo |
| C# | [csharp](csharp/README.md) | P/Invoke |
| Swift | [swift](swift/README.md) | a C module in SwiftPM |

Bun and Node are one npm package, `margen`, with the same generated classes on two backends, chosen when the library loads.

## What is tested

Everything here runs on **every push**, by [`.github/workflows/bindings.yml`](../.github/workflows/bindings.yml) on a GitHub-hosted Ubuntu Linux x86-64 runner, with each language's own toolchain installed. All of it runs against the **C test double** (below), not against the engine: the engine's crates are not linked into the bindings yet. **No language has run against the real library.**

| Language | Toolchain in CI | Shared conformance suite | The package's own tests | Also |
|---|---|---|---|---|
| Bun | Bun 1.x (`oven-sh/setup-bun`) | 33 cases run, 1 not applicable | 6 checks: backend choice, errors, `bun build --compile`, a wrong `MARGEN_BACKEND` | per-call benchmark |
| Node | Node 20 (`actions/setup-node`) | all 34 run | 34 tests of the addon backend | per-call benchmark |
| Python | CPython 3.12 (`actions/setup-python`) | all 34 run | 31 tests, among them the conformance runner | per-call benchmark; the template tests |
| Go | Go 1.22 (`actions/setup-go`) | 32 run, 2 not applicable | the package's tests | per-call benchmark |
| C# | .NET 8 (`actions/setup-dotnet`) | 33 run, 1 not applicable | 27 xunit tests | per-call benchmark |
| Swift | Swift 5.10 on Linux (the `swift:5.10` image: `setup-swift` does not support the runner's Ubuntu) | 31 run, 3 not applicable | 19 XCTest cases | per-call benchmark |

- The **conformance suite** ([conformance](conformance/README.md)) is one language-neutral list of 34 behaviours that every language runs in full: handles and reference counts, object identity, strings (UTF-8, embedded NUL, non-ASCII, empty, very long), nullable and optional values, exceptions and the last error, callbacks in both directions, inheritance and downcasting, releasing from another thread, and the document-thread rule. A case that a language cannot run (Go has no unpaired surrogate to build; Swift closures cannot throw) says so in the case file, with the reason; that is the only way to skip. A script, `conformance/check.py`, fails the build when any language did not report a case. The last job of the workflow runs it over all six reports.
- The **generated files** are checked too: `render.py --check` (every language's generated classes are what the templates write now) and `margen-bindgen --check` (the C headers, glue and Rust wrappers).
- **Rust** uses the same C ABI, but its generated wrappers declare the whole ABI (some 1,800 functions) and the test double implements a few dozen, so it does not run against the test double. The generator's own tests check the Rust output; see [`docs/DECISIONS.md`](../docs/DECISIONS.md).
- Not tested here, because no CI job runs them: Windows and macOS (the code is written for them; the Bun backend's Windows argument passing in particular has never run), and the real library.

Run them yourself: `sh test.sh` runs the template tests and the tests of every language whose toolchain is installed, and lists the rest as skipped. Each language has its own `test/run.sh` (JavaScript: `js/test/run.sh node` or `bun`).

## What is in each folder

Each language package has the same parts:

1. a **runtime layer**, written by hand: finding the library, strings, ownership of objects, errors, callbacks and the document thread. It follows the rules of the ABI document and is the same shape in every language;
2. the **generated code**, one class per interface (`dom.py`, `Dom.cs`, ...). Do not edit it: it is written by the templates in [templates](templates/README.md);
3. **tests**: the shared conformance runner and the language's own tests, against the test double, which also check that nothing leaks;
4. a **benchmark** (`bench/`) of what one call costs.

## The test double

[testdouble](testdouble) is a small C library that implements the part of the DOM that the tests need (documents, elements, events, listeners, class lists) behind the real C ABI. It lets every language be tested before the real library exists, and it counts live objects, live strings and calls from the wrong thread, so that a leak or a threading mistake in a binding fails a test. It is built with `cc` alone: `testdouble/build.sh`.

It is for tests only; it is never shipped.

## The templates

[templates](templates/README.md) holds the templates `margen-bindgen` fills for each interface, and documents the format of the description it reads. `templates/render.py` is the reference renderer, and `templates/sample-dom.json` is the sample description used to make the checked-in generated files.

## Cost of a call

`python3 bench.py` builds the test double and prints this table for every language whose toolchain is installed (`python3 bench.py go python` for some). The test double does almost no work inside a call, so the numbers are the cost of the binding itself: converting the arguments, crossing into the library, and wrapping the result. The cases are the same everywhere:

- **no-op call**: a function of the library that does nothing (`margen_abi_version`): the bare crossing;
- **string round trip**: set an element's `id`, read it back (two crossings, a string each way);
- **handle retain and release**: read `firstChild`: the library retains the child, and the wrapper releases it when it is dropped (in the languages with a garbage collector the release happens after a collection and is queued for the document thread, so that cost is in the number);
- **callback**: dispatch an event to one listener whose function does nothing: the library calls the binding.

Nanoseconds per operation (the best of four timed runs), on a shared GitHub-hosted Linux x86-64 runner with 4 virtual cores, each language built the way its tests are (optimised where the language has the choice: Go and C# by default, Swift in release mode):

| Case (ns per operation) | python | node | bun | go | csharp | swift |
|---|---:|---:|---:|---:|---:|---:|
| no-op call                | 256 | 14 | 2 | 35 | 1 | 1 |
| string round trip         | 5808 | 247 | 690 | 278 | 154 | 112 |
| handle retain and release | 1600 | 276 | 181 | 498 | 97 | 41 |
| callback                  | 3613 | 443 | 776 | 992 | 140 | 81 |

How to read it: the numbers are from one shared machine on one day and vary by a few tens of percent from run to run, so compare orders of magnitude, not neighbours. The no-op calls of C# and Swift are at the floor of what the timer can resolve (the foreign call is a direct call there). Python's `ctypes` pays hundreds of nanoseconds for every call; JavaScript and the compiled languages pay tens or less. What the table says for design is in [Cost of a call](../docs/BINDINGS.md#cost-of-a-call): one crossing per call, no thread hop, strings converted once, so batch coarse-grained calls.
