//! WebKit's style composer: the code that keeps a document's computed styles and its render tree in step with the DOM.
//!
//! When an attribute, a class, the tree or a style sheet changes, WebKit does not restyle the page. Its invalidation
//! (in [`cssstyle`](https://github.com/Daftscientist/margen/tree/main/crates/cssstyle)) marks the elements whose style
//! may have changed; the tree resolver (`Style::TreeResolver`) resolves style again for those elements only and records
//! what changed in a `Style::Update`; the render tree updater (`RenderTreeUpdater`) applies that update, creating,
//! restyling or destroying only the renderers it names. The next read of geometry (`getBoundingClientRect`) then lays
//! out what became dirty and nothing else. This is what makes a `Window` live.
//!
//! This crate owns that code: 15 C++ files and their headers under `native/Source/WebCore/stylecompose/`.
//!
//! # State
//!
//! The crate has **no Rust API yet**, and `cargo build -p stylecompose` compiles none of its C++. The composer builds
//! renderers. The renderer classes moved into `rendertree` (rendertree v1), but that crate's own build compiles only
//! its stage contract, not the renderers, so there is nothing for the composer to link against on its own; and 13
//! headers the composer includes are still in no crate (`unclaimed-headers.tsv`). It is built, linked and tested as
//! part of the whole engine instead, by the engine job (`scripts/margen-engine`), which every change must keep green.
//!
//! What this crate's own tests check today is its boundary (`tests/boundary.rs`): every file is recorded, no crate
//! below includes the composer or names it, and the composer includes only its own headers, headers of the crates it
//! will depend on, and the recorded headers that no crate owns yet.
//!
//! The README has the details and the plan.
#![no_std]
#![forbid(unsafe_code)]
