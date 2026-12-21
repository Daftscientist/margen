//! SVG `preserveAspectRatio` fitting (WebCore's `PreserveAspectRatio`): how a viewBox or an image is placed in a
//! viewport of another shape.

use crate::ffi;
use crate::geometry::Rect;
use crate::transform::AffineTransform;

/// The `align` part of `preserveAspectRatio`. The numbering is the SVG DOM's.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum Align {
    None = 1,
    XMinYMin = 2,
    XMidYMin = 3,
    XMaxYMin = 4,
    XMinYMid = 5,
    XMidYMid = 6,
    XMaxYMid = 7,
    XMinYMax = 8,
    XMidYMax = 9,
    XMaxYMax = 10,
}

/// The `meet` or `slice` part of `preserveAspectRatio`.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum MeetOrSlice {
    /// Scale to fit inside the viewport.
    Meet = 1,
    /// Scale to cover the viewport, cropping.
    Slice = 2,
}

/// A `preserveAspectRatio` value. The default is the SVG default, `xMidYMid meet`.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct PreserveAspectRatio {
    pub align: Align,
    pub meet_or_slice: MeetOrSlice,
}

impl Default for PreserveAspectRatio {
    fn default() -> PreserveAspectRatio {
        PreserveAspectRatio { align: Align::XMidYMid, meet_or_slice: MeetOrSlice::Meet }
    }
}

impl PreserveAspectRatio {
    pub const fn new(align: Align, meet_or_slice: MeetOrSlice) -> PreserveAspectRatio {
        PreserveAspectRatio { align, meet_or_slice }
    }

    /// Fits an image's `source` rectangle into `destination` as `<image>` and `<feImage>` do: returns the updated
    /// (destination, source) pair. With `meet` the destination shrinks to the source's aspect ratio; with `slice` the
    /// source is cropped to the destination's.
    pub fn fit(&self, destination: Rect, source: Rect) -> (Rect, Rect) {
        let (mut dest, mut src) = (destination.raw(), source.raw());
        // SAFETY: both rectangles are read and written in place.
        unsafe {
            ffi::margen_gfx_preserve_aspect_ratio_transform_rect(
                self.align as u8,
                self.meet_or_slice as u8,
                &mut dest,
                &mut src,
            )
        };
        (Rect::from_raw(dest), Rect::from_raw(src))
    }

    /// The viewBox transform: maps `view_box` onto a viewport of `width` x `height` at the origin.
    pub fn view_box_transform(&self, view_box: Rect, width: f32, height: f32) -> AffineTransform {
        // SAFETY: plain values in and out.
        AffineTransform::from_raw(unsafe {
            ffi::margen_gfx_preserve_aspect_ratio_ctm(
                self.align as u8,
                self.meet_or_slice as u8,
                view_box.raw(),
                width,
                height,
            )
        })
    }
}
