# margen-docgen

The tool that writes Margen's API documentation for Rust, C, C++, Python and Bun from one source: the reference pages,
the guides, the static site, the Markdown and `llms.txt` copies for agents, and the comments editors show.

An internal crate: a host tool you run while developing Margen. No crate links it or runs it at build time. It reuses
[`margen-bindgen`](../margen-bindgen/README.md)'s IDL parser, model and binding plan, so every signature it prints and
every reason a member is not available is the binding generator's own.

## What it takes and gives

| Takes | Gives |
|---|---|
| The WebIDL that `margen-bindgen` reads (`webkit/Source/WebCore` and each crate's `native/Source/WebCore`) | Every interface, its members, their C functions and whether each is generated |
| [`docs/reference/margen.idl`](../../../docs/reference/margen.idl) | The Margen-only API (`Window`, the engines, `Load`, fonts, the output functions): designed, not implemented yet |
| [`docs/reference/*.md`](../../../docs/reference/README.md) | Descriptions in our own words, with examples written once |
| [`docs/site/guides/*.md`, `docs/site/theme/`](../../../docs/site/README.md), `docs/assets/brand/` | The guides, the page template, style sheet and script, the fonts and logos |

| Command | Writes |
|---|---|
| `margen-docgen site [--out DIR]` | The site (default `target/margen-docs`): for each language a home page, the guides, a reference index, a coverage page and a page per interface, each as HTML and as Markdown at the same path; a search index per language; `llms.txt` and `llms-full-<language>.txt` |
| `margen-docgen editor [--check]` | The editor files in [`generated/editor/`](generated/editor), checked in for the bindings to use (with `--check`, writes nothing and fails if they are out of date) |
| `margen-docgen examples [--out DIR]` | Every example of the reference and the guides as a file per language (default `target/margen-doc-examples`), for [`tools/check-examples.sh`](tools/check-examples.sh) |
| `margen-docgen check` | Nothing: checks the sources against the API |

Run from the repository root (`--root DIR` to point elsewhere):

```sh
cargo run -p margen-docgen -- check
cargo run -p margen-docgen -- site --out target/margen-docs
cargo run -p margen-docgen -- editor            # after changing a description or the API; commit the result
cargo run -p margen-docgen -- examples && sh crates/internal/margen-docgen/tools/check-examples.sh target/margen-doc-examples
```

## What a reference page says

Every page has the same structure in every language: what the interface is, its package and how to import it, its
availability, then each member with its signature in that language, whether it works today, which engine it needs,
what it returns and raises, an example, and links to the specification and to MDN. Names follow
[docs/BINDINGS.md](../../../docs/BINDINGS.md#the-public-api-decided-2026-12-21): snake_case in Rust, Python and C++,
the web's names in Bun, `margen_<interface>_<member>` in C. The C pages also say, for every member, what the caller
owns and how to free it (`margen_string_free`, `margen_<interface>_release`, `_array_free`, `_clear`).

A member is one of three things, and the page says which:

- **Available**: margen-bindgen generates it in the C ABI. No language binding runs on the engine yet, so
  "available" means the declaration exists and is tested by margen-bindgen, not that a released package has it.
- **Not available**: the web defines it and Margen does not expose it; the reason is margen-bindgen's.
- **Designed**: the Margen-only API, specified in docs/BINDINGS.md and documented here, not implemented yet.

## Editor files

| File | For |
|---|---|
| `generated/editor/docs.json` | Every description keyed by C function, for the Rust wrappers' rustdoc comments |
| `generated/editor/python/margen/*.pyi` | Python stubs with docstrings |
| `generated/editor/typescript/margen.d.ts` | TypeScript declarations with JSDoc, shaped like `lib.dom.d.ts` |
| `generated/editor/c/margen/*.doxygen.h` | margen-bindgen's C declarations with Doxygen comments |
| `generated/editor/c/margen/{window,cssstyle,boxlayout,paintlist,pixpaint}.h` | The designed C API of the Margen-only interfaces, with Doxygen comments |
| `generated/editor/cpp/margen/*.hpp` | The C++ API (designed: a header-only layer over the C ABI), with Doxygen comments |

The bindings do not consume these files yet; wiring them in is the bindings' work.

## Examples are checked

An `example` block is written once in the web's notation and rendered in each language with that language's real
names and signatures: C with every status checked and every handle released, C++ with RAII handles, Rust with `?`.
`check` verifies that each one calls real members with a fitting number of arguments. The docs workflow then compiles
the C examples against margen-bindgen's headers and the C++ examples against the generated C++ header, parses the
Rust examples with `rustfmt`, the Python ones with `ast` and the Bun ones with the TypeScript compiler. Pages say
under each example that it was checked this way. Nothing is run yet, because no binding runs on the engine.

## Tests

```sh
cargo test -p margen-docgen
```

The tests read the checkout's `docs/` and WebIDL, so they run with cargo in a checkout and in the docs workflow. `scripts/margen-build margen-docgen` builds the tool, but its builder receives only `crates/` and `examples/`, so the tests that read the sources fail there with a message saying so.

- `tests/signatures.rs`: exact signatures in all five languages for the most used members, and, for every available
  member, that the C signature is the one in margen-bindgen's headers, the Rust signature the one its wrappers define,
  and the C++, Python and TypeScript signatures the ones in the editor files; every member links its specification.
- `tests/site.rs`: every page as HTML and Markdown, the same pages and headings in every language, the switcher,
  search, both themes, `llms.txt` and `llms-full-<language>.txt`, the guides per language, the C memory guide, and
  that the committed editor files are up to date.
- `tests/sources.rs`: examples in every language, variable names, the checks on examples and guides, and that the
  common interfaces are described in full.
- `tests/markdown.rs`: the Markdown renderer: anchors, escaping, tables, links between pages, raw HTML not trusted.

## Where things are

| Module | What |
|---|---|
| `api` | The API: every interface and member, from margen-bindgen's model and plan, plus `margen.idl` |
| `reference` | The descriptions in `docs/reference` |
| `lang` | Signatures and names in each language |
| `example` | Examples written once, rendered in each language |
| `pages` | Reference pages, the reference index and the coverage page |
| `guides` | The guides |
| `markdown`, `highlight` | Markdown to HTML, and syntax highlighting |
| `site`, `llms` | The site and the files for agents |
| `editor` | The editor files and the example files |
