# margen for Go

Go bindings for Margen's web APIs: the same `Document`, `Element`, `EventTarget`, `Event` and friends that a web page's script has, with the same names and behaviour, called from Go.

Status: **tested** with Go 1.22 on Linux in CI, against the C test double in `../testdouble`: the shared conformance suite (`../conformance`; 32 of its 34 cases run, 2 cannot exist in Go: no unpaired surrogates, no union of the wrong type), the package's own tests, and a per-call cost benchmark (`bench/bench.sh`). Not tested on Windows or macOS, and not yet run against the real library, which is still being built.

Go is not one of Margen's supported languages yet (Rust, C, C++, Python and Bun are; [docs/BINDINGS.md](../../docs/BINDINGS.md#supported-languages-decided-2026-12-21)). This package is kept building and tested, and is not released or promised until Go is added to that list.

## How it works

The package uses cgo. It links Margen's shared library and calls its C functions (the ABI is described in `docs/BINDINGS.md`).

| File | What it is |
|---|---|
| `margen/runtime.go`, `margen/runtime_bridge.c` | Hand-written. Strings, handles that release on garbage collection, errors, callbacks. |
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

func init() {
    runtime.LockOSThread() // see "Rules to know"
}

func main() {
    document, err := margen.NewDocument()
    if err != nil { log.Fatal(err) }
    div, _ := document.CreateElement("div")
    div.ClassList().Add("card", "wide")
    div.SetId("main")
    document.AppendChild(div)

    div.AddEventListener("click", margen.NewEventListener(func(event *margen.Event) {
        fmt.Println(event.Type(), "on", event.CurrentTarget())
    }), margen.AddEventListenerOptions{Once: true})
    event, _ := margen.NewEvent(document, "click", nil)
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

- **One thread.** The thread that makes the first call is the document thread. Go moves goroutines between threads, so the goroutine that uses the library must be locked to its thread with `runtime.LockOSThread()` (typically in an `init` function of the main package) and make every call itself. The error message of a failing call is read from the same thread, so this matters even for a program that is otherwise single threaded.
- **Handles are references.** Each wrapper owns one reference to an engine object and releases it when Go collects the wrapper. The collector runs finalizers on its own thread, so releases are queued; call `margen.DrainReleaseQueue()` on the document goroutine (once per frame or event loop turn) to run them.
- **Listeners and cycles.** The engine keeps a listener's function alive until the listener dies, and a listener lives while its target does. A function that holds its own target makes a loop that neither Go nor the engine can see, so neither is ever freed. Get the target from `event.CurrentTarget()` instead, as the tests do.
- **Panics in callbacks** are reported through `margen.SetCallbackPanicHandler` (default: standard error) and do not reach the engine; the next listener still runs, as in a browser.
- **Callback arguments** are wrapped with a reference of their own, so you may keep an `event` after the callback returns.
- **nil.** Passing nil where an object is required panics with a message that names the argument.

## Running the tests

```sh
cd bindings/go
sh test/run.sh
```

The script builds the C test double (needs `cc`), points cgo at it, runs `go test -tags testdouble ./...` (the package's own tests and the shared conformance suite), and checks that every case of the suite was reported. The tests also check that no object or string is leaked. `sh bench/bench.sh` prints what a call costs.
