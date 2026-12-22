# Margen for C#

C# bindings for Margen's web APIs: the same `Document`, `Element`, `EventTarget`, `Event` and friends that a web page's script has, with the same names and behaviour, called from .NET.

Status: **tested** with .NET 8 on Linux in CI, against the C test double in `../testdouble`: the shared conformance suite (`../conformance`; 33 of its 34 cases run, 1 cannot exist in C#: a union of the wrong type does not compile), 27 xunit tests, and a per-call cost benchmark (`bench/bench.sh`). Not tested on Windows or macOS, and not yet run against the real library, which is still being built.

C# is not one of Margen's supported languages yet (Rust, C, C++, Python and Bun are; [docs/BINDINGS.md](../../docs/BINDINGS.md#supported-languages-decided-2026-12-21)). This package is kept building and tested, and is not released or promised until C# is added to that list.

## How it works

The package uses P/Invoke, with unmanaged function pointers for callbacks. It loads Margen's shared library and calls its C functions (the ABI is described in `docs/BINDINGS.md`). There is nothing to compile besides the C# itself.

| File | What it is |
|---|---|
| `src/Margen/Native.cs`, `src/Margen/Runtime.cs` | Hand-written. Finds the library, converts strings, owns handles, reports callback exceptions. |
| `src/Margen/Errors.cs` | Hand-written. One exception class per `DOMException` name. |
| `src/Margen/Dom.cs` | **Generated** from the templates in [`../templates/csharp`](../templates/csharp). Do not edit. One class per interface, plus the P/Invoke declarations. |
| `tests/Margen.Tests` | Tests, run against the C test double in `../testdouble`. `TestSupport.cs` is test-only and never shipped. |

## Using it

```csharp
using Margen;

var document = new Document();
var div = document.CreateElement("div");
div.ClassList.Add("card", "wide");
div.Id = "main";
document.AppendChild(div);

div.AddEventListener("click", new EventListener(e => Console.WriteLine($"{e.Type} on {e.CurrentTarget}")),
    new AddEventListenerOptions { Once = true });
div.DispatchEvent(new Event(document, "click"));
```

The library is found through `Library.Load("/path/to/libmargen.so")`, the environment variable `MARGEN_LIBRARY`, or the platform's usual search for `margen`.

### How the web platform maps to C#

| Web platform | C# |
|---|---|
| `element.appendChild(node)` | `element.AppendChild(node)`: members are `PascalCase` |
| `element.id = "x"` | `element.Id = "x"`: attributes are properties (read-only ones have no setter) |
| `node.firstChild` is `null` | `node.FirstChild is null` |
| `DOMString` | `string` (UTF-8 across the boundary; a lone surrogate becomes U+FFFD) |
| `DOMString?` | `string?` |
| `add(DOMString... tokens)` | `Add(params string[] tokens)` |
| an optional argument | an optional parameter, `= null` |
| a dictionary such as `EventInit` | a class with properties: `new EventInit { Bubbles = true }`; members left out take the IDL default |
| a union such as `(AddEventListenerOptions or boolean)` | a struct with implicit conversions: pass an `AddEventListenerOptions` or a `bool` |
| a callback or listener | a delegate, wrapped in `new EventListener(e => ...)` |
| `throw new DOMException(...)` | `catch (InvalidCharacterError)` and the other classes in `Errors.cs`, all `DomException`; `Code` is the legacy number, `Name` the web name |
| WebIDL `TypeError`, `RangeError` | `WebTypeError`, `WebRangeError` (also `DomException`) |
| `Element` extends `Node` | `class Element : Node`, so inherited members and conversions work |
| `dyn_into` / casting down | `Element.Downcast(node)` returns an `Element` or `null` |
| comparing two objects with `===` | two wrappers of one engine object are different instances; `Equals` (and so `==` through `Assert.Equal`, dictionaries, ...) compares the object |

## Rules to know

- **One thread.** The thread that makes the first call is the document thread (`Library.Initialize()` makes the choice explicit). Call the API only from it, and not across an `await` that may resume on another thread.
- **Handles are references.** Each wrapper owns one reference to an engine object. `Dispose()` drops it at once (on the document thread). A wrapper that is just forgotten is finalized by the garbage collector, on the finalizer thread, so its release is queued; call `Library.DrainReleaseQueue()` from your main loop to run the queue.
- **Listeners and cycles.** The engine keeps a listener's delegate alive until the listener dies, and a listener lives while its target does. A delegate that holds its own target makes a loop that neither .NET nor the engine can see, so neither is ever freed. Get the target from `e.CurrentTarget` instead, as the tests do.
- **Exceptions in callbacks** go to `Library.CallbackExceptionHandler` (default: standard error) and do not reach the engine; the next listener still runs, as in a browser.
- **Callback arguments** are wrapped with a reference of their own, so you may keep an `event` after the callback returns.

## Running the tests

```sh
cd bindings/csharp
sh test/run.sh
```

The script builds the C test double (needs `cc`), makes it findable as `libmargen`, and runs `dotnet test` (the package's own tests and the shared conformance suite), then checks that every case of the suite was reported. The tests also check that no object or string is leaked. `sh bench/bench.sh` prints what a call costs.
