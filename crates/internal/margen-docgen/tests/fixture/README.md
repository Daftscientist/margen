# Test inputs

A small, hand-written stand-in for the documentation sources of a checkout, so that the generator's tests run where
only `crates/` is present (the remote builder of `scripts/margen-build` receives nothing else).

| Here | Stands in for |
|---|---|
| `reference/margen.idl` | `docs/reference/margen.idl`: a few Margen-only interfaces, enough to test how they are planned (a window made from a dictionary, an engine with a hook, an output function) |
| `reference/*.md` | `docs/reference`: two described interfaces, with an example and a spec link override |
| `site/guides/*.md` | `docs/site/guides`: one guide for every language and one for C only |
| `site/theme/` | `docs/site/theme`: a bare page template with every placeholder the generator fills |

The WebIDL is margen-bindgen's own test copy (`crates/internal/margen-bindgen/tests/webidl`), the same files the
bindings are generated from. The real sources are tested by `tests/checkout.rs` in the docs workflow.
