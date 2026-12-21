// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Points, rectangles, box edges and colours, in CSS pixels from the top left corner of the canvas.

/// A point in CSS pixels.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Point {
    pub x: f32,
    pub y: f32,
}

impl Point {
    pub const fn new(x: f32, y: f32) -> Point {
        Point { x, y }
    }
}

/// A rectangle in CSS pixels.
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

    /// The rectangle between two corners.
    pub(crate) fn from_corners(left: f32, top: f32, right: f32, bottom: f32) -> Rect {
        Rect { x: left, y: top, width: right - left, height: bottom - top }
    }

    pub fn right(&self) -> f32 {
        self.x + self.width
    }

    pub fn bottom(&self) -> f32 {
        self.y + self.height
    }

    /// Whether the rectangle covers no area.
    pub fn is_empty(&self) -> bool {
        !(self.width > 0.0 && self.height > 0.0)
    }

    /// The rectangle moved inwards by `edges` on each side. A side that would cross the opposite one stops at it,
    /// so the result never has a negative size.
    pub fn inset(&self, edges: &Edges<f32>) -> Rect {
        let width = (self.width - edges.left - edges.right).max(0.0);
        let height = (self.height - edges.top - edges.bottom).max(0.0);
        Rect { x: self.x + edges.left.min(self.width), y: self.y + edges.top.min(self.height), width, height }
    }
}

/// One value for each side of a box: border sides, padding widths.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Edges<T> {
    pub top: T,
    pub right: T,
    pub bottom: T,
    pub left: T,
}

impl<T: Copy> Edges<T> {
    /// The same value on all four sides.
    pub const fn all(value: T) -> Edges<T> {
        Edges { top: value, right: value, bottom: value, left: value }
    }
}

/// A colour in sRGB: red, green, blue and alpha (255 is opaque), not premultiplied.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Color {
    pub r: u8,
    pub g: u8,
    pub b: u8,
    pub a: u8,
}

impl Color {
    pub const TRANSPARENT: Color = Color::rgba(0, 0, 0, 0);
    pub const BLACK: Color = Color::rgb(0, 0, 0);
    pub const WHITE: Color = Color::rgb(255, 255, 255);

    /// An opaque colour.
    pub const fn rgb(r: u8, g: u8, b: u8) -> Color {
        Color { r, g, b, a: 255 }
    }

    pub const fn rgba(r: u8, g: u8, b: u8, a: u8) -> Color {
        Color { r, g, b, a }
    }

    /// Whether painting with the colour changes nothing.
    pub fn is_transparent(&self) -> bool {
        self.a == 0
    }

    /// The colour as `[red, green, blue, alpha]`.
    pub const fn to_array(self) -> [u8; 4] {
        [self.r, self.g, self.b, self.a]
    }

    /// The shade the dark sides of a `groove`, `ridge`, `inset` or `outset` border are drawn in: two thirds of
    /// each colour channel.
    pub(crate) fn darkened(self) -> Color {
        let shade = |channel: u8| (channel as u16 * 2 / 3) as u8;
        Color { r: shade(self.r), g: shade(self.g), b: shade(self.b), a: self.a }
    }
}

/// `core` has no rounding functions for floats (they are in `std`), so the few this crate needs are here. They are
/// exact for every value a coordinate can have: beyond 2^23 a float is a whole number already.
pub(crate) fn floor(value: f32) -> f32 {
    if value.is_nan() || value.abs() >= 8_388_608.0 {
        return value;
    }
    let truncated = value as i32 as f32;
    if truncated > value {
        truncated - 1.0
    } else {
        truncated
    }
}

pub(crate) fn ceil(value: f32) -> f32 {
    -floor(-value)
}

/// Rounds to the nearest whole number, halves upwards (as device pixel snapping does).
pub(crate) fn round(value: f32) -> f32 {
    floor(value + 0.5)
}

/// Rounds lengths and positions to whole device pixels, so that edges of boxes are sharp and boxes that touch in
/// layout touch in pixels. Positions go to the nearest device pixel; a box's size follows from its two snapped edges.
#[derive(Clone, Copy, Debug)]
pub(crate) struct PixelSnapper {
    /// Device pixels per CSS pixel.
    scale: f32,
}

impl PixelSnapper {
    pub(crate) fn new(device_pixel_ratio: f32) -> PixelSnapper {
        let usable = device_pixel_ratio.is_finite() && device_pixel_ratio > 0.0;
        PixelSnapper { scale: if usable { device_pixel_ratio } else { 1.0 } }
    }

    /// A position on the nearest device pixel boundary.
    pub(crate) fn position(&self, value: f32) -> f32 {
        round(value * self.scale) / self.scale
    }

    /// A line or border thickness: whole device pixels, rounded down, but never less than one device pixel for a
    /// thickness that is not zero (a hairline stays visible).
    pub(crate) fn thickness(&self, value: f32) -> f32 {
        if value.is_nan() || value <= 0.0 {
            return 0.0;
        }
        floor(value * self.scale).max(1.0) / self.scale
    }

    /// The size of one device pixel in CSS pixels.
    pub(crate) fn device_pixel(&self) -> f32 {
        1.0 / self.scale
    }

    /// A rectangle with each edge on the nearest device pixel boundary.
    pub(crate) fn rect(&self, rect: Rect) -> Rect {
        Rect::from_corners(self.position(rect.x), self.position(rect.y), self.position(rect.right()), self.position(rect.bottom()))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rounding_matches_the_usual_definitions() {
        assert_eq!(floor(1.7), 1.0);
        assert_eq!(floor(-1.2), -2.0);
        assert_eq!(floor(3.0), 3.0);
        assert_eq!(ceil(1.2), 2.0);
        assert_eq!(ceil(-1.7), -1.0);
        assert_eq!(round(2.5), 3.0);
        assert_eq!(round(2.4), 2.0);
        assert_eq!(round(-0.5), 0.0);
        assert_eq!(floor(1.0e12), 1.0e12);
        assert!(floor(f32::NAN).is_nan());
    }

    #[test]
    fn snapping_keeps_touching_boxes_touching() {
        let snapper = PixelSnapper::new(1.0);
        let upper = snapper.rect(Rect::new(0.0, 0.0, 10.0, 10.4));
        let lower = snapper.rect(Rect::new(0.0, 10.4, 10.0, 10.4));
        assert_eq!(upper.bottom(), lower.y);
        assert_eq!((upper.height, lower.height), (10.0, 11.0));
    }

    #[test]
    fn snapping_follows_the_device_scale() {
        let snapper = PixelSnapper::new(2.0);
        assert_eq!(snapper.position(10.3), 10.5);
        assert_eq!(snapper.thickness(0.2), 0.5);
        assert_eq!(snapper.thickness(1.9), 1.5);
        assert_eq!(snapper.thickness(0.0), 0.0);
        // A scale that cannot be used counts as 1.
        assert_eq!(PixelSnapper::new(0.0).position(10.3), 10.0);
    }

    #[test]
    fn inset_stops_at_the_opposite_side() {
        let rect = Rect::new(10.0, 10.0, 20.0, 20.0);
        assert_eq!(rect.inset(&Edges::all(5.0)), Rect::new(15.0, 15.0, 10.0, 10.0));
        let collapsed = rect.inset(&Edges::all(30.0));
        assert!(collapsed.is_empty());
        assert_eq!((collapsed.width, collapsed.height), (0.0, 0.0));
    }
}
