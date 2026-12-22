//! Margen for Rust: the [`Window`] and the web API of the engine (the DOM, the HTML elements, the CSS object model),
//! with the web's names and behaviour. This crate is also `libmargen`, the shared library that C, C++, Python and Bun
//! load: the same functions, as plain C (`include/margen/margen.h`).
//!
//! ```
//! use margen::{Engine, Window, WindowInit};
//!
//! let window = Window::new(WindowInit {
//!     html: Some("<style>h1 { color: rebeccapurple }</style><article class=card><h1>Hello</h1><a href=leo>Profile</a></article>".into()),
//!     base_url: Some("https://example.com/users/".into()),
//!     engines: vec![Engine::Style],
//!     ..Default::default()
//! })
//! .unwrap();
//! let document = window.document();
//! let card = document.query_selector(".card").unwrap().unwrap();
//! card.class_list().add(&["active"]).unwrap();
//! assert_eq!(card.class_name(), "card active");
//! let heading = card.query_selector("h1").unwrap().unwrap();
//! let style = window.get_computed_style(&heading, None).unwrap();
//! assert_eq!(style.get_property_value("color").unwrap(), "rgb(102, 51, 153)");
//! ```
//!
//! # Threads
//!
//! The engine belongs to one thread, the document thread. The first [`Window`] (or [`init`]) makes the calling thread
//! that thread; from then on every handle must be used on it. The handles hold engine objects that count their
//! references without synchronisation, so they are neither `Send` nor `Sync`.
//!
//! # What runs
//!
//! Nothing is fetched and no script runs: style sheets, fonts and images named by URL are not loaded (inline `<style>`,
//! `style` attributes and `data:` URLs apply), and `<script>` elements stay in the document as inert elements. The
//! engines a window runs are the ones you list: [`Engine::Style`] for computed styles. [`Engine::Layout`] is not part
//! of this crate yet and is refused.

#![no_std]

extern crate alloc;

use alloc::string::String;
use alloc::vec::Vec;
use core::ptr::NonNull;

use margen_abi::Str;

pub use cssstyle::web::{cssom, dom, html, runtime};
pub use runtime::DomException;

/// The C declarations of `include/margen/window.h`, generated from it (see `margen_build::Ffi`).
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code, clippy::all)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}

/// Makes the calling thread the document thread and sets the engine up on it: the name tables, the DOM, the HTML and
/// XML parsers, the style engine. Returns false on any thread other than the document thread. [`Window::new`] calls it
/// for you.
pub fn init() -> bool {
    if margen_wtf::engine::adopt().is_err() {
        return false;
    }
    // The markup layer brings the DOM and the name tables; the style layer the SVG namespace it needs.
    markdom::MARKUP_LAYER.ensure();
    cssstyle::STYLE_LAYER.ensure();
    true
}

/// `margen_init` (margen/margen.h): [`init`] for C. A panic is reported as `false`, never unwound into the caller.
#[no_mangle]
pub extern "C" fn margen_init() -> bool {
    margen_platform::thread::catch_panic(init).unwrap_or(false)
}

/// An engine a [`Window`] runs, named by the highest stage it adds.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum Engine {
    /// Computed styles (`getComputedStyle`), from the `cssstyle` crate.
    Style,
    /// Geometry, from the `boxlayout` crate; needs [`Engine::Style`]. Not part of this crate yet: refused with
    /// `NotSupportedError`.
    Layout,
}

impl Engine {
    fn raw(self) -> sys::margen_engine {
        match self {
            Engine::Style => sys::MARGEN_ENGINE_STYLE as sys::margen_engine,
            Engine::Layout => sys::MARGEN_ENGINE_LAYOUT as sys::margen_engine,
        }
    }
}

/// What a [`Window`] is made from. `None` means the default.
#[derive(Clone, Debug)]
pub struct WindowInit {
    /// The content, parsed as a browser parses a page (`""` gives `<html>`, `<head>` and `<body>`). `None`, the
    /// default, leaves the document empty, to be built with the DOM.
    pub html: Option<String>,
    /// `"text/html"` (the default), `"application/xhtml+xml"` or `"application/xml"`.
    pub content_type: Option<String>,
    /// The document's URL, which relative URLs resolve against; default `about:blank`.
    pub base_url: Option<String>,
    /// The viewport in CSS pixels.
    pub width: u32,
    pub height: u32,
    pub device_pixel_ratio: f64,
    /// `"screen"` (the default) or `"print"`.
    pub media_type: Option<String>,
    /// The host's preference: `"light"` (the default) or `"dark"`.
    pub color_scheme: Option<String>,
    /// The engines to run, in any order; none means the DOM only.
    pub engines: Vec<Engine>,
}

impl Default for WindowInit {
    fn default() -> Self {
        WindowInit {
            html: None,
            content_type: None,
            base_url: None,
            width: 1280,
            height: 720,
            device_pixel_ratio: 1.0,
            media_type: None,
            color_scheme: None,
            engines: Vec::new(),
        }
    }
}

/// The object a browser gives a page: a document made from the content and settings in [`WindowInit`], with the
/// engines it lists. From [`Window::document`] on, everything is the standard DOM and CSSOM.
pub struct Window(NonNull<sys::margen_window>);

impl Window {
    /// Parses `init.html` into a new document, as a browser would, and checks the engine list.
    pub fn new(init: WindowInit) -> Result<Window, DomException> {
        if !self::init() {
            return Err(DomException {
                code: margen_abi::sys::MARGEN_INVALID_STATE_ERR as i32,
                name: "InvalidStateError".into(),
                message: "windows belong to the document thread, the thread that created the first window: create this one there".into(),
            });
        }
        let engines: Vec<sys::margen_engine> = init.engines.iter().map(|e| e.raw()).collect();
        let raw = sys::margen_window_init {
            struct_size: core::mem::size_of::<sys::margen_window_init>(),
            html: Str::from_option(init.html.as_deref()),
            content_type: Str::from_option(init.content_type.as_deref()),
            base_url: Str::from_option(init.base_url.as_deref()),
            width: init.width,
            height: init.height,
            device_pixel_ratio: init.device_pixel_ratio,
            media_type: Str::from_option(init.media_type.as_deref()),
            color_scheme: Str::from_option(init.color_scheme.as_deref()),
            engines: engines.as_ptr(),
            engine_count: engines.len(),
        };
        let mut window = core::ptr::null_mut();
        // SAFETY: every string and the engine list outlive the call; on the document thread.
        runtime::check(unsafe { sys::margen_window_new(&raw, &mut window) })?;
        Ok(Window(NonNull::new(window).expect("margen_window_new gives a window when it succeeds")))
    }

    /// `window.document`.
    pub fn document(&self) -> dom::Document {
        // SAFETY: a new reference to the window's document.
        unsafe { dom::Document::from_owned(sys::margen_window_document(self.0.as_ptr()).cast()) }.expect("a window always has a document")
    }

    /// `window.innerWidth`.
    pub fn inner_width(&self) -> u32 {
        unsafe { sys::margen_window_inner_width(self.0.as_ptr()) }
    }

    /// `window.innerHeight`.
    pub fn inner_height(&self) -> u32 {
        unsafe { sys::margen_window_inner_height(self.0.as_ptr()) }
    }

    /// `window.devicePixelRatio`.
    pub fn device_pixel_ratio(&self) -> f64 {
        unsafe { sys::margen_window_device_pixel_ratio(self.0.as_ptr()) }
    }

    /// Whether the window runs `engine`.
    pub fn has_engine(&self, engine: Engine) -> bool {
        unsafe { sys::margen_window_has_engine(self.0.as_ptr(), engine.raw()) }
    }

    /// `window.getComputedStyle(element, pseudoElement)`: the live computed style of an element of this window's
    /// document. Needs [`Engine::Style`].
    pub fn get_computed_style(&self, element: &dom::Element, pseudo_element: Option<&str>) -> Result<cssom::CssStyleDeclaration, DomException> {
        let mut result = core::ptr::null_mut();
        let pseudo = Str::from_option(pseudo_element);
        // SAFETY: the element is a live handle; on the document thread.
        runtime::check(unsafe { sys::margen_window_get_computed_style(self.0.as_ptr(), element.as_raw().cast(), pseudo, &mut result) })?;
        // SAFETY: a new reference on success.
        Ok(unsafe { cssom::CssStyleDeclaration::from_owned(result.cast()) }.expect("a style declaration on success"))
    }

    /// The raw handle, for the C functions of `margen/window.h`. The window keeps its reference.
    pub fn as_raw(&self) -> *mut sys::margen_window {
        self.0.as_ptr()
    }
}

impl Clone for Window {
    fn clone(&self) -> Self {
        unsafe { sys::margen_window_retain(self.0.as_ptr()) };
        Window(self.0)
    }
}

impl Drop for Window {
    fn drop(&mut self) {
        unsafe { sys::margen_window_release(self.0.as_ptr()) }
    }
}

/// Runs every release queued from another thread (`margen_release_later`); call it on the document thread.
pub fn drain_release_queue() -> usize {
    margen_abi::drain_release_queue()
}

// The Window's C++ calls the SVG classes through the style engine; naming the crate keeps its library in the link.
extern crate svgdom;
