//! WebKit's name tables: the element and attribute names of HTML, SVG, MathML and XML, their qualified names and
//! namespaces, the tag ids the HTML tree builder switches on, the DOM event type names and the generic font family
//! names.
//!
//! The tables are the engine's own generated C++ (see `regenerate-tables.sh`), so a lookup here answers exactly as
//! WebKit does when it parses a document. Results are plain Rust values; ids ([`NodeName`], [`TagName`],
//! [`EventType`]) are the engine's numbers and stay valid for the life of the process.
//!
//! ```
//! use webnames::{element, attribute, Namespace};
//! let div = element(Namespace::Html, "div").unwrap();
//! assert_eq!(div.local_name(), "div");
//! assert_eq!(div.namespace(), Namespace::Html);
//! let href = attribute(Namespace::XLink, "href").unwrap();
//! assert_eq!(href.namespace(), Namespace::XLink);
//! assert_eq!(href.qualified_name().namespace_uri.as_deref(), Some("http://www.w3.org/1999/xlink"));
//! ```

use std::os::raw::c_char;
use std::sync::mpsc;
use std::sync::{Mutex, OnceLock};

// The tables' native code needs WTF and the WebCore base; make sure their static library is part of the link.
extern crate margen_wtf;

extern "C" {
    fn margen_names_initialize();
    fn margen_names_string_free(s: *mut c_char);
    fn margen_names_find_element(ns: u8, local: *const c_char, len: usize) -> u16;
    fn margen_names_find_attribute(ns: u8, local: *const c_char, len: usize) -> u16;
    fn margen_names_qualified_name_part(node: u16, part: u32, len: *mut usize) -> *mut c_char;
    fn margen_names_node_namespace(node: u16) -> u8;
    fn margen_names_find_namespace(uri: *const c_char, len: usize) -> u8;
    fn margen_names_namespace_uri(ns: u8, len: *mut usize) -> *mut c_char;
    fn margen_names_find_tag(local: *const c_char, len: usize) -> u16;
    fn margen_names_tag_string(tag: u16, len: *mut usize) -> *mut c_char;
    fn margen_names_adjust_svg_tag(tag: u16) -> u16;
    fn margen_names_find_event_type(name: *const c_char, len: usize) -> u16;
    fn margen_names_event_type_name(event_type: u16, len: *mut usize) -> *mut c_char;
    fn margen_names_is_event_handler_attribute(name: *const c_char, len: usize) -> bool;
    fn margen_names_font_family_count() -> usize;
    fn margen_names_font_family(index: usize, len: *mut usize) -> *mut c_char;
}

/// A namespace the engine knows by number (WebCore's `Namespace`).
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum Namespace {
    /// No namespace: where the attributes of HTML, SVG and MathML elements live.
    Null = 1,
    /// `http://www.w3.org/1999/xhtml`
    Html = 2,
    /// `http://www.w3.org/1998/Math/MathML`
    MathMl = 3,
    /// `http://www.w3.org/2000/svg`
    Svg = 4,
    /// `http://www.w3.org/1999/xlink`
    XLink = 5,
    /// `http://www.w3.org/XML/1998/namespace`
    Xml = 6,
    /// `http://www.w3.org/2000/xmlns/`
    Xmlns = 7,
}

impl Namespace {
    /// Every namespace, in the engine's order.
    pub const ALL: [Namespace; 7] =
        [Namespace::Null, Namespace::Html, Namespace::MathMl, Namespace::Svg, Namespace::XLink, Namespace::Xml, Namespace::Xmlns];

    /// The namespace for a WebCore `Namespace` value; `None` for `Unknown` (0).
    fn from_raw(raw: u8) -> Option<Namespace> {
        Namespace::ALL.into_iter().find(|ns| *ns as u8 == raw)
    }

    /// The namespace URI, read from the engine's tables; empty for [`Namespace::Null`].
    pub fn uri(self) -> String {
        on_engine_thread(move || {
            let mut len = 0;
            // SAFETY: the shim returns a malloc'ed UTF-8 copy of `len` bytes.
            unsafe { take_string(margen_names_namespace_uri(self as u8, &mut len), len) }
        })
    }

    /// The namespace a URI names: [`Namespace::Null`] for the empty string, `None` for a URI the engine has no
    /// table for.
    pub fn from_uri(uri: &str) -> Option<Namespace> {
        let uri = uri.to_owned();
        on_engine_thread(move || Namespace::from_raw(unsafe { margen_names_find_namespace(uri.as_ptr().cast(), uri.len()) }))
    }
}

/// A known element or attribute: an entry of the engine's `NodeName` table.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub struct NodeName(u16);

impl NodeName {
    /// The engine's number for this name (WebCore's `NodeName`). Not stable across engine versions.
    pub fn id(self) -> u16 {
        self.0
    }

    /// The full qualified name.
    pub fn qualified_name(self) -> QualifiedName {
        on_engine_thread(move || {
            let part = |part| {
                let mut len = 0;
                // SAFETY: `self` came from a successful lookup, so it is a known name; the shim returns a malloc'ed copy.
                unsafe { take_string(margen_names_qualified_name_part(self.0, part, &mut len), len) }
            };
            let prefix = part(0);
            let local_name = part(1);
            let namespace_uri = part(2);
            QualifiedName {
                prefix: (!prefix.is_empty()).then_some(prefix),
                local_name,
                namespace_uri: (!namespace_uri.is_empty()).then_some(namespace_uri),
            }
        })
    }

    /// The local name (`div`, `href`, `foreignObject`).
    pub fn local_name(self) -> String {
        self.qualified_name().local_name
    }

    /// The namespace the name is in.
    pub fn namespace(self) -> Namespace {
        on_engine_thread(move || {
            let raw = unsafe { margen_names_node_namespace(self.0) };
            Namespace::from_raw(raw).expect("a known name is in a known namespace")
        })
    }
}

/// A qualified name as the engine stores it: optional prefix, local name, optional namespace URI.
///
/// The names in the tables have no prefix: `xlink:href` is the local name `href` in the XLink namespace. A prefix
/// is part of how a document spells a name, so it appears only on names taken from a document.
#[derive(Clone, Debug, PartialEq, Eq, Hash)]
pub struct QualifiedName {
    pub prefix: Option<String>,
    pub local_name: String,
    pub namespace_uri: Option<String>,
}

impl std::fmt::Display for QualifiedName {
    /// `prefix:local` or `local`, as the DOM writes a qualified name.
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match &self.prefix {
            Some(prefix) => write!(f, "{prefix}:{}", self.local_name),
            None => f.write_str(&self.local_name),
        }
    }
}

/// The element `local_name` in `namespace`, if the engine has one. Only [`Namespace::Html`], [`Namespace::Svg`] and
/// [`Namespace::MathMl`] have elements. Matching is case-sensitive: SVG elements are found under their SVG spelling
/// (`foreignObject`, not `foreignobject`).
pub fn element(namespace: Namespace, local_name: &str) -> Option<NodeName> {
    let local_name = local_name.to_owned();
    on_engine_thread(move || {
        nonzero(unsafe { margen_names_find_element(namespace as u8, local_name.as_ptr().cast(), local_name.len()) }).map(NodeName)
    })
}

/// The attribute `local_name` in `namespace`, if the engine has one. The attributes of HTML, SVG and MathML elements
/// are in [`Namespace::Null`]; `xlink:href`, `xml:lang` and `xmlns` are in [`Namespace::XLink`], [`Namespace::Xml`]
/// and [`Namespace::Xmlns`].
pub fn attribute(namespace: Namespace, local_name: &str) -> Option<NodeName> {
    let local_name = local_name.to_owned();
    on_engine_thread(move || {
        nonzero(unsafe { margen_names_find_attribute(namespace as u8, local_name.as_ptr().cast(), local_name.len()) }).map(NodeName)
    })
}

/// A tag id independent of namespace (WebCore's `TagName`): one number per distinct element local name across HTML,
/// SVG and MathML. The HTML tree builder dispatches on these.
///
/// The tree builder looks tags up after the tokenizer has lowercased them, so SVG's mixed-case names have a second,
/// lowercase id (`foreignobject`) that [`TagName::adjusted_for_svg`] turns into the SVG one (`foreignObject`).
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub struct TagName(u16);

impl TagName {
    /// The engine's number for this tag. Not stable across engine versions.
    pub fn id(self) -> u16 {
        self.0
    }

    /// The tag's local name.
    pub fn name(self) -> String {
        on_engine_thread(move || {
            let mut len = 0;
            // SAFETY: `self` came from a successful lookup; the shim returns a malloc'ed copy.
            unsafe { take_string(margen_names_tag_string(self.0, &mut len), len) }
        })
    }

    /// The tag the HTML tree builder uses for this tag inside SVG content: the SVG spelling of a lowercased SVG name
    /// (`foreignobject` becomes `foreignObject`); any other tag is returned unchanged.
    pub fn adjusted_for_svg(self) -> TagName {
        // A pure mapping between ids; it reads no atom strings, so it needs no engine thread.
        TagName(unsafe { margen_names_adjust_svg_tag(self.0) })
    }
}

/// The tag id for an element local name in any namespace, if the engine has one. Case-sensitive, like the tree
/// builder's lookup: `foreignobject` is found (see [`TagName::adjusted_for_svg`]), `foreignObject` is not.
pub fn tag(local_name: &str) -> Option<TagName> {
    let local_name = local_name.to_owned();
    on_engine_thread(move || nonzero(unsafe { margen_names_find_tag(local_name.as_ptr().cast(), local_name.len()) }).map(TagName))
}

/// A DOM event type the engine knows (WebCore's `EventType`), such as `click` or `DOMContentLoaded`.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub struct EventType(u16);

impl EventType {
    /// The engine's number for this event type. Not stable across engine versions.
    pub fn id(self) -> u16 {
        self.0
    }

    /// The event type name, as passed to `addEventListener`.
    pub fn name(self) -> String {
        on_engine_thread(move || {
            let mut len = 0;
            // SAFETY: `self` came from a successful lookup, so it is not `custom` (0); the shim returns a malloc'ed copy.
            unsafe { take_string(margen_names_event_type_name(self.0, &mut len), len) }
        })
    }
}

/// The event type with this name, if the engine knows it. Names are case-sensitive.
pub fn event_type(name: &str) -> Option<EventType> {
    let name = name.to_owned();
    on_engine_thread(move || nonzero(unsafe { margen_names_find_event_type(name.as_ptr().cast(), name.len()) }).map(EventType))
}

/// Whether `name` is an event handler content attribute (`onclick`, `onload`, ...).
pub fn is_event_handler_attribute(name: &str) -> bool {
    // The engine matches these by content, so this lookup needs no engine thread.
    unsafe { margen_names_is_event_handler_attribute(name.as_ptr().cast(), name.len()) }
}

/// The family names the engine maps the CSS generic families to (`-webkit-serif`, `-webkit-monospace`, ..., `math`),
/// in table order.
pub fn generic_font_families() -> Vec<String> {
    on_engine_thread(|| {
        let count = unsafe { margen_names_font_family_count() };
        (0..count)
            .map(|index| {
                let mut len = 0;
                // SAFETY: index < count; the shim returns a malloc'ed copy.
                unsafe { take_string(margen_names_font_family(index, &mut len), len) }
            })
            .collect()
    })
}

fn nonzero(raw: u16) -> Option<u16> {
    (raw != 0).then_some(raw)
}

/// Copy a malloc'ed UTF-8 buffer of `len` bytes from the shim into a `String` and free it.
unsafe fn take_string(ptr: *mut c_char, len: usize) -> String {
    let bytes = std::slice::from_raw_parts(ptr.cast::<u8>(), len);
    let out = String::from_utf8_lossy(bytes).into_owned();
    margen_names_string_free(ptr);
    out
}

type Job = Box<dyn FnOnce() + Send>;

/// WebKit's atom strings, and so its name tables, belong to the thread that created them, so every lookup runs on
/// one engine thread that the crate starts on first use. Calls from any thread are serialized onto it.
fn on_engine_thread<T: Send + 'static>(job: impl FnOnce() -> T + Send + 'static) -> T {
    static ENGINE: OnceLock<Mutex<mpsc::Sender<Job>>> = OnceLock::new();
    let sender = ENGINE.get_or_init(|| {
        let (tx, rx) = mpsc::channel::<Job>();
        std::thread::Builder::new()
            .name("webnames engine".into())
            .spawn(move || {
                unsafe { margen_names_initialize() };
                for job in rx {
                    job();
                }
            })
            .expect("spawn the webnames engine thread");
        Mutex::new(tx)
    });
    let (done_tx, done_rx) = mpsc::channel();
    sender
        .lock()
        .expect("the webnames engine thread is running")
        .send(Box::new(move || {
            let _ = done_tx.send(job());
        }))
        .expect("the webnames engine thread is running");
    done_rx.recv().expect("the webnames engine thread answered")
}
