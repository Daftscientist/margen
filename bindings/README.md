# Language bindings

Margen's web APIs (DOM, CSSOM, events and the rest) for five languages, over one C ABI described in [docs/BINDINGS.md](../docs/BINDINGS.md). In each language the classes have the names and behaviour of the web platform: a `Document`, an `Element`, `element.appendChild(node)`.

| Language | Folder | How it calls the library | Tested here |
|---|---|---|---|
| Python | [python](python/README.md) | `ctypes` | yes (Python 3.12) |
| Node.js | [node](node/README.md) | a Node-API addon written in C | yes (Node 18) |
| Go | [go](go/README.md) | cgo | **no**: no Go toolchain on the machine that wrote it |
| C# | [csharp](csharp/README.md) | P/Invoke | **no**: no .NET SDK on the machine that wrote it |
| Swift | [swift](swift/README.md) | a C module in SwiftPM | **no**: no Swift toolchain on the machine that wrote it |

"Tested" means the language's tests pass against the C test double (below). None of the packages has run against the real library yet, because it is still being built.

Go, C# and Swift were written carefully and checked by reading and, for their C parts, by the C compiler, but they have never been built. Treat the first run on a machine that has the toolchain as the real test, and send back what breaks. Each README says the same.

## What is in each folder

Each language package has the same three parts:

1. a **runtime layer**, written by hand: finding the library, strings, ownership of objects, errors, callbacks and the document thread. It follows the rules of the ABI document and is the same shape in every language;
2. the **generated code**, one class per interface (`dom.py`, `Dom.cs`, ...). Do not edit it: it is written by the templates in [templates](templates/README.md);
3. a **test** that runs the package against the test double and checks that nothing leaks.

## The test double

[testdouble](testdouble) is a small C library that implements the part of the DOM that the tests need (documents, elements, events, listeners, class lists) behind the real C ABI. It lets every language be tested before the real library exists, and it counts live objects, live strings and calls from the wrong thread, so that a leak or a threading mistake in a binding fails a test. It is built with `cc` alone: `testdouble/build.sh`.

It is for tests only; it is never shipped.

## The templates

[templates](templates/README.md) holds the templates `margen-bindgen` fills for each interface, and documents the format of the description it reads. `templates/render.py` is the reference renderer, and `templates/sample-dom.json` is the sample description used to make the checked-in generated files.

## Running the tests

```sh
sh test.sh
```

runs the template tests and the tests of every language whose toolchain is installed, then lists the languages it skipped. Each language also has its own runner (`node/test/run.sh`, `go/test/run.sh`, and so on).
