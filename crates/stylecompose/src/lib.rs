//! WebKit's style composer: it keeps the styles and the render tree of a document in step with the document, and does
//! again only what a change touched.
//!
//! When an attribute, a class, the tree or a style sheet changes, WebKit does not restyle the page. Its invalidation (in
//! [`cssstyle`]) marks the elements whose style may have changed; the composer resolves style again for those elements, and
//! creates, restyles or destroys only the renderers whose style changed.
//!
//! ```
//! use domtree::Document;
//! use stylecompose::{Composer, Work};
//!
//! let doc = Document::new("http://example.test/");
//! cssstyle::set_viewport(&doc, 800, 600);
//! markdom::parse_html_document(&doc, "<!DOCTYPE html><style>.done { color: green }</style><ul><li>One<li>Two<li>Three</ul>").unwrap();
//!
//! // Attaching the composer resolves every style and builds the whole render tree.
//! let composer = Composer::attach(&doc).unwrap();
//! let second = doc.node().query_selector("li:nth-child(2)").unwrap().unwrap();
//! let renderer = composer.renderer(&second).unwrap();
//!
//! // One item changes: one style is resolved, and its renderer is restyled in place.
//! second.set_attribute("class", "done").unwrap();
//! let work = composer.update();
//! assert_eq!(work, Work { passes: 1, elements_resolved: 1, renderers_created: 0 });
//! assert!(renderer.exists());
//! assert_eq!(renderer.style("color").unwrap(), "rgb(0, 128, 0)");
//!
//! // Nothing changed since: nothing is done.
//! assert_eq!(composer.update(), Work::default());
//! ```
//!
//! # A composer or a `RenderTree`
//!
//! [`rendertree::RenderTree`] builds the same tree and can be told to update it, but it finds out what changed by resolving
//! every style again. The composer is told by the DOM and the style sheets. Use it for a document that changes.
//!
//! # What it does not do
//!
//! There is no layout: renderers have styles, not sizes or positions, and a size container query (`@container (width > 1px)`)
//! is never true, as in a [`rendertree::RenderTree`]. With a layout engine under it (`boxlayout::TreeLayout`) the composer lays
//! out while it resolves style, where a style depends on a size or a position. CSS transitions and animations are created
//! while style is resolved; the time they run by is the host's to give ([`animtimeline`]).
//!
//! Every native call runs on the process's [engine thread](margen_wtf::engine), which every Margen crate shares, so a
//! composer can be used from any thread.
#![no_std]

extern crate alloc;

// The native code calls the code of the crates below it; name the crates so their static libraries are part of the link.
extern crate cssparse;
extern crate fontcore;
extern crate markdom;
extern crate resload;
extern crate svgdom;

use alloc::string::String;
use core::ffi::c_int;

use domtree::{Document, Node};
use margen_wtf::engine::{Initializer, NativePtr};
use rendertree::{BuildError, Renderer};

/// The crate's C functions, generated from `include/margen/stylecompose.h` (see `margen_build::Ffi`). The safe API is
/// built on them; they are public for the crates above, whose generated declarations name the types they share.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}

/// The composer's registration with the style layer, made on the [engine thread](margen_wtf::engine) before the first
/// [`Composer`] is attached, after the [style](cssstyle::STYLE_LAYER), [animation](animtimeline::ANIMATION_LAYER) and
/// [render](rendertree::RENDER_LAYER) layers. From then on the composer drives the updates of the documents it is attached
/// to; every other document resolves its styles on demand, as before.
pub static COMPOSER: Initializer = Initializer::new("stylecompose: the style composer", || {
    cssstyle::STYLE_LAYER.ensure();
    animtimeline::ANIMATION_LAYER.ensure();
    UPDATE_DRIVER.ensure();
});

/// [`COMPOSER`] without the animation layer: what [`Composer::attach_for_layout`] needs.
static UPDATE_DRIVER: Initializer = Initializer::new("stylecompose: the update driver", register_update_driver);

fn register_update_driver() {
    cssstyle::STYLE_LAYER.ensure();
    rendertree::RENDER_LAYER.ensure();
    // SAFETY: runs once, on the engine thread, with the layers it builds on ready.
    unsafe { sys::margen_style_composer_register() }
}

/// What the composer did in one [update](Composer::update). All zero when nothing had changed.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Work {
    /// Passes over the document that resolved style.
    pub passes: u32,
    /// Elements whose style was resolved. An element that a second pass visits again counts again.
    pub elements_resolved: u32,
    /// Renderers made for elements, their `::before` and `::after`, and text. The boxes the engine adds around others
    /// (anonymous boxes, list markers) are not counted.
    pub renderers_created: u32,
}

impl From<sys::margen_style_composer_work> for Work {
    fn from(work: sys::margen_style_composer_work) -> Work {
        Work { passes: work.passes, elements_resolved: work.elements_resolved, renderers_created: work.renderers_created }
    }
}

/// The style composer, attached to a document.
///
/// While it is attached the document has a render tree, and the DOM and the style sheets mark what each change may have
/// affected. [`Composer::update`] then brings the styles and the tree up to date. A change that must take effect at once
/// (a node that leaves the document takes its renderers with it) does.
///
/// Dropping the composer destroys the render tree. The document stays, and can be given another composer or a
/// [`rendertree::RenderTree`].
#[derive(Debug)]
pub struct Composer {
    raw: NativePtr,
    document: Node,
    initial: Work,
}

impl Composer {
    /// Attaches a composer to a document: resolves the style of every element and builds the render tree.
    ///
    /// The document needs a viewport ([`cssstyle::set_viewport`]) and must not have a render tree.
    pub fn attach(document: &Document) -> Result<Composer, BuildError> {
        Composer::attach_after(&COMPOSER, true, document)
    }

    /// Attaches a composer for a layout engine, which differs from [`attach`](Composer::attach) in two ways.
    ///
    /// Nothing is resolved yet: the first [`update`](Composer::update), or the first question about a style or the layout,
    /// builds the tree. A document that is changed before anything is asked is not styled twice.
    ///
    /// The [animation layer](animtimeline::ANIMATION_LAYER) does not become part of the program. Unless the program registers
    /// it itself, CSS transitions and animations do nothing: a property changes at once, and `animation` has no effect. A
    /// layout engine has no clock to move them with, and a transition nobody advances would keep every style at its old value.
    pub fn attach_for_layout(document: &Document) -> Result<Composer, BuildError> {
        Composer::attach_after(&UPDATE_DRIVER, false, document)
    }

    fn attach_after(registration: &'static Initializer, update_now: bool, document: &Document) -> Result<Composer, BuildError> {
        let document = document.node();
        let node = NativePtr::new(document.as_ptr());
        let (raw, work, status) = registration.run(move || {
            let mut work = sys::margen_style_composer_work::default();
            let mut status: c_int = 0;
            // SAFETY: on the engine thread; the node is alive for the call, and the composer keeps its document alive.
            let raw = unsafe { sys::margen_style_composer_attach(node.get(), update_now, &mut work, &mut status) };
            (NativePtr::new(raw), Work::from(work), status)
        });
        match status {
            0 => Ok(Composer { raw, document, initial: work }),
            2 => Err(BuildError::NoViewport),
            3 => Err(BuildError::HasRenderTree),
            other => unreachable!("margen_style_composer_attach: status {other} for a document"),
        }
    }

    /// Brings the styles and the render tree up to date with the document, its style sheets and its viewport, and says what
    /// that took. Work that was done before the call, because reading a style needed it, is not in the answer.
    pub fn update(&self) -> Work {
        let raw = self.raw;
        UPDATE_DRIVER.run(move || {
            let mut work = sys::margen_style_composer_work::default();
            // SAFETY: on the engine thread; the composer is alive until it is dropped.
            unsafe { sys::margen_style_composer_update(raw.get(), &mut work) };
            work.into()
        })
    }

    /// What building the tree took when the composer was attached: the work an update saves. All zero after
    /// [`attach_for_layout`](Composer::attach_for_layout), which leaves it to the first update.
    pub fn initial_work(&self) -> Work {
        self.initial
    }

    /// The root of the render tree: the renderer of the document, as large as the viewport.
    pub fn root(&self) -> Renderer {
        Renderer::of(&self.document).expect("a composed document has a render tree")
    }

    /// The renderer of a node, as of the last [update](Composer::update). `None` when the node has none, or is not in this
    /// document.
    pub fn renderer(&self, node: &Node) -> Option<Renderer> {
        let (raw, pointer) = (self.raw, NativePtr::new(node.as_ptr()));
        // SAFETY: on the engine thread; the composer and the node are alive for the call.
        let ours = UPDATE_DRIVER.run(move || unsafe { sys::margen_style_composer_has_node(raw.get(), pointer.get()) });
        if ours { Renderer::of(node) } else { None }
    }

    /// The render tree as text, one renderer on each line, written like [`rendertree::RenderTree::outline`].
    pub fn outline(&self) -> String {
        self.root().outline()
    }
}

impl Drop for Composer {
    fn drop(&mut self) {
        let raw = self.raw;
        // SAFETY: on the engine thread; the composer is freed once, here.
        UPDATE_DRIVER.run(move || unsafe { sys::margen_style_composer_detach(raw.get()) })
    }
}

// The README's Rust examples are compiled and run as doc tests, so they cannot drift from the API.
#[cfg(doctest)]
#[doc = include_str!("../README.md")]
pub struct ReadmeDoctests;
