<p align="center">
  <img src="docs/assets/readme/hero.png" alt="Margen: HTML and CSS for any program. A fruit stand web page, lifted apart into its layers" width="880">
</p>

<p align="center">
  <b>HTML and CSS as a native software primitive. Any language. Any renderer. No browser required.</b>
</p>

<p align="center">
  <a href="bindings/python/README.md"><img src="docs/assets/readme/python.png" alt="Python" width="66"></a>
  <a href="bindings/js/README.md"><img src="docs/assets/readme/bun.png" alt="Bun" width="66"></a>
  <a href="crates/margen/README.md"><img src="docs/assets/readme/rust.png" alt="Rust" width="66"></a>
  <a href="examples/README.md"><img src="docs/assets/readme/cpp.png" alt="C++" width="66"></a>
  <a href="examples/README.md"><img src="docs/assets/readme/c.png" alt="C" width="66"></a>
</p>

<p align="center">
  <a href="https://github.com/Daftscientist/margen/actions/workflows/checks.yml"><img alt="Checks on main" src="https://img.shields.io/github/actions/workflow/status/Daftscientist/margen/checks.yml?branch=main&label=checks&logo=github&labelColor=181B17"></a>
  <a href="#status"><img alt="Status: early development" src="https://img.shields.io/badge/status-early_development-B6DE39?labelColor=181B17"></a>
  <a href="LICENSE.md"><img alt="Licence: per file, MIT OR Apache-2.0 for Margen's own code" src="https://img.shields.io/badge/license-per_file%3B_MIT_OR_Apache--2.0_for_our_own_code-536F0A?labelColor=181B17"></a>
  <br>
  <!-- wpt-badge:begin -->
  <a href="#web-platform-tests-results"><img alt="WPT conformance 94.6%: 21,594 of 22,820 enrolled tests pass" src="https://img.shields.io/badge/WPT%20conformance-94.6%25-536F0A?labelColor=181B17"></a>
  <a href="#web-platform-tests-results"><img alt="WPT coverage 25.6%: 10,486 of 41,030 applicable test files are enrolled" src="https://img.shields.io/badge/WPT%20coverage-25.6%25-536F0A?labelColor=181B17"></a>
  <a href="#web-platform-tests-results"><img alt="WPT conformance 92.3%: 20,074 of 21,756 enrolled tests pass" src="https://img.shields.io/badge/WPT%20conformance-92.3%25-536F0A?labelColor=181B17"></a>
  <a href="#web-platform-tests-results"><img alt="WPT conformance 92.0%: 20,016 of 21,756 enrolled tests pass" src="https://img.shields.io/badge/WPT%20conformance-92.0%25-536F0A?labelColor=181B17"></a>
  <a href="#web-platform-tests-results"><img alt="WPT coverage 24.0%: 9,852 of 41,030 applicable test files are enrolled" src="https://img.shields.io/badge/WPT%20coverage-24.0%25-536F0A?labelColor=181B17"></a>
  <!-- wpt-badge:end -->
</p>

Margen is the part of WebKit that understands HTML and CSS, made into a library. Your program opens a page, changes it, reacts to it and draws it, using the same DOM you know from the web. There is no JavaScript engine inside and no browser to ship.

> **Early days.** Margen isn't released yet and its API can still change. The DOM and computed styles work today from Rust, C and C++, a first part of the DOM works from Python and Bun, and simple pages already become PNGs. [See what works](#status).

## What will you make?

<p align="center">
  <a href="docs/STATUS.md"><img src="docs/assets/readme/app-interfaces.png" alt="App interfaces: HTML and CSS on screen, your code behind it" width="412"></a>
  <a href="examples/html-to-png/README.md"><img src="docs/assets/readme/images-on-a-server.png" alt="Images on a server: HTML in, PNG out" width="412"></a>
  <a href="crates/paintlist/README.md"><img src="docs/assets/readme/your-own-renderer.png" alt="Your own renderer: for games, terminals and GPUs" width="412"></a>
  <a href="docs/CRATES.md#combining-them"><img src="docs/assets/readme/html-and-css-tools.png" alt="HTML and CSS tools: parse, check and rewrite" width="412"></a>
</p>

These are what Margen is being built for. Tools for HTML and CSS are the furthest along, simple images work, and full app interfaces still need input and the rest of painting. The [status page](docs/STATUS.md) says how far each part is.

## A first look

Open a page, find something in it, change it, and ask what the CSS makes of it. This is Rust, and it runs as one of the [`margen`](crates/margen/README.md) crate's tests:

```rust
use margen::{Engine, Window, WindowInit};

let window = Window::new(WindowInit {
    html: Some("<style>h1 { color: rebeccapurple }</style><article class=card><h1>Hello</h1><a href=leo>Profile</a></article>".into()),
    base_url: Some("https://example.com/users/".into()),
    engines: vec![Engine::Style],
    ..Default::default()
})
.unwrap();
let document = window.document();
let card = document.query_selector(".card").unwrap().unwrap();
card.class_list().add(&["active"]).unwrap();
assert_eq!(card.class_name(), "card active");
let heading = card.query_selector("h1").unwrap().unwrap();
let style = window.get_computed_style(&heading, None).unwrap();
assert_eq!(style.get_property_value("color").unwrap(), "rgb(102, 51, 153)");
```

If you know the web, you already know the API: it is generated from the same definitions browsers use, and each language spells it its own way (`query_selector` in Python and Rust, `querySelector` in Bun).

**Try it in your language:** [the examples](examples/README.md) show small jobs in Rust, C, C++, Python and Bun. The rest of the API is on its way to Python and Bun.

## Use all of it, or one part

<p align="center">
  <picture>
    <source media="(max-width: 520px)" srcset="docs/assets/readme/parts-narrow.png">
    <img src="docs/assets/readme/parts.png" alt="Four parts in a row. Document: read and edit HTML. Style: work out the CSS. Layout: put everything in place. Paint: draw it, here or in your renderer" width="880">
  </picture>
</p>

Margen is a set of small crates, not one big block. Stop at the part you need, and the parts after it never get linked.

| You want | Start with |
|---|---|
| To read or edit HTML | [`markdom`](crates/markdom/README.md) |
| To parse CSS | [`cssparse`](crates/cssparse/README.md) |
| The final style of every element | [`cssstyle`](crates/cssstyle/README.md) |
| The place and size of everything | [`boxlayout`](crates/boxlayout/README.md) |
| A picture of a simple page | [the HTML to PNG example](examples/html-to-png/README.md) |
| The web's own API, in your language | [`margen`](crates/margen/README.md) |

[All the crates](docs/CRATES.md), with what goes into each, what comes out, and how to combine them.

## Status

| Part | Today |
|---|---|
| Document | Works on its own: parse, search, change and write HTML |
| Style | Works: selectors, the cascade and computed styles. Animations have a first part |
| Layout | Blocks, text, floats, positioning and tables work on their own. Flexbox and grid work in the whole engine, not yet as a separate crate |
| Paint | Simple pages work on their own. Images, gradients, shadows, rounded corners, transforms and filters work in the whole engine, not yet in a crate that builds on its own |
| Languages | The DOM and styles from Rust, C and C++, and a first part of the DOM from Python and Bun, all callable from any thread. Layout and drawing from a `Window` are next |
| Packages | Ready and rehearsed, not published |

[The full status](docs/STATUS.md) covers every crate, and the [roadmap](docs/ROADMAP.md) says what comes next.

### Web-platform-tests results

A curated subset of [web-platform-tests](https://web-platform-tests.org/), run against the whole engine. Margen has no JavaScript engine, so the script-based tests are read without running them and checked through the engine's own DOM and CSSOM; how, and what each area contains, is in [tests/wpt/README.md](tests/wpt/README.md).

<details>
<summary><b>Results for each area</b></summary>

<!-- wpt-results:begin -->
**Conformance** is the share of the enrolled tests that pass. **Coverage** is the share of the applicable test files that are enrolled: the applicable files are those of web-platform-tests in the directories Margen implements or will implement ([tests/wpt/scope.tsv](tests/wpt/scope.tsv)), and a file is enrolled when any of its tests is in the subset. Both are defined in [docs/TESTING.md](docs/TESTING.md#web-platform-tests-conformance-and-coverage).

| Area | Tests passing | Tests enrolled | Conformance | Files enrolled | Files applicable | Coverage |
|---|---:|---:|---:|---:|---:|---:|
| HTML parsing and serialization | 1,941 | 1,941 | 100.0% | 1 | 554 | 0.2% |
| DOM | 963 | 963 | 100.0% | 1 | 1,257 | 0.1% |
| HTML elements and rendering | 0 | 0 | n/a | 0 | 2,666 | 0.0% |
| CSS selectors | 449 | 491 | 91.4% | 247 | 1,127 | 21.9% |
| CSS cascade, values and syntax | 401 | 417 | 96.2% | 409 | 1,860 | 22.0% |
| CSS block and inline layout | 5,309 | 5,526 | 96.1% | 3,242 | 11,569 | 28.0% |
| CSS flexbox, grid, tables and columns | 3,979 | 4,297 | 92.6% | 3,128 | 7,149 | 43.8% |
| CSS text and fonts | 1,580 | 1,586 | 99.6% | 178 | 4,525 | 3.9% |
| CSS painting and effects | 3,395 | 3,825 | 88.8% | 2,550 | 5,818 | 43.8% |
| Animations and transitions | 2,666 | 2,713 | 98.3% | 99 | 1,751 | 5.7% |
| CSS block and inline layout | 5,280 | 5,526 | 95.5% | 3,242 | 11,569 | 28.0% |
| CSS flexbox, grid, tables and columns | 3,485 | 4,297 | 81.1% | 3,128 | 7,149 | 43.8% |
| CSS text and fonts | 1,500 | 1,586 | 94.6% | 178 | 4,525 | 3.9% |
| CSS flexbox, grid, tables and columns | 3,517 | 4,297 | 81.8% | 3,128 | 7,149 | 43.8% |
| CSS text and fonts | 1,415 | 1,586 | 89.2% | 178 | 4,525 | 3.9% |
| CSS painting and effects | 3,389 | 3,825 | 88.6% | 2,550 | 5,818 | 43.8% |
| Animations and transitions | 2,666 | 2,710 | 98.4% | 96 | 1,751 | 5.5% |
| CSSOM and CSSOM View | 0 | 0 | n/a | 0 | 968 | 0.0% |
| SVG | 911 | 1,061 | 85.9% | 631 | 883 | 71.5% |
| Events, selection and observers | 0 | 0 | n/a | 0 | 835 | 0.0% |
| Images | 0 | 0 | n/a | 0 | 68 | 0.0% |
| **All** | **21,594** | **22,820** | **94.6%** | **10,486** | **41,030** | **25.6%** |
| **All** | **20,074** | **21,756** | **92.3%** | **9,852** | **41,030** | **24.0%** |
| **All** | **20,016** | **21,756** | **92.0%** | **9,852** | **41,030** | **24.0%** |

Measured on 2026-12-22 at commit [`ca509a15`](https://github.com/Daftscientist/margen/commit/ca509a152231f9663ec2f8eebdc9cc0f65c6c3fe), against web-platform-tests `4f52a077`, by the [engine workflow](.github/workflows/engine.yml), which updates this table on every merge to `main`. What each area contains and how the tests run without a JavaScript engine: [docs/TESTING.md](docs/TESTING.md).
<!-- wpt-results:end -->

</details>

<p align="center">
  <!-- readme-stats:begin -->
  <img alt="38 crates" src="https://img.shields.io/badge/crates-38-536F0A?labelColor=181B17">
  <img alt="923 test functions in the crates" src="https://img.shields.io/badge/tests-923-536F0A?labelColor=181B17">
  <img alt="1,179,654 lines of code in the crates" src="https://img.shields.io/badge/lines_of_code-1%2C179%2C654-536F0A?labelColor=181B17">
  <img alt="counted on 2026-12-22" src="https://img.shields.io/badge/counted-2026--12--22-353C2D?labelColor=181B17">
  <!-- readme-stats:end -->
</p>

## Find your way

| I want to | Go to |
|---|---|
| Copy something that works | [Examples](examples/README.md) |
| Look up a call | [API reference](docs/reference/README.md) |
| Install it | [Installing](docs/INSTALL.md) |
| Pick the right crates | [The crates](docs/CRATES.md) |
| See how it works inside | [Architecture](docs/ARCHITECTURE.md) |
| Call it from another language | [Bindings](docs/BINDINGS.md) |
| Give it stylesheets, images and fonts | [Loading](docs/LOADING.md) |
| Know how it is tested | [Testing](docs/TESTING.md) |
| Find anything else | [All the docs](docs/README.md) |

## What stays outside

Your program is in charge, so Margen leaves these to you:

- **Scripts.** There is no JavaScript engine. Your code does that job, through the same API.
- **The network.** Margen never fetches anything. It asks your code for the bytes.
- **The window.** You own the window, the event loop and the clipboard. [How hosts fit in](docs/ARCHITECTURE.md#hosts-windows-and-platforms-stay-outside).

Video, audio, WebGL, WebRTC, service workers and storage are not part of it.

## Build it

You need Linux, clang 20 and a few system libraries. Each crate builds and tests on its own:

```bash
cargo test -p cssparse     # a small one to start with
cargo test -p margen       # the Window and its tests
```

[CONTRIBUTING.md](CONTRIBUTING.md) has the setup.

## Join in

Bug reports, questions and changes of any size are welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md), ask in the places [SUPPORT.md](SUPPORT.md) lists, and report security problems [in private](SECURITY.md). We follow a [code of conduct](CODE_OF_CONDUCT.md).

## License

Margen's own code is `MIT OR Apache-2.0`. The files that come from WebKit keep their own licences, mostly BSD and the LGPL, so check [what that asks of your program](docs/LICENSING.md) before you ship. [LICENSE.md](LICENSE.md) and [NOTICE.md](NOTICE.md) have the details.

WebKit is a trademark of Apple Inc. Margen is not affiliated with or endorsed by Apple.
