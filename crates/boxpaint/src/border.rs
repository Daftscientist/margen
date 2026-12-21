// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Borders (CSS Backgrounds and Borders 3, section 4): the four sides of a box, each with its own width, style and
//! colour, turned into rectangles, four-sided shapes and dots.
//!
//! A border is the ring between the border box and the padding box. Two sides that meet at a corner share the corner
//! area along its diagonal, unless they look the same there; then the horizontal side takes the whole corner, so that
//! the common case (four solid sides in one colour) is four rectangles that do not overlap.

use crate::geometry::{ceil, floor, Color, Edges, PixelSnapper, Point, Rect};
use crate::item::PaintItem;
use crate::tree::{BorderSide, BorderStyle};
use alloc::vec::Vec;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Side {
    Top,
    Right,
    Bottom,
    Left,
}

impl Side {
    const ALL: [Side; 4] = [Side::Top, Side::Right, Side::Bottom, Side::Left];

    fn is_horizontal(self) -> bool {
        matches!(self, Side::Top | Side::Bottom)
    }

    /// The sides that meet this one at its start corner and at its end corner, going left to right along a
    /// horizontal side and top to bottom along a vertical one.
    fn neighbours(self) -> (Side, Side) {
        if self.is_horizontal() {
            (Side::Left, Side::Right)
        } else {
            (Side::Top, Side::Bottom)
        }
    }

    fn of<T: Copy>(self, edges: &Edges<T>) -> T {
        match self {
            Side::Top => edges.top,
            Side::Right => edges.right,
            Side::Bottom => edges.bottom,
            Side::Left => edges.left,
        }
    }
}

/// How the sides of a band are shaded to look carved in or raised.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Shading {
    /// Every side in the border's colour.
    Flat,
    /// Top and left dark, as if the box were sunk into the page.
    Sunken,
    /// Bottom and right dark, as if the box stood out of the page.
    Raised,
}

/// A stripe of a border side that runs along it: from `from` to `to` of the side's width, counted from the outer edge.
#[derive(Clone, Copy, Debug)]
struct Band {
    from: f32,
    to: f32,
    shading: Shading,
}

const fn band(from: f32, to: f32, shading: Shading) -> Band {
    Band { from, to, shading }
}

/// The bands a style is drawn as; empty for the styles that are not drawn as bands (none, dashed, dotted).
fn bands(style: BorderStyle, width_in_device_pixels: f32) -> &'static [Band] {
    const THIRD: f32 = 1.0 / 3.0;
    static SOLID: [Band; 1] = [band(0.0, 1.0, Shading::Flat)];
    static DOUBLE: [Band; 2] = [band(0.0, THIRD, Shading::Flat), band(2.0 * THIRD, 1.0, Shading::Flat)];
    static GROOVE: [Band; 2] = [band(0.0, 0.5, Shading::Sunken), band(0.5, 1.0, Shading::Raised)];
    static RIDGE: [Band; 2] = [band(0.0, 0.5, Shading::Raised), band(0.5, 1.0, Shading::Sunken)];
    static INSET: [Band; 1] = [band(0.0, 1.0, Shading::Sunken)];
    static OUTSET: [Band; 1] = [band(0.0, 1.0, Shading::Raised)];
    match style {
        BorderStyle::None | BorderStyle::Dashed | BorderStyle::Dotted => &[],
        BorderStyle::Solid => &SOLID,
        // Two lines and the gap between them need three device pixels; a thinner double border is one line.
        BorderStyle::Double if width_in_device_pixels < 3.0 => &SOLID,
        BorderStyle::Double => &DOUBLE,
        // Likewise the two halves of a groove or ridge need two.
        BorderStyle::Groove | BorderStyle::Ridge if width_in_device_pixels < 2.0 => &SOLID,
        BorderStyle::Groove => &GROOVE,
        BorderStyle::Ridge => &RIDGE,
        BorderStyle::Inset => &INSET,
        BorderStyle::Outset => &OUTSET,
    }
}

fn band_color(color: Color, shading: Shading, side: Side) -> Color {
    let dark = match shading {
        Shading::Flat => false,
        Shading::Sunken => matches!(side, Side::Top | Side::Left),
        Shading::Raised => matches!(side, Side::Bottom | Side::Right),
    };
    if dark {
        color.darkened()
    } else {
        color
    }
}

/// Whether a side draws anything.
fn is_drawn(side: &BorderSide) -> bool {
    side.width > 0.0 && side.style != BorderStyle::None && !side.color.is_transparent()
}

/// Appends the border of a box (or of one piece of an inline box) to `items`.
///
/// `outer` is the border box and `sides` the four sides; both must already be on device pixels. A side that the piece
/// does not have (the left side of the second line of a `<span>`) has a width of zero. Only what can show in `visible`
/// (the canvas) is produced for the styles whose item count grows with the box, dashes and dots.
pub(crate) fn paint_border(items: &mut Vec<PaintItem>, outer: Rect, sides: &Edges<BorderSide>, visible: Rect, snapper: &PixelSnapper) {
    if !Side::ALL.iter().any(|side| is_drawn(&side.of(sides))) {
        return;
    }
    let widths = Edges { top: sides.top.width, right: sides.right.width, bottom: sides.bottom.width, left: sides.left.width };
    // The ring at `fraction` of the way from the outer edge of the border to its inner edge.
    let ring = |fraction: f32| {
        let step = |width: f32| snapper.position(width * fraction);
        outer.inset(&Edges { top: step(widths.top), right: step(widths.right), bottom: step(widths.bottom), left: step(widths.left) })
    };

    for side in Side::ALL {
        let this = side.of(sides);
        if !is_drawn(&this) {
            continue;
        }
        if matches!(this.style, BorderStyle::Dashed | BorderStyle::Dotted) {
            paint_dashes(items, side, outer, &this, visible, snapper);
            continue;
        }
        let side_bands = bands(this.style, this.width / snapper.device_pixel());
        for (index, band) in side_bands.iter().enumerate() {
            let color = band_color(this.color, band.shading, side);
            // At a corner the two sides share the corner area along its diagonal, unless the neighbour draws the same
            // thing there.
            let joins_squarely = |neighbour: Side| {
                let other = neighbour.of(sides);
                is_drawn(&other)
                    && other.style == this.style
                    && bands(other.style, other.width / snapper.device_pixel()).get(index).is_some_and(|other_band| {
                        other_band.from == band.from && other_band.to == band.to && band_color(other.color, other_band.shading, neighbour) == color
                    })
            };
            let (start, end) = side.neighbours();
            let points = side_shape(side, ring(band.from), ring(band.to), !joins_squarely(start), !joins_squarely(end));
            push_shape(items, side, points, color);
        }
    }
}

/// The shape of one side of the ring between `outer` and `inner`, as outer start, outer end, inner end, inner start.
///
/// A mitred end is cut along the diagonal of the corner. At an end that is not mitred, a horizontal side covers the
/// whole corner and a vertical side stops short of it, so the four sides of a ring never overlap.
fn side_shape(side: Side, outer: Rect, inner: Rect, mitre_start: bool, mitre_end: bool) -> [Point; 4] {
    match side {
        Side::Top | Side::Bottom => {
            let (outer_y, inner_y) = if side == Side::Top { (outer.y, inner.y) } else { (outer.bottom(), inner.bottom()) };
            let inner_start = if mitre_start { inner.x } else { outer.x };
            let inner_end = if mitre_end { inner.right() } else { outer.right() };
            [Point::new(outer.x, outer_y), Point::new(outer.right(), outer_y), Point::new(inner_end, inner_y), Point::new(inner_start, inner_y)]
        }
        Side::Left | Side::Right => {
            let (outer_x, inner_x) = if side == Side::Left { (outer.x, inner.x) } else { (outer.right(), inner.right()) };
            let outer_start = if mitre_start { outer.y } else { inner.y };
            let outer_end = if mitre_end { outer.bottom() } else { inner.bottom() };
            [Point::new(outer_x, outer_start), Point::new(outer_x, outer_end), Point::new(inner_x, inner.bottom()), Point::new(inner_x, inner.y)]
        }
    }
}

/// Appends a side's shape: as a rectangle when its ends are square, which most are.
fn push_shape(items: &mut Vec<PaintItem>, side: Side, points: [Point; 4], color: Color) {
    let [outer_start, outer_end, inner_end, inner_start] = points;
    let horizontal = side.is_horizontal();
    let square_ends = if horizontal {
        outer_start.x == inner_start.x && outer_end.x == inner_end.x
    } else {
        outer_start.y == inner_start.y && outer_end.y == inner_end.y
    };
    if square_ends {
        let (left, right) = (outer_start.x.min(inner_end.x), outer_start.x.max(inner_end.x));
        let (top, bottom) = (outer_start.y.min(inner_end.y), outer_start.y.max(inner_end.y));
        let rect = Rect::from_corners(left, top, right, bottom);
        if !rect.is_empty() {
            items.push(PaintItem::Rect { rect, color });
        }
        return;
    }
    // A shape with no thickness (a side of zero width between two mitres) has nothing to fill.
    let thickness = if horizontal { (inner_start.y - outer_start.y).abs() } else { (inner_start.x - outer_start.x).abs() };
    if thickness > 0.0 {
        items.push(PaintItem::Quad { points, color });
    }
}

/// A dashed or dotted side: pieces along the side from corner to corner, the first and the last at the corners, the
/// others spread evenly between them. CSS leaves the lengths to the implementation; here a dash and the gap after it
/// are about three times the border width long, and dots are a border width apart.
fn paint_dashes(items: &mut Vec<PaintItem>, side: Side, outer: Rect, border: &BorderSide, visible: Rect, snapper: &PixelSnapper) {
    let thickness = border.width;
    let strip = match side {
        Side::Top => Rect::new(outer.x, outer.y, outer.width, thickness.min(outer.height)),
        Side::Bottom => Rect::new(outer.x, outer.bottom() - thickness.min(outer.height), outer.width, thickness.min(outer.height)),
        Side::Left => Rect::new(outer.x, outer.y, thickness.min(outer.width), outer.height),
        Side::Right => Rect::new(outer.right() - thickness.min(outer.width), outer.y, thickness.min(outer.width), outer.height),
    };
    if strip.is_empty() {
        return;
    }
    let horizontal = side.is_horizontal();
    let (start, length) = if horizontal { (strip.x, strip.width) } else { (strip.y, strip.height) };
    let (visible_start, visible_end) = if horizontal { (visible.x, visible.right()) } else { (visible.y, visible.bottom()) };
    let dotted = border.style == BorderStyle::Dotted;
    let piece = if dotted { thickness } else { 3.0 * thickness };
    // Round dots need a few pixels to look round; thinner ones are drawn as squares.
    let round = dotted && thickness >= 3.0 * snapper.device_pixel();

    let mut push_piece = |offset: f32, piece_length: f32| {
        let from = snapper.position(start + offset);
        let to = snapper.position(start + offset + piece_length);
        let rect = if horizontal { Rect::from_corners(from, strip.y, to, strip.bottom()) } else { Rect::from_corners(strip.x, from, strip.right(), to) };
        if rect.is_empty() {
            return;
        }
        items.push(if round { PaintItem::Ellipse { bounds: rect, color: border.color } } else { PaintItem::Rect { rect, color: border.color } });
    };

    // Too short for two pieces and a gap: one piece.
    if length < 2.0 * piece {
        push_piece(0.0, if dotted { piece.min(length) } else { length });
        return;
    }
    // As many pieces as fit with a gap of their own length between them; then the gaps take up the slack.
    let count = floor((length + piece) / (2.0 * piece)).max(2.0);
    let spacing = (length - piece) / (count - 1.0);
    // Only the pieces that can show: a very long side must not make a very long list.
    let first = floor((visible_start - start - piece) / spacing).max(0.0);
    let last = ceil((visible_end - start) / spacing).min(count - 1.0);
    let mut index = first;
    while index <= last {
        push_piece(index * spacing, piece);
        index += 1.0;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const RED: Color = Color::rgb(255, 0, 0);
    const BLUE: Color = Color::rgb(0, 0, 255);
    const CANVAS: Rect = Rect::new(0.0, 0.0, 1000.0, 1000.0);

    fn border(outer: Rect, sides: Edges<BorderSide>) -> Vec<PaintItem> {
        let mut items = Vec::new();
        paint_border(&mut items, outer, &sides, CANVAS, &PixelSnapper::new(1.0));
        items
    }

    fn rect(x: f32, y: f32, width: f32, height: f32, color: Color) -> PaintItem {
        PaintItem::Rect { rect: Rect::new(x, y, width, height), color }
    }

    #[test]
    fn four_equal_solid_sides_are_four_rectangles_that_do_not_overlap() {
        let items = border(Rect::new(10.0, 10.0, 100.0, 50.0), Edges::all(BorderSide::solid(5.0, RED)));
        assert_eq!(
            items,
            [
                rect(10.0, 10.0, 100.0, 5.0, RED),  // top, with both corners
                rect(105.0, 15.0, 5.0, 40.0, RED),  // right, between the corners
                rect(10.0, 55.0, 100.0, 5.0, RED),  // bottom, with both corners
                rect(10.0, 15.0, 5.0, 40.0, RED),   // left, between the corners
            ]
        );
    }

    #[test]
    fn sides_of_different_colours_meet_on_the_diagonal() {
        let sides = Edges { top: BorderSide::solid(10.0, RED), right: BorderSide::solid(20.0, BLUE), bottom: BorderSide::solid(10.0, RED), left: BorderSide::solid(20.0, BLUE) };
        let items = border(Rect::new(0.0, 0.0, 100.0, 100.0), sides);
        let p = Point::new;
        assert_eq!(
            items,
            [
                PaintItem::Quad { points: [p(0.0, 0.0), p(100.0, 0.0), p(80.0, 10.0), p(20.0, 10.0)], color: RED },
                PaintItem::Quad { points: [p(100.0, 0.0), p(100.0, 100.0), p(80.0, 90.0), p(80.0, 10.0)], color: BLUE },
                PaintItem::Quad { points: [p(0.0, 100.0), p(100.0, 100.0), p(80.0, 90.0), p(20.0, 90.0)], color: RED },
                PaintItem::Quad { points: [p(0.0, 0.0), p(0.0, 100.0), p(20.0, 90.0), p(20.0, 10.0)], color: BLUE },
            ]
        );
    }

    #[test]
    fn a_single_side_is_a_rectangle() {
        let sides = Edges { bottom: BorderSide::solid(3.0, RED), ..Edges::default() };
        assert_eq!(border(Rect::new(0.0, 0.0, 50.0, 20.0), sides), [rect(0.0, 17.0, 50.0, 3.0, RED)]);
    }

    #[test]
    fn a_side_next_to_a_transparent_one_is_cut_diagonally() {
        // The well-known CSS triangle: a box of no size whose borders are all corner.
        let clear = BorderSide::solid(10.0, Color::TRANSPARENT);
        let sides = Edges { top: clear, right: clear, bottom: BorderSide::solid(10.0, RED), left: clear };
        let p = Point::new;
        assert_eq!(
            border(Rect::new(0.0, 0.0, 20.0, 20.0), sides),
            [PaintItem::Quad { points: [p(0.0, 20.0), p(20.0, 20.0), p(10.0, 10.0), p(10.0, 10.0)], color: RED }]
        );
    }

    #[test]
    fn sides_without_style_colour_or_width_draw_nothing() {
        let sides = Edges {
            top: BorderSide::new(5.0, BorderStyle::None, RED),
            right: BorderSide::solid(0.0, RED),
            bottom: BorderSide::solid(5.0, Color::TRANSPARENT),
            left: BorderSide::default(),
        };
        assert_eq!(border(Rect::new(0.0, 0.0, 50.0, 50.0), sides), []);
    }

    #[test]
    fn a_double_border_is_two_rings_a_third_of_the_width_each() {
        let items = border(Rect::new(0.0, 0.0, 60.0, 60.0), Edges::all(BorderSide::new(9.0, BorderStyle::Double, RED)));
        assert_eq!(
            items,
            [
                rect(0.0, 0.0, 60.0, 3.0, RED),
                rect(6.0, 6.0, 48.0, 3.0, RED),
                rect(57.0, 3.0, 3.0, 54.0, RED),
                rect(51.0, 9.0, 3.0, 42.0, RED),
                rect(0.0, 57.0, 60.0, 3.0, RED),
                rect(6.0, 51.0, 48.0, 3.0, RED),
                rect(0.0, 3.0, 3.0, 54.0, RED),
                rect(6.0, 9.0, 3.0, 42.0, RED),
            ]
        );
        // Too thin for two lines and a gap: drawn solid.
        let thin = border(Rect::new(0.0, 0.0, 60.0, 60.0), Edges::all(BorderSide::new(2.0, BorderStyle::Double, RED)));
        assert_eq!(thin.len(), 4);
        assert_eq!(thin[0], rect(0.0, 0.0, 60.0, 2.0, RED));
    }

    #[test]
    fn inset_and_outset_shade_two_sides() {
        let grey = Color::rgb(150, 150, 150);
        let dark = Color::rgb(100, 100, 100);
        let colors = |style| {
            border(Rect::new(0.0, 0.0, 40.0, 40.0), Edges::all(BorderSide::new(4.0, style, grey)))
                .iter()
                .map(|item| match item {
                    PaintItem::Rect { color, .. } | PaintItem::Quad { color, .. } => *color,
                    other => panic!("unexpected {other:?}"),
                })
                .collect::<Vec<_>>()
        };
        // Top, right, bottom, left.
        assert_eq!(colors(BorderStyle::Inset), [dark, grey, grey, dark]);
        assert_eq!(colors(BorderStyle::Outset), [grey, dark, dark, grey]);
        // A groove is an inset outer half and an outset inner half, per side.
        assert_eq!(colors(BorderStyle::Groove), [dark, grey, grey, dark, grey, dark, dark, grey]);
        assert_eq!(colors(BorderStyle::Ridge), [grey, dark, dark, grey, dark, grey, grey, dark]);
    }

    #[test]
    fn shaded_sides_meet_squarely_where_they_match_and_diagonally_where_they_differ() {
        let grey = Color::rgb(150, 150, 150);
        let items = border(Rect::new(0.0, 0.0, 40.0, 40.0), Edges::all(BorderSide::new(4.0, BorderStyle::Inset, grey)));
        let p = Point::new;
        // The top is dark like the left (square corner) and unlike the right (diagonal).
        assert_eq!(items[0], PaintItem::Quad { points: [p(0.0, 0.0), p(40.0, 0.0), p(36.0, 4.0), p(0.0, 4.0)], color: Color::rgb(100, 100, 100) });
    }

    #[test]
    fn dashes_start_and_end_at_the_corners() {
        let sides = Edges { top: BorderSide::new(2.0, BorderStyle::Dashed, RED), ..Edges::default() };
        // 30 long with dashes of 6: three dashes, at 0, 12 and 24.
        assert_eq!(
            border(Rect::new(0.0, 0.0, 30.0, 10.0), sides),
            [rect(0.0, 0.0, 6.0, 2.0, RED), rect(12.0, 0.0, 6.0, 2.0, RED), rect(24.0, 0.0, 6.0, 2.0, RED)]
        );
        // A side too short for two dashes and a gap is one dash.
        assert_eq!(border(Rect::new(0.0, 0.0, 10.0, 10.0), sides), [rect(0.0, 0.0, 10.0, 2.0, RED)]);
    }

    #[test]
    fn dots_are_round_when_thick_and_square_when_thin() {
        let dotted = |width| Edges { left: BorderSide::new(width, BorderStyle::Dotted, BLUE), ..Edges::default() };
        let thick = border(Rect::new(0.0, 0.0, 20.0, 20.0), dotted(4.0));
        assert_eq!(
            thick,
            [
                PaintItem::Ellipse { bounds: Rect::new(0.0, 0.0, 4.0, 4.0), color: BLUE },
                PaintItem::Ellipse { bounds: Rect::new(0.0, 8.0, 4.0, 4.0), color: BLUE },
                PaintItem::Ellipse { bounds: Rect::new(0.0, 16.0, 4.0, 4.0), color: BLUE },
            ]
        );
        let thin = border(Rect::new(0.0, 0.0, 20.0, 5.0), dotted(1.0));
        assert_eq!(thin, [rect(0.0, 0.0, 1.0, 1.0, BLUE), rect(0.0, 2.0, 1.0, 1.0, BLUE), rect(0.0, 4.0, 1.0, 1.0, BLUE)]);
    }

    #[test]
    fn only_the_dashes_on_the_canvas_are_produced() {
        let sides = Edges { top: BorderSide::new(1.0, BorderStyle::Dotted, RED), ..Edges::default() };
        let mut items = Vec::new();
        // A side ten million pixels long, of which a hundred are on the canvas.
        paint_border(&mut items, Rect::new(-5_000_000.0, 0.0, 10_000_000.0, 10.0), &sides, Rect::new(0.0, 0.0, 100.0, 100.0), &PixelSnapper::new(1.0));
        assert!(!items.is_empty());
        assert!(items.len() <= 60, "{} items", items.len());
    }
}
