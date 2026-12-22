# engine-tests

Tests that use several Margen crates' Rust APIs in one program. The crate has no API of its own.

An internal crate: it only holds tests.

## What it checks

Every crate whose C++ touches WebKit's thread-bound state runs it on the process's one engine thread ([`margen_wtf::engine`](../margen-wtf/README.md#the-engine-thread)). Each crate's own tests use that crate alone; these tests put them together:

| Test program | What it does |
|---|---|
| [tests/one_program.rs](tests/one_program.rs) | Uses names, URLs, requests, CSS parsing, text measuring, image decoding, HTML parsing, selectors, SVG and the render stage contract in one program; checks that eight threads can use the crates at once and that documents move between threads |
| [tests/names_before_dom.rs](tests/names_before_dom.rs) | Uses the name tables before the DOM: the order that once stopped a program when those crates had engine threads of their own |
| [tests/host_loop.rs](tests/host_loop.rs) | Drives WebKit's run loop as a host does: dispatched work waits for the host, then runs on the engine thread and builds a DOM there |

Text is measured with `textshape`'s test fonts (the tests install the `textshape` font backend) and images come from `imgcodec`'s samples, so the results do not depend on the machine's fonts.

## Crates it pulls in

Only as dev-dependencies, so building the crate links nothing: `margen-wtf`, `webnames`, `webdata`, `resload`, `cssparse`, `textshape`, `imgcodec`, `domtree`, `markdom`, `svgdom`, `rendertree` and `htmlparse`.

## Build and test

```bash
margen-build engine-tests
```

The test programs link the native libraries of all those crates, so the first build compiles all their C++ (a remote build reuses its compiler cache).
