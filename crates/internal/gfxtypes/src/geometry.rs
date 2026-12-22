//! Points, rectangles, quads, regions and layout units, computed with WebCore's `FloatRect`, `IntRect`, `LayoutUnit`,
//! `LayoutRect`, `FloatQuad`, `FloatRoundedRect` and `Region`.

use alloc::{string::String, vec, vec::Vec};
use crate::ffi;

/// A point in floating-point coordinates (WebCore's `FloatPoint`).
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Point {
    pub x: f32,
    pub y: f32,
}

impl Point {
    pub const fn new(x: f32, y: f32) -> Point {
        Point { x, y }
    }

    pub(crate) fn raw(self) -> ffi::Point {
        ffi::Point { x: self.x, y: self.y }
    }

    pub(crate) fn from_raw(raw: ffi::Point) -> Point {
        Point { x: raw.x, y: raw.y }
    }
}

/// A rectangle in floating-point coordinates (WebCore's `FloatRect`): origin and size.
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

    pub fn max_x(&self) -> f32 {
        self.x + self.width
    }

    pub fn max_y(&self) -> f32 {
        self.y + self.height
    }

    /// The smallest rectangle containing both; an empty rectangle does not count.
    pub fn unite(&self, other: &Rect) -> Rect {
        // SAFETY: plain values in and out.
        Rect::from_raw(unsafe { ffi::margen_gfx_rect_unite(self.raw(), other.raw()) })
    }

    /// The overlap of both; an empty rectangle at the origin when they do not overlap.
    pub fn intersect(&self, other: &Rect) -> Rect {
        // SAFETY: plain values in and out.
        Rect::from_raw(unsafe { ffi::margen_gfx_rect_intersect(self.raw(), other.raw()) })
    }

    /// Whether the point lies inside or on the edge.
    pub fn contains(&self, point: Point) -> bool {
        // SAFETY: plain values in and out.
        unsafe { ffi::margen_gfx_rect_contains_point(self.raw(), point.raw()) }
    }

    /// The rectangle grown by `amount` on every side (shrunk for a negative amount).
    pub fn inflate(&self, amount: f32) -> Rect {
        // SAFETY: plain values in and out.
        Rect::from_raw(unsafe { ffi::margen_gfx_rect_inflate(self.raw(), amount) })
    }

    /// The smallest integer rectangle that contains this one.
    pub fn enclosing_int_rect(&self) -> IntRect {
        // SAFETY: plain values in and out.
        IntRect::from_raw(unsafe { ffi::margen_gfx_rect_enclosing_int_rect(self.raw()) })
    }

    /// The rectangle with its origin and far corner rounded to integers.
    pub fn rounded_int_rect(&self) -> IntRect {
        // SAFETY: plain values in and out.
        IntRect::from_raw(unsafe { ffi::margen_gfx_rect_rounded_int_rect(self.raw()) })
    }

    /// The engine's text form, as render tree dumps print it.
    pub fn dump(&self) -> String {
        // SAFETY: plain value in, string out.
        ffi::string_from(|len| unsafe { ffi::margen_gfx_rect_dump(self.raw(), len) }).unwrap_or_default()
    }

    pub(crate) fn raw(self) -> ffi::Rect {
        ffi::Rect { x: self.x, y: self.y, width: self.width, height: self.height }
    }

    pub(crate) fn from_raw(raw: ffi::Rect) -> Rect {
        Rect { x: raw.x, y: raw.y, width: raw.width, height: raw.height }
    }
}

/// A rectangle in integer coordinates (WebCore's `IntRect`).
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash)]
pub struct IntRect {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
}

impl IntRect {
    pub const fn new(x: i32, y: i32, width: i32, height: i32) -> IntRect {
        IntRect { x, y, width, height }
    }

    /// The engine's text form, as render tree dumps print it.
    pub fn dump(&self) -> String {
        // SAFETY: plain value in, string out.
        ffi::string_from(|len| unsafe { ffi::margen_gfx_int_rect_dump(self.raw(), len) }).unwrap_or_default()
    }

    pub(crate) fn raw(self) -> ffi::IntRect {
        ffi::IntRect { x: self.x, y: self.y, width: self.width, height: self.height }
    }

    pub(crate) fn from_raw(raw: ffi::IntRect) -> IntRect {
        IntRect { x: raw.x, y: raw.y, width: raw.width, height: raw.height }
    }
}

/// Layout's fixed-point number (WebCore's `LayoutUnit`): 1/64 of a CSS pixel, saturating at the ends of its range.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub struct LayoutUnit(i32);

impl LayoutUnit {
    /// Units per CSS pixel.
    pub const DENOMINATOR: i32 = 64;

    pub const fn from_raw(raw: i32) -> LayoutUnit {
        LayoutUnit(raw)
    }

    /// `value` in units, truncated toward zero and saturated to the representable range, as the engine converts floats.
    pub fn from_f32(value: f32) -> LayoutUnit {
        // SAFETY: plain values in and out.
        LayoutUnit(unsafe { ffi::margen_gfx_layout_unit_from_float(value) })
    }

    /// The smallest representable value not below `value`.
    pub fn from_f32_ceil(value: f32) -> LayoutUnit {
        // SAFETY: plain values in and out.
        LayoutUnit(unsafe { ffi::margen_gfx_layout_unit_from_float_ceil(value) })
    }

    /// The largest representable value not above `value`.
    pub fn from_f32_floor(value: f32) -> LayoutUnit {
        // SAFETY: plain values in and out.
        LayoutUnit(unsafe { ffi::margen_gfx_layout_unit_from_float_floor(value) })
    }

    /// A whole number of pixels, saturated to the representable range.
    pub fn from_i32(value: i32) -> LayoutUnit {
        // SAFETY: plain values in and out.
        LayoutUnit(unsafe { ffi::margen_gfx_layout_unit_from_int(value) })
    }

    pub const fn raw(self) -> i32 {
        self.0
    }

    pub fn to_f32(self) -> f32 {
        // SAFETY: plain values in and out.
        unsafe { ffi::margen_gfx_layout_unit_to_float(self.0) }
    }

    /// Rounded to the nearest whole pixel; a half rounds up (toward positive infinity), as the engine rounds.
    pub fn round(self) -> i32 {
        // SAFETY: plain values in and out.
        unsafe { ffi::margen_gfx_layout_unit_round(self.0) }
    }
}

/// A rectangle in layout units (WebCore's `LayoutRect`).
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash)]
pub struct LayoutRect {
    pub x: LayoutUnit,
    pub y: LayoutUnit,
    pub width: LayoutUnit,
    pub height: LayoutUnit,
}

impl LayoutRect {
    pub const fn new(x: LayoutUnit, y: LayoutUnit, width: LayoutUnit, height: LayoutUnit) -> LayoutRect {
        LayoutRect { x, y, width, height }
    }

    /// The integer rectangle the engine paints for this one: its edges snapped to whole pixels, so neighbouring
    /// boxes stay adjacent.
    pub fn snapped(&self) -> IntRect {
        let raw = self.raw();
        // SAFETY: `raw` holds the four values the shim reads.
        IntRect::from_raw(unsafe { ffi::margen_gfx_layout_rect_snapped(raw.as_ptr()) })
    }

    /// The smallest integer rectangle that contains this one.
    pub fn enclosing_int_rect(&self) -> IntRect {
        let raw = self.raw();
        // SAFETY: `raw` holds the four values the shim reads.
        IntRect::from_raw(unsafe { ffi::margen_gfx_layout_rect_enclosing_int_rect(raw.as_ptr()) })
    }

    /// The engine's text form, as render tree dumps print it.
    pub fn dump(&self) -> String {
        let raw = self.raw();
        // SAFETY: `raw` holds the four values the shim reads.
        ffi::string_from(|len| unsafe { ffi::margen_gfx_layout_rect_dump(raw.as_ptr(), len) }).unwrap_or_default()
    }

    fn raw(&self) -> [i32; 4] {
        [self.x.raw(), self.y.raw(), self.width.raw(), self.height.raw()]
    }
}

/// Integer amounts on the four sides of a box (WebCore's `IntBoxExtent`), as margins, borders and paddings are kept.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash)]
pub struct IntBoxExtent {
    pub top: i32,
    pub right: i32,
    pub bottom: i32,
    pub left: i32,
}

impl IntBoxExtent {
    /// The engine's text form, as render tree dumps print it.
    pub fn dump(&self) -> String {
        let sides = [self.top, self.right, self.bottom, self.left];
        // SAFETY: `sides` holds the four values the shim reads.
        ffi::string_from(|len| unsafe { ffi::margen_gfx_int_box_extent_dump(sides.as_ptr(), len) }).unwrap_or_default()
    }
}

/// A quadrilateral (WebCore's `FloatQuad`), such as a rectangle after a transform.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Quad {
    pub points: [Point; 4],
}

impl Quad {
    pub const fn new(p1: Point, p2: Point, p3: Point, p4: Point) -> Quad {
        Quad { points: [p1, p2, p3, p4] }
    }

    pub fn contains(&self, point: Point) -> bool {
        let raw = self.raw();
        // SAFETY: `raw` holds the four points the shim reads.
        unsafe { ffi::margen_gfx_quad_contains_point(raw.as_ptr(), point.raw()) }
    }

    /// The smallest rectangle containing the four points.
    pub fn bounding_box(&self) -> Rect {
        let raw = self.raw();
        // SAFETY: `raw` holds the four points the shim reads.
        Rect::from_raw(unsafe { ffi::margen_gfx_quad_bounding_box(raw.as_ptr()) })
    }

    fn raw(&self) -> [ffi::Point; 4] {
        self.points.map(Point::raw)
    }
}

/// Whether a rectangle with the same elliptical radius at every corner can be drawn as one: the radii fit along
/// every edge (WebCore's `FloatRoundedRect::isRenderable`).
pub fn rounded_rect_is_renderable(rect: Rect, radius_x: f32, radius_y: f32) -> bool {
    // SAFETY: plain values in and out.
    unsafe { ffi::margen_gfx_rounded_rect_is_renderable(rect.raw(), radius_x, radius_y) }
}

/// One step of building a [`Region`].
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum RegionOp {
    Unite(IntRect),
    Subtract(IntRect),
}

/// An area made of integer rectangles (WebCore's `Region`), as damage and repaint tracking keep it.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Region {
    ops: Vec<RegionOp>,
}

impl Region {
    pub fn new() -> Region {
        Region::default()
    }

    pub fn unite(mut self, rect: IntRect) -> Region {
        self.ops.push(RegionOp::Unite(rect));
        self
    }

    pub fn subtract(mut self, rect: IntRect) -> Region {
        self.ops.push(RegionOp::Subtract(rect));
        self
    }

    /// The disjoint rectangles the engine stores for the area, top to bottom, then left to right.
    pub fn rects(&self) -> Vec<IntRect> {
        let rects: Vec<ffi::IntRect> = self
            .ops
            .iter()
            .map(|op| match op {
                RegionOp::Unite(r) | RegionOp::Subtract(r) => r.raw(),
            })
            .collect();
        let subtract: Vec<bool> = self.ops.iter().map(|op| matches!(op, RegionOp::Subtract(_))).collect();
        let mut out = vec![ffi::IntRect::default(); 16];
        loop {
            // SAFETY: `rects` and `subtract` have `len` entries; `out` has room for `out.len()` rectangles.
            let count = unsafe {
                ffi::margen_gfx_region_rects(
                    rects.as_ptr(),
                    subtract.as_ptr(),
                    rects.len(),
                    out.as_mut_ptr(),
                    out.len(),
                )
            };
            if count <= out.len() {
                out.truncate(count);
                return out.into_iter().map(IntRect::from_raw).collect();
            }
            out.resize(count, ffi::IntRect::default());
        }
    }
}
