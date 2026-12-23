//! WebKit's accessibility tree: what a document is to a screen reader, a test or an automation tool.
//!
//! The accessibility tree says what the things on a page are, not how they look: this is a button called "Buy", that is a
//! heading of level 2, this checkbox is checked. It is made from the DOM, the ARIA attributes and the render tree, and it is
//! smaller than either: what is hidden, decorative or says nothing of its own is left out.
//!
//! ```
//! use axtree::{AccessibilityTree, State};
//! use domtree::Document;
//! use rendertree::RenderTree;
//!
//! let doc = Document::new("http://example.test/");
//! cssstyle::set_viewport(&doc, 800, 600);
//! markdom::parse_html_document(&doc, "<!DOCTYPE html><h1>Fruit</h1>
//!     <label><input type=checkbox checked> Ripe only</label> <button hidden>Buy</button>").unwrap();
//!
//! let render = RenderTree::build(&doc).unwrap();
//! let tree = AccessibilityTree::build(&doc).unwrap();
//! let find = |selector| doc.node().query_selector(selector).unwrap().unwrap();
//!
//! let title = tree.object(&find("h1")).unwrap();
//! assert_eq!((title.role().as_str(), title.name().as_str()), ("heading", "Fruit"));
//! let ripe = tree.object(&find("input")).unwrap();
//! assert_eq!((ripe.role().as_str(), ripe.name().as_str()), ("checkbox", "Ripe only"));
//! assert!(ripe.states().contains(State::Checked));
//! assert!(tree.object(&find("button")).is_none());
//!
//! // The document changes; first the render tree follows, then the accessibility tree.
//! find("button").remove_attribute("hidden").unwrap();
//! render.update();
//! tree.update();
//! assert_eq!(tree.object(&find("button")).unwrap().name(), "Buy");
//! ```
//!
//! The document needs no page and no window. It needs a render tree ([`rendertree::RenderTree`]), which says what is
//! displayed.
//!
//! # What needs a layout
//!
//! Four things come from the sizes and places of a layout. No crate below this one lays out a render tree yet, only the whole
//! engine does, so this crate on its own does not give them:
//!
//! - [`Object::bounds`] is `None`;
//! - [`State::Showing`] does not say whether an object is on screen;
//! - the text of a list item's marker (its bullet or number) is empty;
//! - images and canvases of a pixel or less are in the tree, where they would be left out.
//!
//! # Platforms and threads
//!
//! Passing the tree on to a platform's accessibility API (AT-SPI, UI Automation, NSAccessibility) is the host's part.
//!
//! Every native call runs on the process's [engine thread](margen_wtf::engine), which every Margen crate shares, so a tree and
//! its objects can be used from any thread.

#![no_std]

extern crate alloc;

// The native code calls the code of the crates below it; name the crates so their static libraries are part of the link.
extern crate animtimeline;
extern crate cssparse;
extern crate cssstyle;
extern crate fontcore;
extern crate markdom;
extern crate resload;
extern crate svgdom;

mod tree;

pub use tree::{AccessibilityTree, BuildError, Object, Range, Rect, State, States};

#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}
