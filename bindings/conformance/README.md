# The conformance suites

There are two. The first, [cases.json](cases.json), is about **how a binding behaves**: ownership, identity, strings, errors, callbacks, threads. It uses a small part of the web API and runs against the C test double as well as the engine. The second, [web-cases.json](#the-web-suite), is about **what the web API gives**, and needs the engine.

## The first suite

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

### How a case is written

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

### Who runs it

| Language | Runner | Run by |
|---|---|---|
| Python | [`../python/tests/test_conformance.py`](../python/tests/test_conformance.py) | `python/test/run.sh` |
| Node and Bun | [`../js/test/conformance.mjs`](../js/test/conformance.mjs) (one file; it reports as whichever runtime runs it) | `js/test/run.sh node`, `js/test/run.sh bun` |
| Go | [`../go/margen/conformance_test.go`](../go/margen/conformance_test.go) | `go/test/run.sh` |
| C# | [`../csharp/tests/Margen.Tests/ConformanceTests.cs`](../csharp/tests/Margen.Tests/ConformanceTests.cs) | `csharp/test/run.sh` |
| Swift | [`../swift/Tests/MargenTests/ConformanceTests.swift`](../swift/Tests/MargenTests/ConformanceTests.swift) | `swift/test/run.sh` |

Each runner is a small interpreter: it reads `cases.json`, and has one function per operation that calls its language's API. It writes a report, one line per case (`ok ID`, `na ID reason`, `not ok ID message`), to the file named by `MARGEN_CONFORMANCE_REPORT`, and the language's `run.sh` then runs the checker on it.

## The web suite

[web-cases.json](web-cases.json) has 60 cases for the parts of the web API that programs use most: `querySelector` and `querySelectorAll`, `matches` and `closest`, `textContent` and `innerHTML`, children, siblings and changes to the tree, attributes and classes, the URL of a link, `element.style`, `getComputedStyle` (the cascade, a pseudo-element, a change that shows at once), the CSS object model (style sheets, `insertRule`, a rule's style, `CSS.supports`, a disabled sheet), SVG (its interfaces, lengths, transforms, shapes, a filter primitive), the window's waiting tasks (`runTasks()` with mutation observers, `slotchange`, `toggle`), `matchMedia()`, the constructors of events, and forms (`FormData`, `valueAsDate`). Rust, C, C++, Python and Bun each run all of them on the engine, and the runners check that nothing leaked (after each case; in Bun, whose collector decides when an object goes, at the end).

A case is a list of steps, as in the first suite:

```json
{"op": "Document.querySelector", "on": "$document", "args": [".card"], "as": "$card"},
{"op": "Window.getComputedStyle", "on": "$window", "args": ["$card"], "as": "$style"},
{"op": "CSSStyleDeclaration.getPropertyValue", "on": "$style", "args": ["color"], "is": "rgb(102, 51, 153)"}
```

The difference is that `op` is always a member of the web API under its web name, never an operation of the suite (but for `downcast`, which views an object as a more derived interface; its argument is the interface). So no runner has a list of operations:

- **Python and Bun** look the member up on the object, by the name the package promises. Runners: [`../python/tests/test_web_conformance.py`](../python/tests/test_web_conformance.py), [`../js/test/web-conformance.mjs`](../js/test/web-conformance.mjs).
- **C, C++ and Rust** are compiled, so [`web_cases.py`](web_cases.py) writes the cases out as a program in each language, with the names and types of the API's description (`crates/margen/webapi/api.json`). A member that has another name or shape does not compile. `c/test/run.sh`, `cpp/test/run.sh` and `rust/test/run.sh` build and run them.

Every case starts from the page and the window at the top of the file. A step has `op`, `on`, `args`, `as` and `is` as above, `set` for assigning an attribute, and `throws` with the error's `name` and `code`. `new` as the member calls the interface's constructor. The values of `args`, `set` and `is`:

| Value | Meaning |
|---|---|
| `"$name"` | the object in this variable: the same one, not an equal one |
| `[...]` | a list, of strings or objects |
| `{"dict": {...}}` | a dictionary, its members under their web names |
| `{"date": 0}` | a date: a `Date` in Bun, a `datetime` in Python, the milliseconds since 1970 elsewhere |
| `{"callback": "name"}` | a listener or the function of a mutation observer |

A callback writes one line when it is called: its name, then the event's type or the `type` of each mutation record. With `"path": true` the names of the nodes of `composedPath()` follow. With `"runsTasks": true` it calls the window's `runTasks()`, which must fail, and the error's name follows. With `"fails": true` it fails after its line, and what the binding reports is a line `reported name`. (C has no way to fail, and in Rust a panic in a callback ends the program: those two write that line themselves.) The step `{"op": "log", "is": [...]}` compares the lines since the last one.

A case that leaves an object behind because of an engine bug says so in `leavesBehind`, and fails when that stops being true.

## Geometry

[geometry.json](geometry.json) is a third, smaller list for the engine alone, because the test double has no layout: pages, and what their elements report through `getBoundingClientRect()`, `getClientRects()`, `offsetParent`, `offset*`, `client*` and `scroll*` in a window with the `Style` and `Layout` engines. The five supported languages run every case, and none can skip one. A case has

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

## Animations

[animations.json](animations.json) is a fourth list, also for the engine alone: pages in a window with the `Style` and `Animations` engines, whose clock the case moves. The five supported languages run every case, and none can skip one. A case has the `html`, the `engines` when they are others, and `steps`, each with one key:

| Step | Meaning |
|---|---|
| `advance` | move the window's clock by this many milliseconds |
| `attribute` | set an attribute of an element |
| `animate` | call `element.animate()` with these keyframes and a `duration` or `options`; the steps below that name no element are about this animation |
| `call`, `currentTime` | call this method of the animation, or set its time |
| `style`, `width` | a computed value of an element, or its width in a window with `Layout` too |
| `animation`, `timing`, `keyframes` | the state of the animation, members of `effect.getComputedTiming()`, and `effect.getKeyframes()` as `[offset, computedOffset, easing, number of properties]` |
| `events` | every animation and transition event since the last such step, as `type id` |
| `count` | the length of `document.getAnimations()` |
| `fails` | this member must fail with this error, whose message says these things |

| Language | Runner | Run by |
|---|---|---|
| Rust | [`crates/margen/tests/web_animations.rs`](../../crates/margen/tests/web_animations.rs) | `cargo test -p margen` |
| C | [`../c/test/animations.c`](../c/test/animations.c) | `run-engine.sh` |
| C++ | [`../cpp/test/animations.cpp`](../cpp/test/animations.cpp) | `run-engine.sh` |
| Python | [`../python/tests/engine_animations.py`](../python/tests/engine_animations.py) | `run-engine.sh` |
| Bun | [`../js/test/animations.mjs`](../js/test/animations.mjs) | `run-engine.sh` |

The Python and Bun runners also test what only they have: the web's shapes of keyframes, and `ready` and `finished`.

## Loading

[loading/](loading/) is a page with a style sheet, an `@import`, a font and images, for the `Load` engine; the test double loads nothing. Each language's test makes a window from `index.html`, answers its requests with the files of the directory (404 for one that is not there), waits for the page, and compares with [expected.json](loading/expected.json): what was asked for, each once; the `load` and `error` events of the elements; the geometry, which only comes out right when the font, the images and the imported sheet are all applied; and the images' natural sizes. It then loads the page again from a recording and compares the same numbers. The files are Margen's own but for the font, which is the web-platform-tests' Ahem, in the public domain.

Beside the page, each test covers what its language's hooks can do: answer later, use the window, fail, and never answer.

| Language | Runner | Run by |
|---|---|---|
| Rust | [`crates/margen/tests/loading.rs`](../../crates/margen/tests/loading.rs) | `cargo test -p margen` |
| C | [`../c/test/loading.c`](../c/test/loading.c) | `run-engine.sh` |
| C++ | [`../cpp/test/loading.cpp`](../cpp/test/loading.cpp) | `run-engine.sh` |
| Python | [`../python/tests/engine_loading.py`](../python/tests/engine_loading.py) | `run-engine.sh` |
| Bun | [`../js/test/loading.mjs`](../js/test/loading.mjs) | `run-engine.sh` |

## The checker

```sh
python3 check.py --validate         # the case file is well formed
python3 check.py --adapters         # every runner mentions every operation the cases use
python3 check.py LANGUAGE REPORT    # REPORT covers every case, none failed, and every `na` is allowed by the case
python3 check.py --all DIRECTORY    # the same for DIRECTORY/<language>.txt for every language (CI does this)
python3 check.py --web LANGUAGE REPORT   # REPORT covers every case of the web suite
python3 check.py --engine DIRECTORY # both suites, for the five languages that run on the engine
python3 check.py --self-test
```

The check fails when a language has no line for a case, a line names a case that does not exist, a case failed, or a language says `na` for a case that does not list it. Adding a case to `cases.json` therefore fails every language until each one runs it; adding an operation fails `--adapters` until every runner handles it.

## Adding to a suite

For the web suite, add the case to `web-cases.json` and run `python3 check.py --validate`; no runner changes. For the first suite:

1. Add the case to `cases.json` (and the operation to `ops` and to every runner if it needs a new one).
2. Run `python3 check.py --validate`.
3. Run each language's `run.sh`. A language that cannot do what the case asks gets a `notApplicable` entry with the reason, which a reviewer reads.
