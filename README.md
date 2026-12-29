<p align="center">
  <img src="docs/assets/readme/hero.png" alt="Margen: HTML and CSS for any program. A fruit stand web page, lifted apart into its layers" width="880">
</p>

<p align="center">
  <b>HTML and CSS as a native software primitive. Any language. Any renderer. No browser required.</b>
</p>

<p align="center">
  <a href="https://daftscientist.github.io/margen/python/"><img src="docs/assets/readme/python.png" alt="Python" width="66"></a>
  <a href="https://daftscientist.github.io/margen/bun/"><img src="docs/assets/readme/bun.png" alt="Bun" width="66"></a>
  <a href="https://daftscientist.github.io/margen/rust/"><img src="docs/assets/readme/rust.png" alt="Rust" width="66"></a>
  <a href="https://daftscientist.github.io/margen/cpp/"><img src="docs/assets/readme/cpp.png" alt="C++" width="66"></a>
  <a href="https://daftscientist.github.io/margen/c/"><img src="docs/assets/readme/c.png" alt="C" width="66"></a>
</p>

<p align="center"><a href="https://daftscientist.github.io/margen/"><b>Read the docs</b></a></p>

<p align="center">
  <a href="https://github.com/Daftscientist/margen/actions/workflows/checks.yml"><img alt="Checks on main" src="https://img.shields.io/github/actions/workflow/status/Daftscientist/margen/checks.yml?branch=main&label=checks&logo=github&labelColor=181B17"></a>
  <a href="#status"><img alt="Status: early development" src="https://img.shields.io/badge/status-early_development-B6DE39?labelColor=181B17"></a>
  <a href="LICENSE.md"><img alt="Licence: per file, MIT OR Apache-2.0 for Margen's own code" src="https://img.shields.io/badge/license-per_file%3B_MIT_OR_Apache--2.0_for_our_own_code-536F0A?labelColor=181B17"></a>
  <br>
  <!-- wpt-badge:begin -->
  <a href="#web-platform-tests-results"><img alt="WPT conformance 93.8%: 33,077 of 35,268 reftests and value tests pass on the engine" src="https://img.shields.io/badge/WPT%20conformance-93.8%25-536F0A?labelColor=181B17"></a>
  <a href="#web-platform-tests-results"><img alt="WPT script tests 81.6%: 269,072 of 329,695 tests written in JavaScript pass under Bun" src="https://img.shields.io/badge/WPT%20script%20tests-81.6%25-536F0A?labelColor=181B17"></a>
  <a href="#web-platform-tests-results"><img alt="WPT coverage 79.0%: 32,833 of 41,578 applicable test files are enrolled" src="https://img.shields.io/badge/WPT%20coverage-79.0%25-536F0A?labelColor=181B17"></a>
  <!-- wpt-badge:end -->
</p>

Margen is the part of WebKit that understands HTML and CSS, made into a library. Your program opens a page, changes it, reacts to it and draws it, using the same DOM you know from the web. There is no JavaScript engine inside and no browser to ship.

> **Early days.** Margen isn't released yet and its API can still change. The DOM, computed styles and animations work today from Rust, C, C++, Python and Bun, and simple pages already become PNGs. [See what works](#status).

## What will you make?

<p align="center">
  <a href="docs/STATUS.md"><img src="docs/assets/readme/app-interfaces.png" alt="App interfaces: HTML and CSS on screen, your code behind it" width="380"></a>
  <a href="examples/html-to-png/README.md"><img src="docs/assets/readme/images-on-a-server.png" alt="Images on a server: HTML in, PNG out" width="380"></a>
  <a href="crates/paintlist/README.md"><img src="docs/assets/readme/your-own-renderer.png" alt="Your own renderer: for games, terminals and GPUs" width="380"></a>
  <a href="docs/CRATES.md#combining-them"><img src="docs/assets/readme/html-and-css-tools.png" alt="HTML and CSS tools: parse, check and rewrite" width="380"></a>
</p>

These are what Margen is being built for. Tools for HTML and CSS are the furthest along, simple images work, and full app interfaces still need input and the rest of painting. The [status page](docs/STATUS.md) says how far each part is.

## A first look

Open a page, find something in it, change it, and ask what the CSS makes of it. This is Rust, and it runs as one of the [`margen`](crates/margen/README.md) crate's tests:

```rust
use margen::{Engine, Window, WindowInit};

let window = Window::new(WindowInit {
    html: Some("<style>h1 { color: rebeccapurple }</style>\
        <article class=card><h1>Hello</h1><a href=leo>Profile</a></article>".into()),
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

**Try it in your language:** [the examples](examples/README.md) show the same small jobs in Rust, C, C++, Python and Bun. All five have the same API, and a check compares them member by member (Python and Bun write the parts of a keyframe their own way).

## It moves

A `Window` runs CSS animations, transitions and `element.animate()`. Your program owns the clock: nothing moves until you call `advance`. This Rust example changes a class and looks a quarter of a second later:

```rust
use margen::{Engine, Window, WindowInit};

let window = Window::new(WindowInit {
    html: Some("<style>div { opacity: 1; transition: opacity 1s linear } \
        .out { opacity: 0 }</style><div>Hello</div>".into()),
    engines: vec![Engine::Style, Engine::Animations],
    ..Default::default()
})
.unwrap();
let div = window.document().query_selector("div").unwrap().unwrap();
div.set_class_name("out").unwrap(); // the transition starts
window.advance(250.0).unwrap(); // a quarter of a second later
let style = window.get_computed_style(&div, None).unwrap();
assert_eq!(style.get_property_value("opacity").unwrap(), "0.75");
```

The same calls work in all five languages: see [`Window` in the reference](https://daftscientist.github.io/margen/python/reference/Window.html).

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
| What a screen reader sees | [`axtree`](crates/axtree/README.md) |
| A picture of a simple page | [the HTML to PNG example](examples/html-to-png/README.md) |
| The web's own API, in your language | [`margen`](crates/margen/README.md) |

[All the crates](docs/CRATES.md), with what goes into each, what comes out, and how to combine them.

## Status

| Part | Today |
|---|---|
| Document | Done: parse, search, change and write HTML, on its own |
| Style | Done, except what needs a laid-out page: selectors, the cascade and computed styles. Animations run on a clock your program holds |
| Layout | Works on its own: blocks, text, floats, positioning, tables, flexbox, grid and columns. A `Window` does not lay out the last three yet, and [some pages stop the program](docs/KNOWN-ISSUES.md) (KI-72) |
| Paint | Simple pages work on their own. Images, gradients, shadows, rounded corners, transforms and filters work in the whole engine, not yet in a crate that builds on its own |
| Languages | The same API in Rust, C, C++, Python and Bun, from any thread. A `Window` gives the DOM, computed styles, positions and sizes, and animations, and loads the style sheets, fonts and images your program supplies. Focus, popovers and form validation work as in a browser, and mutation observers, `toggle` events and `matchMedia()` answer when your program says so. Drawing from a `Window` is next |
| Packages | Ready and rehearsed for Linux on x86-64, not published |
| Extras | The tree a screen reader reads, and restyling only what changed, both on their own from Rust. Fonts come bundled, so text measures the same on every machine |

[The full status](docs/STATUS.md) covers every crate, and the [roadmap](docs/ROADMAP.md) says what comes next.

### Web-platform-tests results

The web's own conformance tests, [web-platform-tests](https://web-platform-tests.org/), run on Margen in two ways: pages are compared on the whole engine, and tests written in JavaScript run under Bun. Page comparisons are picked by what their files contain, never by whether they pass ([how](docs/TESTING.md#which-engine-tests-are-enrolled), [what fails and why](docs/plans/wpt-coverage.md), [each area](tests/wpt/README.md)).

<details>
<summary><b>Results for each area</b></summary>

<!-- wpt-results:begin -->
Two results, which test different things and are not added together:

- **Engine tests: 33,077 of 35,268 pass (93.8%).** Reftests, which compare how two pages render, and tests of parsing and of computed values, whose data is read without running a script. They run on the whole engine, layout and painting included. **Conformance** is the share of them that pass.
- **Script tests: 269,072 of 329,695 pass (81.6%).** Pages of JavaScript, run as written in Bun on Margen's `window` and `document`. They test the web API that programs call through `libmargen`, which does not reach all of the engine yet. Of the 60,623 that do not pass, grouped by their messages: the Layout engine cannot answer: a box it does not build yet, or a question about scrolling or points (31%); an interface or member is not in the C interface yet (26%); the engine gave another answer than the test expects (24%); an animation or a transition gives another answer than the test expects (11%); the rest are smaller groups ([all of them](docs/TESTING.md#running-a-page-under-bun)).

**Coverage** is one figure for both: the share of the applicable test files that are enrolled in either. The applicable files are those of web-platform-tests in the directories Margen implements or will implement ([tests/wpt/scope.tsv](tests/wpt/scope.tsv)). All three are defined in [docs/TESTING.md](docs/TESTING.md#web-platform-tests-conformance-and-coverage).

| Area | Engine tests passing | Conformance | Script tests passing | Share | Test files enrolled | Coverage |
|---|---:|---:|---:|---:|---:|---:|
| HTML parsing and serialization | 1,960 of 1,960 | 100.0% | 3,274 of 5,675 | 57.7% | 322 of 554 | 58.1% |
| DOM | 967 of 967 | 100.0% | 60,783 of 71,582 | 84.9% | 831 of 1,257 | 66.1% |
| HTML elements and rendering | 387 of 463 | 83.6% | 75,418 of 85,763 | 87.9% | 1,854 of 2,666 | 69.5% |
| CSS selectors | 507 of 549 | 92.3% | 5,470 of 5,931 | 92.2% | 683 of 1,127 | 60.6% |
| CSS cascade, values and syntax | 631 of 675 | 93.5% | 12,637 of 17,933 | 70.5% | 1,557 of 1,860 | 83.7% |
| CSS block and inline layout | 10,287 of 10,914 | 94.3% | 25,165 of 33,662 | 74.8% | 9,822 of 11,569 | 84.9% |
| CSS flexbox, grid, tables and columns | 5,605 of 6,198 | 90.4% | 12,537 of 23,334 | 53.7% | 6,422 of 7,149 | 89.8% |
| CSS text and fonts | 4,611 of 5,044 | 91.4% | 11,897 of 13,653 | 87.1% | 4,153 of 4,526 | 91.8% |
| CSS painting and effects | 4,400 of 4,650 | 94.6% | 48,731 of 52,833 | 92.2% | 4,188 of 5,934 | 70.6% |
| Animations and transitions | 2,732 of 2,741 | 99.7% | 6,776 of 8,771 | 77.3% | 992 of 1,754 | 56.6% |
| CSSOM and CSSOM View | none | n/a | 2,834 of 5,027 | 56.4% | 516 of 968 | 53.3% |
| SVG | 958 of 1,075 | 89.1% | 2,758 of 3,701 | 74.5% | 990 of 1,221 | 81.1% |
| Events, selection and observers | none | n/a | 719 of 1,695 | 42.4% | 416 of 835 | 49.8% |
| Images | 32 of 32 | 100.0% | 1 of 1 | 100.0% | 33 of 68 | 48.5% |
| Loading of style sheets, fonts and images | none | n/a | 72 of 134 | 53.7% | 54 of 90 | 60.0% |
| **All** | **33,077 of 35,268** | **93.8%** | **269,072 of 329,695** | **81.6%** | **32,833 of 41,578** | **79.0%** |

Measured on 2026-12-29 at commit [`63e4c6f1`](https://github.com/Daftscientist/margen/commit/63e4c6f1e50629a4fe30894ab3faf86bcf5c183b), against web-platform-tests `4f52a077`, by the [engine workflow](.github/workflows/engine.yml), which updates the engine tests in this table on every merge to `main`. The script tests are as in the [expected results](tests/wpt/script), which the same workflow checks on every run. What each area contains and how the tests run: [docs/TESTING.md](docs/TESTING.md).
<!-- wpt-results:end -->

</details>

### One test suite, five languages

[Bun](https://bun.sh) runs the script tests once, and every call they make is written down with its answer. Then Rust, C, C++ and Python make the same calls, and each must get the same answers. (Bun reaches the engine here through a layer made for the tests, so the `margen` package for Bun is not what is tested.)

<p align="center">
  <picture>
    <source media="(max-width: 520px) and (prefers-color-scheme: dark)" srcset="docs/assets/replay-narrow-dark.svg">
    <source media="(max-width: 520px)" srcset="docs/assets/replay-narrow-light.svg">
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/replay-dark.svg">
    <img alt="A web-platform-tests page runs in Bun on Margen's engine; the trace of its calls is replayed through Python, Rust, C and C++, which must get the same results" src="docs/assets/replay-light.svg" width="680">
  </picture>
</p>

<!-- replay-results:begin -->
| Language | Test pages replayed | Calls translated | Callbacks checked | JavaScript-only steps, skipped | Calls beyond its API | Mismatches |
|---|---:|---:|---:|---:|---:|---:|
| Python | 9,899 | 10,442,231 | 7,972 | 797,291 | 0 | 0 |
| Rust | 9,899 | 10,442,231 | 7,972 | 797,291 | 0 | 0 |
| C | 9,899 | 10,442,231 | 7,972 | 797,291 | 0 | 0 |
| C++ | 9,899 | 10,442,231 | 7,972 | 797,291 | 0 | 0 |

Replayed on 2026-12-29 at commit [`d422698a`](https://github.com/Daftscientist/margen/commit/d422698a8f87fcdafef6986f72231bb0c98df3f7) by [`margen-wpt-bun`](scripts/verify/wpt-bun/margen-wpt-bun). A mismatch is a result, an error, a callback or an object that differs from what the page got. Not counted as mismatches: up to 1,749 differences per language that are not the binding's fault, [listed with their reasons](tests/wpt/replay-known.tsv).
<!-- replay-results:end -->

[How it works, and what a replay cannot test](docs/TESTING.md#one-test-suite-five-languages).

<p align="center">
  <!-- readme-stats:begin -->
  <img alt="39 crates" src="https://img.shields.io/badge/crates-39-536F0A?labelColor=181B17">
  <img alt="1,406 test functions in the crates" src="https://img.shields.io/badge/tests-1%2C406-536F0A?labelColor=181B17">
  <img alt="1,335,932 lines of code in the crates" src="https://img.shields.io/badge/lines_of_code-1%2C335%2C932-536F0A?labelColor=181B17">
  <img alt="counted on 2026-12-29" src="https://img.shields.io/badge/counted-2026--12--29-353C2D?labelColor=181B17">
  <!-- readme-stats:end -->
</p>

## Find your way

| I want to | Go to |
|---|---|
| Copy something that works | [Examples](examples/README.md) |
| Learn Margen or look up a call | [The docs](https://daftscientist.github.io/margen/): guides, examples and a full reference for each language |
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
- **The network.** Margen never fetches anything. With the `Load` engine it asks your code for the style sheets, fonts and images a page names ([how](docs/LOADING.md)).
- **The window.** You own the window, the event loop and the clipboard. [How hosts fit in](docs/ARCHITECTURE.md#hosts-windows-and-platforms-stay-outside).

Video, audio, WebGL, WebRTC, service workers and storage are not part of it.

## Build it

You need clang 20 and a few system libraries. The core crates build and pass their tests on [Linux, macOS and Windows](docs/PLATFORMS.md), each on its own. Windows also needs [a linker option](docs/PLATFORMS.md#the-linker-option-on-windows). The examples, the language packages and the whole-engine tests run on Linux only so far.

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
