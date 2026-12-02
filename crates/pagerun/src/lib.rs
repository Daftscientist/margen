//! The page runtime (G7 design section 0): `page/**` without the DOM and render models, `loader/**` without
//! `loader/cache`, the editing runtime, `history/**`, events, scrolling, page overlays, and the embedding layer
//! (`PageEmbedding` and the host adapters that speak `hostbridge`). It does not reach accessibility, docshot,
//! the facade, pageview or a paint backend. Package X-PR fills it.
