//! WebKit's render tree: build the tree of a document, walk it, and bring it up to date after the document changed.
//!
//! The render tree is what the engine makes from the DOM before it lays anything out: one renderer for each box or run of
//! text. It differs from the DOM. An element with `display: none` has no renderer. `::before` and list markers have one
//! without having a node. Boxes that CSS requires around others (the block around text next to a block, the row around a
//! lone table cell) are added as anonymous renderers.
//!
//! ```
//! use domtree::Document;
//! use rendertree::{RenderKind, RenderTree};
//!
//! let doc = Document::new("http://example.test/");
//! cssstyle::set_viewport(&doc, 800, 600);
//! markdom::parse_html_document(&doc, "<!DOCTYPE html><body><h1>Title</h1><p hidden>Not shown</p>").unwrap();
//!
//! let tree = RenderTree::build(&doc).unwrap();
//! let find = |selector| doc.node().query_selector(selector).unwrap().unwrap();
//! let title = tree.renderer(&find("h1")).unwrap();
//! assert_eq!(title.kind(), Some(RenderKind::BlockFlow));
//! assert_eq!(title.style("font-weight").unwrap(), "700");
//! assert_eq!(title.children()[0].text().unwrap(), "Title");
//! assert!(tree.renderer(&find("p")).is_none());
//!
//! // The document changes; the tree follows when it is told to.
//! find("p").remove_attribute("hidden").unwrap();
//! tree.update();
//! assert_eq!(tree.renderer(&find("p")).unwrap().children()[0].text().unwrap(), "Not shown");
//! ```
//!
//! A tree has no layout: renderers have styles, not sizes or positions. For geometry, use the `boxlayout` crate.
//! The contract through which layout, painting and the other stages plug in to a tree is in [`stage`].
//!
//! Every native call runs on the process's [engine thread](margen_wtf::engine), which every Margen crate shares, so a tree and
//! its renderers can be used from any thread.

#![no_std]

extern crate alloc;

// The native code calls the code of the crates below it; name the crates so their static libraries are part of the link.
extern crate animtimeline;
extern crate cssparse;
extern crate fontcore;
extern crate resload;
extern crate svgdom;

pub mod stage;
mod tree;

pub use tree::{BuildError, RenderKind, RenderTree, Renderer, StyleError, RENDER_LAYER};

/// The crate's C functions, generated from `include/margen/rendertree.h` (see `margen_build::Ffi`). The safe API is
/// built on them; they are public for the crates above, whose generated declarations name the types they share.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}

// The README's Rust examples are compiled and run as doc tests, so they cannot drift from the API.
#[cfg(doctest)]
#[doc = include_str!("../README.md")]
pub struct ReadmeDoctests;
