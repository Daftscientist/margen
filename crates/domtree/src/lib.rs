//! WebKit's DOM tree on its own: `Document`, nodes, attributes, mutation, selectors and markup serialisation.
//!
//! Nothing above the tree is linked: no style resolution, no render tree, no layout, no painting, no page runtime and no loader. Where
//! the DOM asks an upper layer something (is there a renderer, what is the computed style, schedule a style update) it asks the layer
//! registry, which answers with its null implementation until a composition root registers the real layers.
//!
//! The native DOM runs on one thread, the process's [engine thread](margen_wtf::engine), which every Margen crate
//! shares; documents and nodes can be used from any thread, and every operation is carried out there, after the
//! [`DOM`] initializer.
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

use margen_wtf::engine::{Initializer, NativePtr};

// The native code needs WTF and the css model's lower leaves (names, colours, selectors); make sure their static libraries are part of the link.
extern crate cssparse;

/// What the native DOM needs on the [engine thread](margen_wtf::engine) before its first call: the name tables
/// (`webnames`), which element and attribute names are atoms of. Every operation here runs after it; the crates built
/// on the tree (`markdom`, `svgdom`) ensure it from their own initializers, which register their DOM layers.
pub static DOM: Initializer = Initializer::new("domtree: the DOM", || webnames::NAME_TABLES.ensure());

/// Runs `job` on the engine thread, after the [`DOM`] initializer.
fn run<T: Send>(job: impl FnOnce() -> T + Send) -> T {
    DOM.run(job)
}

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

/// A failed DOM operation: the legacy code of its `DOMException` (`DOMException.code`), or `-1` when the operation
/// does not apply to the node's type.
///
/// The legacy codes are the numbers the DOM standard gives the older exception names: 3 `HierarchyRequestError`,
/// 5 `InvalidCharacterError`, 8 `NotFoundError`, 12 `SyntaxError`, and so on. A failure that has no legacy code (a
/// newer name such as `NotAllowedError`, or an ECMAScript `TypeError` or `RangeError`) is reported as
/// [`DomError::NO_LEGACY_CODE`] plus WebKit's own number for it, which can change between engine versions.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DomError(pub i32);

impl DomError {
    /// The base of the codes given to failures that have no legacy `DOMException` code.
    pub const NO_LEGACY_CODE: i32 = 1000;
}

fn check(code: c_int) -> Result<(), DomError> {
    if code == 0 {
        Ok(())
    } else {
        Err(DomError(code))
    }
}

/// Copies a string the native side allocated and frees it. Runs on the engine thread, inside the job that got it.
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
///
/// Documents and nodes can be used from any thread: every operation runs on the [engine thread](margen_wtf::engine).
pub struct Document {
    raw: *mut RawDocument,
}

// SAFETY: the native document is only touched on the engine thread; the handle itself is a plain pointer.
unsafe impl Send for Document {}
unsafe impl Sync for Document {}

impl Document {
    pub fn new(url: &str) -> Document {
        let raw = run(|| NativePtr::new(unsafe { margen_dom_document_new(url.as_ptr() as *const c_char, url.len()) }));
        Document { raw: raw.get() }
    }

    fn ptr(&self) -> NativePtr {
        NativePtr::new(self.raw)
    }

    /// The document as a node (the root of the tree).
    pub fn node(&self) -> Node {
        let document = self.ptr();
        Node::adopt(run(move || NativePtr::new(unsafe { margen_dom_document_node(document.get()) })))
    }

    pub fn create_element(&self, name: &str) -> Result<Node, DomError> {
        let document = self.ptr();
        let raw = run(move || NativePtr::new(unsafe { margen_dom_create_element(document.get(), name.as_ptr() as *const c_char, name.len()) }));
        if raw.is_null() {
            Err(DomError(5)) // InvalidCharacterError
        } else {
            Ok(Node::adopt(raw))
        }
    }

    pub fn create_text(&self, data: &str) -> Node {
        let document = self.ptr();
        Node::adopt(run(move || NativePtr::new(unsafe { margen_dom_create_text(document.get(), data.as_ptr() as *const c_char, data.len()) })))
    }

    /// A `<textarea>`, built with no renderer (the text-control path of the DOM).
    pub fn create_textarea(&self) -> Node {
        let document = self.ptr();
        Node::adopt(run(move || NativePtr::new(unsafe { margen_dom_create_textarea(document.get()) })))
    }
}

impl Drop for Document {
    fn drop(&mut self) {
        let document = self.ptr();
        run(move || unsafe { margen_dom_release_document(document.get()) });
    }
}

/// An owning handle to a node. The node outlives its document handle as long as a handle to it is held.
pub struct Node {
    raw: *mut RawNode,
}

// SAFETY: the native node is only touched on the engine thread; the handle itself is a plain pointer.
unsafe impl Send for Node {}
unsafe impl Sync for Node {}

fn opt(raw: NativePtr) -> Option<Node> {
    if raw.is_null() {
        None
    } else {
        Some(Node::adopt(raw))
    }
}

/// Reads a string result of a native call: `call` fills in the length and returns the malloc'd text, or null for none.
fn string_result(call: impl FnOnce(&mut usize) -> *mut c_char + Send) -> Option<String> {
    run(move || {
        let mut len = 0usize;
        let ptr = call(&mut len);
        (!ptr.is_null()).then(|| take(ptr, len))
    })
}

impl Node {
    fn adopt(raw: NativePtr) -> Node {
        Node { raw: raw.get() }
    }

    fn ptr(&self) -> NativePtr {
        NativePtr::new(self.raw)
    }

    /// The native node (`WebCore::Node*`) this handle owns a reference to, for the crates built on the tree (`markdom`, `svgdom`).
    /// Native code may use it only on the [engine thread](margen_wtf::engine), inside a job run through [`DOM`].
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
        let (parent, child) = (self.ptr(), child.ptr());
        check(run(move || unsafe { margen_dom_append_child(parent.get(), child.get()) }))
    }

    pub fn insert_before(&self, child: &Node, reference: Option<&Node>) -> Result<(), DomError> {
        let (parent, child) = (self.ptr(), child.ptr());
        let reference = NativePtr::new(reference.map_or(std::ptr::null_mut(), |r| r.raw));
        check(run(move || unsafe { margen_dom_insert_before(parent.get(), child.get(), reference.get()) }))
    }

    pub fn remove_child(&self, child: &Node) -> Result<(), DomError> {
        let (parent, child) = (self.ptr(), child.ptr());
        check(run(move || unsafe { margen_dom_remove_child(parent.get(), child.get()) }))
    }

    pub fn replace_child(&self, child: &Node, old: &Node) -> Result<(), DomError> {
        let (parent, child, old) = (self.ptr(), child.ptr(), old.ptr());
        check(run(move || unsafe { margen_dom_replace_child(parent.get(), child.get(), old.get()) }))
    }

    pub fn set_attribute(&self, name: &str, value: &str) -> Result<(), DomError> {
        let node = self.ptr();
        check(run(move || unsafe {
            margen_dom_set_attribute(node.get(), name.as_ptr() as *const c_char, name.len(), value.as_ptr() as *const c_char, value.len())
        }))
    }

    pub fn remove_attribute(&self, name: &str) -> Result<(), DomError> {
        let node = self.ptr();
        check(run(move || unsafe { margen_dom_remove_attribute(node.get(), name.as_ptr() as *const c_char, name.len()) }))
    }

    pub fn attribute(&self, name: &str) -> Option<String> {
        let node = self.ptr();
        string_result(move |len| unsafe { margen_dom_get_attribute(node.get(), name.as_ptr() as *const c_char, name.len(), len) })
    }

    pub fn set_text_content(&self, data: &str) -> Result<(), DomError> {
        let node = self.ptr();
        check(run(move || unsafe { margen_dom_set_text_content(node.get(), data.as_ptr() as *const c_char, data.len()) }))
    }

    pub fn text_content(&self) -> String {
        let node = self.ptr();
        string_result(move |len| unsafe { margen_dom_text_content(node.get(), len) }).unwrap_or_default()
    }

    pub fn clone_node(&self, deep: bool) -> Option<Node> {
        let node = self.ptr();
        opt(run(move || NativePtr::new(unsafe { margen_dom_clone(node.get(), deep as c_int) })))
    }

    pub fn parent(&self) -> Option<Node> {
        let node = self.ptr();
        opt(run(move || NativePtr::new(unsafe { margen_dom_parent(node.get()) })))
    }

    pub fn first_child(&self) -> Option<Node> {
        let node = self.ptr();
        opt(run(move || NativePtr::new(unsafe { margen_dom_first_child(node.get()) })))
    }

    pub fn next_sibling(&self) -> Option<Node> {
        let node = self.ptr();
        opt(run(move || NativePtr::new(unsafe { margen_dom_next_sibling(node.get()) })))
    }

    pub fn kind(&self) -> NodeKind {
        let node = self.ptr();
        match run(move || unsafe { margen_dom_node_type(node.get()) }) {
            1 => NodeKind::Element,
            3 => NodeKind::Text,
            8 => NodeKind::Comment,
            9 => NodeKind::Document,
            other => NodeKind::Other(other),
        }
    }

    pub fn node_name(&self) -> String {
        let node = self.ptr();
        string_result(move |len| unsafe { margen_dom_node_name(node.get(), len) }).unwrap_or_default()
    }

    /// The first element under this node that matches the selector list.
    pub fn query_selector(&self, selectors: &str) -> Result<Option<Node>, DomError> {
        let node = self.ptr();
        let (raw, error) = run(move || {
            let mut error = 0;
            let raw = unsafe { margen_dom_query_selector(node.get(), selectors.as_ptr() as *const c_char, selectors.len(), &mut error) };
            (NativePtr::new(raw), error)
        });
        check(error).map(|_| opt(raw))
    }

    pub fn query_selector_all_count(&self, selectors: &str) -> Result<u32, DomError> {
        let node = self.ptr();
        let (count, error) = run(move || {
            let mut error = 0;
            let count = unsafe { margen_dom_query_selector_all_count(node.get(), selectors.as_ptr() as *const c_char, selectors.len(), &mut error) };
            (count, error)
        });
        check(error).map(|_| count)
    }

    pub fn matches(&self, selectors: &str) -> Result<bool, DomError> {
        let node = self.ptr();
        let (result, error) = run(move || {
            let mut error = 0;
            let result = unsafe { margen_dom_matches(node.get(), selectors.as_ptr() as *const c_char, selectors.len(), &mut error) };
            (result, error)
        });
        check(error).map(|_| result != 0)
    }

    /// The markup of the node's children (the HTML fragment serialisation algorithm).
    pub fn serialize_children(&self) -> String {
        let node = self.ptr();
        string_result(move |len| unsafe { margen_dom_serialize_children(node.get(), len) }).unwrap_or_default()
    }

    /// The markup of the node and its subtree.
    pub fn serialize_node(&self) -> String {
        let node = self.ptr();
        string_result(move |len| unsafe { margen_dom_serialize_node(node.get(), len) }).unwrap_or_default()
    }

    /// Text controls: set the value through the element's own setter (it writes the inner text of the shadow tree).
    pub fn set_control_value(&self, value: &str) {
        let node = self.ptr();
        run(move || unsafe { margen_dom_text_control_set_value(node.get(), value.as_ptr() as *const c_char, value.len()) })
    }

    /// Text controls: `HTMLTextFormControlElement::setInnerTextValue` itself.
    pub fn set_inner_text_value(&self, value: &str) {
        let node = self.ptr();
        run(move || unsafe { margen_dom_text_control_set_inner_text(node.get(), value.as_ptr() as *const c_char, value.len()) })
    }

    pub fn control_value(&self) -> Option<String> {
        let node = self.ptr();
        string_result(move |len| unsafe { margen_dom_text_control_value(node.get(), len) })
    }
}

impl Drop for Node {
    fn drop(&mut self) {
        let node = self.ptr();
        run(move || unsafe { margen_dom_release(node.get()) });
    }
}

impl std::fmt::Debug for Node {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "Node({:?} {})", self.kind(), self.node_name())
    }
}
