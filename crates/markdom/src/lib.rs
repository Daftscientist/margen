//! WebKit's HTML tree builder and XML parser populating a [`domtree::Document`], usable on its own.
//!
//! The HTML parser (tokenizer from `htmlparse`, tree construction, the fragment algorithm) and the XML parser (libxml2, XHTML, XML
//! documents) build a DOM tree through the same node API the DOM tree exposes; no style, render tree, layout, painting, page runtime or
//! loader is behind them.
//!
//! ```
//! use domtree::Document;
//! let doc = Document::new("http://example.test/");
//! markdom::parse_html_document(&doc, "<!doctype html><title>t</title><p class=a>Hi<p>there").unwrap();
//! let body = doc.node().query_selector("body").unwrap().unwrap();
//! assert_eq!(body.serialize_children(), "<p class=\"a\">Hi</p><p>there</p>");
//! ```

use domtree::{DomError, Document, Node};
use margen_wtf::engine::{Initializer, NativePtr};
use std::os::raw::{c_char, c_int};

extern crate cssparse;
extern crate htmlparse;

extern "C" {
    fn margen_mark_register_layer();
    fn margen_mark_parse_html_document(node: *mut std::ffi::c_void, markup: *const c_char, len: usize) -> c_int;
    fn margen_mark_set_inner_html(node: *mut std::ffi::c_void, markup: *const c_char, len: usize) -> c_int;
    fn margen_mark_new_xml_document(url: *const c_char, len: usize, xhtml: c_int) -> *mut std::ffi::c_void;
    fn margen_mark_release_xml_document(document: *mut std::ffi::c_void);
    fn margen_mark_xml_document_node(document: *mut std::ffi::c_void) -> *mut std::ffi::c_void;
    fn margen_mark_parse_xml_document(document: *mut std::ffi::c_void, markup: *const c_char, len: usize) -> c_int;
}

/// This crate's markup layer, registered with the DOM's layer registry on the [engine thread](margen_wtf::engine) before
/// the crate's first call (after domtree's [`DOM`](domtree::DOM) initializer). The DOM parses markup through that layer
/// (`Document::setMarkupUnsafe`, `Element::setInnerHTML`, the document parsers); without it they parse nothing. The
/// integrated engine registers the same layer in `registerEngineDOMLayers()`.
pub static MARKUP_LAYER: Initializer = Initializer::new("markdom: the markup layer", register_markup_layer);

fn register_markup_layer() {
    domtree::DOM.ensure();
    // SAFETY: runs once, on the engine thread, with the DOM ready.
    unsafe { margen_mark_register_layer() }
}

/// Runs `job` on the engine thread, after the markup layer is registered.
fn run<T: Send>(job: impl FnOnce() -> T + Send) -> T {
    MARKUP_LAYER.run(job)
}

fn check(code: c_int) -> Result<(), DomError> {
    if code == 0 {
        Ok(())
    } else {
        Err(DomError(code))
    }
}

/// Parse a complete HTML document into `document`, replacing its content (the document-level insertion mode machine: doctype, quirks,
/// implied html/head/body).
pub fn parse_html_document(document: &Document, markup: &str) -> Result<(), DomError> {
    let node = document.node();
    let target = NativePtr::new(node.as_ptr());
    check(run(move || unsafe { margen_mark_parse_html_document(target.get(), markup.as_ptr() as *const c_char, markup.len()) }))
}

/// The HTML fragment parsing algorithm: replace the children of `element` with the nodes `markup` parses to in its context
/// (`innerHTML`).
pub fn set_inner_html(element: &Node, markup: &str) -> Result<(), DomError> {
    let target = NativePtr::new(element.as_ptr());
    check(run(move || unsafe { margen_mark_set_inner_html(target.get(), markup.as_ptr() as *const c_char, markup.len()) }))
}

/// An XML (or XHTML, `xhtml` true) document with the settings the parser needs.
///
/// Like domtree's documents it can be used from any thread: every operation runs on the [engine thread](margen_wtf::engine).
pub struct XmlDocument {
    raw: NativePtr,
}

// SAFETY: the native document is only touched on the engine thread; the handle itself is a plain pointer.
unsafe impl Sync for XmlDocument {}

impl XmlDocument {
    pub fn new(url: &str, xhtml: bool) -> XmlDocument {
        let raw = run(move || NativePtr::new(unsafe { margen_mark_new_xml_document(url.as_ptr() as *const c_char, url.len(), xhtml as c_int) }));
        XmlDocument { raw }
    }

    /// The document as a node.
    pub fn node(&self) -> Node {
        let document = self.raw;
        let node = run(move || NativePtr::new(unsafe { margen_mark_xml_document_node(document.get()) }));
        // SAFETY: the shim returns the document node with one reference for the handle.
        unsafe { Node::from_raw(node.get()) }
    }

    /// Parse an XML document (well-formedness errors yield an error document, as in a browser).
    pub fn parse(&self, markup: &str) -> Result<(), DomError> {
        let document = self.raw;
        check(run(move || unsafe { margen_mark_parse_xml_document(document.get(), markup.as_ptr() as *const c_char, markup.len()) }))
    }
}

impl Drop for XmlDocument {
    fn drop(&mut self) {
        let document = self.raw;
        run(move || unsafe { margen_mark_release_xml_document(document.get()) });
    }
}
