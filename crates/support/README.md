# Support crates

Helpers the pipeline crates share. They come in with the crates that need them, and the crates that use them are listed in each README. Two you add yourself: the font backend, `textshape`, when your program measures or draws text in real fonts, and `webleaf`, which nothing pulls in yet: it is for programs that need those jobs outside the engine.

| Crate | What it does |
|---|---|
| [`fontcore`](fontcore/README.md) | The fonts, with no font backend: fonts and font cascades with their fallback, the font cache, and the two shapers that measure text, on an interface a font backend implements. The font values they work on are in [`fontvalues`](../internal/fontvalues/README.md) |
| [`margen-fonts`](margen-fonts/README.md) | The bundled fonts, and the ordered list of fonts your program can give instead |
| [`textshape`](textshape/README.md) | The font backend on Skia and HarfBuzz: the bundled fonts by default, installed fonts when you ask, glyph metrics and shaping. Your program installs it with `textshape::install()` |
| [`imgcodec`](imgcodec/README.md) | Image decoding: PNG, JPEG, GIF, WebP, BMP and ICO into pixels |
| [`resload`](resload/README.md) | Resource loading values: requests, responses, HTTP cache rules and the memory cache, filled through your program's fetch callback |
| [`webleaf`](webleaf/README.md) | Rust libraries for text encodings, Unicode algorithms, font reading and URLs, each behind a feature and measured against what WebKit uses. Nothing in the engine uses it yet |

Each one is a normal crate with its own tests (`cargo test -p textshape`, and so on), so you can use it on its own. Their READMEs are short and plain on purpose; the pipeline crates' READMEs, with an example each, are listed in [the crates](../../docs/CRATES.md). The plumbing the pipeline crates share is in [`crates/internal/`](../internal/README.md).
