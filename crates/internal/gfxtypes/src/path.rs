//! Path segments (WebCore's `PathSegment` and its data types): the geometry a path is made of, measured by the
//! engine. Building a drawable path, filling and stroking belong to the paint layer; this is the value side.

use alloc::{string::String, vec::Vec};
use crate::ffi;
use crate::geometry::{Point, Rect};

/// One path segment, in the engine's terms. Angles are in radians.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Segment {
    MoveTo(Point),
    LineTo(Point),
    QuadCurveTo {
        control: Point,
        end: Point,
    },
    BezierCurveTo {
        control1: Point,
        control2: Point,
        end: Point,
    },
    /// Canvas `arcTo`: a corner arc of `radius` between the lines towards `control1` and from there to `control2`.
    ArcTo {
        control1: Point,
        control2: Point,
        radius: f32,
    },
    Arc {
        center: Point,
        radius: f32,
        start_angle: f32,
        end_angle: f32,
        counterclockwise: bool,
    },
    Ellipse {
        center: Point,
        radius_x: f32,
        radius_y: f32,
        rotation: f32,
        start_angle: f32,
        end_angle: f32,
        counterclockwise: bool,
    },
    Rect(Rect),
    CloseSubpath,
}

impl Segment {
    fn raw(self) -> ffi::Segment {
        let flag = |b: bool| if b { 1.0 } else { 0.0 };
        let (kind, values) = match self {
            Segment::MoveTo(p) => (0, [p.x, p.y, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0]),
            Segment::LineTo(p) => (1, [p.x, p.y, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0]),
            Segment::QuadCurveTo { control, end } => (2, [control.x, control.y, end.x, end.y, 0.0, 0.0, 0.0, 0.0]),
            Segment::BezierCurveTo { control1, control2, end } => {
                (3, [control1.x, control1.y, control2.x, control2.y, end.x, end.y, 0.0, 0.0])
            }
            Segment::ArcTo { control1, control2, radius } => {
                (4, [control1.x, control1.y, control2.x, control2.y, radius, 0.0, 0.0, 0.0])
            }
            Segment::Arc { center, radius, start_angle, end_angle, counterclockwise } => {
                (5, [center.x, center.y, radius, start_angle, end_angle, flag(counterclockwise), 0.0, 0.0])
            }
            Segment::Ellipse { center, radius_x, radius_y, rotation, start_angle, end_angle, counterclockwise } => {
                (6, [center.x, center.y, radius_x, radius_y, rotation, start_angle, end_angle, flag(counterclockwise)])
            }
            Segment::Rect(r) => (7, [r.x, r.y, r.width, r.height, 0.0, 0.0, 0.0, 0.0]),
            Segment::CloseSubpath => (8, [0.0; 8]),
        };
        ffi::Segment { kind, values }
    }

    /// The engine's text form of the segment.
    pub fn dump(self) -> String {
        // SAFETY: plain value in, string out (every Segment kind is accepted).
        ffi::string_from(|len| unsafe { ffi::margen_gfx_path_segment_dump(self.raw(), len) }).unwrap_or_default()
    }
}

/// A sequence of segments, each starting where the previous one ended, as a path stores them.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct PathBuilder {
    segments: Vec<Segment>,
}

impl PathBuilder {
    pub fn new() -> PathBuilder {
        PathBuilder::default()
    }

    pub fn move_to(mut self, x: f32, y: f32) -> PathBuilder {
        self.segments.push(Segment::MoveTo(Point::new(x, y)));
        self
    }

    pub fn line_to(mut self, x: f32, y: f32) -> PathBuilder {
        self.segments.push(Segment::LineTo(Point::new(x, y)));
        self
    }

    pub fn quad_to(mut self, cx: f32, cy: f32, x: f32, y: f32) -> PathBuilder {
        self.segments.push(Segment::QuadCurveTo { control: Point::new(cx, cy), end: Point::new(x, y) });
        self
    }

    pub fn cubic_to(mut self, c1x: f32, c1y: f32, c2x: f32, c2y: f32, x: f32, y: f32) -> PathBuilder {
        self.segments.push(Segment::BezierCurveTo {
            control1: Point::new(c1x, c1y),
            control2: Point::new(c2x, c2y),
            end: Point::new(x, y),
        });
        self
    }

    pub fn close(mut self) -> PathBuilder {
        self.segments.push(Segment::CloseSubpath);
        self
    }

    pub fn push(mut self, segment: Segment) -> PathBuilder {
        self.segments.push(segment);
        self
    }

    pub fn segments(&self) -> &[Segment] {
        &self.segments
    }

    /// The exact bounds of the path's geometry (curves measured at their extremes, not their control points).
    /// Ellipse segments add only the point the segment starts from: the engine does not measure them exactly yet
    /// (`PathEllipse::extendBoundingRect` is unfinished upstream), so use [`PathBuilder::fast_bounding_rect`] for them.
    pub fn bounding_rect(&self) -> Rect {
        self.measure(true).0
    }

    /// The quick bounds the engine uses for culling: they include the curves' control points.
    pub fn fast_bounding_rect(&self) -> Rect {
        self.measure(false).0
    }

    /// Where the path ends (after a close, the start of the closed subpath).
    pub fn end_point(&self) -> Point {
        self.measure(true).1
    }

    fn measure(&self, exact: bool) -> (Rect, Point) {
        let raw: Vec<ffi::Segment> = self.segments.iter().map(|s| s.raw()).collect();
        let (mut bounds, mut end) = (ffi::Rect::default(), ffi::Point::default());
        // SAFETY: `raw` has `len` segments; both outputs are written on success.
        let ok = unsafe { ffi::margen_gfx_path_bounds(raw.as_ptr(), raw.len(), exact, &mut bounds, &mut end) };
        assert!(ok, "the engine rejected a path segment");
        (Rect::from_raw(bounds), Point::from_raw(end))
    }
}
