# Examples in every language

The same five small programs, written in Rust, C, C++, Python and Bun. Each one reads or changes the same page through the web's own API, so you can put two languages side by side and see what differs: the names (`query_selector`, `querySelector`, `margen_element_query_selector`), who frees what, and how a failure arrives. They are the part of Margen to copy from.

Every example checks what it prints and stops with an error if the engine disagrees, and all of them run against the real engine on every pull request ([`.github/workflows/examples.yml`](../.github/workflows/examples.yml)). The output shown below is what they print: a check in the same workflow fails if this page and the programs drift apart.

| Task | What it shows | Rust | C | C++ | Python | Bun |
|---|---|---|---|---|---|---|
| [Parse and read](#parse-and-read) | Make a `Window` from HTML, search the document, read text, attributes and a resolved URL | [rs](../examples/rust/src/bin/parse_and_read.rs) | [c](../examples/c/parse_and_read.c) | [cpp](../examples/cpp/parse_and_read.cpp) | [py](../examples/python/parse_and_read.py) (part) | [mjs](../examples/bun/parse_and_read.mjs) (part) |
| [Computed style](#computed-style) | Run the `Style` engine and read computed values: cascade, `em`, `vw`, `inherit`, media queries | [rs](../examples/rust/src/bin/computed_style.rs) | [c](../examples/c/computed_style.c) | [cpp](../examples/cpp/computed_style.cpp) | not yet | not yet |
| [Change the document](#change-the-document) | Change classes, inline styles, text and the tree, and watch a computed style follow | [rs](../examples/rust/src/bin/change_document.rs) | [c](../examples/c/change_document.c) | [cpp](../examples/cpp/change_document.cpp) | [py](../examples/python/change_document.py) (part) | [mjs](../examples/bun/change_document.mjs) (part) |
| [Threads](#threads) | The thread rules: which thread may call, where listeners run, what a worker may do | [rs](../examples/rust/src/bin/threads.rs) | [c](../examples/c/threads.c) | [cpp](../examples/cpp/threads.cpp) | [py](../examples/python/threads.py) | [mjs](../examples/bun/threads.mjs) |
| [Errors](#errors) | Failures with the web's names, absent values that are not failures, refused settings | [rs](../examples/rust/src/bin/errors.rs) | [c](../examples/c/errors.c) | [cpp](../examples/cpp/errors.cpp) | [py](../examples/python/errors.py) | [mjs](../examples/bun/errors.mjs) |

"Part" and "not yet" mean the Python and Bun packages do not have all of the API yet: [what the examples cannot do yet](#what-the-examples-cannot-do-yet) says which members, and what the example does instead.

Only the public API of [BINDINGS.md](BINDINGS.md#the-public-api-decided-2026-12-21) is used: a `Window`, then the web's DOM and CSS object model. Nothing is fetched and no script runs (a style sheet must be inside the page), which is how a `Window` works today.

## Run them

Rust links the `margen` crate itself. C, C++, Python and Bun load `libmargen`, the shared library that crate builds. Building the engine needs Linux, clang 20 and a few system libraries ([CONTRIBUTING.md](../CONTRIBUTING.md)), and the engine is large, so the first build takes a while. Once a release is published, [INSTALL.md](INSTALL.md) has the prebuilt library and the `margen` packages (`pip install margen-engine`, `bun add margen`, `cargo add margen`, the C and C++ SDK archive); nothing is published yet.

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

Every example reads the same page, in a window 800 by 600 pixels, with the base URL `https://example.com/users/`. The style sheet is inside the page because nothing is fetched. (The Python and Bun examples read a smaller page, which starts with the `<html>` element; see below.)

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
| Search | `card.query_selector("h1")?` gives `Option<Element>` | `margen_element_query_selector(card, str, &h1)` sets `h1` to `NULL` when nothing matches | `card.query_selector("h1")` gives `std::optional<Element>` | not yet | not yet |
| Read text | `h1.text_content()` gives `Option<String>` | `margen_node_text_content(node)` gives a `margen_string` that you free | `h1.text_content()` gives `std::optional<std::string>` | not yet | not yet |
| Add a class | `card.class_list().add(&["active"])?` | `margen_dom_token_list_add(classes, slice)` | `card.class_list().add({ "active" })` | `card.class_list.add("active")` | `card.classList.add("active")` |
| A failure | `Err(DomException)`, with `name`, `code`, `message` | a `margen_status` other than `MARGEN_OK`, then `margen_last_error_name()` | `throw margen::DomException` | `raise margen.DomException` (a subclass per name) | `throw` a `DomException` (a subclass per name) |
| Letting go | when the handle goes out of scope (`Drop`) | `margen_<interface>_release(handle)`, and `margen_string_free(string)` | when the object goes out of scope | when the object is collected | when the object is collected |

## Parse and read

A `Window` is the one object you create. It parses the page you give it, as a browser does, and from there on everything is the standard DOM. The example reads the page back: the title, an element's tag name, `id` and `class`, the text of a heading and of a paragraph with an element inside it, the children of the card, and a link's `href` twice. The attribute is what the page says (`ada`); the `href` property is what it means, resolved against the base URL.

Two things to look for. A selector that matches nothing is not an error: it gives `None`, `NULL` or an empty `optional`. And `href` is not a member of `Element`: it belongs to the `<a>` element's own interface, so the program views the element as one first (a downcast), which the web's JavaScript does for you.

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

In C, the example frees every string and releases every handle it was given. Rust and C++ do it when a value goes out of scope.

The Python and Bun examples cannot search the document yet. They parse a page whose first node is the `<html>` element and walk down `first_child` (`firstChild`), which the binding has:

<!-- output: python / parse_and_read -->
```text
viewport: 800 x 600
the document's first node: <HTML> id=root lang=en
an attribute the page does not have: None
classes of the root: page dark (2)
first-child chain: HTML > HEAD > TITLE > #text
the text node has no children: False
```

<!-- output: bun / parse_and_read -->
```text
viewport: 800 x 600
the document's first node: <HTML> id=root lang=en
an attribute the page does not have: null
classes of the root: page dark (2)
first-child chain: HTML > HEAD > TITLE > #text
the text node has no children: false
```

## Computed style

The `Style` engine is one of the engines you list when you make the window: `engines: vec![Engine::Style]` in Rust, `MARGEN_ENGINE_STYLE` in C, `margen::Engine::Style` in C++. With it, `get_computed_style(element)` returns what a browser's script gets: a `CSSStyleDeclaration` of the element's values after the cascade. The example reads a colour, a `display`, a width given in `vw`, a font size given in `em`, a colour taken by `inherit`, and the colour in a second window that asks for the dark colour scheme, which makes the page's media query match.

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

The Python and Bun packages do not have `get_computed_style` yet, so there is no example for them.

## Change the document

The document is live, and so is a computed style: the example takes the card's style once and reads it again after each change, without asking the window anything. It adds a class (which turns on `.card.active`), sets and removes an inline style (an inline declaration beats the style sheet, and removing it gives the sheet's rule back), changes a heading's text, adds a paragraph and appends it, and removes the link.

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

The Python and Bun examples build a card from an empty window instead, with `create_element`, `set_attribute`, `class_list` and `append_child`, because they have no `text_content`, `query_selector`, `style` or `get_computed_style` yet:

<!-- output: python / change_document -->
```text
a document with no content: False
card: <ARTICLE> id=profile class=card active wide
data-state, set twice: ready
the document's first node: ARTICLE
the card's first child: H1
the heading's id: name
```

<!-- output: bun / change_document -->
```text
a document with no content: false
card: <ARTICLE> id=profile class=card active wide
data-state, set twice: ready
the document's first node: ARTICLE
the card's first child: H1
the heading's id: name
```

## Threads

The web's DOM is single-threaded, and so is Margen. The thread that makes the first window is the **document thread**: every call on every object of that document happens there, and the engine calls your event listeners there too, synchronously, from inside the call that dispatches the event. The examples show the rule being followed, in four steps:

1. A listener is added, the event is dispatched, and when `dispatch_event` returns the listener has already run, on the same thread.
2. Another thread tries to make a window and is refused with `InvalidStateError` (Bun's package refuses earlier, when a worker tries to load the library at all).
3. A worker thread gets a plain value (a string), works on it and hands back a number. The document thread reads the text out beforehand and writes the result in afterwards. Nothing that belongs to the document crosses to the worker.
4. In C, the one thing a worker may do with an object it was given: `margen_<interface>_release_later` queues a release, and the document thread runs the queue with `margen_drain_release_queue()`.

How each language keeps you on the rule: Rust's handles are not `Send`, so the compiler rejects `thread::spawn(move || element.tag_name())`. In C and C++ nothing stops you, so keep every call on the thread that made the window, and drop handles there (a C++ object releases its reference when destroyed, so do not let one be destroyed on another thread). Python queues the release of a handle that is collected on another thread and runs it on the document thread (`margen.drain_release_queue()`); Bun's package refuses to load the library on a worker thread.

<!-- output: rust cpp / threads -->
```text
the listener ran inside dispatch_event, on the document thread: true
a window made on another thread: InvalidStateError
a worker counted the words in the heading: 2
data-words, written on the document thread: 2
```

<!-- output: c / threads -->
```text
the listener ran inside dispatch_event, on the document thread: true
a window made on another thread: InvalidStateError
a worker counted the words in the heading: 2
data-words, written on the document thread: 2
releases queued by a worker, run on the document thread: 1
```

<!-- output: python / threads -->
```text
the listener ran inside dispatch_event, on the document thread: true
a window made on another thread: InvalidStateError
a worker counted the words in the title: 2
data-words, written on the document thread: 2
```

<!-- output: bun / threads -->
```text
before dispatchEvent, the listener has not run: false
the listener ran inside dispatchEvent: true
a window made in a worker: Margen can be used from one thread only
a worker counted the words in the title: 2
data-words, written on the document thread: 2
```

These examples keep every call on the document thread, which is the rule today and stays right when other threads may call too. The [threads guide](site/guides/threads.md) describes where that is going: any thread using any handle, handed over to the document thread, with `window.batch` for many calls in one hop. It is not built yet ([STUBS.md](STUBS.md#bindings-on-the-real-engine-2026-12-22)).

## Errors

A call that can fail reports the web's own error: its **name** (`SyntaxError`, `InvalidCharacterError`, `HierarchyRequestError`, `NotSupportedError`, `TypeError`), a legacy **code** and a **message** that says what went wrong. How it arrives is the language's habit: `Result<T, DomException>` in Rust, a `margen_status` and the last error of the thread in C, `margen::DomException` thrown in C++, `margen.DomException` raised in Python (a subclass per name, and the web's `TypeError` is also Python's), `DomException` thrown in Bun (a subclass per name, and `TypeError` is JavaScript's own).

What is merely absent is not an error: a selector with no match, an attribute that is not there. What the example makes fail: a selector that is not valid, a tag name that is not a name, a node appended into its own child, a computed style asked of a window that has no `Style` engine (the message says what to add), a colour scheme the window does not know and an engine that is not built yet.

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

<!-- output: python / errors -->
```text
get_attribute("missing"): None
create_element("not a name"): InvalidCharacterError
appending the card to its own heading: HierarchyRequestError
an InvalidCharacterError has the legacy code: 5
a colour scheme of "sepia": TypeError
Python's own TypeError catches it, and it is still a DomException: true
the Layout engine, which is not built yet: NotSupportedError
```

<!-- output: bun / errors -->
```text
getAttribute("missing"): null
createElement("not a name"): InvalidCharacterError
appending the card to its own heading: HierarchyRequestError
an InvalidCharacterError is a DomException: true true
and has the legacy code: 5
a colour scheme of "sepia": TypeError
the Layout engine, which is not built yet: NotSupportedError
```

## What the examples cannot do yet

The examples use only the public API. Where a package does not have a member of it yet, the example does without, or is left out, and the gap is listed here and in [STUBS.md](STUBS.md#bindings-on-the-real-engine-2026-12-22) with the work that closes it. Nothing in the examples works around a gap.

| Gap | What the examples do about it |
|---|---|
| **Python and Bun bind a sample of the API**: about 20 members of 7 interfaces (the window, `create_element`, `append_child`, `first_child`, attributes, `class_list`, events). They have no `query_selector`, `text_content`, `style`, `get_computed_style` or `children` | Parse and Change are shortened as described above, and there is no Computed style example. When the packages are generated from the full API, these examples become the Rust, C and C++ ones in Python and Bun |
| **Other threads cannot call yet**: the design lets any thread use any object, handed over to the document thread, with `window.batch`; today every call must be on the document thread and Rust's handles are not `Send` | The thread examples show the rule that holds today, and plain data going to workers and back |
| **No `Layout` engine on the window**: no `getBoundingClientRect()`, boxes, display list or pictures from a `Window`. `Engine::Layout` is refused | There are no examples of geometry or pictures from a window. [`html-to-png`](../examples/html-to-png/README.md) goes from HTML to a PNG through the crates directly |
| **Nothing is loaded** (the loader is planned) and **fonts** are not set on the window | The page carries its style sheet, and no example reads a value that needs font metrics (`ex`, `ch`) |

## How the examples are checked

[`examples/run.sh`](../examples/run.sh) builds and runs every example against `libmargen` and exits with an error if any fails; each example compares what it reads from the engine with what it expects and stops at the first difference. [`examples/check-docs.py`](../examples/check-docs.py) then compares each block of output on this page and in [examples/README.md](../examples/README.md), the one that follows a marker `<!-- output: ... -->`, with what the examples printed. The workflow builds the engine on a remote builder, like the [bindings workflow](../.github/workflows/bindings.yml), and says so in a notice, instead of failing, on a pull request from a fork, which has no credentials for it.
