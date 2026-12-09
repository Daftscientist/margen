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
use std::os::raw::{c_char, c_int};

extern crate cssparse;
extern crate domtree;
extern crate htmlparse;
extern crate margen_wtf;

extern "C" {
    fn margen_mark_parse_html_document(node: *mut std::ffi::c_void, markup: *const c_char, len: usize) -> c_int;
    fn margen_mark_set_inner_html(node: *mut std::ffi::c_void, markup: *const c_char, len: usize) -> c_int;
    fn margen_mark_new_xml_document(url: *const c_char, len: usize, xhtml: c_int) -> *mut std::ffi::c_void;
    fn margen_mark_release_xml_document(document: *mut std::ffi::c_void);
    fn margen_mark_xml_document_node(document: *mut std::ffi::c_void) -> *mut std::ffi::c_void;
    fn margen_mark_parse_xml_document(document: *mut std::ffi::c_void, markup: *const c_char, len: usize) -> c_int;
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
    check(unsafe { margen_mark_parse_html_document(document.node().as_ptr(), markup.as_ptr() as *const c_char, markup.len()) })
}

/// The HTML fragment parsing algorithm: replace the children of `element` with the nodes `markup` parses to in its context
/// (`innerHTML`).
pub fn set_inner_html(element: &Node, markup: &str) -> Result<(), DomError> {
    check(unsafe { margen_mark_set_inner_html(element.as_ptr(), markup.as_ptr() as *const c_char, markup.len()) })
}

/// An XML (or XHTML, `xhtml` true) document with the settings the parser needs.
pub struct XmlDocument {
    raw: *mut std::ffi::c_void,
}

impl XmlDocument {
    pub fn new(url: &str, xhtml: bool) -> XmlDocument {
        XmlDocument { raw: unsafe { margen_mark_new_xml_document(url.as_ptr() as *const c_char, url.len(), xhtml as c_int) } }
    }

    /// The document as a node.
    pub fn node(&self) -> Node {
        unsafe { Node::from_raw(margen_mark_xml_document_node(self.raw)) }
    }

    /// Parse an XML document (well-formedness errors yield an error document, as in a browser).
    pub fn parse(&self, markup: &str) -> Result<(), DomError> {
        check(unsafe { margen_mark_parse_xml_document(self.raw, markup.as_ptr() as *const c_char, markup.len()) })
    }
}

impl Drop for XmlDocument {
    fn drop(&mut self) {
        unsafe { margen_mark_release_xml_document(self.raw) };
    }
}
