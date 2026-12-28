# Examples in every language

The same five small programs, written in Rust, C, C++, Python and Bun. Each one reads or changes the same page through the web's own API, so you can put two languages side by side and see what differs: the names (`query_selector`, `querySelector`, `margen_element_query_selector`), who frees what, and how a failure arrives. They are the part of Margen to copy from.

Every example checks what it prints and stops with an error if the engine disagrees, and all of them run against the real engine on every pull request ([`.github/workflows/examples.yml`](../.github/workflows/examples.yml)). The output shown below is what they print: a check in the same workflow fails if this page and the programs drift apart.

| Task | What it shows | Rust | C | C++ | Python | Bun |
|---|---|---|---|---|---|---|
| [Parse and read](#parse-and-read) | Make a `Window` from HTML, search the document, read text, attributes and a resolved URL | [rs](../examples/rust/src/bin/parse_and_read.rs) | [c](../examples/c/parse_and_read.c) | [cpp](../examples/cpp/parse_and_read.cpp) | [py](../examples/python/parse_and_read.py) | [mjs](../examples/bun/parse_and_read.mjs) |
| [Computed style](#computed-style) | Run the `Style` engine and read computed values: cascade, `em`, `vw`, `inherit`, media queries | [rs](../examples/rust/src/bin/computed_style.rs) | [c](../examples/c/computed_style.c) | [cpp](../examples/cpp/computed_style.cpp) | [py](../examples/python/computed_style.py) | [mjs](../examples/bun/computed_style.mjs) |
| [Change the document](#change-the-document) | Change classes, inline styles, text and the tree, and watch a computed style follow | [rs](../examples/rust/src/bin/change_document.rs) | [c](../examples/c/change_document.c) | [cpp](../examples/cpp/change_document.cpp) | [py](../examples/python/change_document.py) | [mjs](../examples/bun/change_document.mjs) |
| [Threads](#threads) | Calls from other threads, where listeners run, many calls in one hop | [rs](../examples/rust/src/bin/threads.rs) | [c](../examples/c/threads.c) | [cpp](../examples/cpp/threads.cpp) | [py](../examples/python/threads.py) | [mjs](../examples/bun/threads.mjs) |
| [Errors](#errors) | Failures with the web's names, absent values that are not failures, refused settings | [rs](../examples/rust/src/bin/errors.rs) | [c](../examples/c/errors.c) | [cpp](../examples/cpp/errors.cpp) | [py](../examples/python/errors.py) | [mjs](../examples/bun/errors.mjs) |

All five languages do all five tasks and print the same text. The labels are the same everywhere so that the outputs can be compared: Bun's `querySelector` prints as `query_selector` too.

Only the public API of [BINDINGS.md](BINDINGS.md#the-public-api-decided-2026-12-21) is used: a `Window`, then the web's DOM and CSS object model. No script runs, and nothing is loaded, because the examples do not use the [`Load`](LOADING.md) engine: a style sheet must be inside the page.

## Run them

Rust links the `margen` crate itself. C, C++, Python and Bun load `libmargen`, the shared library that crate builds. The examples run on Linux only so far. Building the engine needs clang 20 and a few system libraries ([CONTRIBUTING.md](../CONTRIBUTING.md)), and the engine is large, so the first build takes a while. Once a release is published, [INSTALL.md](INSTALL.md) has the prebuilt library and the `margen` packages (`pip install margen-engine`, `bun add margen`, `cargo add margen`, the C and C++ SDK archive); nothing is published yet.

```sh
cargo build --release -p margen          # target/release/libmargen.so
sh examples/run.sh target/release/libmargen.so build/examples      # every example in every language
```

The second command builds and runs each language in turn and keeps what every example printed in `build/examples/<language>/<example>.txt`. One language at a time:

| Language | Command | Needs |
|---|---|---|
| Rust | `cargo run --release -p margen-examples --bin parse_and_read` (or `sh examples/rust/run.sh`) | a Rust toolchain |
| C | `sh examples/c/run.sh target/release/libmargen.so` | a C11 compiler |
| C++ | `sh examples/cpp/run.sh target/release/libmargen.so` | a C++20 compiler |
| Python | `sh examples/python/run.sh target/release/libmargen.so` | Python 3.9 or newer |
| Bun | `sh examples/bun/run.sh target/release/libmargen.so` | Bun 1.1 or newer |

The scripts show how each language finds the library, which is the one thing a program of your own has to arrange: C and C++ link `libmargen.so` and the headers under `crates/*/include` and `crates/*/webapi`; Python imports `margen` from `bindings/python/src` and finds the library through `MARGEN_LIBRARY`; Bun finds `margen` in `node_modules` (the script links `bindings/js` there) and the library through `MARGEN_LIBRARY`.

## The page

Every example reads the same page, in a window 800 by 600 pixels, with the base URL `https://example.com/users/`. The style sheet is inside the page, so the examples need no [`Load`](LOADING.md) engine.

```html
<!doctype html>
<title>Ada Lovelace</title>
<style>
  .card { color: rebeccapurple; width: 50vw }
  .card.active { color: tomato }
  @media (prefers-color-scheme: dark) { .card { color: white } }
  h1 { font-size: 2em; margin-left: 1em }
  a { color: inherit }
</style>
<article class="card" id="profile">
  <h1>Ada Lovelace</h1>
  <p>Mathematician and <em>first programmer</em>.</p>
  <a href="ada">Profile</a>
</article>
```

## The same call in each language

| | Rust | C | C++ | Python | Bun |
|---|---|---|---|---|---|
| Make the window | `Window::new(WindowInit { html: Some(page.into()), ..Default::default() })?` | `margen_window_new(&init, &window)` after `margen_window_init_default(&init)` | `margen::Window window({ .html = page })` | `margen.Window(html=page)` | `new Window({ html: page })` |
| Search | `card.query_selector("h1")?` gives `Option<Element>` | `margen_element_query_selector(card, str, &h1)` sets `h1` to `NULL` when nothing matches | `card.query_selector("h1")` gives `std::optional<Element>` | `card.query_selector("h1")` gives an element or `None` | `card.querySelector("h1")` gives an element or `null` |
| Read text | `h1.text_content()` gives `Option<String>` | `margen_node_text_content(node)` gives a `margen_string` that you free | `h1.text_content()` gives `std::optional<std::string>` | `h1.text_content` | `h1.textContent` |
| Read a computed style | `window.get_computed_style(&h1, None)?.get_property_value("color")?` | `margen_window_get_computed_style(...)`, then `margen_css_style_declaration_get_property_value(...)` | `window.get_computed_style(h1).get_property_value("color")` | `window.get_computed_style(h1).color` | `window.getComputedStyle(h1).color` |
| Add a class | `card.class_list().add(&["active"])?` | `margen_dom_token_list_add(classes, slice)` | `card.class_list().add({ "active" })` | `card.class_list.add("active")` | `card.classList.add("active")` |
| A failure | `Err(DomException)`, with `name`, `code`, `message` | a `margen_status` other than `MARGEN_OK`, then `margen_last_error_name()` | `throw margen::DomException` | `raise margen.DomException` (a subclass per name) | `throw` a `DomException` (a subclass per name) |
| Letting go | when the handle goes out of scope (`Drop`) | `margen_<interface>_release(handle)`, and `margen_string_free(string)` | when the object goes out of scope | when the object is collected | when the object is collected |

## Parse and read

A `Window` is the one object you create. It parses the page you give it, as a browser does, and from there on everything is the standard DOM. The example reads the page back: the title, an element's tag name, `id` and `class`, the text of a heading and of a paragraph with an element inside it, the children of the card, and a link's `href` twice. The attribute is what the page says (`ada`); the `href` property is what it means, resolved against the base URL.

Two things to look for. A selector that matches nothing is not an error: it gives `None`, `NULL` or an empty `optional`. And `href` is not a member of `Element`: it belongs to the `<a>` element's own interface, so the Rust, C and C++ programs view the element as one first (a downcast). In Python and Bun every object is already of its own class, as in a browser.

<!-- output: rust c cpp python bun / parse_and_read -->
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

In C, the example frees every string and releases every handle it was given. Rust and C++ do it when a value goes out of scope, and Python and Bun when an object is collected.

## Computed style

The `Style` engine is one of the engines you list when you make the window: `engines: vec![Engine::Style]` in Rust, `MARGEN_ENGINE_STYLE` in C, `margen::Engine::Style` in C++, `engines=[Style()]` in Python and `engines: [new Style()]` in Bun (`from margen.cssstyle import Style`, `import { Style } from "margen/cssstyle"`). With it, `get_computed_style(element)` returns what a browser's script gets: a `CSSStyleDeclaration` of the element's values after the cascade. The example reads a colour, a `display`, a width given in `vw`, a font size given in `em`, a colour taken by `inherit`, and the colour in a second window that asks for the dark colour scheme, which makes the page's media query match.

<!-- output: rust c cpp python bun / computed_style -->
```text
card color: rgb(102, 51, 153)
card display: block
card width: 400px
heading font-size: 32px
heading margin-left: 32px
link color: rgb(102, 51, 153)
card color in a dark window: rgb(255, 255, 255)
```

In Python and Bun every CSS property is also an attribute of the result: `style.font_size`, `style.fontSize`.

## Change the document

The document is live, and so is a computed style: the example takes the card's style once and reads it again after each change, without asking the window anything. It adds a class (which turns on `.card.active`), sets and removes an inline style (an inline declaration beats the style sheet, and removing it gives the sheet's rule back), changes a heading's text, adds a paragraph and appends it, and removes the link.

<!-- output: rust c cpp python bun / change_document -->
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

## Threads

The web's DOM is single-threaded. Margen runs it on a thread of its own, the **document thread**, and hands every call from your threads to it, so any thread may use any object and nothing needs a lock. A listener runs on the thread whose call dispatched the event. The examples show it in these steps:

1. A listener is added, the event is dispatched, and when `dispatch_event` returns the listener has already run, on the same thread.
2. Another thread reads the heading of the same document and writes a value back.
3. Another thread dispatches the event, and the listener runs on that thread. It also makes a window of its own.
4. Many calls go in one hand-over, with `window.batch` (`margen_run_on_document_thread` in C).
5. In C, a thread that must not wait queues a release with `margen_<interface>_release_later`, and `margen_drain_release_queue()` runs the queue.

Bun's JavaScript objects stay in the thread that made them, so in its example a worker opens the page in a window of its own and does steps 2 and 3 there; for step 4 it puts the calls in one turn of the event loop with `runAsync`. A hand-over costs a few microseconds: put loops of many calls in a batch. The rules are in [BINDINGS.md](BINDINGS.md#18-threading).

<!-- output: rust cpp python bun / threads -->
```text
the listener ran inside dispatch_event, on the thread that dispatched: true
another thread counted the words in the heading and wrote them in: 2
a listener dispatched by another thread ran on that thread: true
a window made on another thread: allowed
data-count after a batch of 100 updates: 100
```

<!-- output: c / threads -->
```text
the listener ran inside dispatch_event, on the thread that dispatched: true
another thread counted the words in the heading and wrote them in: 2
a listener dispatched by another thread ran on that thread: true
a window made on another thread: allowed
data-count after a batch of 100 updates: 100
releases queued by a worker, run by a drain: 1
```

## Errors

A call that can fail reports the web's own error: its **name** (`SyntaxError`, `InvalidCharacterError`, `HierarchyRequestError`, `NotSupportedError`, `TypeError`), a legacy **code** and a **message** that says what went wrong. How it arrives is the language's habit: `Result<T, DomException>` in Rust, a `margen_status` and the last error of the thread in C, `margen::DomException` thrown in C++, `margen.DomException` raised in Python (a subclass per name, and the web's `TypeError` is also Python's), `DomException` thrown in Bun (a subclass per name, and `TypeError` is JavaScript's own).

What is merely absent is not an error: a selector with no match, an attribute that is not there. What the example makes fail: a selector that is not valid, a tag name that is not a name, a node appended into its own child, a computed style asked of a window that has no `Style` engine (the message says what to add), a colour scheme the window does not know, and a `Layout` engine without the `Style` engine it needs.

<!-- output: rust c cpp python bun / errors -->
```text
query_selector(".missing"): no match, no error
query_selector("!!"): SyntaxError
create_element("not a name"): InvalidCharacterError
appending the card to its own heading: HierarchyRequestError
get_computed_style without the Style engine: NotSupportedError
  the message says: getComputedStyle needs the Style engine (the cssstyle crate): add MARGEN_ENGINE_STYLE to the window's engines
a colour scheme of "sepia": TypeError
the Layout engine without the Style engine: NotSupportedError
```

## What the examples cannot do yet

The examples use only the public API. Where a package does not have a member of it yet, the example does without, or is left out, and the gap is listed here and in [STUBS.md](STUBS.md#bindings-on-the-real-engine-2026-12-22) with the work that closes it. Nothing in the examples works around a gap.

| Gap | What the examples do about it |
|---|---|
| **No boxes, display list or pictures from a `Window`**. The geometry of elements works: with the `Style` and `Layout` engines, `getBoundingClientRect()`, `offsetTop` and the other members answer ([what they do not answer yet](STUBS.md#the-layout-engine-on-the-window-2026-12-22)) | None of the examples here uses geometry; the site's guide [Measure boxes](site/guides/python/measure.md) does. There is none of pictures from a window. [`html-to-png`](../examples/html-to-png/README.md) goes from HTML to a PNG through the crates directly |
| The examples **load nothing** (they do not use the [`Load`](LOADING.md) engine) and a window has only Margen's bundled **fonts** besides those a page loads: there is no setting to choose others | The page carries its style sheet, and no example reads a value that needs font metrics (`ex`, `ch`) |

## How the examples are checked

[`examples/run.sh`](../examples/run.sh) builds and runs every example against `libmargen` and exits with an error if any fails; each example compares what it reads from the engine with what it expects and stops at the first difference. [`examples/check-docs.py`](../examples/check-docs.py) then compares each block of output on this page and in [examples/README.md](../examples/README.md), the one that follows a marker `<!-- output: ... -->`, with what the examples printed. The [Examples workflow](../.github/workflows/examples.yml) does both on every pull request and every push to `main`: it builds the engine on GitHub's own runners, with the compiler cache of the bindings workflow, and fails unless every example ran and every block matched. To run it for a branch without a pull request, start it by hand: `gh workflow run examples.yml --ref <branch>`.
