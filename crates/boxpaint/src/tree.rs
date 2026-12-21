// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The painter's input: a tree of laid-out boxes with the parts of their style that painting reads.
//!
//! The tree is plain data. A program fills it from whatever laid the document out (in Margen, `boxlayout` for the
//! geometry and `cssstyle` for the style); nothing here refers to an engine.

use crate::geometry::{Color, Edges, Rect};
use alloc::vec::Vec;

/// Names a box of a [`BoxTree`]. Only the tree that made it understands it.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub struct BoxId(u32);

impl BoxId {
    /// The position of the box in the order the boxes were added (the root is 0).
    pub fn index(self) -> usize {
        self.0 as usize
    }
}

/// The CSS `position` of a box, as far as painting cares.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Position {
    /// `static`: the box is painted with the content around it.
    #[default]
    Static,
    /// `relative` (and `sticky`): in the flow, but painted in a layer above it.
    Relative,
    /// `absolute`: out of the flow; clipped only by its containing block (its nearest positioned ancestor) and that
    /// box's ancestors.
    Absolute,
    /// `fixed`: out of the flow, positioned against the viewport; no ancestor clips it.
    Fixed,
}

/// The CSS `border-style` of one side.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum BorderStyle {
    /// `none` and `hidden`: nothing is drawn.
    #[default]
    None,
    Solid,
    Double,
    Dashed,
    Dotted,
    Groove,
    Ridge,
    Inset,
    Outset,
}

/// One side of a border: its used width in CSS pixels, its style and its colour.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct BorderSide {
    pub width: f32,
    pub style: BorderStyle,
    pub color: Color,
}

impl BorderSide {
    pub const fn new(width: f32, style: BorderStyle, color: Color) -> BorderSide {
        BorderSide { width, style, color }
    }

    /// A solid side.
    pub const fn solid(width: f32, color: Color) -> BorderSide {
        BorderSide { width, style: BorderStyle::Solid, color }
    }
}

/// The CSS `background-clip` of a box: how far its background colour reaches.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum BackgroundClip {
    /// Under the border, to the outer edge of the box.
    #[default]
    BorderBox,
    /// To the inner edge of the border.
    PaddingBox,
    /// Only behind the content.
    ContentBox,
}

/// The CSS `text-decoration` a box sets on the text inside it. The lines are drawn on every piece of text in the
/// box, in `color`, however deep the text is (but not inside floats, absolutely positioned boxes and inline-blocks).
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct TextDecoration {
    pub underline: bool,
    pub overline: bool,
    pub line_through: bool,
    /// The used `text-decoration-color`.
    pub color: Color,
}

impl TextDecoration {
    /// Whether the box asks for no line at all.
    pub fn is_none(&self) -> bool {
        !(self.underline || self.overline || self.line_through)
    }
}

/// The piece of an inline box (`display: inline`) on one line.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct InlineFragment {
    /// The border box of the piece.
    pub rect: Rect,
    /// The index of the line the piece is on, among the lines of the block that holds the inline content.
    pub line: u32,
    /// Whether the piece has the box's left border and padding. A box broken over several lines has them only on
    /// its first piece (its last, in right-to-left text).
    pub left_edge: bool,
    /// Whether the piece has the box's right border and padding.
    pub right_edge: bool,
}

/// A run of text on one line, drawn with one font in one direction.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct TextFragment {
    /// The box of the run: as wide as the text, as tall as the font's ascent and descent.
    pub rect: Rect,
    /// The vertical position of the baseline the glyphs stand on.
    pub baseline: f32,
    /// The index of the line the run is on, among the lines of the block that holds the inline content.
    pub line: u32,
}

/// What kind of box this is, with its geometry.
#[derive(Clone, Debug, PartialEq)]
pub enum BoxKind {
    /// A box with one rectangle that is laid out as a block: a block container, a float or an absolutely positioned
    /// box.
    Block {
        /// The border box.
        border_box: Rect,
    },
    /// A box with one rectangle that sits on a line of text: an inline-block.
    InlineBlock {
        /// The border box.
        border_box: Rect,
        /// The index of the line the box is on.
        line: u32,
    },
    /// An inline box (`display: inline`, such as a `<span>`): one piece per line it is on.
    Inline { fragments: Vec<InlineFragment> },
    /// The text of a text node: one run per line (and per direction on a line), all in one font and colour.
    Text {
        fragments: Vec<TextFragment>,
        /// The used `color`.
        color: Color,
        /// The used `font-size`, from which the thickness of text decoration lines follows.
        font_size: f32,
    },
}

/// A laid-out box and the style painting reads from it.
///
/// The fields other than `kind` have the values of a box that paints nothing of its own (see [`PaintBox::new`]), so
/// a program sets only what its style says.
#[derive(Clone, Debug, PartialEq)]
pub struct PaintBox {
    pub kind: BoxKind,
    pub position: Position,
    /// Whether the box is a float (`float: left` or `right`). Only meaningful for [`BoxKind::Block`].
    pub float: bool,
    /// The used `z-index`: `None` for `auto`. It only has an effect on a positioned box.
    pub z_index: Option<i32>,
    /// The used `opacity`, from 0 to 1. Below 1, the box and everything in it are painted as one group that is then
    /// blended as a whole.
    pub opacity: f32,
    /// Whether content outside the padding box is cut off (`overflow` other than `visible`). Only meaningful for
    /// boxes with one rectangle.
    pub clips_overflow: bool,
    /// False for `visibility: hidden` (or `collapse`): the box paints nothing itself, but boxes inside it that are
    /// visible again still paint.
    pub visible: bool,
    /// The used `background-color`.
    pub background: Color,
    pub background_clip: BackgroundClip,
    /// The four border sides, with their used widths.
    pub border: Edges<BorderSide>,
    /// The used padding widths. Only read to find the content box, for [`BackgroundClip::ContentBox`].
    pub padding: Edges<f32>,
    /// The text decoration lines this box sets on the text inside it.
    pub text_decoration: TextDecoration,
}

impl PaintBox {
    /// A box of `kind` that is in the normal flow and paints nothing of its own: no background, no border, fully
    /// opaque and visible.
    pub fn new(kind: BoxKind) -> PaintBox {
        PaintBox {
            kind,
            position: Position::Static,
            float: false,
            z_index: None,
            opacity: 1.0,
            clips_overflow: false,
            visible: true,
            background: Color::TRANSPARENT,
            background_clip: BackgroundClip::BorderBox,
            border: Edges::default(),
            padding: Edges::default(),
            text_decoration: TextDecoration::default(),
        }
    }

    /// A block-level box (see [`BoxKind::Block`]).
    pub fn block(border_box: Rect) -> PaintBox {
        PaintBox::new(BoxKind::Block { border_box })
    }

    /// An inline-block on line `line` (see [`BoxKind::InlineBlock`]).
    pub fn inline_block(border_box: Rect, line: u32) -> PaintBox {
        PaintBox::new(BoxKind::InlineBlock { border_box, line })
    }

    /// An inline box (see [`BoxKind::Inline`]).
    pub fn inline(fragments: Vec<InlineFragment>) -> PaintBox {
        PaintBox::new(BoxKind::Inline { fragments })
    }

    /// The text of a text node (see [`BoxKind::Text`]).
    pub fn text(fragments: Vec<TextFragment>, color: Color, font_size: f32) -> PaintBox {
        PaintBox::new(BoxKind::Text { fragments, color, font_size })
    }

    /// Whether `position` is anything but `static`.
    pub fn is_positioned(&self) -> bool {
        self.position != Position::Static
    }

    /// Whether the box is taken out of the flow by `position: absolute` or `fixed`.
    pub fn is_out_of_flow_positioned(&self) -> bool {
        matches!(self.position, Position::Absolute | Position::Fixed)
    }

    /// Whether the box establishes a stacking context: it is positioned with a `z-index` other than `auto`, or it
    /// is not fully opaque. (The root of a tree always does.)
    pub fn establishes_stacking_context(&self) -> bool {
        (self.is_positioned() && self.z_index.is_some()) || self.opacity < 1.0
    }
}

struct Node {
    paint_box: PaintBox,
    parent: Option<BoxId>,
    children: Vec<BoxId>,
}

/// The boxes of a laid-out document, in document order, and the canvas they are painted on.
///
/// ```
/// use boxpaint::{BoxTree, Color, PaintBox, Rect};
/// let mut page = PaintBox::block(Rect::new(0.0, 0.0, 200.0, 100.0));
/// page.background = Color::WHITE;
/// let mut tree = BoxTree::new(Rect::new(0.0, 0.0, 200.0, 100.0), page);
/// let child = tree.append(tree.root(), PaintBox::block(Rect::new(10.0, 10.0, 50.0, 20.0)));
/// assert_eq!(tree.children(tree.root()), [child]);
/// assert_eq!(tree.parent(child), Some(tree.root()));
/// ```
pub struct BoxTree {
    canvas: Rect,
    nodes: Vec<Node>,
    body: Option<BoxId>,
}

impl BoxTree {
    /// A tree with its root box (the box of the document's root element), painted on a canvas of `canvas` (the
    /// viewport).
    pub fn new(canvas: Rect, root: PaintBox) -> BoxTree {
        BoxTree { canvas, nodes: alloc::vec![Node { paint_box: root, parent: None, children: Vec::new() }], body: None }
    }

    /// The area the document is painted on. The root's background fills it.
    pub fn canvas(&self) -> Rect {
        self.canvas
    }

    pub fn root(&self) -> BoxId {
        BoxId(0)
    }

    /// Adds `paint_box` as the last child of `parent`. Children are painted in the order they are added, which must
    /// be document order.
    ///
    /// # Panics
    /// If `parent` is not a box of this tree.
    pub fn append(&mut self, parent: BoxId, paint_box: PaintBox) -> BoxId {
        assert!(parent.index() < self.nodes.len(), "the parent is not a box of this tree");
        let id = BoxId(u32::try_from(self.nodes.len()).expect("a tree holds at most u32::MAX boxes"));
        self.nodes.push(Node { paint_box, parent: Some(parent), children: Vec::new() });
        self.nodes[parent.index()].children.push(id);
        id
    }

    /// Says which box is the HTML `<body>` element's. When the root box has no background of its own, the body's
    /// background is painted on the whole canvas instead of on the body's box, as CSS says for HTML documents
    /// (CSS Backgrounds 3, section 2.11.2).
    pub fn set_body(&mut self, body: BoxId) {
        assert!(body.index() < self.nodes.len(), "the body is not a box of this tree");
        self.body = Some(body);
    }

    pub fn body(&self) -> Option<BoxId> {
        self.body
    }

    /// The number of boxes.
    pub fn len(&self) -> usize {
        self.nodes.len()
    }

    /// A tree always has its root, so it is never empty.
    pub fn is_empty(&self) -> bool {
        false
    }

    /// The box `id` names.
    pub fn get(&self, id: BoxId) -> &PaintBox {
        &self.nodes[id.index()].paint_box
    }

    pub fn parent(&self, id: BoxId) -> Option<BoxId> {
        self.nodes[id.index()].parent
    }

    /// The children of `id`, in document order.
    pub fn children(&self, id: BoxId) -> &[BoxId] {
        &self.nodes[id.index()].children
    }

    /// Every box, parents before their children.
    pub(crate) fn ids(&self) -> impl Iterator<Item = BoxId> {
        (0..self.nodes.len() as u32).map(BoxId)
    }
}
