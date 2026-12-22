# Margen for Swift

Swift bindings for Margen's web APIs: the same `Document`, `Element`, `EventTarget`, `Event` and friends that a web page's script has, with the same names and behaviour, called from Swift on macOS or Linux.

Status: **tested** on Linux with Swift 5.10 in CI, against the C test double in `../testdouble`: the shared conformance suite (`../conformance`; 30 of its 34 cases run, 4 cannot exist in Swift: no unpaired surrogates, no union of the wrong type, closures cannot throw, and a wrapper is never released through a queue), 28 XCTest cases (among them calls from many threads at once, the `async` overloads, and what a call costs), and a per-call cost benchmark (`bench/bench.sh`). Not tested on macOS; the same tests also run against `libmargen`, the real library, in the engine run ([conformance/run-engine.sh](../conformance/run-engine.sh)).

Swift is not one of Margen's supported languages yet (Rust, C, C++, Python and Bun are; [docs/BINDINGS.md](../../docs/BINDINGS.md#supported-languages-decided-2026-12-21)). This package is kept building and tested, and is not released or promised until Swift is added to that list.

## How it works

A small SwiftPM package. The C headers (see `docs/BINDINGS.md`) are imported as the module `CMargen`, and Swift calls the C functions directly; there is nothing to compile besides Swift.

| File | What it is |
|---|---|
| `Sources/CMargen` | The module map and a header that includes `margen/dom.h`. |
| `Sources/Margen/Runtime.swift` | Hand-written. Strings, handles, the `Engine` actor, errors. |
| `Sources/Margen/Window.swift` | Hand-written. `Window()` makes an empty window with the default settings; `window.document` is the document. |
| `Sources/Margen/Errors.swift` | Hand-written. `DOMException` and the list of failure kinds. |
| `Sources/Margen/Dom.swift` | **Generated** from the templates in [`../templates/swift`](../templates/swift). Do not edit. One class per interface. |
| `Tests/MargenTests` | Tests, run against the C test double in `../testdouble`. |

The package does not bring Margen's headers or library. Tell the compiler where they are:

```sh
swift build -Xcc -I/path/to/include -Xlinker -L/path/to/lib
```

(The include directory holds `margen/dom.h`; the library directory holds `libmargen`.)

## Using it

```swift
import Margen

let document = try Window().document   // an empty window; its document
let div = try document.createElement("div")
try div.classList.add("card", "wide")
try div.setId("main")
try document.appendChild(div)

try div.addEventListener("click", EventListener { event in
    print("\(event.type) on \(String(describing: event.currentTarget))")
}, .addEventListenerOptions(AddEventListenerOptions(once: true)))
try div.dispatchEvent(try Event("click"))
```

### How the web platform maps to Swift

| Web platform | Swift |
|---|---|
| `element.appendChild(node)` | `try element.appendChild(node)`: members are `camelCase`, and every call that can fail throws |
| `element.id = "x"` | `try element.setId("x")` (a read-only attribute has no setter). Reading is `element.id` |
| `node.firstChild` is `null` | `node.firstChild == nil` |
| `DOMString`, `DOMString?` | `String`, `String?` (UTF-8 across the boundary) |
| `add(DOMString... tokens)` | `add(_ tokens: String...)` |
| an optional argument | a default value, `= nil` |
| a dictionary such as `EventInit` | a struct: `EventInit(bubbles: true)`; members left out take the IDL default |
| a union such as `(AddEventListenerOptions or boolean)` | an enum: `.addEventListenerOptions(...)` or `.bool(true)` |
| a callback or listener | a closure, wrapped as `EventListener { event in ... }` |
| `throw new DOMException(...)` | `catch let error as DOMException where error.kind == .invalidCharacter`; `code` is the legacy number, `name` the web name |
| `Element` extends `Node` | `class Element: Node`, so inherited members and conversions work |
| casting down | `node.downcast(to: Element.self)` returns an `Element?` |
| comparing two objects with `===` | two wrappers of one engine object are different instances; `==` and `hash` compare the object |

## Rules to know

- **Any thread, and `async`.** Call the API from any thread or task: the engine has a thread of its own, and a call from another thread is handed to it and waits for the result. Every wrapper is `Sendable`. Every operation (except variadic ones) has an `async` overload that runs on the `Engine` actor, one call at a time in the order the awaits started, so a task does not hold a cooperative-pool thread while the engine works (`try await element.setAttribute("a", "b")`); `await Engine.shared.run { ... }` runs several calls in one hop. A listener runs on the thread whose call caused it, which need not be the thread that made it, so its closure is `@Sendable` and cannot change a captured `var`. The last error is kept per thread.
- **Handles are references.** Each wrapper owns one reference to an engine object and drops it, at once, when the last Swift reference to the wrapper goes away, on whichever thread that is. `Library.drainReleaseQueue()` remains only for a program that queued releases itself.
- **Listeners and cycles.** The engine keeps a listener's closure alive until the listener dies, and a listener lives while its target does. A closure that holds its own target makes a loop that neither Swift's reference counting nor the engine can break, so neither is ever freed. Get the target from `event.currentTarget` instead, as the tests do (or capture it `[weak]`).
- **Callbacks cannot throw.** A Swift closure that handles an event has no way to report an error to the engine; handle it inside the closure.
- **Callback arguments** are wrapped with a reference of their own, so you may keep an `event` after the callback returns.

## Running the tests

```sh
cd bindings/swift
sh test/run.sh
```

The script builds the C test double (needs `cc`), makes it findable as `libmargen`, runs `swift test` (the package's own tests and the shared conformance suite), and checks that every case of the suite was reported. The tests also check that no object or string is leaked. `sh bench/bench.sh` prints what a call costs.
