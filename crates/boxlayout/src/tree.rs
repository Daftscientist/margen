//! The layout of a render tree.

use alloc::string::String;
use core::ops::Deref;

use domtree::Document;
use margen_wtf::engine::NativePtr;
use rendertree::BuildError;
use stylecompose::Composer;

use crate::{sys, take_string, Layout, LayoutError};

/// A document laid out the way the engine lays out a page: its render tree, which a [style composer](Composer) keeps up to date,
/// with every renderer placed by the engine's own layout code. This covers flexbox, grid, tables with captions, columns, form
/// controls, lists, generated content, shadow trees and inline SVG, which [`layout`](crate::layout) does not.
///
/// The geometry is that of [`Layout`], which this type gives access to:
///
/// ```
/// use domtree::Document;
/// let doc = Document::new("http://example.test/");
/// cssstyle::set_viewport(&doc, 800, 600);
/// markdom::parse_html_document(&doc, "<!DOCTYPE html><style>body { margin: 0; display: flex } \
///     #a { flex: 1 } #b { flex: 3; height: 40px }</style><div id=a></div><div id=b></div>").unwrap();
/// let mut layout = boxlayout::TreeLayout::build(&doc).unwrap();
/// let a = doc.node().query_selector("#a").unwrap().unwrap();
/// // A quarter of the row, stretched to its height.
/// let rect = layout.box_geometry(&a).unwrap().border_box;
/// assert_eq!((rect.width, rect.height), (200.0, 40.0));
///
/// // After a change, update() brings the tree up to date and lays out what changed.
/// a.set_attribute("style", "flex: 3").unwrap();
/// layout.update().unwrap();
/// assert_eq!(layout.box_geometry(&a).unwrap().border_box.width, 400.0);
/// ```
///
/// Script-visible geometry ([`Layout::client_rects`], [`Layout::element_metrics`]) has transforms applied, as in a browser. The
/// other functions give the boxes as they were laid out, before transforms. What is inside an element with
/// `content-visibility: hidden` is not laid out and has no geometry.
///
/// A style can depend on the layout: the rules of a size container query (`@container (width > 400px)`) apply when a box is wide
/// enough, and with anchor positioning a box is placed at another one (`top: anchor(--menu bottom)`). Style and layout are then
/// repeated until both agree, as in a browser. CSS transitions and animations have no clock here: a property changes at once,
/// unless the program uses the `animtimeline` crate and moves the time itself.
///
/// After a change to the document, call [`update`](TreeLayout::update) before reading geometry again. Until then the geometry is
/// that of the last layout, or none at all: as soon as the change takes a box out of the tree or marks one for layout, every
/// function returns what it returns for a node without a box, and [`Layout::element_metrics`] returns `None`.
///
/// Dropping this destroys the render tree and leaves the document as it was.
pub struct TreeLayout {
    // Dropped in this order: the renderers use the layout until they are gone.
    composer: Composer,
    layout: Layout,
}

impl TreeLayout {
    /// Builds the render tree of `document` as it is now and lays it out in the viewport (see [`cssstyle::set_viewport`]).
    pub fn build(document: &Document) -> Result<TreeLayout, LayoutError> {
        let mut layout = TreeLayout::attach(document)?;
        layout.update()?;
        Ok(layout)
    }

    /// Prepares a document for layout without doing any of it: the first [`update`](TreeLayout::update) builds the render tree
    /// and lays it out, and there is no geometry before.
    ///
    /// For a document that may still change before its layout is needed, and for a program that keeps the tree while a document
    /// has content that cannot be laid out ([`LayoutError::Unsupported`]): the update fails, and succeeds again once the content
    /// is gone.
    pub fn attach(document: &Document) -> Result<TreeLayout, LayoutError> {
        let node = document.node();
        let target = NativePtr::new(node.as_ptr());
        let layout = rendertree::RENDER_LAYER.run(move || {
            let mut status = 0;
            let raw = NativePtr::new(unsafe { sys::margen_boxlayout_attach(target.get(), &mut status) });
            match status {
                0 => Ok(Layout { raw }),
                4 => Err(LayoutError::HasRenderTree),
                _ => unreachable!("the node of a document is a document"),
            }
        })?;
        let composer = Composer::attach_for_layout(document).map_err(|error| match error {
            BuildError::NoViewport => LayoutError::NoViewport,
            BuildError::HasRenderTree => LayoutError::HasRenderTree,
        })?;
        Ok(TreeLayout { composer, layout })
    }

    /// Brings the styles, the render tree and the layout up to date with the document and the viewport. Only what the changes
    /// since the last update touched is done again; when nothing changed, nothing is.
    ///
    /// After an error there is no geometry until an update succeeds.
    pub fn update(&mut self) -> Result<(), LayoutError> {
        self.composer.update();
        self.run()
    }

    /// The composer that keeps the render tree: it gives the renderers.
    pub fn composer(&self) -> &Composer {
        &self.composer
    }

    /// The render tree and the geometry of its boxes, lines of text and layers as text, in the format of WebKit's own render tree
    /// dumps. Positions are relative to the parent box. Meant for debugging and tests. Empty when there is no geometry: after an update that
    /// failed, or when a change to the document waits for an update.
    pub fn dump(&self) -> String {
        let layout = self.layout.raw;
        crate::run(move || {
            let mut length = 0;
            let text = unsafe { sys::margen_boxlayout_dump(layout.get(), &mut length) };
            unsafe { take_string(text, length) }
        })
    }

    fn run(&mut self) -> Result<(), LayoutError> {
        let layout = self.layout.raw;
        crate::run(move || {
            let (mut detail, mut length) = (core::ptr::null_mut(), 0);
            match unsafe { sys::margen_boxlayout_run(layout.get(), &mut detail, &mut length) } {
                0 => Ok(()),
                3 => Err(LayoutError::Unsupported(unsafe { take_string(detail, length) })),
                _ => unreachable!("the document has the render tree this layout built"),
            }
        })
    }
}

impl Deref for TreeLayout {
    type Target = Layout;

    fn deref(&self) -> &Layout {
        &self.layout
    }
}
