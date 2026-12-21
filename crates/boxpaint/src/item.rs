// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The painter's output: drawing commands, in the order they are drawn.

use crate::geometry::{Color, Point, Rect};
use crate::tree::BoxId;

/// One drawing command. A list of them, drawn in order, is the picture of the document: later items cover earlier
/// ones. Coordinates are CSS pixels from the top left corner of the canvas.
///
/// The items are few and simple on purpose, so that any drawing interface can take them: a display list recorder, a
/// rasteriser, a terminal.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum PaintItem {
    /// Fill a rectangle: a background, a straight piece of a border, a text decoration line.
    Rect { rect: Rect, color: Color },
    /// Fill a four-sided shape: a border side whose ends are cut diagonally where it meets a side of another colour.
    /// The points go around the shape.
    Quad { points: [Point; 4], color: Color },
    /// Fill the ellipse that fits in `bounds`: a dot of a dotted border.
    Ellipse { bounds: Rect, color: Color },
    /// Draw a run of text. The painter does not hold the characters or the font: `text` and `fragment` name the run
    /// (the box in the tree, and which of its [fragments](crate::TextFragment)), and the program that built the tree
    /// knows what they are.
    Text {
        text: BoxId,
        fragment: usize,
        /// Where the run starts: its left end, on the baseline.
        origin: Point,
        color: Color,
    },
    /// From here to the matching [`PopClip`](PaintItem::PopClip), draw only inside `rect`, and inside every
    /// clip that is already in force.
    PushClip { rect: Rect },
    /// End the innermost clip.
    PopClip,
    /// From here to the matching [`PopOpacity`](PaintItem::PopOpacity), draw into a separate transparent layer;
    /// at the end, blend that layer as a whole into what is below it, with `opacity` (0 to 1). No clip is in force
    /// when a group starts or ends; the items inside it carry their own clips.
    PushOpacity { opacity: f32 },
    /// End the innermost opacity group.
    PopOpacity,
}
