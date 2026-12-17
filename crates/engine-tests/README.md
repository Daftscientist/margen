# engine-tests

Tests that use several Margen crates' Rust APIs in one program. The crate has no API of its own.

## What it checks

Every Margen crate whose C++ touches WebKit's thread-bound state (atom strings, the name tables, documents and nodes) runs it on the process's one engine thread ([`margen_wtf::engine`](../margen-wtf/README.md#the-engine-thread)). Each crate's own tests use that crate alone; these tests put them together:

| Test program | What it does |
|---|---|
| [tests/one_program.rs](tests/one_program.rs) | Looks up names (`webnames`), parses URLs (`webdata`) and requests (`resload`), parses CSS (`cssparse`), measures text (`textshape`), decodes an image (`imgcodec`), parses a document (`markdom`) and queries it with a selector the CSS parser wrote (`domtree`), reads SVG elements (`svgdom`) and drives the render stage contract (`rendertree`). Other tests check that stage client callbacks run on the engine thread, that eight threads can use the crates at once, and that documents move between threads. The tests run in parallel, so any crate may start the engine. |
| [tests/names_before_dom.rs](tests/names_before_dom.rs) | Uses `webnames`, `cssparse`, `textshape` and `webdata` first and the DOM after them: the order that stopped a program when those crates had engine threads of their own. |
| [tests/host_loop.rs](tests/host_loop.rs) | Drives WebKit's run loop as a host does (`margen_wtf::engine::run_pending`): work dispatched from another thread waits for the host, then runs on the engine thread and builds a DOM there. |

Text is measured with textshape's test fonts (Ahem and Noto Sans Devanagari, through a private fontconfig configuration), and images come from imgcodec's samples, so the results do not depend on the machine's fonts.

## Dependencies

Only dev-dependencies, so building the crate links nothing: `margen-wtf`, `webnames`, `webdata`, `resload`, `cssparse`, `textshape`, `imgcodec`, `domtree`, `markdom`, `svgdom`, `rendertree`. `htmlparse`'s standalone tokenizer API is left out: it cannot yet be linked with `markdom`, which defines the same `HTMLParserOptions` constructor ([STUBS.md](../../docs/STUBS.md), "One engine thread").

## Build and test

```sh
margen-build engine-tests
```

The test programs link the native libraries of all those crates, so the first build compiles all their C++ (a remote build reuses its compiler cache).
