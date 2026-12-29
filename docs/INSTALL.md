# Installing Margen

Margen supports five languages: Rust, C, C++, Python and JavaScript on Bun. Each gets a prebuilt engine, so none of them compiles WebKit. How the packages are made: [DISTRIBUTION.md](DISTRIBUTION.md).

> **Nothing is published yet.** The first release, `0.0.1`, has not been tagged, so the commands below are what will work once it is, and none of them works today. Until then, [build from source](#from-source). Where a command is checked by the release rehearsal, it says so.

**What you get.** The `Window` and the web API (the DOM, the HTML elements, the CSS object model, events) with the `Style` engine, which gives `getComputedStyle()`, the `Layout` engine, which gives the geometry of elements (`getBoundingClientRect()`, `offsetTop`), and the `Animations` engine, which runs CSS animations, transitions and `element.animate()` on a clock your program moves. The `Load` engine asks your program for the style sheets, fonts and images a page names ([how](LOADING.md)). Pictures and the other crates' own APIs (parsing, layout, painting on their own) are not in the packages. All five languages have the same API ([what is left](STUBS.md#bindings-on-the-real-engine-2026-12-22)). Margen has no network of its own, and no script runs.

**Platform.** Linux on x86-64 with glibc 2.38 or newer (Ubuntu 24.04, Debian 13, Fedora 39 and newer). macOS, Windows and ARM Linux have no packages yet. The engine [builds from source](#from-source) on macOS (Apple silicon) and on Windows, where you have to set [a linker option](PLATFORMS.md#the-linker-option-on-windows), but no package uses those builds yet. ARM Linux has not been tried ([PLATFORMS.md](PLATFORMS.md)).

| Language | Install | Needs on the machine |
|---|---|---|
| [Rust](#rust) | `cargo add margen` | `curl` and `tar` for the build; at run time, [the system libraries](#system-libraries) |
| [C and C++](#c-and-c) | the SDK archive from the release page | a compiler; at run time, [the system libraries](#system-libraries) |
| [Python](#python) | `pip install margen-engine` | Python 3.9 or newer; nothing else |
| [Bun](#bun) | `bun add margen` | Bun 1.1 or newer; nothing else |
| Node, Go, C#, Swift | not distributed | see [below](#node-go-c-and-swift) |

## Rust

```sh
cargo add margen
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
```

The crate has no C++ in it. Its build (the build script of `margen-abi`) downloads the engine's library for your target from the release page of the same version, checks its SHA-256 against the digest published inside the crate, and links it. A file that does not match is refused and the build stops. The release rehearsal builds the published crates three ways: with a download, with a download that was tampered with (which must fail), and with nothing to download (which must build the engine from source).

When there is no library to download for your platform, or no network, or you set `MARGEN_BUILD_FROM_SOURCE=1`, the build **compiles the engine from source**: it clones the repository at the release's commit and runs `cargo build --release -p margen`. That compiles WebKit's C++ and takes a long time, and needs `git`, Python 3, clang 20 and the libraries listed in [CONTRIBUTING.md](../CONTRIBUTING.md). Cargo prints a warning when it does this.

| Setting | What it does |
|---|---|
| `MARGEN_SDK_DIR` | Use an SDK you unpacked yourself (a folder with `lib/` and `include/`), and download nothing |
| `MARGEN_RELEASE_BASE_URL` | Download from a mirror of the release page instead of GitHub |
| `MARGEN_SDK_CACHE` | A folder that keeps the downloaded archive between builds (for CI caches) |
| `MARGEN_BUILD_FROM_SOURCE` | `1` skips the download and builds the engine from source |
| `MARGEN_SOURCE_DIR` | A checkout of the repository to build from, instead of cloning it |
| `MARGEN_SOURCE_TARGET_DIR` | Where that build keeps its files, so that it can be reused |

`libmargen` is a shared library. `cargo run` and `cargo test` find it. A program you copy elsewhere needs the library next to it or on the loader's path: copy `libmargen.so` from the build's `OUT_DIR`, or install it from the [SDK](#c-and-c). It needs [the same system libraries](#system-libraries) as the SDK.

## C and C++

Download the SDK for your platform from the release page, check it, and unpack it anywhere:

```sh
v=0.0.1; t=x86_64-unknown-linux-gnu
curl -LO https://github.com/Daftscientist/margen/releases/download/v$v/margen-$v-$t.tar.gz
curl -LO https://github.com/Daftscientist/margen/releases/download/v$v/margen-$v-$t.tar.gz.sha256
sha256sum --check margen-$v-$t.tar.gz.sha256
tar -xzf margen-$v-$t.tar.gz
```

The folder is relocatable: `lib/libmargen.so`, `include/margen/` (`margen.h` for C, `margen.hpp` for C++20), `lib/cmake/margen/`, `lib/pkgconfig/margen.pc` and `share/doc/margen/` (the licences and notices).

### System libraries

The SDK, and a Rust program, need libraries of the system: for fonts (FreeType, HarfBuzz), images (libpng, libjpeg-turbo, libwebp, Little CMS), Unicode (ICU) and XML (libxml2, Expat). On Ubuntu 24.04:

```sh
sudo apt install libexpat1 libfreetype6 libharfbuzz-icu0 libharfbuzz0b libicu74 libjpeg-turbo8 liblcms2-2 libpng16-16t64 libwebp7 libwebpdemux2 libxml2
```

`apt` adds the few that these need themselves. The library is built for the versions of Ubuntu 24.04. Another system must have the same ones: ICU 74, for example, and not a newer ICU. `share/doc/margen/system/libraries.json` in the SDK lists every library with its version, its licence and the address of its source. The Python wheel and the Bun package bring their own copies.

**CMake.**

```cmake
find_package(margen 0.0.1 CONFIG REQUIRED)       # run cmake with -DCMAKE_PREFIX_PATH=/path/to/margen-0.0.1-x86_64-unknown-linux-gnu
add_executable(app main.cpp)
target_link_libraries(app PRIVATE margen::margen_cxx)   # margen::margen for C
```

The program runs without setting a library path: CMake records where the SDK is. `find_package` refuses another major version.

**pkg-config.**

```sh
export PKG_CONFIG_PATH=/path/to/margen-0.0.1-x86_64-unknown-linux-gnu/lib/pkgconfig
cc main.c $(pkg-config --cflags --libs margen) -o app
LD_LIBRARY_PATH=/path/to/margen-0.0.1-x86_64-unknown-linux-gnu/lib ./app     # or add -Wl,-rpath,/path/to/.../lib
```

A first program, in C++:

```cpp
#include <margen/margen.hpp>

int main() {
    margen::Window window({ .html = "<article class=card><h1>Hello</h1></article>", .engines = { margen::Engine::Style } });
    margen::Document document = window.document();
    std::optional<margen::Element> card = document.query_selector(".card");
    card->class_list().add({ "active" });
}
```

The release rehearsal builds the 34-case conformance suite in C and C++ against an unpacked SDK, once with pkg-config and once with CMake, in a machine that has only the compilers and the libraries above.

## Python

```sh
pip install margen-engine
```

The project is `margen-engine` on PyPI and the package is `margen`:

```python
import margen

window = margen.Window(html="<article class=card><h1>Hello</h1></article>", width=800, engines=[margen.Style()])
document = window.document
card = document.create_element("div")
card.class_list.add("card", "wide")
print(window.inner_width, card.get_attribute("class"))     # 800 card wide
```

The wheel carries the engine and the system libraries it needs, so nothing else has to be installed. It is built for Linux x86-64 (`manylinux_2_38`), for Python 3.9 and newer; `pip` on another platform finds no wheel and fails rather than compiling. Set `MARGEN_LIBRARY` to use a library you built yourself. On Python 3.10 and newer it also carries a compiled module that makes the most used calls fast. The package has the whole web API, as the other four languages do ([Python README](../bindings/python/README.md)).

## Bun

```sh
bun add margen
```

```js
import { Window, Style } from 'margen';

const window = new Window({ html: '<article class=card><h1>Hello</h1></article>', width: 800, engines: [new Style()] });
const card = window.document.createElement('div');
card.classList.add('card', 'wide');
console.log(window.innerWidth, card.getAttribute('class'));   // 800 card wide
```

There are two npm packages. `margen` holds the JavaScript, and depends on a package that holds the engine for each platform (`@margen/margen-linux-x64`), which npm installs only on the machine that matches. The library inside it brings the system libraries it needs. Do not install with `--omit=optional` or `--no-optional`, which skips the platform package; then set `MARGEN_LIBRARY` to a library of your own. Nothing is compiled, and `bun build --compile` works. The rehearsal installs both packages in a machine that has only Bun and runs the Bun conformance suite through them.

## Node, Go, C# and Swift

These are not supported languages ([BINDINGS.md](BINDINGS.md#supported-languages-decided-2026-12-21)) and no package is published for them. Their bindings are in [`bindings/`](../bindings/README.md), kept building and tested, against a stand-in library and against the engine. If you want to try one anyway, [build the library](#from-source) and point the binding at it as its README says (`MARGEN_LIBRARY`, or the build flags of the SDK headers). Nothing is promised about them.

## From source

For a platform without a prebuilt engine, for working on Margen, or to use only some of the crates (the DOM without style, say), build from the repository. This is the slow path: it compiles WebKit's C++, and needs clang 20, Python 3 and the engine's system libraries, on Linux, or on macOS or Windows as [PLATFORMS.md](PLATFORMS.md) describes ([CONTRIBUTING.md](../CONTRIBUTING.md)).

```sh
git clone https://github.com/Daftscientist/margen && cd margen
cargo build --release -p margen            # target/release/libmargen.so
```

For Rust, depend on the workspace's crates by path or git instead of `margen` from crates.io (they compile the C++ themselves), or build the library as above and use it with `MARGEN_SDK_DIR`. For other languages, `libmargen.so` is the same library the packages carry, and the headers are in `crates/margen/include/` and the `webapi/` folders of the crates (the SDK collects them: `python3 distribution/package.py sdk --target x86_64-unknown-linux-gnu --library target/release/libmargen.so --output sdk`).

## When something goes wrong

- **Cargo says the SDK archive has the wrong SHA-256.** The file you got is not the one published: a broken mirror, a proxy, or a damaged download. Nothing was used. Try again from the release page itself.
- **Cargo prints "building Margen's engine from source".** There was nothing to download for your platform, or the download failed. Check the network, or set `MARGEN_SDK_DIR` to an SDK you downloaded another way.
- **`error while loading shared libraries: libxml2.so.2` (or `libfreetype`, `libicuuc` and so on).** The SDK or the Rust program needs [the system libraries](#system-libraries). The wheel and the npm package bring their own.
- **`pip` finds no matching distribution.** Only Linux x86-64 with glibc 2.38 or newer has a wheel. Check with `python3 -c "import platform; print(platform.libc_ver())"`.
