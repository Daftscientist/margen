# Test inputs

A small, hand-written stand-in for the sources of the documentation, so that the generator's tests run where only
`crates/` is present (the remote builder of `scripts/margen-build` receives nothing else).

| Here | Stands in for |
|---|---|
| `checkout/` | the bindings of a checkout, with a few members each, the README's tables and a few rows of `docs/STATUS.md`. Python and Bun lack `DOMTokenList.contains`, which the others have |
| `reference/margen.idl` | `docs/reference/margen.idl`: a few Margen-only interfaces, enough to test how they are planned (a window made from a dictionary, an engine with a hook, an output function) |
| `reference/*.md`, `reference/*.tsv` | `docs/reference`: three described interfaces and the short sentences |
| `site/guides/` | `docs/site/guides`: three guides of "Learn Margen", four for each language, and one for C only |
| `site/programs/` | `docs/site/programs`: programs with the marks the generator reads, and made-up results. In Python one example of the reference ran and one failed |
| `site/theme/`, `site/diagrams/` | bare page templates with every placeholder the generator fills, and one drawing |

The WebIDL is margen-bindgen's own test copy (`crates/internal/margen-bindgen/tests/webidl`), the same files the
bindings are generated from. The real sources are tested by `tests/checkout.rs` in the docs workflow.
