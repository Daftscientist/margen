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
//! With [`Engine::Layout`] elements have geometry, in the viewport the window was given:
//!
//! ```
//! use margen::cssom_view::{ElementCssomView, HtmlElementCssomView};
//! use margen::{html::HtmlElement, Engine, Window, WindowInit};
//!
//! let window = Window::new(WindowInit {
//!     html: Some("<!doctype html><style>body { margin: 10px } div { width: 50%; height: 40px }</style><div></div>".into()),
//!     width: 800,
//!     engines: vec![Engine::Style, Engine::Layout],
//!     ..Default::default()
//! })
//! .unwrap();
//! let div = window.document().query_selector("div").unwrap().unwrap();
//! let rect = div.get_bounding_client_rect().unwrap();
//! assert_eq!((rect.x(), rect.y(), rect.width(), rect.height()), (10.0, 10.0, 390.0, 40.0));
//! div.set_attribute("style", "margin-top: 25px").unwrap();
//! assert_eq!(HtmlElement::downcast(&div).unwrap().offset_top().unwrap(), 25);
//! ```
//!
//! With [`Engine::Animations`] CSS animations, CSS transitions and the Web Animations API run, on a clock the program holds:
//!
//! ```
//! use margen::{Engine, Window, WindowInit};
//!
//! let window = Window::new(WindowInit {
//!     html: Some("<style>div { opacity: 1; transition: opacity 1s linear } .out { opacity: 0 }</style><div>Hello</div>".into()),
//!     engines: vec![Engine::Style, Engine::Animations],
//!     ..Default::default()
//! })
//! .unwrap();
//! let div = window.document().query_selector("div").unwrap().unwrap();
//! div.set_class_name("out").unwrap(); // the transition starts
//! window.advance(250.0).unwrap(); // a quarter of a second later
//! assert_eq!(window.get_computed_style(&div, None).unwrap().get_property_value("opacity").unwrap(), "0.75");
//! ```
//!
//! # Threads
//!
//! Any thread can use anything. The engine runs on one thread of its own, the document thread, which starts with the
//! first [`Window`] (or [`init`]). A call made on that thread runs directly. A call made on any other thread is handed
//! to it and waits for the result, so a [`Window`] and every handle that comes from it is [`Send`] and [`Sync`], and
//! several threads may use one document at once: their calls run one at a time, in the order they arrive.
//!
//! A listener or other callback runs on the thread whose call caused it, while that call waits: the closure you give
//! to `add_event_listener` runs on whichever thread calls `dispatch_event`. So the closures are `Send`, and a
//! callback may call the engine again. [`Window::batch`] runs a closure on the document thread, where its calls are
//! direct and the callbacks it causes run on the document thread too: use it for many calls in a row, so they cost one
//! hand-over (a few microseconds) instead of one each.
//!
//! ```
//! use margen::{Window, WindowInit};
//! use std::sync::{Arc, Mutex};
//!
//! let window = Window::new(WindowInit { html: Some("<p id=a>one</p><p id=b>two</p>".into()), ..Default::default() }).unwrap();
//! let document = window.document();
//! let heard = Arc::new(Mutex::new(Vec::new()));
//! let workers: Vec<_> = (0..4)
//!     .map(|n| {
//!         let document = document.clone();
//!         let heard = heard.clone();
//!         std::thread::spawn(move || {
//!             let paragraph = document.query_selector("#a").unwrap().unwrap();
//!             paragraph.set_attribute(&format!("data-n{n}"), "x").unwrap(); // from another thread: handed over
//!             heard.lock().unwrap().push(paragraph.has_attribute(&format!("data-n{n}")).unwrap());
//!         })
//!     })
//!     .collect();
//! for worker in workers {
//!     worker.join().unwrap();
//! }
//! assert_eq!(*heard.lock().unwrap(), [true; 4]);
//! // Twenty calls, one hand-over:
//! let ids = window.batch(|document| (0..20).map(|_| document.query_selector("#b").unwrap().unwrap().id()).collect::<Vec<_>>()).unwrap();
//! assert_eq!(ids.len(), 20);
//! ```
//!
//! # Loading
//!
//! The library has no network, file or cookie code. With [`Engine::Load`] a page asks a function of yours, the hook, for
//! each style sheet, font and image it needs, and [`Window::loaded`] waits until it has them all:
//!
//! ```
//! use margen::cssom_view::ElementCssomView;
//! use margen::loader::{hook, Request, Response};
//! use margen::{Engine, Load, Window, WindowInit};
//!
//! let load = Load::new(hook::from_fn(|request: &Request| match request.url.as_str() {
//!     "https://example.com/style.css" => Ok(Response::ok("text/css", "div { width: 120px; height: 30px }")),
//!     url => Ok(Response::with_status(404, format!("{url} is not here"))),
//! }));
//! let window = Window::new(WindowInit {
//!     html: Some("<!doctype html><link rel=stylesheet href=style.css><div></div>".into()),
//!     base_url: Some("https://example.com/".into()),
//!     engines: vec![Engine::Style, Engine::Layout, Engine::Load(load)],
//!     ..Default::default()
//! })
//! .unwrap();
//! window.loaded().unwrap();
//! let div = window.document().query_selector("div").unwrap().unwrap();
//! assert_eq!(div.get_bounding_client_rect().unwrap().width(), 120.0);
//! ```
//!
//! The hook runs on the thread that calls [`Window::loaded`], while the engine is free, so it may use the window. The
//! [`loader`] module has the hooks, answers that come later or from other threads, limits, and recordings.
//!
//! # What runs
//!
//! No script runs: `<script>` elements stay in the document as inert elements. Without [`Engine::Load`] nothing named by
//! URL is loaded (inline `<style>`, `style` attributes and `data:` URLs apply). The engines a window runs are the ones
//! you list: [`Engine::Style`] for computed styles, [`Engine::Layout`] for geometry, [`Engine::Animations`] for
//! animations and transitions, whose time stands still until [`Window::advance`] moves it, and [`Engine::Load`] for what a
//! page refers to. A member that needs an engine the window does not run fails with an error that says what to add.

#![no_std]

extern crate alloc;

use alloc::string::String;
use alloc::vec::Vec;
use core::ptr::NonNull;

use margen_abi::Str;

mod layout;
mod loading;

pub use animtimeline::web::web_animations;
pub use boxlayout::web::cssom_view;
pub use cssstyle::web::{cssom, dom, html, runtime, svg};
/// Hooks, requests and responses, limits, caches and recordings, for [`Engine::Load`].
pub use loader;
pub use loader::Load;
pub use runtime::DomException;

/// The C declarations of `include/margen/window.h`, generated from it (see `margen_build::Ffi`).
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code, clippy::all)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}

/// Starts the engine thread, if it is not running yet, and sets the engine up on it: the name tables, the DOM, the HTML
/// and XML parsers, the style engine, fonts, the layout engine and the animations engine. Any thread may call it, and any number of times.
/// Returns false only if the engine cannot run, because a thread of the program's own took the document thread
/// (`margen_wtf::engine::adopt`). [`Window::new`] calls it for you.
pub fn init() -> bool {
    // The set-up runs on the engine thread, whichever thread asks (this one, if the program gave it the engine with
    // margen_init_document_thread). The markup layer brings the DOM and the name tables; the style layer the SVG
    // namespace it needs.
    margen_platform::thread::catch_panic(|| {
        margen_wtf::engine::run(|| {
            // Before the first font is made, which computing a style can do.
            textshape::install();
            markdom::MARKUP_LAYER.ensure();
            cssstyle::STYLE_LAYER.ensure();
            animtimeline::ANIMATION_LAYER.ensure();
            layout::register();
            loading::register();
        })
    })
    .is_ok()
}

/// `margen_init` (margen/margen.h): [`init`] for C. A panic is reported as `false`, never unwound into the caller.
#[no_mangle]
pub extern "C" fn margen_init() -> bool {
    init()
}

/// An engine a [`Window`] runs, named by the highest stage it adds.
#[derive(Clone, Debug)]
pub enum Engine {
    /// Computed styles (`getComputedStyle`), from the `cssstyle` crate.
    Style,
    /// Geometry (`getBoundingClientRect`, `offsetTop`, `clientWidth` and the like: [`cssom_view`]), from the `boxlayout`
    /// crate; needs [`Engine::Style`]. The document is laid out when geometry is asked for; after a change, only what
    /// changed is styled and laid out again. `getComputedStyle` then gives the size a box has (`width` in pixels). When the
    /// document holds something the engine cannot lay out (`content-visibility: auto`, for example), the geometry members
    /// fail with a `NotSupportedError` that names the element.
    Layout,
    /// CSS animations, CSS transitions and the Web Animations API, from the `animtimeline` crate; needs [`Engine::Style`].
    /// They run on the window's clock, which stands still until [`Window::advance`] moves it.
    Animations,
    /// The page's style sheets, `@import` sheets, fonts and images, each answered by the hook in the [`Load`], from the
    /// `loader` crate. [`Window::loaded`] waits for them. Images of styles are asked for with [`Engine::Style`], and fonts
    /// when text is measured with them, so they need [`Engine::Layout`].
    Load(Load),
}

impl Engine {
    fn raw(&self) -> sys::margen_engine {
        match self {
            Engine::Style => sys::MARGEN_ENGINE_STYLE as sys::margen_engine,
            Engine::Layout => sys::MARGEN_ENGINE_LAYOUT as sys::margen_engine,
            Engine::Animations => sys::MARGEN_ENGINE_ANIMATIONS as sys::margen_engine,
            Engine::Load(_) => sys::MARGEN_ENGINE_LOAD as sys::margen_engine,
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

fn engine_unavailable() -> DomException {
    DomException {
        code: margen_abi::sys::MARGEN_INVALID_STATE_ERR as i32,
        name: "InvalidStateError".into(),
        message: "the engine cannot run: another thread of the program is the document thread, and must make every call itself".into(),
    }
}

/// The object a browser gives a page: a document made from the content and settings in [`WindowInit`], with the
/// engines it lists. From [`Window::document`] on, everything is the standard DOM and CSSOM.
pub struct Window(NonNull<sys::margen_window>);

impl Window {
    /// Parses `init.html` into a new document, as a browser would, and checks the engine list.
    pub fn new(init: WindowInit) -> Result<Window, DomException> {
        if !self::init() {
            return Err(engine_unavailable());
        }
        let engines: Vec<sys::margen_engine> = init.engines.iter().map(|e| e.raw()).collect();
        // As in the C interface, the last one counts when an engine is listed twice.
        let load = init.engines.iter().rev().find_map(|engine| match engine {
            Engine::Load(load) => Some(load),
            _ => None,
        });
        // The window takes a reference of its own; this one goes when the call has returned.
        let hook = load.map(|load| OwnedHook(loader::ffi::hook_handle(load.hook().clone())));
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
            load_hook: hook.as_ref().map_or(core::ptr::null_mut(), |hook| hook.0.cast()),
            load_cors: load.is_none_or(Load::enforces_cors),
            load_csp: load.is_none_or(Load::enforces_csp),
            load_limits: loading::limits_to_c(&load.map_or(loader::Limits::safe_defaults(), Load::current_limits)),
        };
        let mut window = core::ptr::null_mut();
        // SAFETY: every string and the engine list outlive the call; the call is handed to the document thread when made elsewhere.
        runtime::check(unsafe { sys::margen_window_new(&raw, &mut window) })?;
        Ok(Window(NonNull::new(window).expect("margen_window_new gives a window when it succeeds")))
    }

    /// `window.document`.
    ///
    /// Panics on a thread the engine cannot be reached from (another thread of the program is the document thread).
    pub fn document(&self) -> dom::Document {
        // SAFETY: a new reference to the window's document.
        unsafe { dom::Document::from_owned(sys::margen_window_document(self.0.as_ptr()).cast()) }.expect("the document thread can be reached from this thread")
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

    /// Whether the window runs `engine` (for [`Engine::Load`], with whatever hook).
    pub fn has_engine(&self, engine: Engine) -> bool {
        unsafe { sys::margen_window_has_engine(self.0.as_ptr(), engine.raw()) }
    }

    /// `window.getComputedStyle(element, pseudoElement)`: the live computed style of an element of this window's
    /// document. Needs [`Engine::Style`].
    pub fn get_computed_style(&self, element: &dom::Element, pseudo_element: Option<&str>) -> Result<cssom::CssStyleDeclaration, DomException> {
        let mut result = core::ptr::null_mut();
        let pseudo = Str::from_option(pseudo_element);
        // SAFETY: the element is a live handle; the call is handed to the document thread when made elsewhere.
        runtime::check(unsafe { sys::margen_window_get_computed_style(self.0.as_ptr(), element.as_raw().cast(), pseudo, &mut result) })?;
        // SAFETY: a new reference on success.
        Ok(unsafe { cssom::CssStyleDeclaration::from_owned(result.cast()) }.expect("a style declaration on success"))
    }

    /// `window.matchMedia(query)`: whether the window fits a media query, now and whenever that changes. The list's `matches`
    /// is measured against this window, and it gets a `change` event when the answer changes ([`Window::resize_to`]). A
    /// query with a syntax error is no error: as on the web it reads `not all` and matches nothing.
    ///
    /// The window keeps a list that has a `change` listener, so dropping the handle does not end the listening. Needs
    /// [`Engine::Style`].
    ///
    /// ```
    /// use margen::{Engine, Window, WindowInit};
    ///
    /// let init = WindowInit { html: Some("<p>Hello</p>".into()), width: 1000, engines: vec![Engine::Style], ..Default::default() };
    /// let window = Window::new(init).unwrap();
    /// let narrow = window.match_media("(max-width: 600px)").unwrap();
    /// assert!(!narrow.matches());
    /// window.resize_to(400, 700).unwrap();
    /// assert!(narrow.matches());
    /// ```
    pub fn match_media(&self, query: &str) -> Result<cssom::MediaQueryList, DomException> {
        let mut result = core::ptr::null_mut();
        // SAFETY: the window is live; the call is handed to the document thread when made elsewhere.
        runtime::check(unsafe { sys::margen_window_match_media(self.0.as_ptr(), Str::from_option(Some(query)), &mut result) })?;
        // SAFETY: a new reference on success.
        Ok(unsafe { cssom::MediaQueryList::from_owned(result.cast()) }.expect("a media query list on success"))
    }

    /// `window.resizeTo(width, height)`: gives the window another viewport, in CSS pixels. Styles and geometry are those of
    /// the new size when it returns, and the lists of [`Window::match_media`] whose answer changed have had their `change`
    /// event. There is no `resize` event. Fails with a `RangeError` for a width or height of 0.
    pub fn resize_to(&self, width: u32, height: u32) -> Result<(), DomException> {
        // SAFETY: the window is live; the call is handed to the document thread when made elsewhere.
        runtime::check(unsafe { sys::margen_window_resize_to(self.0.as_ptr(), width, height) })
    }

    /// Moves the window's clock `milliseconds` forward and runs the animations to that time: the document's timeline gets the new
    /// time, every animation and transition is updated, and their events are dispatched. A new window's clock is at 0. What
    /// the program did since the last call (a class that starts a transition, `element.animate()`) happened at the time before
    /// this call, so it has run for `milliseconds` when the call returns.
    ///
    /// One call is one frame, however long: call it with `1000.0 / 60.0` again and again to see every frame of a 60 Hz
    /// screen. Nothing else moves the clock: no timer, no thread and no wall clock, so the same calls give the same values.
    ///
    /// What waits in the window runs too ([`Window::run_tasks`]), before the frame and after it.
    ///
    /// Needs [`Engine::Animations`]. Fails for a time that is negative or not a finite number, and with `InvalidStateError` in a
    /// callback, because a frame never runs in the middle of another call.
    pub fn advance(&self, milliseconds: f64) -> Result<(), DomException> {
        // SAFETY: the window is live; the call is handed to the document thread when made elsewhere.
        runtime::check(unsafe { sys::margen_window_advance(self.0.as_ptr(), milliseconds) })
    }

    /// Runs what waits in the window, as a browser does when a script has ended: the callbacks of mutation observers, and the
    /// `slotchange`, `toggle` and `select` events. Returns whether anything ran.
    ///
    /// The web dispatches these a moment after the call that caused them. Here that moment is this call, [`Window::advance`],
    /// [`Window::loaded`] and [`Window::poll_loaded`]: no timer and no thread runs them behind the program's back. A task
    /// queued while others run waits for the next call, so this one always returns; `while window.run_tasks()? {}` runs until
    /// nothing waits.
    ///
    /// Fails with `InvalidStateError` in a callback, because a task never runs in the middle of another call. What still
    /// waits when the last `Window` handle goes is dropped.
    ///
    /// ```
    /// use margen::{Window, WindowInit};
    ///
    /// let window = Window::new(WindowInit { html: Some("<details id=more><p>Text</p></details>".into()), ..Default::default() }).unwrap();
    /// let details = window.document().query_selector("#more").unwrap().unwrap();
    /// details.set_attribute("open", "").unwrap(); // a toggle event waits
    /// assert!(window.run_tasks().unwrap());
    /// assert!(!window.run_tasks().unwrap());
    /// ```
    pub fn run_tasks(&self) -> Result<bool, DomException> {
        let mut ran = false;
        // SAFETY: the window is live and `ran` is written before the call returns.
        runtime::check(unsafe { sys::margen_window_run_tasks(self.0.as_ptr(), &mut ran) })?;
        Ok(ran)
    }

    /// Loads the page: waits until everything it asked for has arrived or failed. `document.readyState` is then
    /// `"complete"` and the load event has fired on [`Window::event_target`].
    ///
    /// The hook runs on this thread, while the engine is free, so it may use the window; an answer it gives later, from any
    /// thread, ends the wait. A request that fails does not fail the page: its element gets an `error` event. Call it
    /// again after a change that needs something new, such as an image you added. What waits in the window runs too
    /// ([`Window::run_tasks`]); without [`Engine::Load`] that is all it does.
    ///
    /// Fails with `InvalidStateError` when the hook itself calls it, or a listener of an event that loading fires, because
    /// each would wait for itself, and inside [`Window::batch`], which keeps the engine busy; and with `TimeoutError` when a page asks for more and more after its time limit
    /// ([`loader::Limits`]). A panic in the hook is resumed here.
    pub fn loaded(&self) -> Result<(), DomException> {
        // SAFETY: `self` holds a reference to the window.
        runtime::check(unsafe { loading::loaded(self.0.as_ptr()) })
    }

    /// [`Window::loaded`] for a program with an event loop: calls the hook for what the page asks for now, applies what has
    /// been answered, and returns at once whether the page has everything. While it is false, call it again when the
    /// hook has answered, and now and then for the time limits.
    pub fn poll_loaded(&self) -> Result<bool, DomException> {
        // SAFETY: `self` holds a reference to the window.
        unsafe { loading::poll(self.0.as_ptr()) }.map_err(|status| runtime::check(status).expect_err("a failure has a status"))
    }

    /// `window` as an event target, for `add_event_listener` and `dispatch_event`. Events that bubble past the document
    /// reach it, and the page's `load` event fires on it.
    ///
    /// Panics on a thread the engine cannot be reached from (another thread of the program is the document thread).
    pub fn event_target(&self) -> dom::EventTarget {
        // SAFETY: a new reference to the window's event target.
        unsafe { dom::EventTarget::from_owned(sys::margen_window_event_target(self.0.as_ptr()).cast()) }.expect("the document thread can be reached from this thread")
    }

    /// Runs `f` on the document thread, with the window's document, and returns its result; waits for it when called from
    /// another thread. Inside `f` every call is direct, and the callbacks it causes run on the document thread, so many
    /// calls in a row cost one hand-over instead of one each. Fails with `InvalidStateError` only when the engine cannot
    /// run it (a thread of the program's own took the document thread). A panic in `f` is resumed on the calling thread.
    pub fn batch<R: Send>(&self, f: impl FnOnce(&dom::Document) -> R + Send) -> Result<R, DomException> {
        // The document is fetched inside the job: a direct call there, and not attempted when the job cannot run.
        margen_abi::run_on_document_thread(move || f(&self.document())).ok_or_else(engine_unavailable)
    }

    /// The raw handle, for the C functions of `margen/window.h`. The window keeps its reference.
    pub fn as_raw(&self) -> *mut sys::margen_window {
        self.0.as_ptr()
    }
}

/// A hook handle for one call of `margen_window_new`.
struct OwnedHook(*mut loader::ffi::HookHandle);

impl Drop for OwnedHook {
    fn drop(&mut self) {
        // SAFETY: the reference made by hook_handle, released once.
        unsafe { loader::ffi::margen_load_hook_release(self.0) }
    }
}

// SAFETY: every function of margen/window.h hands a call made on another thread to the document thread and waits for it
// (margen/abi.h, "Threads"), so a window may be used, shared and dropped from any thread.
unsafe impl Send for Window {}
unsafe impl Sync for Window {}

impl Clone for Window {
    /// Panics on a thread the engine cannot be reached from (another thread of the program is the document thread): a
    /// copy that took no reference would release one too many.
    fn clone(&self) -> Self {
        // SAFETY: the window is live while `self` exists.
        let second = unsafe { sys::margen_window_retain(self.0.as_ptr()) };
        assert!(!second.is_null(), "a Window cloned on a thread the engine cannot be reached from");
        Window(self.0)
    }
}

impl Drop for Window {
    fn drop(&mut self) {
        unsafe { sys::margen_window_release(self.0.as_ptr()) }
    }
}

/// Runs every release queued from another thread (`margen_release_later`); any thread may call it.
pub fn drain_release_queue() -> usize {
    margen_abi::drain_release_queue()
}

// The Window's C++ calls the SVG classes through the style engine, and the image decoders; naming the crates keeps their
// libraries in the link.
extern crate imgcodec;
extern crate svgdom;
