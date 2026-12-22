# Examples

Small programs that use Margen, one folder per language. They are written to be copied: each is short, commented, and the same task is written the same way in every language, so you can read your language next to another.

| Folder | Language | How it reaches the engine |
|---|---|---|
| [rust](rust) | Rust | the [`margen`](../crates/margen/README.md) crate |
| [c](c) | C | `libmargen.so` and `#include <margen/margen.h>` |
| [cpp](cpp) | C++20 | the same library and `#include <margen/margen.hpp>` (header-only) |
| [python](python) | Python | the [`margen` package](../bindings/python/README.md), over `libmargen.so` |
| [bun](bun) | JavaScript on Bun | the [`margen` package](../bindings/js/README.md), over `libmargen.so` with `bun:ffi` |

They use only the public API ([BINDINGS.md](../docs/BINDINGS.md#the-public-api-decided-2026-12-21)): you make a `Window` from HTML, and from there everything is the web's own DOM and CSS object model. [docs/EXAMPLES.md](../docs/EXAMPLES.md) explains the examples in full, with the same call side by side in each language.

## The tasks

Every task reads the same page (a profile card with a style sheet inside it) in an 800 by 600 window. Each example checks what it prints and stops with an error if the engine disagrees, so the output below is also what it asserts.

**Parse and read**: make a `Window` from HTML; search the document; read an element's tag name, `id`, `class` and text; read a link's `href` as the page wrote it and as it resolves against the base URL.

<!-- output: rust c cpp / parse_and_read -->
```text
viewport: 800 x 600
title: Ada Lovelace
card: <ARTICLE> id=profile class=card
heading: Ada Lovelace
paragraph: Mathematician and first programmer.
link text: Profile
link attribute href: ada
link property href: https://example.com/users/ada
children of the card: H1, P, A
```

**Computed style**: run the `Style` engine and read computed values: the cascade, `vw` and `em`, `inherit`, and a media query that matches a window asking for the dark colour scheme. (Python and Bun do not have computed styles yet.)

<!-- output: rust c cpp / computed_style -->
```text
card color: rgb(102, 51, 153)
card display: block
card width: 400px
heading font-size: 32px
heading margin-left: 32px
link color: rgb(102, 51, 153)
card color in a dark window: rgb(255, 255, 255)
```

**Change the document**: change a class, an inline style, text and the tree, and read the same computed style after each change, to see that it is live.

<!-- output: rust c cpp / change_document -->
```text
before: class=card color=rgb(102, 51, 153)
after class_list.add: class=card active color=rgb(255, 99, 71)
after style.set_property: class=card active color=rgb(0, 128, 128)
after style.remove_property: class=card active color=rgb(255, 99, 71)
heading: Ada, Countess of Lovelace
children after appending: H1, P, A, P
new paragraph font-weight: 700
children after removing the link: H1, P, P
```

**Threads**: one thread owns the document, listeners run on it from inside the call that dispatches the event, another thread cannot make a window, and a worker is given plain values instead of objects. (C also shows the one thing a worker may do with an object it was given: `release_later`.)

<!-- output: rust cpp / threads -->
```text
the listener ran inside dispatch_event, on the document thread: true
a window made on another thread: InvalidStateError
a worker counted the words in the heading: 2
data-words, written on the document thread: 2
```

**Errors**: failures arrive with the web's names; an absent value is not a failure; a window refuses a setting it does not know.

<!-- output: rust c cpp / errors -->
```text
query_selector(".missing"): no match, no error
query_selector("!!"): SyntaxError
create_element("not a name"): InvalidCharacterError
appending the card to its own heading: HierarchyRequestError
get_computed_style without the Style engine: NotSupportedError
  the message says: getComputedStyle needs the Style engine (the cssstyle crate): add MARGEN_ENGINE_STYLE to the window's engines
a colour scheme of "sepia": TypeError
the Layout engine, which is not built yet: NotSupportedError
```

The Python and Bun examples do the same tasks with what their packages have today, which is a sample of the API: they cannot search a document or read a computed style yet, so their parse and change examples read and build a tree with `first_child` and `create_element`, and there is no computed style example. [docs/EXAMPLES.md](../docs/EXAMPLES.md#what-the-examples-cannot-do-yet) lists what is missing and shows their output.

## Run them

```sh
cargo build --release -p margen                                     # target/release/libmargen.so
sh examples/run.sh target/release/libmargen.so build/examples       # every example in every language
```

`run.sh` runs each language in turn and keeps what each example printed in `build/examples/<language>/<example>.txt`. Each language also has a `run.sh` of its own (`sh examples/c/run.sh target/release/libmargen.so`); [docs/EXAMPLES.md](../docs/EXAMPLES.md#run-them) lists what each needs.

They run on every pull request, against an engine built on a remote builder ([`.github/workflows/examples.yml`](../.github/workflows/examples.yml)); the same workflow checks that the output on this page and in docs/EXAMPLES.md is what the examples print.

## Other examples

[html-to-png](html-to-png/README.md) takes an HTML file through the crates one step at a time to a PNG picture. It uses the crates' own Rust API, not the `Window`.

## License

`MIT OR Apache-2.0` ([LICENSE-MIT](rust/LICENSE-MIT), [LICENSE-APACHE](rust/LICENSE-APACHE)). A program that links the engine also takes the engine's licences ([docs/LICENSING.md](../docs/LICENSING.md)).
