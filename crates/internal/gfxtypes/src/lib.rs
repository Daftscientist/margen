//! WebKit's graphics value types: the geometry, layout units, colours, transforms, path segments and timing curves
//! that every layer of the engine above WTF passes around.
//!
//! The values are plain Rust data; every computation (uniting rectangles, snapping layout rectangles to pixels,
//! converting a colour to OKLab, composing and interpolating transforms, measuring a path, solving an easing curve)
//! runs WebCore's own C++, so the results are exactly the engine's. The crate sits on `margen-wtf` alone: no
//! rasteriser, fonts, images or DOM.
//!
//! ```
//! use gfxtypes::{Color, ColorSpace, Rect};
//! let a = Rect::new(0.0, 0.0, 10.0, 10.0);
//! assert_eq!(a.unite(&Rect::new(5.0, 5.0, 10.0, 10.0)), Rect::new(0.0, 0.0, 15.0, 15.0));
//! assert_eq!(Color::rgba(255, 0, 0, 255).to_css(), "rgb(255, 0, 0)");
//! let lab = Color::WHITE.to_space(ColorSpace::Lab);
//! assert!((lab[0] - 100.0).abs() < 1e-3);
//! ```

#![no_std]

extern crate alloc;

// The value types' native code needs WTF; make sure its static library is part of the link.
extern crate margen_wtf;

mod ffi;

/// The crate's C functions and value structs, generated from `include/margen/gfxtypes.h` (see
/// `margen_build::Ffi`). The safe API is built on them; they are public for the crates above, whose generated
/// declarations name these structs.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}

pub mod aspect;
pub mod color;
pub mod geometry;
pub mod path;
pub mod timing;
pub mod transform;

pub use aspect::{Align, MeetOrSlice, PreserveAspectRatio};
pub use color::{parse_composite_operation, Color, ColorSpace, CompositeOperation, Interpolation};
pub use geometry::{IntBoxExtent, IntRect, LayoutRect, LayoutUnit, Point, Quad, Rect, Region};
pub use path::{PathBuilder, Segment};
pub use timing::{Spring, UnitBezier};
pub use transform::{blend_transform_lists, transform_list_matrix, AffineTransform, Matrix3D, TransformFunction};
