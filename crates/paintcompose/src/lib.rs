//! WebKit's painters: the code that draws a laid-out page.
//!
//! Layout says where every box and every line of text is. Painting decides what is drawn there and in which order:
//! the page is walked layer by layer (`RenderLayer`, stacking contexts and `z-index`), and for each box its
//! background, border, shadows, outline, images, text and text decorations are drawn, under the clips, transforms,
//! opacity, masks and filters that apply to it. The painters never touch pixels. They call
//! [`paintlist`](https://github.com/Daftscientist/margen/tree/main/crates/paintlist)'s abstract `GraphicsContext`, so
//! the same walk either records a display list or draws straight into a rasteriser such as
//! [`pixpaint`](https://github.com/Daftscientist/margen/tree/main/crates/pixpaint).
//!
//! This crate owns that code: the paint half of every renderer family (`native/Source/WebCore/paint/g5/`), the box,
//! border, background, outline and text painters (`native/Source/WebCore/rendering/*Painter.*`), the layer filters,
//! and the entry that records a window or one element into a display list (`native/Source/WebCore/paint/compose/`).
//!
//! # State
//!
//! The crate has **no Rust API yet**, and `cargo build -p paintcompose` compiles none of its C++. The painters are
//! members of the renderer classes, and those are still in `webkit/`, on their way into `rendertree`; until they are a
//! crate there is nothing for the painters to link against on their own (`unclaimed-headers.tsv` lists the headers
//! they wait for). They are built, linked and tested as part of the whole engine instead, by the engine job
//! (`scripts/margen-engine`), which every change must keep green.
//!
//! What this crate's own tests check today is its boundary (`tests/boundary.rs`): every file is recorded, no crate
//! below includes a painter, and the painters include only their own headers, headers of the crates they will depend
//! on, and the recorded headers that no crate owns yet. No rasteriser is among them.
//!
//! The README has the details and the plan.
#![no_std]
#![forbid(unsafe_code)]
