//! Timing curves: WebCore's `UnitBezier` (CSS `cubic-bezier()` easing) and `SpringSolver` (spring easing).

use crate::ffi;

/// A cubic Bézier easing curve from (0, 0) to (1, 1) with two control points, as CSS `cubic-bezier(x1, y1, x2, y2)`.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct UnitBezier {
    pub x1: f64,
    pub y1: f64,
    pub x2: f64,
    pub y2: f64,
}

impl UnitBezier {
    /// CSS `ease`.
    pub const EASE: UnitBezier = UnitBezier { x1: 0.25, y1: 0.1, x2: 0.25, y2: 1.0 };

    pub const fn new(x1: f64, y1: f64, x2: f64, y2: f64) -> UnitBezier {
        UnitBezier { x1, y1, x2, y2 }
    }

    /// The eased output for input progress `x`, found to within `epsilon` on the x axis.
    pub fn solve(&self, x: f64, epsilon: f64) -> f64 {
        // SAFETY: plain values in and out.
        unsafe { ffi::margen_gfx_unit_bezier_solve(self.x1, self.y1, self.x2, self.y2, x, epsilon) }
    }
}

/// A damped spring (WebCore's `SpringSolver`, CSS spring easing): [`Spring::solve`] gives the progress after `time`
/// seconds, 0 at the start and settling at 1.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Spring {
    pub mass: f64,
    pub stiffness: f64,
    pub damping: f64,
    pub initial_velocity: f64,
}

impl Spring {
    pub fn solve(&self, time: f64) -> f64 {
        // SAFETY: plain values in and out.
        unsafe { ffi::margen_gfx_spring_solve(self.mass, self.stiffness, self.damping, self.initial_velocity, time) }
    }
}
