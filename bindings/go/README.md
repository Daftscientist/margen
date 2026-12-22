# margen for Go

Go bindings for Margen's web APIs: the same `Document`, `Element`, `EventTarget`, `Event` and friends that a web page's script has, with the same names and behaviour, called from Go.

Status: **tested** with Go 1.22 on Linux in CI, against the C test double in `../testdouble`: the shared conformance suite (`../conformance`; 31 of its 34 cases run, 3 cannot exist in Go: no unpaired surrogates, no union of the wrong type, and a wrapper is never released through a queue), the package's own tests (among them calls from many goroutines at once and what a call costs), and a per-call cost benchmark (`bench/bench.sh`). Not tested on Windows or macOS; its thread tests and a measurement of what a call costs also run against `libmargen` in the engine run ([conformance/run-engine.sh](../conformance/run-engine.sh)), but the rest of the package is not run against the real library yet.

Go is not one of Margen's supported languages yet (Rust, C, C++, Python and Bun are; [docs/BINDINGS.md](../../docs/BINDINGS.md#supported-languages-decided-2026-12-21)). This package is kept building and tested, and is not released or promised until Go is added to that list.

## How it works

The package uses cgo. It links Margen's shared library and calls its C functions (the ABI is described in `docs/BINDINGS.md`).

| File | What it is |
|---|---|
| `margen/runtime.go`, `margen/runtime_bridge.c` | Hand-written. Strings, handles that release on garbage collection, errors, callbacks. |
| `margen/window.go` | Hand-written. `NewWindow()` makes an empty window with the default settings; `window.Document()` is the document, as `window.document` is on the web. |
| `margen/errors.go` | Hand-written. `DOMException` and one `Err...` value per `DOMException` name. |
| `margen/dom.go`, `margen/dom_bridge.c`, `margen/dom_bridge.h` | **Generated** from the templates in [`../templates/go`](../templates/go). Do not edit. One struct per interface. |
| `margen/dom_test.go` | Tests, run against the C test double in `../testdouble`. |
| `margen/internal/testdouble` | Test-only: reads the test double's counters. Behind the build tag `testdouble`, never part of a normal build. |

## Building

```sh
CGO_CFLAGS=-I/path/to/include CGO_LDFLAGS=-L/path/to/lib go build ./...
```

The package links `-lmargen`, so the library has to be called `libmargen`. At run time the dynamic linker has to find it (`LD_LIBRARY_PATH`, or an rpath in `CGO_LDFLAGS`).

## Using it

```go
import "github.com/Daftscientist/margen/bindings/go/margen"

func main() {
    window, err := margen.NewWindow() // an empty window; the document is `window.Document()`
    if err != nil { log.Fatal(err) }
    document := window.Document()
    div, _ := document.CreateElement("div", nil)
    div.ClassList().Add("card", "wide")
    div.SetId("main")
    document.AppendChild(div)

    div.AddEventListener("click", margen.NewEventListener(func(event *margen.Event) {
        fmt.Println(event.Type(), "on", event.CurrentTarget())
    }), margen.AddEventListenerOptions{Once: true})
    event, _ := margen.NewEvent("click", nil)
    div.DispatchEvent(event)
}
```

### How the web platform maps to Go

| Web platform | Go |
|---|---|
| `element.appendChild(node)` | `element.AppendChild(node)`: members are `PascalCase`, and a call that can fail returns an `error` |
| `element.id = "x"` | `element.SetId("x")`; reading is `element.Id()` |
| `node.firstChild` is `null` | `node.FirstChild() == nil` |
| `DOMString` | `string` (UTF-8 across the boundary) |
| `DOMString?` | `*string`, `nil` is null |
| `add(DOMString... tokens)` | `Add(tokens ...string)` |
| an optional argument | pass `nil` |
| a dictionary such as `EventInit` | a struct: `margen.EventInit{Bubbles: true}`, passed by pointer where optional; `margen.DefaultEventInit()` has the IDL defaults, and the zero value has every member false |
| a union such as `(AddEventListenerOptions or boolean)` | an interface that the member types implement: `margen.AddEventListenerOptions{Once: true}` or `margen.AddEventListenerOptionsOrBoolBool(true)` |
| a callback or listener | a Go function, wrapped with `margen.NewEventListener(fn)` |
| `throw new DOMException(...)` | a `*margen.DOMException`; `errors.Is(err, margen.ErrInvalidCharacter)` and `errors.As` work; `Code` is the legacy number |
| `Element` extends `Node` | `Element` embeds `Node`, so `element.NodeName()` works and `*Element` can be passed wherever a `NodeLike` (anything that is a `Node`) is taken |
| `dyn_into` / casting down | `margen.ElementFrom(node)` returns an `*Element` or `nil` |
| comparing two objects with `===` | two wrappers of one engine object are different pointers; use `a.Equals(b)` |

## Rules to know

- **Any goroutine.** Call from any goroutine, as you would call any other Go function. The engine is single threaded, and the library hides that: a call from a goroutine runs on the engine's own thread and the goroutine waits for the result, a few microseconds (see [Cost of a call](../README.md#cost-of-a-call)). There is nothing to set up: no `runtime.LockOSThread`, no document goroutine. Calls from many goroutines on one document are serialised in the order they arrive and each sees the others' changes whole; a sequence of calls is not atomic, so take a `sync.Mutex` of your own when two calls must go together. Each call that can fail pins its goroutine to its OS thread while it reads the error (the library keeps it per thread), at a cost of some ten nanoseconds; the generated code does it, you never see it.
- **Listeners run on the goroutine that caused them.** `DispatchEvent` runs the listeners on the goroutine that called it, while the call waits, and a listener may call the package again. A listener is never run on a thread Go does not own.
- **Handles are references.** Each wrapper owns one reference to an engine object and releases it when Go collects the wrapper: the finalizer hands the release to the engine's thread and waits for it, like any other call. Nothing is queued, so there is nothing to drain (`margen.DrainReleaseQueue()` exists only for a program that queues releases through the C API).
- **Listeners and cycles.** The engine keeps a listener's function alive until the listener dies, and a listener lives while its target does. A function that holds its own target makes a loop that neither Go nor the engine can see, so neither is ever freed. Get the target from `event.CurrentTarget()` instead, as the tests do.
- **Panics in callbacks** are reported through `margen.SetCallbackPanicHandler` (default: standard error) and do not reach the engine; the next listener still runs, as in a browser.
- **Callback arguments** are wrapped with a reference of their own, so you may keep an `event` after the callback returns.
- **nil.** Passing nil where an object is required panics with a message that names the argument.

## Running the tests

```sh
cd bindings/go
sh test/run.sh
```

The script builds the C test double (needs `cc`), points cgo at it, runs `go test -tags testdouble ./...` (the package's own tests and the shared conformance suite), and checks that every case of the suite was reported. `margen/threads_test.go` runs the package from sixteen goroutines at once (none locked to a thread): building one document, failing calls that each read their own error, listeners that run on the goroutine that caused them, and finalizers that release without a queue. The tests also check that no object or string is leaked. `sh bench/bench.sh` prints what a call costs.
