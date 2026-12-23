# The conformance suite

One list of behaviours that **every** language binding must have, written once in [cases.json](cases.json) and run by every language. It is the answer to "does the Go binding do what the Python one does about embedded NULs, about a listener that fails, about releasing from another thread?": each one is a case here, and a language that does not run it, or that fails it, fails the build.

| Area | What it checks |
|---|---|
| `abi` | the binding's ABI version is the library's |
| `handles` | creating and navigating objects; reference counts rise and fall exactly as they should; a tree owns its children; every call balances its references |
| `identity` | two wrappers of one engine object are "the same object"; a wrapper keeps the class of the interface that returned it |
| `inheritance` | an element is a node and an event target; downcasting gives the same object as a more derived interface, or null |
| `strings` | UTF-8 round trip and non-ASCII (including outside the Basic Multilingual Plane); empty is not null; embedded NUL in both directions; a million-byte string; unpaired surrogates; lists of strings; nothing leaks |
| `nullable` | a missing string and a missing object are null |
| `optional` | an optional dictionary left out, empty or partly filled; a union given each of its types, null or nothing; a wrong type refused |
| `errors` | a failing call throws the language's error with the library's code, name and message; each failure its own; a failed call changes nothing |
| `callbacks` | the library calls the function given as a listener with the right event; the event may be kept; a listener that fails is reported and dispatch goes on; a listener may call back into the library; the callback lives exactly as long as the listener is attached |
| `threads` | a reference dropped on another thread is queued, then released on the document thread (only C and C++ run this one: every other language releases at once, through the hand-over, and says so in the case file); objects found by the garbage collector wherever it runs never call the library from the wrong thread, and calls from many threads on one document all take effect |

After every case the runner checks that the library holds no object and no string any more, and that no call came from a thread other than the document thread.

## How a case is written

A case is a list of steps, in JSON, so that no language is favoured:

```json
{
  "id": "strings.embedded-nul-is-returned-with-its-length",
  "area": "strings",
  "summary": "A string that comes back with a NUL in the middle is returned whole, not cut at the NUL.",
  "steps": [
    {"op": "Document.new", "as": "$doc"},
    {"op": "Document.createElement", "on": "$doc", "args": ["div"], "as": "$div"},
    {"op": "Element.setAttribute", "on": "$div", "args": ["data-nul", "before\u0000after"]},
    {"op": "Element.getAttribute", "on": "$div", "args": ["data-nul"], "is": "before\u0000after"},
    {"op": "Element.setId", "on": "$div", "args": ["\u0000"]},
    {"op": "Element.id", "on": "$div", "is": "\u0000"}
  ]
}
```

| Key | Meaning |
|---|---|
| `op` | the operation: `Interface.member` for the web API (`Element.getAttribute`), or one of the suite's own (below) |
| `on` | the variable holding the object the operation is called on |
| `args` | the arguments: a literal, `"$name"` for a variable, `{"dict": "EventInit", ...}` for a dictionary, `{"repeat": "x", "times": 1000}` for a long string, `{"utf16": [97, 55296, 98]}` for a string built from UTF-16 code units; `EventListener.new` takes a list of listener actions instead (below) |
| `as` | store the result in a variable (a variable is dropped when the case ends, or at `release`) |
| `is` | the result must equal this: a literal, `null`, a variable, or `{"startsWith": ..., "endsWith": ...}` |
| `throws` | the operation must fail with an error that has these fields: `kind` (`DomException` or `TypeError`), `name`, `code`, `message` |
| `var` | for `release` and `dropOnOtherThread`: the variable (not its value) |

The suite's own operations: `sameObject`, `isA` (is the value of this type of the API), `release` (drop a variable and let the language free what it can), `dropOnOtherThread`, `collect`, `drainReleaseQueue`, `log` and `reportedErrors` (what listeners logged and what the language's error handler received), and the counters of the test double: `liveObjects`, `liveStrings`, `liveCallbacks`, `pendingReleases`, `wrongThreadCalls`. A counter that depends on the garbage collector (`liveObjects`, `liveCallbacks`) is read first and, if it is not what the case expects, the runner collects garbage and reads it again, up to a limit.

A **listener action** is one of `{"log": "type"}` (also `currentTargetIs`, `eventClass`, `text`), `{"keep": "$var"}` (keep the event in a variable), `{"throw": "message"}` (fail), `{"appendChild": "tag", "document": "$doc"}` (change the tree from inside the callback).

A case may name languages that cannot run it, with the reason, under `notApplicable`: for example Go has no unpaired surrogate to build, and Swift closures cannot throw. This is the only way a language skips a case.

## Who runs it

| Language | Runner | Run by |
|---|---|---|
| Python | [`../python/tests/test_conformance.py`](../python/tests/test_conformance.py) | `python/test/run.sh` |
| Node and Bun | [`../js/test/conformance.mjs`](../js/test/conformance.mjs) (one file; it reports as whichever runtime runs it) | `js/test/run.sh node`, `js/test/run.sh bun` |
| Go | [`../go/margen/conformance_test.go`](../go/margen/conformance_test.go) | `go/test/run.sh` |
| C# | [`../csharp/tests/Margen.Tests/ConformanceTests.cs`](../csharp/tests/Margen.Tests/ConformanceTests.cs) | `csharp/test/run.sh` |
| Swift | [`../swift/Tests/MargenTests/ConformanceTests.swift`](../swift/Tests/MargenTests/ConformanceTests.swift) | `swift/test/run.sh` |

Each runner is a small interpreter: it reads `cases.json`, and has one function per operation that calls its language's API. It writes a report, one line per case (`ok ID`, `na ID reason`, `not ok ID message`), to the file named by `MARGEN_CONFORMANCE_REPORT`, and the language's `run.sh` then runs the checker on it.

## Geometry

[geometry.json](geometry.json) is a second, smaller list for the engine alone, because the test double has no layout: pages, and what their elements report through `getBoundingClientRect()`, `getClientRects()`, `offsetParent`, `offset*`, `client*` and `scroll*` in a window with the `Style` and `Layout` engines. The five supported languages run every case, and none can skip one. A case has

| Key | Meaning |
|---|---|
| `html`, `width`, `height`, `engines` | what the window is made from (`engines` defaults to `Style` and `Layout`) |
| `elements` | the values each element must report; every list of four is left, top, width, height |
| `change`, `after` | an attribute to set, and what elements must report then |
| `error` | the geometry members of this element must fail with this error, whose message says these things |

| Language | Runner | Run by |
|---|---|---|
| Rust | [`crates/margen/tests/geometry.rs`](../../crates/margen/tests/geometry.rs) | `cargo test -p margen` |
| C | [`../c/test/geometry.c`](../c/test/geometry.c) | `run-engine.sh` |
| C++ | [`../cpp/test/geometry.cpp`](../cpp/test/geometry.cpp) | `run-engine.sh` |
| Python | [`../python/tests/engine_geometry.py`](../python/tests/engine_geometry.py) | `run-engine.sh` |
| Bun | [`../js/test/geometry.mjs`](../js/test/geometry.mjs) | `run-engine.sh` |

## The checker

```sh
python3 check.py --validate         # the case file is well formed
python3 check.py --adapters         # every runner mentions every operation the cases use
python3 check.py LANGUAGE REPORT    # REPORT covers every case, none failed, and every `na` is allowed by the case
python3 check.py --all DIRECTORY    # the same for DIRECTORY/<language>.txt for every language (CI does this)
python3 check.py --self-test
```

The check fails when a language has no line for a case, a line names a case that does not exist, a case failed, or a language says `na` for a case that does not list it. Adding a case to `cases.json` therefore fails every language until each one runs it; adding an operation fails `--adapters` until every runner handles it.

## Adding to the suite

1. Add the case to `cases.json` (and the operation to `ops` and to every runner if it needs a new one).
2. Run `python3 check.py --validate`.
3. Run each language's `run.sh`. A language that cannot do what the case asks gets a `notApplicable` entry with the reason, which a reviewer reads.
