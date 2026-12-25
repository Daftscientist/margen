# margen

The `Window` and the web API (the DOM, the HTML elements, the CSS object model) of Margen's engine, for Rust, with the web's
names and behaviour. **Nothing to compile**: the engine is a prebuilt shared library that the build downloads, checks against a
SHA-256 digest published with this crate, and links (see [`margen-abi`](https://crates.io/crates/margen-abi) for the options,
and for building the engine from source when there is no archive for your target).

```toml
[dependencies]
margen = "0.0.1"
```

```rust
use margen::{Engine, Window, WindowInit};

let window = Window::new(WindowInit {
    html: Some("<style>h1 { color: rebeccapurple }</style><article class=card><h1>Hello</h1></article>".into()),
    engines: vec![Engine::Style],
    ..Default::default()
})
.unwrap();
let card = window.document().query_selector(".card").unwrap().unwrap();
card.class_list().add(&["active"]).unwrap();
assert_eq!(card.class_name(), "card active");
let heading = card.query_selector("h1").unwrap().unwrap();
let style = window.get_computed_style(&heading, None).unwrap();
assert_eq!(style.get_property_value("color").unwrap(), "rgb(102, 51, 153)");
```

What works today, what does not, and how the engine is installed for other languages: the
[repository](https://github.com/Daftscientist/margen) and its [installation guide](https://github.com/Daftscientist/margen/blob/main/docs/INSTALL.md).
The engine has no network: with `Engine::Load` your program supplies the files a page names. No script runs. Any thread may use any handle (handles are `Send` and `Sync`): the engine
runs on a thread of its own, and `window.batch` runs many calls on it in one hop.

Licences: see `LICENSE.md`, `NOTICE.md` and `THIRD_PARTY_NOTICES.md` in the package. The shared library contains WebKit-derived code under
the LGPL; it is a separate file you can replace.
