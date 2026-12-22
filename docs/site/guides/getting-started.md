---
title: Getting started
order: 1
summary: Install Margen, make a window from some HTML and read the page back.
---

Margen gives your program the parts of a browser that understand a page: the HTML parser, the DOM, CSS and layout,
taken from WebKit. You make a `Window` from some HTML, then use the same API a script in a browser would use:
`querySelector`, `classList`, `getComputedStyle`, `getBoundingClientRect`. There is no browser window, no network and
no JavaScript engine behind it: only your program and the page.

**Where things stand.** Margen is not released yet, so the install commands below do not work today: they show the
packages as they will be published. The web APIs (the DOM, CSSOM and events) are generated and tested against a test
library, not yet against the real engine. `Window`, the engines and the output functions are designed and documented
here, and not implemented yet. Every reference page says, member by member, what is available. The examples on this
site are checked: each one is compiled or parsed against the generated declarations in CI, and they will run once the
bindings run on the engine.

## Install

The `margen` package holds `Window` and the DOM. Each engine and output function comes from its own package, named
after the crate that provides it, so you only ship what you use: `margen-cssstyle` (the `Style` engine),
`margen-boxlayout` (the `Layout` engine and `boxes`), `margen-paintlist` (`record`) and `margen-pixpaint`
(`rasterize`). `margen-all` installs everything.

::: python
```sh
pip install margen-all
```

Margen supports CPython 3.10 and newer, including the free-threaded 3.13t build. Wheels are built per CPython version
for Linux, macOS and Windows.
:::

::: bun
```sh
bun add margen @margen/cssstyle @margen/boxlayout
```

The packages call the native library through `bun:ffi`, so there is no addon to compile, and they work inside a
`bun build --compile` executable.
:::

::: rust
```sh
cargo add margen margen-cssstyle margen-boxlayout
```

The crates build WebKit's C++ from source the first time, which takes a while; later builds are incremental.
:::

::: c cpp
The release archive for your platform holds the headers, the libraries and pkg-config files. Unpack it and point
pkg-config at it:

```sh
export PKG_CONFIG_PATH=$PWD/margen/lib/pkgconfig
cc first.c $(pkg-config --cflags --libs margen margen-cssstyle margen-boxlayout)
```
:::

::: c
Include `<margen/window.h>` for `Window` and `<margen/dom.h>` for the DOM; each package's header is named after it
(`<margen/cssstyle.h>`, `<margen/boxlayout.h>`). The C API needs C11.
:::

::: cpp
Include `<margen/margen.hpp>`. The C++ API is a header-only layer over the C API, so it costs nothing over C: handles
release themselves, errors are exceptions (`margen::DomException`) and strings are `std::string`. It needs C++20.
:::

## A first program

Make a window from some HTML, find elements and read them back. A window with no engines is a DOM-only window: the
document is parsed and you can query and change it, but nothing is styled or laid out.

```python
from margen import Window

window = Window(html="<!doctype html><title>Shop</title><ul><li class=item>Tea<li class=item>Cake</ul>")
document = window.document
print(document.title)                          # Shop
for item in document.query_selector_all(".item"):
    print(item.text_content)                   # Tea, then Cake
```

```ts
import { Window } from "margen";

const window = new Window({ html: "<!doctype html><title>Shop</title><ul><li class=item>Tea<li class=item>Cake</ul>" });
const document = window.document;
console.log(document.title);                   // Shop
for (const item of document.querySelectorAll(".item")) {
  console.log(item.textContent);               // Tea, then Cake
}
```

```rust
use margen::{DomException, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let window = Window::new(&WindowInit {
        html: Some("<!doctype html><title>Shop</title><ul><li class=item>Tea<li class=item>Cake</ul>".into()),
        ..Default::default()
    })?;
    let document = window.document();
    println!("{}", document.title()); // Shop
    let items = document.query_selector_all(".item")?;
    for i in 0..items.length() {
        if let Some(item) = items.item(i)? {
            println!("{}", item.text_content().unwrap_or_default()); // Tea, then Cake
        }
    }
    Ok(())
}
```

```cpp
#include <iostream>
#include <margen/margen.hpp>

int main()
{
    margen::WindowInit init;
    init.html = "<!doctype html><title>Shop</title><ul><li class=item>Tea<li class=item>Cake</ul>";
    margen::Window window(init);
    auto document = window.document();
    std::cout << document.title() << "\n"; // Shop
    auto items = document.query_selector_all(".item");
    for (std::uint32_t i = 0; i < items.length(); i++) {
        if (auto item = items.item(i))
            std::cout << item->text_content().value_or("") << "\n"; // Tea, then Cake
    }
    return 0;
}
```

```c
#include <stdio.h>
#include <margen/window.h>

int main(void)
{
    margen_window* window = NULL;
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = margen_str_from_cstr("<!doctype html><title>Shop</title><p>Hello</p>");

    margen_status status = margen_window_new(&init, &window);
    if (status != MARGEN_OK) {
        margen_string message = margen_last_error_message();
        fprintf(stderr, "cannot make the window: %s\n", message.data ? message.data : "");
        margen_string_free(message);
        return 1;
    }

    /* Every handle and string you are given is yours: release each exactly once. */
    margen_document* document = margen_window_document(window);
    margen_string title = margen_document_title(document);
    printf("%s\n", title.data); /* Shop */

    margen_string_free(title);
    margen_document_release(document);
    margen_window_release(window);
    return 0;
}
```

::: c
Every handle and every string the C API gives you is yours to release, exactly once, and every call that can fail
returns a status you must check. The [C memory guide](c-memory.md) explains the rules; read it before you write more
than a few lines.
:::

## Styles and layout

Add engines when you need more than the tree. `Style` computes every element's style, so `getComputedStyle` works;
`Layout` lays the page out, so geometry works. `Layout` needs `Style`, and the window tells you if it is missing.

```python
from margen import Window
from margen.cssstyle import Style
from margen.boxlayout import Layout

window = Window(
    html="<!doctype html><style>.card { width: 50%; padding: 16px }</style><div class=card>Hi</div>",
    width=800, height=600,
    engines=[Style(), Layout()],
)
card = window.document.query_selector(".card")
print(window.get_computed_style(card).get_property_value("padding-top"))   # 16px
print(card.get_bounding_client_rect().width)                               # 432
```

```ts
import { Window } from "margen";
import { Style } from "@margen/cssstyle";
import { Layout } from "@margen/boxlayout";

const window = new Window({
  html: "<!doctype html><style>.card { width: 50%; padding: 16px }</style><div class=card>Hi</div>",
  width: 800, height: 600,
  engines: [new Style(), new Layout()],
});
const card = window.document.querySelector(".card")!;
console.log(window.getComputedStyle(card).getPropertyValue("padding-top"));  // 16px
console.log(card.getBoundingClientRect().width);                             // 432
```

```rust
use margen::{DomException, Window, WindowInit};
use margen_boxlayout::Layout;
use margen_cssstyle::Style;

fn main() -> Result<(), DomException> {
    let window = Window::new(&WindowInit {
        html: Some("<!doctype html><style>.card { width: 50%; padding: 16px }</style><div class=card>Hi</div>".into()),
        width: 800,
        height: 600,
        engines: vec![Style::new()?.into(), Layout::new()?.into()],
        ..Default::default()
    })?;
    let card = window.document().query_selector(".card")?.expect("the page has a card");
    let style = window.get_computed_style(&card, None)?;
    println!("{}", style.get_property_value("padding-top")?); // 16px
    println!("{}", card.get_bounding_client_rect()?.width()); // 432
    Ok(())
}
```

```cpp
#include <iostream>
#include <margen/margen.hpp>

int main()
{
    margen::Style style;
    margen::Layout layout;
    margen::WindowInit init;
    init.html = "<!doctype html><style>.card { width: 50%; padding: 16px }</style><div class=card>Hi</div>";
    init.width = 800;
    init.height = 600;
    init.engines = { &style, &layout };
    margen::Window window(init);
    auto card = window.document().query_selector(".card");
    std::cout << window.get_computed_style(*card).get_property_value("padding-top") << "\n"; // 16px
    std::cout << card->get_bounding_client_rect().width() << "\n";                           // 432
    return 0;
}
```

::: c
The same in C, with each engine released once the window holds it, is the first example on the
[Window](../reference/Window.md) page.
:::

## Where to go next

- [Window and engines](window-and-engines.md): the settings, which engine each member needs, and DOM-only windows.
- [Working with the DOM](dom.md): finding, reading, changing and making nodes, and events.
- [Loading, fonts and scripts](loading.md): style sheets, images and fonts from outside the page, and why scripts do
  not run.
- [Output](output.md): the box tree, display lists and pixels.
- [Errors](errors.md), [Threads](threads.md) and [Speed](speed.md).
- The [reference](../reference/index.md): every interface, with every member's signature in this language.
