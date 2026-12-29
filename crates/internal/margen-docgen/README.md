# margen-docgen

The tool that makes [the documentation site](https://daftscientist.github.io/margen/) for Python, Bun, Rust, C++ and C,
its Markdown and `llms.txt` copies for agents, and the comments that editors show.

An internal crate: a host tool you run while developing Margen. No crate links it or runs it at build time. It reuses
[`margen-bindgen`](../margen-bindgen/README.md)'s IDL parser and model.

## Where the facts come from

Nothing on the site is typed in twice. A page that would be wrong fails the build instead.

| On the site | Read from |
|---|---|
| Which calls a language has, and their signatures | The committed bindings: `bindings/`, `crates/margen`, the C headers |
| Whether a call works | The recorded run of its example on the real engine (`docs/site/programs/output/`) |
| Code and its output | [`docs/site/programs/`](../../../docs/site/programs/README.md) |
| The strings and status codes of C | `crates/internal/margen-abi/include/margen/abi.h` |
| What a call does | [`docs/reference/`](../../../docs/reference/README.md) |
| The status page | The bindings, [`docs/STATUS.md`](../../../docs/STATUS.md) and the tables of the [README](../../../README.md) |
| The guides, the look | [`docs/site/`](../../../docs/site/README.md) |

## Commands

| Command | Does |
|---|---|
| `check` | Checks everything and prints the calls and words counted: names, links, ids, limits on length, examples that ran |
| `site [--out DIR] [--base /margen/]` | Writes the site, by default to `target/margen-docs`. `--base` is the path it will be served at |
| `programs` | Writes the examples of the reference as programs for Rust, C++ and C, in `docs/site/programs` |
| `editor [--check]` | Writes [`generated/editor/`](generated/editor); with `--check`, only says whether it is up to date |
| `examples [--out DIR]` | Writes the examples of the editor files one by one, for [`tools/check-examples.sh`](tools/check-examples.sh) |

Run from the root of the repository, or point `--root` at it:

```sh
cargo run -p margen-docgen -- check
cargo run -p margen-docgen -- site
```

## The editor files

| File | For |
|---|---|
| `generated/editor/docs.json` | Every description by C function, for rustdoc comments |
| `generated/editor/python/margen/*.pyi` | Python stubs with docstrings |
| `generated/editor/typescript/margen.d.ts` | TypeScript declarations with JSDoc |
| `generated/editor/c/margen/*.doxygen.h` | The functions of the real C headers again, with Doxygen comments |
| `generated/editor/cpp/margen/margen.hpp` | The C++ classes with Doxygen comments |

The C files hold only what a C program can link. The others hold the planned parts too, and each says `Not implemented
yet.` or `Not available in Bun.` in its comment. Nobody writes that by hand: `surface` looks for every member of
[`margen.idl`](../../../docs/reference/margen.idl) in the sources of each binding. A member that a language writes in a
form of its own, such as `Engine::Style` in Rust, is a line of `EXCEPTIONS` in [`src/surface.rs`](src/surface.rs), and
every command stops when such a line is wrong or no longer needed. `check` also compares the `Note: not implemented yet.`
lines of `docs/reference` with the bindings.

The packages do not use these files yet ([STUBS.md](../../../docs/STUBS.md#api-documentation)).

## Tests

```sh
cargo test -p margen-docgen                      # the generator, on a small fixture: runs anywhere
cargo test -p margen-docgen --features checkout  # also the real sources of this checkout
```

Most tests run on [tests/fixture/](tests/fixture/README.md). Everything they read is under `crates/`, so they also pass
on the remote builder (`scripts/margen-build margen-docgen`), which receives nothing else.

- `tests/signatures.rs`: signatures in all five languages.
- `tests/sources.rs`: that a wrong description, example, guide or `not implemented yet` stops the build.
- `tests/site.rs`: pages, menus, links, search, and that a page shows only what its language has.
- `tests/markdown.rs`: the Markdown renderer.
- `tests/checkout.rs`: the real site: every link leads somewhere, every cookbook has six programs, no page speaks of
  another language, no id is on a page twice, and every call that works has an example that ran.

A browser checks the rest: [`docs/site/checks/`](../../../docs/site/checks/README.md).

## Where things are

| Module | What |
|---|---|
| `api`, `lang` | The API, from the WebIDL, and how each language writes it |
| `surface` | What each language really has, read from the bindings |
| `reference` | The descriptions in `docs/reference` |
| `programs`, `results`, `trials` | The programs, what they printed, and the examples of the reference as programs |
| `example` | Examples written once, in each language |
| `refpages`, `pages`, `words` | The pages of the reference |
| `library` | "Strings and errors", the part of C under every call |
| `guides`, `limits` | The guides, and the rules on their length |
| `home`, `status` | The home page and the status page |
| `page`, `site`, `llms` | A page as HTML and Markdown, the whole site, the files for agents |
| `markdown`, `highlight` | Markdown to HTML, and colours for code |
| `editor` | The editor files |
