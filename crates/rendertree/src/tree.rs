//! The render tree of a document (see the crate documentation).

use alloc::{string::String, vec::Vec};
use core::ffi::{c_char, c_int, CStr};

use domtree::{Document, Node};
use margen_wtf::engine::{Initializer, NativePtr};

use crate::sys;

/// This crate's render layer, registered with the DOM's layer registry on the [engine thread](margen_wtf::engine) before the
/// first render tree is built, after the [style layer](cssstyle::STYLE_LAYER). Through it the DOM removes the renderers of the
/// nodes it removes. The integrated engine registers the same layer.
pub static RENDER_LAYER: Initializer = Initializer::new("rendertree: the render layer", register_render_layer);

fn register_render_layer() {
    cssstyle::STYLE_LAYER.ensure();
    // SAFETY: runs once, on the engine thread, with the DOM and the style layer ready.
    unsafe { sys::margen_render_tree_register_layer() }
}

/// Runs `job` on the engine thread, after the render layer is registered.
fn run<T: Send>(job: impl FnOnce() -> T + Send) -> T {
    RENDER_LAYER.run(job)
}

/// Why a document's render tree could not be built.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum BuildError {
    /// The document has no viewport: give it one with [`cssstyle::set_viewport`]. The root of the tree is as large as the
    /// viewport, and lengths such as `10vw` are measured against it.
    NoViewport,
    /// The document has a render tree already. It can have one at a time.
    HasRenderTree,
}

impl core::fmt::Display for BuildError {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.write_str(match self {
            BuildError::NoViewport => "the document has no viewport",
            BuildError::HasRenderTree => "the document has a render tree already",
        })
    }
}

impl core::error::Error for BuildError {}

/// Why a property of a renderer's style could not be read.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum StyleError {
    /// The renderer does not exist any more (see [`Renderer::exists`]).
    Gone,
    /// No CSS property has this name.
    UnknownProperty,
}

impl core::fmt::Display for StyleError {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.write_str(match self {
            StyleError::Gone => "the renderer does not exist any more",
            StyleError::UnknownProperty => "no CSS property has this name",
        })
    }
}

impl core::error::Error for StyleError {}

/// What a renderer is, by the box it makes. The engine has two renderers for most SVG shapes; they count as one kind.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u32)]
#[non_exhaustive]
pub enum RenderKind {
    /// A block container: `display: block`, `flow-root`, `inline-block` and most anonymous boxes.
    BlockFlow = sys::MARGEN_RENDER_KIND_BLOCK_FLOW,
    /// A button.
    Button = sys::MARGEN_RENDER_KIND_BUTTON,
    /// Text combined upright (`text-combine-upright`).
    CombineText = sys::MARGEN_RENDER_KIND_COMBINE_TEXT,
    /// The text of a `counter()`.
    Counter = sys::MARGEN_RENDER_KIND_COUNTER,
    /// `display: -webkit-box`.
    DeprecatedFlexibleBox = sys::MARGEN_RENDER_KIND_DEPRECATED_FLEXIBLE_BOX,
    /// The triangle of a `<summary>`.
    DetailsMarker = sys::MARGEN_RENDER_KIND_DETAILS_MARKER,
    /// `<object>` or `<embed>`.
    EmbeddedObject = sys::MARGEN_RENDER_KIND_EMBEDDED_OBJECT,
    /// `<input type=file>`.
    FileUploadControl = sys::MARGEN_RENDER_KIND_FILE_UPLOAD_CONTROL,
    /// `display: flex`.
    FlexibleBox = sys::MARGEN_RENDER_KIND_FLEXIBLE_BOX,
    /// `<frame>`.
    Frame = sys::MARGEN_RENDER_KIND_FRAME,
    /// `<frameset>`.
    FrameSet = sys::MARGEN_RENDER_KIND_FRAME_SET,
    /// `display: grid`.
    Grid = sys::MARGEN_RENDER_KIND_GRID,
    /// `<canvas>`.
    Canvas = sys::MARGEN_RENDER_KIND_CANVAS,
    /// `<iframe>`.
    Iframe = sys::MARGEN_RENDER_KIND_IFRAME,
    /// `<img>` or generated image content.
    Image = sys::MARGEN_RENDER_KIND_IMAGE,
    /// An inline box: `display: inline`.
    Inline = sys::MARGEN_RENDER_KIND_INLINE,
    /// `<br>` or `<wbr>`.
    LineBreak = sys::MARGEN_RENDER_KIND_LINE_BREAK,
    /// A `<select>` that shows a list.
    ListBox = sys::MARGEN_RENDER_KIND_LIST_BOX,
    /// `display: list-item`.
    ListItem = sys::MARGEN_RENDER_KIND_LIST_ITEM,
    /// The marker of a list item.
    ListMarker = sys::MARGEN_RENDER_KIND_LIST_MARKER,
    /// A `<select>` that shows a menu.
    MenuList = sys::MARGEN_RENDER_KIND_MENU_LIST,
    /// `<meter>`.
    Meter = sys::MARGEN_RENDER_KIND_METER,
    /// The flow of a multi-column container, which holds its content.
    MultiColumnFlow = sys::MARGEN_RENDER_KIND_MULTI_COLUMN_FLOW,
    /// A row of columns of a multi-column container.
    MultiColumnSet = sys::MARGEN_RENDER_KIND_MULTI_COLUMN_SET,
    /// Where a `column-span: all` element comes in the flow.
    MultiColumnSpannerPlaceholder = sys::MARGEN_RENDER_KIND_MULTI_COLUMN_SPANNER_PLACEHOLDER,
    /// `<progress>`.
    Progress = sys::MARGEN_RENDER_KIND_PROGRESS,
    /// The text of `open-quote` or `close-quote`.
    Quote = sys::MARGEN_RENDER_KIND_QUOTE,
    /// A reflection (`-webkit-box-reflect`).
    Replica = sys::MARGEN_RENDER_KIND_REPLICA,
    /// A part of a styled scrollbar.
    ScrollbarPart = sys::MARGEN_RENDER_KIND_SCROLLBAR_PART,
    /// `<input type=search>`.
    SearchField = sys::MARGEN_RENDER_KIND_SEARCH_FIELD,
    /// `<input type=range>`.
    Slider = sys::MARGEN_RENDER_KIND_SLIDER,
    /// The track of a slider.
    SliderContainer = sys::MARGEN_RENDER_KIND_SLIDER_CONTAINER,
    /// `display: table`.
    Table = sys::MARGEN_RENDER_KIND_TABLE,
    /// `display: table-caption`.
    TableCaption = sys::MARGEN_RENDER_KIND_TABLE_CAPTION,
    /// `display: table-cell`.
    TableCell = sys::MARGEN_RENDER_KIND_TABLE_CELL,
    /// `display: table-column` or `table-column-group`.
    TableCol = sys::MARGEN_RENDER_KIND_TABLE_COL,
    /// `display: table-row`.
    TableRow = sys::MARGEN_RENDER_KIND_TABLE_ROW,
    /// `display: table-row-group`, `table-header-group` or `table-footer-group`.
    TableSection = sys::MARGEN_RENDER_KIND_TABLE_SECTION,
    /// The text of a text node.
    Text = sys::MARGEN_RENDER_KIND_TEXT,
    /// The editable part of a text field.
    TextControlInnerBlock = sys::MARGEN_RENDER_KIND_TEXT_CONTROL_INNER_BLOCK,
    /// The container around the editable part of a text field.
    TextControlInnerContainer = sys::MARGEN_RENDER_KIND_TEXT_CONTROL_INNER_CONTAINER,
    /// `<textarea>`.
    TextControlMultiLine = sys::MARGEN_RENDER_KIND_TEXT_CONTROL_MULTI_LINE,
    /// A text field.
    TextControlSingleLine = sys::MARGEN_RENDER_KIND_TEXT_CONTROL_SINGLE_LINE,
    /// A piece of text: generated content, or the parts a `::first-letter` splits a text into.
    TextFragment = sys::MARGEN_RENDER_KIND_TEXT_FRAGMENT,
    /// The root: the viewport, the initial containing block.
    View = sys::MARGEN_RENDER_KIND_VIEW,
    /// The picture of an element in a view transition.
    ViewTransitionCapture = sys::MARGEN_RENDER_KIND_VIEW_TRANSITION_CAPTURE,
    /// SVG: ellipse.
    SvgEllipse = sys::MARGEN_RENDER_KIND_SVG_ELLIPSE,
    /// SVG: foreign object.
    SvgForeignObject = sys::MARGEN_RENDER_KIND_SVG_FOREIGN_OBJECT,
    /// SVG: gradient stop.
    SvgGradientStop = sys::MARGEN_RENDER_KIND_SVG_GRADIENT_STOP,
    /// SVG: hidden container.
    SvgHiddenContainer = sys::MARGEN_RENDER_KIND_SVG_HIDDEN_CONTAINER,
    /// SVG: image.
    SvgImage = sys::MARGEN_RENDER_KIND_SVG_IMAGE,
    /// SVG: inline.
    SvgInline = sys::MARGEN_RENDER_KIND_SVG_INLINE,
    /// SVG: inline text.
    SvgInlineText = sys::MARGEN_RENDER_KIND_SVG_INLINE_TEXT,
    /// SVG: path.
    SvgPath = sys::MARGEN_RENDER_KIND_SVG_PATH,
    /// SVG: rect.
    SvgRect = sys::MARGEN_RENDER_KIND_SVG_RECT,
    /// SVG: resource clipper.
    SvgResourceClipper = sys::MARGEN_RENDER_KIND_SVG_RESOURCE_CLIPPER,
    /// SVG: resource filter.
    SvgResourceFilter = sys::MARGEN_RENDER_KIND_SVG_RESOURCE_FILTER,
    /// SVG: resource filter primitive.
    SvgResourceFilterPrimitive = sys::MARGEN_RENDER_KIND_SVG_RESOURCE_FILTER_PRIMITIVE,
    /// SVG: resource linear gradient.
    SvgResourceLinearGradient = sys::MARGEN_RENDER_KIND_SVG_RESOURCE_LINEAR_GRADIENT,
    /// SVG: resource marker.
    SvgResourceMarker = sys::MARGEN_RENDER_KIND_SVG_RESOURCE_MARKER,
    /// SVG: resource masker.
    SvgResourceMasker = sys::MARGEN_RENDER_KIND_SVG_RESOURCE_MASKER,
    /// SVG: resource pattern.
    SvgResourcePattern = sys::MARGEN_RENDER_KIND_SVG_RESOURCE_PATTERN,
    /// SVG: resource radial gradient.
    SvgResourceRadialGradient = sys::MARGEN_RENDER_KIND_SVG_RESOURCE_RADIAL_GRADIENT,
    /// SVG: root.
    SvgRoot = sys::MARGEN_RENDER_KIND_SVG_ROOT,
    /// SVG: tspan.
    SvgTspan = sys::MARGEN_RENDER_KIND_SVG_TSPAN,
    /// SVG: text.
    SvgText = sys::MARGEN_RENDER_KIND_SVG_TEXT,
    /// SVG: text path.
    SvgTextPath = sys::MARGEN_RENDER_KIND_SVG_TEXT_PATH,
    /// SVG: transformable container.
    SvgTransformableContainer = sys::MARGEN_RENDER_KIND_SVG_TRANSFORMABLE_CONTAINER,
    /// SVG: viewport container.
    SvgViewportContainer = sys::MARGEN_RENDER_KIND_SVG_VIEWPORT_CONTAINER,
}

impl RenderKind {
    fn from_raw(raw: u32) -> Option<RenderKind> {
        use RenderKind::*;
        Some(match raw {
            sys::MARGEN_RENDER_KIND_BLOCK_FLOW => BlockFlow,
            sys::MARGEN_RENDER_KIND_BUTTON => Button,
            sys::MARGEN_RENDER_KIND_COMBINE_TEXT => CombineText,
            sys::MARGEN_RENDER_KIND_COUNTER => Counter,
            sys::MARGEN_RENDER_KIND_DEPRECATED_FLEXIBLE_BOX => DeprecatedFlexibleBox,
            sys::MARGEN_RENDER_KIND_DETAILS_MARKER => DetailsMarker,
            sys::MARGEN_RENDER_KIND_EMBEDDED_OBJECT => EmbeddedObject,
            sys::MARGEN_RENDER_KIND_FILE_UPLOAD_CONTROL => FileUploadControl,
            sys::MARGEN_RENDER_KIND_FLEXIBLE_BOX => FlexibleBox,
            sys::MARGEN_RENDER_KIND_FRAME => Frame,
            sys::MARGEN_RENDER_KIND_FRAME_SET => FrameSet,
            sys::MARGEN_RENDER_KIND_GRID => Grid,
            sys::MARGEN_RENDER_KIND_CANVAS => Canvas,
            sys::MARGEN_RENDER_KIND_IFRAME => Iframe,
            sys::MARGEN_RENDER_KIND_IMAGE => Image,
            sys::MARGEN_RENDER_KIND_INLINE => Inline,
            sys::MARGEN_RENDER_KIND_LINE_BREAK => LineBreak,
            sys::MARGEN_RENDER_KIND_LIST_BOX => ListBox,
            sys::MARGEN_RENDER_KIND_LIST_ITEM => ListItem,
            sys::MARGEN_RENDER_KIND_LIST_MARKER => ListMarker,
            sys::MARGEN_RENDER_KIND_MENU_LIST => MenuList,
            sys::MARGEN_RENDER_KIND_METER => Meter,
            sys::MARGEN_RENDER_KIND_MULTI_COLUMN_FLOW => MultiColumnFlow,
            sys::MARGEN_RENDER_KIND_MULTI_COLUMN_SET => MultiColumnSet,
            sys::MARGEN_RENDER_KIND_MULTI_COLUMN_SPANNER_PLACEHOLDER => MultiColumnSpannerPlaceholder,
            sys::MARGEN_RENDER_KIND_PROGRESS => Progress,
            sys::MARGEN_RENDER_KIND_QUOTE => Quote,
            sys::MARGEN_RENDER_KIND_REPLICA => Replica,
            sys::MARGEN_RENDER_KIND_SCROLLBAR_PART => ScrollbarPart,
            sys::MARGEN_RENDER_KIND_SEARCH_FIELD => SearchField,
            sys::MARGEN_RENDER_KIND_SLIDER => Slider,
            sys::MARGEN_RENDER_KIND_SLIDER_CONTAINER => SliderContainer,
            sys::MARGEN_RENDER_KIND_TABLE => Table,
            sys::MARGEN_RENDER_KIND_TABLE_CAPTION => TableCaption,
            sys::MARGEN_RENDER_KIND_TABLE_CELL => TableCell,
            sys::MARGEN_RENDER_KIND_TABLE_COL => TableCol,
            sys::MARGEN_RENDER_KIND_TABLE_ROW => TableRow,
            sys::MARGEN_RENDER_KIND_TABLE_SECTION => TableSection,
            sys::MARGEN_RENDER_KIND_TEXT => Text,
            sys::MARGEN_RENDER_KIND_TEXT_CONTROL_INNER_BLOCK => TextControlInnerBlock,
            sys::MARGEN_RENDER_KIND_TEXT_CONTROL_INNER_CONTAINER => TextControlInnerContainer,
            sys::MARGEN_RENDER_KIND_TEXT_CONTROL_MULTI_LINE => TextControlMultiLine,
            sys::MARGEN_RENDER_KIND_TEXT_CONTROL_SINGLE_LINE => TextControlSingleLine,
            sys::MARGEN_RENDER_KIND_TEXT_FRAGMENT => TextFragment,
            sys::MARGEN_RENDER_KIND_VIEW => View,
            sys::MARGEN_RENDER_KIND_VIEW_TRANSITION_CAPTURE => ViewTransitionCapture,
            sys::MARGEN_RENDER_KIND_SVG_ELLIPSE => SvgEllipse,
            sys::MARGEN_RENDER_KIND_SVG_FOREIGN_OBJECT => SvgForeignObject,
            sys::MARGEN_RENDER_KIND_SVG_GRADIENT_STOP => SvgGradientStop,
            sys::MARGEN_RENDER_KIND_SVG_HIDDEN_CONTAINER => SvgHiddenContainer,
            sys::MARGEN_RENDER_KIND_SVG_IMAGE => SvgImage,
            sys::MARGEN_RENDER_KIND_SVG_INLINE => SvgInline,
            sys::MARGEN_RENDER_KIND_SVG_INLINE_TEXT => SvgInlineText,
            sys::MARGEN_RENDER_KIND_SVG_PATH => SvgPath,
            sys::MARGEN_RENDER_KIND_SVG_RECT => SvgRect,
            sys::MARGEN_RENDER_KIND_SVG_RESOURCE_CLIPPER => SvgResourceClipper,
            sys::MARGEN_RENDER_KIND_SVG_RESOURCE_FILTER => SvgResourceFilter,
            sys::MARGEN_RENDER_KIND_SVG_RESOURCE_FILTER_PRIMITIVE => SvgResourceFilterPrimitive,
            sys::MARGEN_RENDER_KIND_SVG_RESOURCE_LINEAR_GRADIENT => SvgResourceLinearGradient,
            sys::MARGEN_RENDER_KIND_SVG_RESOURCE_MARKER => SvgResourceMarker,
            sys::MARGEN_RENDER_KIND_SVG_RESOURCE_MASKER => SvgResourceMasker,
            sys::MARGEN_RENDER_KIND_SVG_RESOURCE_PATTERN => SvgResourcePattern,
            sys::MARGEN_RENDER_KIND_SVG_RESOURCE_RADIAL_GRADIENT => SvgResourceRadialGradient,
            sys::MARGEN_RENDER_KIND_SVG_ROOT => SvgRoot,
            sys::MARGEN_RENDER_KIND_SVG_TSPAN => SvgTspan,
            sys::MARGEN_RENDER_KIND_SVG_TEXT => SvgText,
            sys::MARGEN_RENDER_KIND_SVG_TEXT_PATH => SvgTextPath,
            sys::MARGEN_RENDER_KIND_SVG_TRANSFORMABLE_CONTAINER => SvgTransformableContainer,
            sys::MARGEN_RENDER_KIND_SVG_VIEWPORT_CONTAINER => SvgViewportContainer,
            _ => return None,
        })
    }
}

/// The render tree of a document. Dropping it destroys its renderers and leaves the document as it was.
///
/// The tree describes the document as it was when it was built or last [updated](RenderTree::update), with one exception:
/// removing a node from the document removes its renderers at once.
pub struct RenderTree {
    raw: NativePtr,
}

// SAFETY: the native tree is only touched on the engine thread; the handle itself is a plain pointer.
unsafe impl Send for RenderTree {}
unsafe impl Sync for RenderTree {}

impl RenderTree {
    /// Builds the render tree of `document` as it is now, from its nodes and their computed style (see [`cssstyle`]).
    pub fn build(document: &Document) -> Result<RenderTree, BuildError> {
        let node = document.node();
        let target = NativePtr::new(node.as_ptr());
        run(move || {
            let mut status: c_int = 0;
            let raw = NativePtr::new(unsafe { sys::margen_render_tree_build(target.get(), &mut status) });
            match status {
                0 => Ok(RenderTree { raw }),
                2 => Err(BuildError::NoViewport),
                3 => Err(BuildError::HasRenderTree),
                _ => unreachable!("the node of a document is a document"),
            }
        })
    }

    /// Brings the tree up to date with everything that changed in the document since: nodes added and moved, text, attributes,
    /// style sheets and the viewport. A renderer that still fits its element stays and takes the new style or text, so handles
    /// to it stay valid; one that does not (`display` changed from `block` to `flex`, say) is replaced.
    ///
    /// The tree is then the one a new document with the same content gets, apart from four leftovers of an earlier state that
    /// change nothing on the page:
    ///
    /// - the anonymous block that wrapped a line of text next to a block child can stay when that child leaves or becomes inline;
    /// - a floating or absolutely positioned box can be first in such an anonymous block instead of just before it;
    /// - a text of nothing but white space that does not show can stay when `white-space` changes;
    /// - a text whose first letter had a box of its own stays a [`RenderKind::TextFragment`], of all of the text.
    ///
    /// Two things are left to the style composer, the crate `stylecompose`, which keeps a tree of its own up to date:
    ///
    /// - **Styles that need more than the cascade.** An element here has the style that its style sheets give it. Running
    ///   animations and transitions are not applied, nor are view transitions, anchor positions and container queries on a
    ///   size (these also need a layout).
    /// - **Knowing what changed.** This function computes the style of every element of the document and compares it with the
    ///   tree, so its cost grows with the document and not with the change. The composer restyles only what a change touched.
    pub fn update(&self) {
        let tree = self.raw;
        run(move || unsafe { sys::margen_render_tree_update(tree.get()) })
    }

    /// The root of the tree: the renderer of the document itself, as large as the viewport.
    pub fn root(&self) -> Renderer {
        let tree = self.raw;
        run(move || Renderer { raw: NativePtr::new(unsafe { sys::margen_render_tree_root(tree.get()) }) })
    }

    /// The renderer of a node, or `None` when the node has none: it is not displayed, it has `display: contents`, it is not in
    /// this document, or it was added since the last update.
    pub fn renderer(&self, node: &Node) -> Option<Renderer> {
        let (tree, node) = (self.raw, NativePtr::new(node.as_ptr()));
        run(move || Renderer::adopt(unsafe { sys::margen_render_tree_renderer_of(tree.get(), node.get()) }))
    }

    /// The tree as text: one line for each renderer, indented by its depth, with its kind, the element, pseudo-element or text it
    /// is for. Meant for debugging and tests.
    pub fn outline(&self) -> String {
        self.root().outline()
    }
}

impl Drop for RenderTree {
    fn drop(&mut self) {
        let tree = self.raw;
        run(move || unsafe { sys::margen_render_tree_free(tree.get()) });
    }
}

/// A renderer: a box, or a run of text, in a [`RenderTree`].
///
/// This is a handle. The renderer belongs to the tree, which may replace it on an update or remove it with its node; then
/// [`Renderer::exists`] is false and the other functions answer `None` or empty. Two handles are equal when they are of the same
/// existing renderer.
pub struct Renderer {
    raw: NativePtr,
}

// SAFETY: the native handle is only touched on the engine thread; this one is a plain pointer.
unsafe impl Send for Renderer {}
unsafe impl Sync for Renderer {}

impl Renderer {
    fn adopt(raw: *mut sys::margen_render_object) -> Option<Renderer> {
        (!raw.is_null()).then(|| Renderer { raw: NativePtr::new(raw) })
    }

    /// The renderer of a node, in whichever render tree its document has: one built with [`RenderTree::build`], or one that
    /// another crate keeps (the style composer, `stylecompose`). `None` when the node has none. The renderer of a document is
    /// the root of its tree.
    pub fn of(node: &Node) -> Option<Renderer> {
        let node = NativePtr::new(node.as_ptr());
        run(move || Renderer::adopt(unsafe { sys::margen_render_object_of(node.get()) }))
    }

    /// The renderer and everything below it as text, written like [`RenderTree::outline`].
    pub fn outline(&self) -> String {
        let mut out = String::new();
        // Walks without recursion, because documents nest deeply. The first renderer is this one; its children follow on the
        // stack.
        let mut stack = alloc::vec![(None, 0usize)];
        while let Some((renderer, depth)) = stack.pop() {
            let renderer: &Renderer = renderer.as_ref().unwrap_or(self);
            for _ in 0..depth {
                out.push_str("  ");
            }
            out.push_str(&renderer.describe());
            out.push('\n');
            stack.extend(renderer.children().into_iter().rev().map(|child| (Some(child), depth + 1)));
        }
        out
    }

    /// Whether the renderer is still in the tree.
    pub fn exists(&self) -> bool {
        let object = self.raw;
        run(move || unsafe { sys::margen_render_object_exists(object.get()) })
    }

    /// What the renderer is.
    pub fn kind(&self) -> Option<RenderKind> {
        let object = self.raw;
        RenderKind::from_raw(run(move || unsafe { sys::margen_render_object_kind(object.get()) }))
    }

    /// The node the renderer is made for: an element, a text node or the document. For the box of a `::before` or `::after`, the
    /// element the pseudo-element belongs to (see [`Renderer::pseudo_element`]). `None` for a box the engine added.
    pub fn node(&self) -> Option<Node> {
        let object = self.raw;
        let node = run(move || NativePtr::new(unsafe { sys::margen_render_object_node(object.get()) }));
        // SAFETY: the native side hands over one reference to the node.
        (!node.is_null()).then(|| unsafe { Node::from_raw(node.get()) })
    }

    /// The pseudo-element the renderer is a box of: `"::before"`, `"::after"`, `"::marker"`, `"::first-letter"` or
    /// `"::backdrop"`.
    pub fn pseudo_element(&self) -> Option<&'static str> {
        let object = self.raw;
        run(move || {
            let name = unsafe { sys::margen_render_object_pseudo_element(object.get()) };
            // SAFETY: a non-null name is a static ASCII string.
            (!name.is_null()).then(|| unsafe { CStr::from_ptr(name) }.to_str().unwrap_or_default())
        })
    }

    /// Whether this is a box the engine added, for no node or pseudo-element, because CSS requires one there: the block around
    /// text that has a block next to it, or the table parts around a lone `display: table-cell`.
    pub fn is_anonymous(&self) -> bool {
        let object = self.raw;
        run(move || unsafe { sys::margen_render_object_is_anonymous(object.get()) })
    }

    /// Whether the renderer is laid out on the lines of its container, as text and `display: inline-block` are, rather than as a
    /// block of its own.
    pub fn is_inline(&self) -> bool {
        let object = self.raw;
        run(move || unsafe { sys::margen_render_object_is_inline(object.get()) })
    }

    /// The renderer this one is a child of. `None` for the root.
    pub fn parent(&self) -> Option<Renderer> {
        let object = self.raw;
        run(move || Renderer::adopt(unsafe { sys::margen_render_object_parent(object.get()) }))
    }

    /// The children, in the order they are laid out.
    pub fn children(&self) -> Vec<Renderer> {
        let object = self.raw;
        run(move || {
            let mut children = Vec::new();
            let mut next = Renderer::adopt(unsafe { sys::margen_render_object_first_child(object.get()) });
            while let Some(child) = next {
                next = Renderer::adopt(unsafe { sys::margen_render_object_next_sibling(child.raw.get()) });
                children.push(child);
            }
            children
        })
    }

    /// The text this renderer shows, after `text-transform`. `None` when it is not one of text.
    pub fn text(&self) -> Option<String> {
        let object = self.raw;
        run(move || {
            let mut length = 0;
            let text = unsafe { sys::margen_render_object_text(object.get(), &mut length) };
            (!text.is_null()).then(|| unsafe { take_string(text, length) })
        })
    }

    /// The computed value of a CSS property (`"color"`, `"margin-left"`, `"--custom"`) in the style the renderer has, written as
    /// `getComputedStyle()` writes it. Text has the style of the renderer it is in.
    pub fn style(&self, property: &str) -> Result<String, StyleError> {
        self.style_value(property, false)
    }

    /// Like [`style`](Self::style), for the part of the renderer in the first line of its block: with the `::first-line` rules
    /// of the block, or of a block around it that begins with the same line.
    pub fn first_line_style(&self, property: &str) -> Result<String, StyleError> {
        self.style_value(property, true)
    }

    fn style_value(&self, property: &str, first_line: bool) -> Result<String, StyleError> {
        let object = self.raw;
        run(move || {
            let (mut length, mut status) = (0, 0 as c_int);
            let value = unsafe {
                sys::margen_render_object_style_value(
                    object.get(),
                    property.as_ptr() as *const c_char,
                    property.len(),
                    first_line,
                    &mut length,
                    &mut status,
                )
            };
            match status {
                0 => Ok(unsafe { take_string(value, length) }),
                1 => Err(StyleError::Gone),
                _ => Err(StyleError::UnknownProperty),
            }
        })
    }

    /// One line of [`RenderTree::outline`].
    fn describe(&self) -> String {
        let Some(kind) = self.kind() else { return String::from("(gone)") };
        if let Some(text) = self.text() {
            return alloc::format!("{kind:?} {text:?}");
        }
        if kind == RenderKind::View {
            return String::from("View");
        }
        let name = self.node().map(|node| node.node_name().to_lowercase());
        let pseudo_element = self.pseudo_element().unwrap_or_default();
        match name {
            Some(name) => alloc::format!("{kind:?} {name}{pseudo_element}"),
            None if !pseudo_element.is_empty() => alloc::format!("{kind:?} {pseudo_element}"),
            None => alloc::format!("{kind:?} (anonymous)"),
        }
    }
}

/// Takes over a string the native side allocated.
///
/// # Safety
/// `string` must be `length` bytes returned by a `margen_render_object_*` function.
unsafe fn take_string(string: *mut c_char, length: usize) -> String {
    let text = String::from_utf8_lossy(unsafe { core::slice::from_raw_parts(string as *const u8, length) }).into_owned();
    unsafe { sys::margen_render_string_free(string) };
    text
}

impl PartialEq for Renderer {
    fn eq(&self, other: &Renderer) -> bool {
        let (a, b) = (self.raw, other.raw);
        run(move || unsafe { sys::margen_render_object_same(a.get(), b.get()) })
    }
}

impl core::fmt::Debug for Renderer {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        write!(f, "Renderer({})", self.describe())
    }
}

impl Drop for Renderer {
    fn drop(&mut self) {
        let object = self.raw;
        run(move || unsafe { sys::margen_render_object_free(object.get()) });
    }
}
