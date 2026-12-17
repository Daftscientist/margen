//! Geometry computed by the engine: rectangles, pixel snapping, layout units, quads, rounded rectangles, regions.

use gfxtypes::geometry::{rounded_rect_is_renderable, IntBoxExtent};
use gfxtypes::{IntRect, LayoutRect, LayoutUnit, Point, Quad, Rect, Region};

#[test]
fn rect_unite_intersect_contains_inflate() {
    let a = Rect::new(0.0, 0.0, 10.0, 10.0);
    let b = Rect::new(5.0, 5.0, 10.0, 20.0);
    assert_eq!(a.unite(&b), Rect::new(0.0, 0.0, 15.0, 25.0));
    assert_eq!(a.intersect(&b), Rect::new(5.0, 5.0, 5.0, 5.0));
    // Disjoint rectangles intersect to an empty rectangle.
    let far = Rect::new(100.0, 100.0, 1.0, 1.0);
    let none = a.intersect(&far);
    assert!(none.width == 0.0 || none.height == 0.0);
    // An empty rectangle does not grow a union.
    assert_eq!(a.unite(&Rect::new(50.0, 50.0, 0.0, 0.0)), a);

    assert!(a.contains(Point::new(5.0, 5.0)));
    assert!(a.contains(Point::new(10.0, 10.0)), "points on the edge count");
    assert!(!a.contains(Point::new(10.5, 5.0)));

    assert_eq!(a.inflate(2.0), Rect::new(-2.0, -2.0, 14.0, 14.0));
    assert_eq!(a.inflate(-1.0), Rect::new(1.0, 1.0, 8.0, 8.0));
}

#[test]
fn float_rects_to_integer_rects() {
    let r = Rect::new(0.5, 0.25, 10.2, 10.6);
    // Enclosing: floor the origin, ceil the far corner (10.7 -> 11, 10.85 -> 11).
    assert_eq!(r.enclosing_int_rect(), IntRect::new(0, 0, 11, 11));
    // Rounded: round the origin and the size separately.
    assert_eq!(r.rounded_int_rect(), IntRect::new(1, 0, 10, 11));
    assert_eq!(Rect::new(-1.5, -0.5, 1.0, 1.0).enclosing_int_rect(), IntRect::new(-2, -1, 2, 2));
}

#[test]
fn layout_unit_is_sixty_fourths_and_saturates() {
    assert_eq!(LayoutUnit::DENOMINATOR, 64);
    assert_eq!(LayoutUnit::from_f32(1.5).raw(), 96);
    assert_eq!(LayoutUnit::from_i32(3).raw(), 192);
    assert_eq!(LayoutUnit::from_raw(1).to_f32(), 1.0 / 64.0);

    // 0.01 px is 0.64 units: truncated to 0, or rounded out either way.
    assert_eq!(LayoutUnit::from_f32(0.01).raw(), 0);
    assert_eq!(LayoutUnit::from_f32_ceil(0.01).raw(), 1);
    assert_eq!(LayoutUnit::from_f32_floor(0.01).raw(), 0);
    assert_eq!(LayoutUnit::from_f32_floor(-0.01).raw(), -1);
    assert_eq!(LayoutUnit::from_f32(-0.01).raw(), 0);

    // Whole pixels beyond the range clamp to the largest and smallest values.
    assert_eq!(LayoutUnit::from_i32(i32::MAX).raw(), i32::MAX);
    assert_eq!(LayoutUnit::from_i32(i32::MIN).raw(), i32::MIN);
    assert_eq!(LayoutUnit::from_f32(1e20).raw(), i32::MAX);
    assert_eq!(LayoutUnit::from_f32(-1e20).raw(), i32::MIN);

    assert_eq!(LayoutUnit::from_f32(1.5).round(), 2);
    assert_eq!(LayoutUnit::from_f32(1.25).round(), 1);
    assert_eq!(LayoutUnit::from_f32(-1.5).round(), -1, "a half rounds up");
    assert_eq!(LayoutUnit::from_f32(-1.75).round(), -2);
}

#[test]
fn layout_rects_snap_to_pixels_so_neighbours_stay_adjacent() {
    let px = LayoutUnit::from_f32;
    // x 0.5 rounds to 1; the right edge 10.75 rounds to 11, so the width is 10.
    let a = LayoutRect::new(px(0.5), px(0.0), px(10.25), px(10.0));
    assert_eq!(a.snapped(), IntRect::new(1, 0, 10, 10));
    // A box starting where the previous one ended (x 10.75) starts at pixel 11.
    let b = LayoutRect::new(px(10.75), px(0.0), px(5.0), px(10.0));
    assert_eq!(b.snapped().x, a.snapped().x + a.snapped().width);
    assert_eq!(a.enclosing_int_rect(), IntRect::new(0, 0, 11, 10));
}

#[test]
fn quad_contains_and_bounds() {
    // A diamond around (10, 10).
    let quad = Quad::new(Point::new(10.0, 0.0), Point::new(20.0, 10.0), Point::new(10.0, 20.0), Point::new(0.0, 10.0));
    assert!(quad.contains(Point::new(10.0, 10.0)));
    assert!(quad.contains(Point::new(14.0, 10.0)));
    assert!(!quad.contains(Point::new(2.0, 2.0)), "the corner of the bounding box is outside the diamond");
    assert_eq!(quad.bounding_box(), Rect::new(0.0, 0.0, 20.0, 20.0));
}

#[test]
fn rounded_rect_radii_must_fit() {
    let rect = Rect::new(0.0, 0.0, 100.0, 50.0);
    assert!(rounded_rect_is_renderable(rect, 20.0, 20.0));
    assert!(rounded_rect_is_renderable(rect, 50.0, 25.0), "radii that exactly fill an edge fit");
    assert!(!rounded_rect_is_renderable(rect, 30.0, 30.0), "two 30px radii do not fit a 50px edge");
    assert!(!rounded_rect_is_renderable(rect, 60.0, 10.0));
}

#[test]
fn region_union_and_subtraction() {
    // Two overlapping squares: three bands (top of the first, the overlap row, bottom of the second).
    let union = Region::new().unite(IntRect::new(0, 0, 10, 10)).unite(IntRect::new(5, 5, 10, 10));
    let rects = union.rects();
    assert_eq!(rects, vec![IntRect::new(0, 0, 10, 5), IntRect::new(0, 5, 15, 5), IntRect::new(5, 10, 10, 5)]);
    let area: i32 = rects.iter().map(|r| r.width * r.height).sum();
    assert_eq!(area, 175, "100 + 100 - the 25 they share");

    let cut = Region::new().unite(IntRect::new(0, 0, 10, 10)).subtract(IntRect::new(0, 0, 5, 10));
    assert_eq!(cut.rects(), vec![IntRect::new(5, 0, 5, 10)]);

    let hole = Region::new().unite(IntRect::new(0, 0, 30, 30)).subtract(IntRect::new(10, 10, 10, 10));
    assert_eq!(hole.rects().len(), 4, "a frame is a top band, two side pieces and a bottom band");

    assert!(Region::new().unite(IntRect::new(0, 0, 5, 5)).subtract(IntRect::new(0, 0, 5, 5)).rects().is_empty());
}

#[test]
fn many_rects_come_back_whole() {
    // More disjoint rectangles than the first buffer holds.
    let mut region = Region::new();
    for i in 0..40 {
        region = region.unite(IntRect::new(i * 20, i * 20, 10, 10));
    }
    let rects = region.rects();
    assert_eq!(rects.len(), 40);
    assert_eq!(rects[39], IntRect::new(780, 780, 10, 10));
}

#[test]
fn box_extent_dump() {
    let extent = IntBoxExtent { top: 1, right: 2, bottom: 3, left: 4 };
    assert_eq!(extent.dump(), "top: 1 right: 2 bottom: 3 left: 4");
}
