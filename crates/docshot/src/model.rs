//! The in-memory form of a snapshot: plain columnar data, no engine types.
//!
//! Every table is a set of parallel columns ("struct of arrays"): row `i` of each column of a
//! table describes item `i`. Rows refer to each other by index. Strings are stored once in
//! [`Snapshot::strings`] and referred to by index. Where a reference may be absent the column is
//! signed and [`NONE`] (-1) means "no such row".
//!
//! The columns are public so that producers and consumers can work on them directly. The
//! `push` methods add one complete row at a time and keep the columns the same length; the
//! `get` methods read one row back. [`Snapshot::validate`] checks that the columns agree with
//! each other; [`Snapshot::encode`](crate::Snapshot::encode) and
//! [`Snapshot::decode`](crate::Snapshot::decode) call it, so a decoded snapshot is always
//! consistent.

use alloc::{string::String, vec::Vec};
use crate::sections::Sections;

/// The value of a signed reference column that means "no row" (no string, no box, no style, ...).
pub const NONE: i32 = -1;

/// An axis-aligned rectangle in CSS pixels.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Rect {
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
}

impl Rect {
    pub const fn new(x: f32, y: f32, width: f32, height: f32) -> Rect {
        Rect { x, y, width, height }
    }
}

/// The four sides of a box edge (padding, border or margin) in CSS pixels.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Insets {
    pub top: f32,
    pub right: f32,
    pub bottom: f32,
    pub left: f32,
}

impl Insets {
    pub const fn new(top: f32, right: f32, bottom: f32, left: f32) -> Insets {
        Insets { top, right, bottom, left }
    }
}

/// The viewport the document was laid out in.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Viewport {
    /// Width in CSS pixels.
    pub width: f32,
    /// Height in CSS pixels.
    pub height: f32,
    /// Device pixels per CSS pixel.
    pub device_pixel_ratio: f32,
}

impl Default for Viewport {
    fn default() -> Viewport {
        Viewport { width: 0.0, height: 0.0, device_pixel_ratio: 1.0 }
    }
}

/// A 4x4 transformation matrix, 16 floats in column-major order.
pub type Matrix = [f32; 16];

/// The kind of a DOM node row. Doctype and comment nodes are not recorded.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum NodeKind {
    Document = 0,
    Element = 1,
    Text = 2,
}

/// Which pseudo-element a box was generated for.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum Pseudo {
    /// Not a pseudo-element box.
    #[default]
    None = 0,
    /// `::before`
    Before = 1,
    /// `::after`
    After = 2,
    /// `::marker`
    Marker = 3,
    /// `::first-line`
    FirstLine = 4,
    /// `::first-letter`
    FirstLetter = 5,
    /// Any other pseudo-element.
    Other = 6,
}

/// What made a box paint an image.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum ImageKind {
    /// The box's replaced content: `<img>`, `<input type=image>`, an SVG `<image>`, a video poster.
    Content = 0,
    /// One layer of `background-image`.
    Background = 1,
    /// `list-style-image`.
    ListMarker = 2,
    /// `border-image-source`.
    BorderImage = 3,
}

macro_rules! byte_enum {
    ($ty:ident { $($variant:ident = $value:literal),* $(,)? }) => {
        impl $ty {
            /// The value as stored in the file.
            pub const fn to_byte(self) -> u8 {
                self as u8
            }
            /// The value for a stored byte, or `None` if this format version does not define it.
            pub const fn from_byte(byte: u8) -> Option<$ty> {
                match byte {
                    $($value => Some($ty::$variant),)*
                    _ => None,
                }
            }
        }
    };
}

byte_enum!(NodeKind { Document = 0, Element = 1, Text = 2 });
byte_enum!(Pseudo { None = 0, Before = 1, After = 2, Marker = 3, FirstLine = 4, FirstLetter = 5, Other = 6 });
byte_enum!(ImageKind { Content = 0, Background = 1, ListMarker = 2, BorderImage = 3 });

/// The DOM tree in composed-tree pre-order (shadow trees and slots resolved). The row index is the
/// node id; row 0 is the document. A parent's row is always before its children's.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Nodes {
    /// Parent node row, or [`NONE`] for the document.
    pub parent: Vec<i32>,
    pub kind: Vec<NodeKind>,
    /// Element local name in lower case (string index); the empty string for documents and text.
    pub name: Vec<u32>,
    /// Value of the `id` attribute (string index), or [`NONE`].
    pub id_attr: Vec<i32>,
    /// Value of the `class` attribute (string index), or [`NONE`].
    pub class_attr: Vec<i32>,
    /// Text node data (string index), or [`NONE`] for elements and the document.
    pub text: Vec<i32>,
    /// First row of this node's attributes in `attr_name` / `attr_value`.
    pub attr_first: Vec<u32>,
    /// Number of attributes.
    pub attr_count: Vec<u32>,
    /// Attribute names (string indexes). Its own row space, addressed by `attr_first`/`attr_count`.
    pub attr_name: Vec<u32>,
    /// Attribute values (string indexes), parallel to `attr_name`.
    pub attr_value: Vec<u32>,
    /// The node's principal box (row of [`Boxes`]), or [`NONE`] if it has none (`display: none`,
    /// or the boxes section was not captured). Written `box` in the schema and JSON.
    pub principal_box: Vec<i32>,
}

/// One row of [`Nodes`], used by [`Nodes::push`] and [`Nodes::get`].
#[derive(Clone, Debug, PartialEq)]
pub struct Node {
    pub parent: i32,
    pub kind: NodeKind,
    pub name: u32,
    pub id_attr: i32,
    pub class_attr: i32,
    pub text: i32,
    pub principal_box: i32,
    /// `(name, value)` string indexes, in document order.
    pub attributes: Vec<(u32, u32)>,
}

impl Nodes {
    /// Number of node rows.
    pub fn len(&self) -> usize {
        self.parent.len()
    }

    pub fn is_empty(&self) -> bool {
        self.parent.is_empty()
    }

    /// Append a node and its attributes; returns its row.
    pub fn push(&mut self, node: Node) -> u32 {
        let row = self.parent.len() as u32;
        self.parent.push(node.parent);
        self.kind.push(node.kind);
        self.name.push(node.name);
        self.id_attr.push(node.id_attr);
        self.class_attr.push(node.class_attr);
        self.text.push(node.text);
        self.attr_first.push(self.attr_name.len() as u32);
        self.attr_count.push(node.attributes.len() as u32);
        for (name, value) in node.attributes {
            self.attr_name.push(name);
            self.attr_value.push(value);
        }
        self.principal_box.push(node.principal_box);
        row
    }

    /// Read one row back, or `None` if `row` is out of range or the columns are inconsistent.
    pub fn get(&self, row: usize) -> Option<Node> {
        let first = *self.attr_first.get(row)? as usize;
        let count = *self.attr_count.get(row)? as usize;
        let end = first.checked_add(count)?;
        let names = self.attr_name.get(first..end)?;
        let values = self.attr_value.get(first..end)?;
        Some(Node {
            parent: *self.parent.get(row)?,
            kind: *self.kind.get(row)?,
            name: *self.name.get(row)?,
            id_attr: *self.id_attr.get(row)?,
            class_attr: *self.class_attr.get(row)?,
            text: *self.text.get(row)?,
            principal_box: *self.principal_box.get(row)?,
            attributes: names.iter().copied().zip(values.iter().copied()).collect(),
        })
    }
}

/// The box tree (the engine's render tree) in pre-order, one row per box including anonymous
/// ones. The row index is the box id; row 0 is the root (the view). A parent's row is always
/// before its children's.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Boxes {
    /// Parent box row, or [`NONE`] for the root.
    pub parent: Vec<i32>,
    /// The DOM node row this box was made for, or [`NONE`] (anonymous boxes, or no tree section).
    pub node: Vec<i32>,
    pub pseudo: Vec<Pseudo>,
    /// The engine's name for the kind of box (`RenderBlock`, `RenderText`, ...; string index).
    pub class_name: Vec<u32>,
    /// True for boxes the engine generated without a DOM node of their own.
    pub anonymous: Vec<bool>,
    /// Row of [`Styles`], or [`NONE`].
    pub style: Vec<i32>,
    /// Border box in document coordinates, transforms ignored.
    pub border_box: Vec<Rect>,
    /// Border box relative to the parent box's origin.
    pub local_box: Vec<Rect>,
    /// Bounding rectangle in document coordinates, transforms applied.
    pub bounding: Vec<Rect>,
    pub padding: Vec<Insets>,
    pub border: Vec<Insets>,
    pub margin: Vec<Insets>,
    /// Index into [`Snapshot::transforms`], or [`NONE`].
    pub transform: Vec<i32>,
    /// Index into [`Snapshot::clips`], or [`NONE`].
    pub clip: Vec<i32>,
    /// Scrollable overflow size; 0 for boxes that do not scroll.
    pub scroll_width: Vec<i32>,
    pub scroll_height: Vec<i32>,
}

/// One row of [`Boxes`], used by [`Boxes::push`] and [`Boxes::get`].
#[derive(Clone, Debug, PartialEq)]
pub struct BoxRow {
    pub parent: i32,
    pub node: i32,
    pub pseudo: Pseudo,
    pub class_name: u32,
    pub anonymous: bool,
    pub style: i32,
    pub border_box: Rect,
    pub local_box: Rect,
    pub bounding: Rect,
    pub padding: Insets,
    pub border: Insets,
    pub margin: Insets,
    pub transform: i32,
    pub clip: i32,
    pub scroll_width: i32,
    pub scroll_height: i32,
}

impl Boxes {
    /// Number of box rows.
    pub fn len(&self) -> usize {
        self.parent.len()
    }

    pub fn is_empty(&self) -> bool {
        self.parent.is_empty()
    }

    /// Append a box; returns its row.
    pub fn push(&mut self, b: BoxRow) -> u32 {
        let row = self.parent.len() as u32;
        self.parent.push(b.parent);
        self.node.push(b.node);
        self.pseudo.push(b.pseudo);
        self.class_name.push(b.class_name);
        self.anonymous.push(b.anonymous);
        self.style.push(b.style);
        self.border_box.push(b.border_box);
        self.local_box.push(b.local_box);
        self.bounding.push(b.bounding);
        self.padding.push(b.padding);
        self.border.push(b.border);
        self.margin.push(b.margin);
        self.transform.push(b.transform);
        self.clip.push(b.clip);
        self.scroll_width.push(b.scroll_width);
        self.scroll_height.push(b.scroll_height);
        row
    }

    /// Read one row back, or `None` if `row` is out of range in any column.
    pub fn get(&self, row: usize) -> Option<BoxRow> {
        Some(BoxRow {
            parent: *self.parent.get(row)?,
            node: *self.node.get(row)?,
            pseudo: *self.pseudo.get(row)?,
            class_name: *self.class_name.get(row)?,
            anonymous: *self.anonymous.get(row)?,
            style: *self.style.get(row)?,
            border_box: *self.border_box.get(row)?,
            local_box: *self.local_box.get(row)?,
            bounding: *self.bounding.get(row)?,
            padding: *self.padding.get(row)?,
            border: *self.border.get(row)?,
            margin: *self.margin.get(row)?,
            transform: *self.transform.get(row)?,
            clip: *self.clip.get(row)?,
            scroll_width: *self.scroll_width.get(row)?,
            scroll_height: *self.scroll_height.get(row)?,
        })
    }
}

/// Line boxes of inline layout.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Lines {
    /// The block box that contains the line (box row).
    pub owner_box: Vec<u32>,
    /// The line's rectangle in document coordinates.
    pub rect: Vec<Rect>,
    /// The line's baseline as a document y coordinate.
    pub baseline: Vec<f32>,
}

/// One row of [`Lines`].
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Line {
    pub owner_box: u32,
    pub rect: Rect,
    pub baseline: f32,
}

impl Lines {
    pub fn len(&self) -> usize {
        self.owner_box.len()
    }

    pub fn is_empty(&self) -> bool {
        self.owner_box.is_empty()
    }

    /// Append a line; returns its row.
    pub fn push(&mut self, line: Line) -> u32 {
        let row = self.owner_box.len() as u32;
        self.owner_box.push(line.owner_box);
        self.rect.push(line.rect);
        self.baseline.push(line.baseline);
        row
    }

    pub fn get(&self, row: usize) -> Option<Line> {
        Some(Line { owner_box: *self.owner_box.get(row)?, rect: *self.rect.get(row)?, baseline: *self.baseline.get(row)? })
    }
}

/// Text runs: one row per piece of text placed on a line, in visual order within each line. One
/// text node can produce several runs.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Fragments {
    /// The text box (`RenderText`) the run belongs to (box row). Written `box` in the schema and JSON.
    pub text_box: Vec<u32>,
    /// Row of [`Lines`], or [`NONE`].
    pub line: Vec<i32>,
    /// The run's rectangle in document coordinates.
    pub rect: Vec<Rect>,
    /// The run's text (string index).
    pub text: Vec<u32>,
    /// Start and end offsets of the run in the text node's data (`start <= end`).
    pub start: Vec<u32>,
    pub end: Vec<u32>,
    /// Family name of the font actually used (string index).
    pub font_family: Vec<u32>,
    /// Font size in CSS pixels.
    pub font_size: Vec<f32>,
    /// Font weight (100 to 900).
    pub font_weight: Vec<u16>,
    /// True for right-to-left runs.
    pub rtl: Vec<bool>,
}

/// One row of [`Fragments`].
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Fragment {
    pub text_box: u32,
    pub line: i32,
    pub rect: Rect,
    pub text: u32,
    pub start: u32,
    pub end: u32,
    pub font_family: u32,
    pub font_size: f32,
    pub font_weight: u16,
    pub rtl: bool,
}

impl Fragments {
    pub fn len(&self) -> usize {
        self.text_box.len()
    }

    pub fn is_empty(&self) -> bool {
        self.text_box.is_empty()
    }

    /// Append a text run; returns its row.
    pub fn push(&mut self, f: Fragment) -> u32 {
        let row = self.text_box.len() as u32;
        self.text_box.push(f.text_box);
        self.line.push(f.line);
        self.rect.push(f.rect);
        self.text.push(f.text);
        self.start.push(f.start);
        self.end.push(f.end);
        self.font_family.push(f.font_family);
        self.font_size.push(f.font_size);
        self.font_weight.push(f.font_weight);
        self.rtl.push(f.rtl);
        row
    }

    pub fn get(&self, row: usize) -> Option<Fragment> {
        Some(Fragment {
            text_box: *self.text_box.get(row)?,
            line: *self.line.get(row)?,
            rect: *self.rect.get(row)?,
            text: *self.text.get(row)?,
            start: *self.start.get(row)?,
            end: *self.end.get(row)?,
            font_family: *self.font_family.get(row)?,
            font_size: *self.font_size.get(row)?,
            font_weight: *self.font_weight.get(row)?,
            rtl: *self.rtl.get(row)?,
        })
    }
}

/// Computed styles, interned: boxes with identical styles share a row. Each row is a range of
/// property entries in `prop` / `value` / `used`.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Styles {
    /// First property entry of the row.
    pub first: Vec<u32>,
    /// Number of property entries.
    pub count: Vec<u32>,
    /// Property names (string indexes). Its own row space, addressed by `first`/`count`.
    pub prop: Vec<u32>,
    /// Property values as CSS text (string indexes), parallel to `prop`.
    pub value: Vec<u32>,
    /// True when the value is a used (layout-dependent) value rather than a computed one.
    pub used: Vec<bool>,
}

/// One property entry of a style row.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct StyleProperty {
    pub prop: u32,
    pub value: u32,
    pub used: bool,
}

impl Styles {
    /// Number of style rows.
    pub fn len(&self) -> usize {
        self.first.len()
    }

    pub fn is_empty(&self) -> bool {
        self.first.is_empty()
    }

    /// Append a style row with these properties; returns its row.
    pub fn push(&mut self, properties: &[StyleProperty]) -> u32 {
        let row = self.first.len() as u32;
        self.first.push(self.prop.len() as u32);
        self.count.push(properties.len() as u32);
        for p in properties {
            self.prop.push(p.prop);
            self.value.push(p.value);
            self.used.push(p.used);
        }
        row
    }

    /// The properties of one style row.
    pub fn get(&self, row: usize) -> Option<Vec<StyleProperty>> {
        let first = *self.first.get(row)? as usize;
        let end = first.checked_add(*self.count.get(row)? as usize)?;
        let props = self.prop.get(first..end)?;
        let values = self.value.get(first..end)?;
        let used = self.used.get(first..end)?;
        Some(
            (0..props.len())
                .map(|i| StyleProperty { prop: props[i], value: values[i], used: used[i] })
                .collect(),
        )
    }
}

/// Images painted by boxes. The snapshot records where an image is drawn and what it is, not the
/// image's pixels: the host that fetched the image keeps the bytes, keyed by `source`.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Images {
    /// The box that paints the image (box row).
    pub owner_box: Vec<u32>,
    pub kind: Vec<ImageKind>,
    /// Where the image is drawn, in document coordinates, transforms ignored. For content images
    /// this is the content box; for backgrounds it is the painted area of the layer.
    pub rect: Vec<Rect>,
    /// The image's resolved URL (string index), or [`NONE`] for generated images such as gradients.
    pub source: Vec<i32>,
    /// The image's natural size in CSS pixels; 0 when it has none or it is not loaded.
    pub natural_width: Vec<f32>,
    pub natural_height: Vec<f32>,
}

/// One row of [`Images`].
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Image {
    pub owner_box: u32,
    pub kind: ImageKind,
    pub rect: Rect,
    pub source: i32,
    pub natural_width: f32,
    pub natural_height: f32,
}

impl Images {
    pub fn len(&self) -> usize {
        self.owner_box.len()
    }

    pub fn is_empty(&self) -> bool {
        self.owner_box.is_empty()
    }

    /// Append an image; returns its row.
    pub fn push(&mut self, image: Image) -> u32 {
        let row = self.owner_box.len() as u32;
        self.owner_box.push(image.owner_box);
        self.kind.push(image.kind);
        self.rect.push(image.rect);
        self.source.push(image.source);
        self.natural_width.push(image.natural_width);
        self.natural_height.push(image.natural_height);
        row
    }

    pub fn get(&self, row: usize) -> Option<Image> {
        Some(Image {
            owner_box: *self.owner_box.get(row)?,
            kind: *self.kind.get(row)?,
            rect: *self.rect.get(row)?,
            source: *self.source.get(row)?,
            natural_width: *self.natural_width.get(row)?,
            natural_height: *self.natural_height.get(row)?,
        })
    }
}

/// A snapshot of one laid-out document.
///
/// Tables of sections that are not in [`sections`](Snapshot::sections) must be empty.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Snapshot {
    /// Which sections were captured.
    pub sections: Sections,
    pub viewport: Viewport,
    /// Every string the snapshot uses, stored once. Use [`StringTable`](crate::StringTable) to
    /// build it without duplicates.
    pub strings: Vec<String>,
    /// Section [`TREE`](Sections::TREE).
    pub nodes: Nodes,
    /// Section [`BOXES`](Sections::BOXES).
    pub boxes: Boxes,
    /// Section [`STYLES`](Sections::STYLES).
    pub styles: Styles,
    /// Section [`BOXES`](Sections::BOXES).
    pub lines: Lines,
    /// Section [`FRAGMENTS`](Sections::FRAGMENTS).
    pub fragments: Fragments,
    /// Section [`IMAGES`](Sections::IMAGES).
    pub images: Images,
    /// Each box's own transform, referenced by [`Boxes::transform`]. Section
    /// [`BOXES`](Sections::BOXES).
    pub transforms: Vec<Matrix>,
    /// Clip rectangles (the padding box of a box that clips its overflow) in document
    /// coordinates, referenced by [`Boxes::clip`]. Section [`BOXES`](Sections::BOXES).
    pub clips: Vec<Rect>,
}

impl Snapshot {
    /// An empty snapshot with these sections (normalized, see [`Sections::normalized`]) and viewport.
    pub fn new(sections: Sections, viewport: Viewport) -> Snapshot {
        Snapshot { sections: sections.normalized(), viewport, ..Snapshot::default() }
    }

    /// The string at `index`, or `None` if out of range.
    pub fn string(&self, index: u32) -> Option<&str> {
        self.strings.get(index as usize).map(String::as_str)
    }

    /// The string at a signed index, or `None` for [`NONE`] or an index out of range.
    pub fn optional_string(&self, index: i32) -> Option<&str> {
        u32::try_from(index).ok().and_then(|i| self.string(i))
    }
}
