//! WebKit's DOM tree on its own: `Document`, nodes, attributes, mutation, selectors and markup serialisation.
//!
//! Nothing above the tree is linked: no style resolution, no render tree, no layout, no painting, no page runtime and no loader. Where
//! the DOM asks an upper layer something (is there a renderer, what is the computed style, schedule a style update) it asks the layer
//! registry, which answers with its null implementation until a composition root registers the real layers.
//!
//! ```
//! use domtree::Document;
//! let doc = Document::new("http://example.test/");
//! let body = doc.create_element("div").unwrap();
//! body.set_attribute("class", "a b").unwrap();
//! body.append_child(&doc.create_text("hi")).unwrap();
//! assert_eq!(body.serialize_node(), "<div class=\"a b\">hi</div>");
//! assert!(body.matches("div.a").unwrap());
//! ```

use std::os::raw::{c_char, c_int, c_uint};

pub mod localization;

// The native code needs WTF and the css model's lower leaves (names, colours, selectors); make sure their static libraries are part of the link.
extern crate cssparse;
extern crate margen_wtf;

#[repr(C)]
struct RawDocument {
    _private: [u8; 0],
}

#[repr(C)]
struct RawNode {
    _private: [u8; 0],
}

extern "C" {
    fn margen_dom_document_new(url: *const c_char, len: usize) -> *mut RawDocument;
    fn margen_dom_release_document(doc: *mut RawDocument);
    fn margen_dom_document_node(doc: *mut RawDocument) -> *mut RawNode;
    fn margen_dom_release(node: *mut RawNode);
    fn margen_dom_free_string(s: *mut c_char);
    fn margen_dom_create_element(doc: *mut RawDocument, name: *const c_char, len: usize) -> *mut RawNode;
    fn margen_dom_create_text(doc: *mut RawDocument, data: *const c_char, len: usize) -> *mut RawNode;
    fn margen_dom_append_child(parent: *mut RawNode, child: *mut RawNode) -> c_int;
    fn margen_dom_insert_before(parent: *mut RawNode, child: *mut RawNode, reference: *mut RawNode) -> c_int;
    fn margen_dom_remove_child(parent: *mut RawNode, child: *mut RawNode) -> c_int;
    fn margen_dom_replace_child(parent: *mut RawNode, child: *mut RawNode, old: *mut RawNode) -> c_int;
    fn margen_dom_set_attribute(node: *mut RawNode, name: *const c_char, nlen: usize, value: *const c_char, vlen: usize) -> c_int;
    fn margen_dom_remove_attribute(node: *mut RawNode, name: *const c_char, nlen: usize) -> c_int;
    fn margen_dom_get_attribute(node: *mut RawNode, name: *const c_char, nlen: usize, len: *mut usize) -> *mut c_char;
    fn margen_dom_set_text_content(node: *mut RawNode, data: *const c_char, len: usize) -> c_int;
    fn margen_dom_text_content(node: *mut RawNode, len: *mut usize) -> *mut c_char;
    fn margen_dom_clone(node: *mut RawNode, deep: c_int) -> *mut RawNode;
    fn margen_dom_parent(node: *mut RawNode) -> *mut RawNode;
    fn margen_dom_first_child(node: *mut RawNode) -> *mut RawNode;
    fn margen_dom_next_sibling(node: *mut RawNode) -> *mut RawNode;
    fn margen_dom_node_type(node: *mut RawNode) -> c_uint;
    fn margen_dom_node_name(node: *mut RawNode, len: *mut usize) -> *mut c_char;
    fn margen_dom_query_selector(node: *mut RawNode, sel: *const c_char, len: usize, error: *mut c_int) -> *mut RawNode;
    fn margen_dom_query_selector_all_count(node: *mut RawNode, sel: *const c_char, len: usize, error: *mut c_int) -> c_uint;
    fn margen_dom_matches(node: *mut RawNode, sel: *const c_char, len: usize, error: *mut c_int) -> c_int;
    fn margen_dom_serialize_children(node: *mut RawNode, len: *mut usize) -> *mut c_char;
    fn margen_dom_serialize_node(node: *mut RawNode, len: *mut usize) -> *mut c_char;
    fn margen_dom_create_textarea(doc: *mut RawDocument) -> *mut RawNode;
    fn margen_dom_text_control_set_value(node: *mut RawNode, data: *const c_char, len: usize);
    fn margen_dom_text_control_set_inner_text(node: *mut RawNode, data: *const c_char, len: usize);
    fn margen_dom_text_control_value(node: *mut RawNode, len: *mut usize) -> *mut c_char;
}

/// A DOMException code (or `-1` when the operation does not apply to the node's type).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DomError(pub i32);

fn check(code: c_int) -> Result<(), DomError> {
    if code == 0 {
        Ok(())
    } else {
        Err(DomError(code))
    }
}

fn take(ptr: *mut c_char, len: usize) -> String {
    let s = unsafe { String::from_utf8_lossy(std::slice::from_raw_parts(ptr as *const u8, len)).into_owned() };
    unsafe { margen_dom_free_string(ptr) };
    s
}

/// The kind of a node (`Node.nodeType`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum NodeKind {
    Element,
    Text,
    Comment,
    Document,
    Other(u32),
}

/// A document with its own (default) settings.
pub struct Document {
    raw: *mut RawDocument,
}

impl Document {
    pub fn new(url: &str) -> Document {
        Document { raw: unsafe { margen_dom_document_new(url.as_ptr() as *const c_char, url.len()) } }
    }

    /// The document as a node (the root of the tree).
    pub fn node(&self) -> Node {
        Node { raw: unsafe { margen_dom_document_node(self.raw) } }
    }

    pub fn create_element(&self, name: &str) -> Result<Node, DomError> {
        let raw = unsafe { margen_dom_create_element(self.raw, name.as_ptr() as *const c_char, name.len()) };
        if raw.is_null() {
            Err(DomError(5)) // InvalidCharacterError
        } else {
            Ok(Node { raw })
        }
    }

    pub fn create_text(&self, data: &str) -> Node {
        Node { raw: unsafe { margen_dom_create_text(self.raw, data.as_ptr() as *const c_char, data.len()) } }
    }

    /// A `<textarea>`, built with no renderer (the text-control path of the DOM).
    pub fn create_textarea(&self) -> Node {
        Node { raw: unsafe { margen_dom_create_textarea(self.raw) } }
    }
}

impl Drop for Document {
    fn drop(&mut self) {
        unsafe { margen_dom_release_document(self.raw) };
    }
}

/// An owning handle to a node. The node outlives its document handle as long as a handle to it is held.
pub struct Node {
    raw: *mut RawNode,
}

fn opt(raw: *mut RawNode) -> Option<Node> {
    if raw.is_null() {
        None
    } else {
        Some(Node { raw })
    }
}

impl Node {
    /// The native node (`WebCore::Node*`) this handle owns a reference to, for the crates built on the tree (`markdom`, `svgdom`).
    pub fn as_ptr(&self) -> *mut std::ffi::c_void {
        self.raw as *mut std::ffi::c_void
    }

    /// Adopt an owning native node pointer (one reference, as the `margen_dom_*` functions return it).
    ///
    /// # Safety
    /// `raw` must be a `WebCore::Node*` carrying a reference that this handle takes over.
    pub unsafe fn from_raw(raw: *mut std::ffi::c_void) -> Node {
        Node { raw: raw as *mut RawNode }
    }

    pub fn append_child(&self, child: &Node) -> Result<(), DomError> {
        check(unsafe { margen_dom_append_child(self.raw, child.raw) })
    }

    pub fn insert_before(&self, child: &Node, reference: Option<&Node>) -> Result<(), DomError> {
        check(unsafe { margen_dom_insert_before(self.raw, child.raw, reference.map_or(std::ptr::null_mut(), |r| r.raw)) })
    }

    pub fn remove_child(&self, child: &Node) -> Result<(), DomError> {
        check(unsafe { margen_dom_remove_child(self.raw, child.raw) })
    }

    pub fn replace_child(&self, child: &Node, old: &Node) -> Result<(), DomError> {
        check(unsafe { margen_dom_replace_child(self.raw, child.raw, old.raw) })
    }

    pub fn set_attribute(&self, name: &str, value: &str) -> Result<(), DomError> {
        check(unsafe { margen_dom_set_attribute(self.raw, name.as_ptr() as *const c_char, name.len(), value.as_ptr() as *const c_char, value.len()) })
    }

    pub fn remove_attribute(&self, name: &str) -> Result<(), DomError> {
        check(unsafe { margen_dom_remove_attribute(self.raw, name.as_ptr() as *const c_char, name.len()) })
    }

    pub fn attribute(&self, name: &str) -> Option<String> {
        let mut len = 0usize;
        let ptr = unsafe { margen_dom_get_attribute(self.raw, name.as_ptr() as *const c_char, name.len(), &mut len) };
        if ptr.is_null() {
            None
        } else {
            Some(take(ptr, len))
        }
    }

    pub fn set_text_content(&self, data: &str) -> Result<(), DomError> {
        check(unsafe { margen_dom_set_text_content(self.raw, data.as_ptr() as *const c_char, data.len()) })
    }

    pub fn text_content(&self) -> String {
        let mut len = 0usize;
        let ptr = unsafe { margen_dom_text_content(self.raw, &mut len) };
        take(ptr, len)
    }

    pub fn clone_node(&self, deep: bool) -> Option<Node> {
        opt(unsafe { margen_dom_clone(self.raw, deep as c_int) })
    }

    pub fn parent(&self) -> Option<Node> {
        opt(unsafe { margen_dom_parent(self.raw) })
    }

    pub fn first_child(&self) -> Option<Node> {
        opt(unsafe { margen_dom_first_child(self.raw) })
    }

    pub fn next_sibling(&self) -> Option<Node> {
        opt(unsafe { margen_dom_next_sibling(self.raw) })
    }

    pub fn kind(&self) -> NodeKind {
        match unsafe { margen_dom_node_type(self.raw) } {
            1 => NodeKind::Element,
            3 => NodeKind::Text,
            8 => NodeKind::Comment,
            9 => NodeKind::Document,
            other => NodeKind::Other(other),
        }
    }

    pub fn node_name(&self) -> String {
        let mut len = 0usize;
        let ptr = unsafe { margen_dom_node_name(self.raw, &mut len) };
        take(ptr, len)
    }

    /// The first element under this node that matches the selector list.
    pub fn query_selector(&self, selectors: &str) -> Result<Option<Node>, DomError> {
        let mut error = 0;
        let raw = unsafe { margen_dom_query_selector(self.raw, selectors.as_ptr() as *const c_char, selectors.len(), &mut error) };
        check(error).map(|_| opt(raw))
    }

    pub fn query_selector_all_count(&self, selectors: &str) -> Result<u32, DomError> {
        let mut error = 0;
        let count = unsafe { margen_dom_query_selector_all_count(self.raw, selectors.as_ptr() as *const c_char, selectors.len(), &mut error) };
        check(error).map(|_| count)
    }

    pub fn matches(&self, selectors: &str) -> Result<bool, DomError> {
        let mut error = 0;
        let result = unsafe { margen_dom_matches(self.raw, selectors.as_ptr() as *const c_char, selectors.len(), &mut error) };
        check(error).map(|_| result != 0)
    }

    /// The markup of the node's children (the HTML fragment serialisation algorithm).
    pub fn serialize_children(&self) -> String {
        let mut len = 0usize;
        let ptr = unsafe { margen_dom_serialize_children(self.raw, &mut len) };
        take(ptr, len)
    }

    /// The markup of the node and its subtree.
    pub fn serialize_node(&self) -> String {
        let mut len = 0usize;
        let ptr = unsafe { margen_dom_serialize_node(self.raw, &mut len) };
        take(ptr, len)
    }

    /// Text controls: set the value through the element's own setter (it writes the inner text of the shadow tree).
    pub fn set_control_value(&self, value: &str) {
        unsafe { margen_dom_text_control_set_value(self.raw, value.as_ptr() as *const c_char, value.len()) }
    }

    /// Text controls: `HTMLTextFormControlElement::setInnerTextValue` itself.
    pub fn set_inner_text_value(&self, value: &str) {
        unsafe { margen_dom_text_control_set_inner_text(self.raw, value.as_ptr() as *const c_char, value.len()) }
    }

    pub fn control_value(&self) -> Option<String> {
        let mut len = 0usize;
        let ptr = unsafe { margen_dom_text_control_value(self.raw, &mut len) };
        if ptr.is_null() {
            None
        } else {
            Some(take(ptr, len))
        }
    }
}

impl Drop for Node {
    fn drop(&mut self) {
        unsafe { margen_dom_release(self.raw) };
    }
}

impl std::fmt::Debug for Node {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "Node({:?} {})", self.kind(), self.node_name())
    }
}
