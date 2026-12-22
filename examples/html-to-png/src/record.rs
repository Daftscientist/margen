// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! From the painter's items to drawing calls.
//!
//! `boxpaint` produces a short list of plain drawing commands. This module makes each one a call on a
//! `paintlist::GraphicsContext`: a recorder (which turns the calls into a display list) or a surface (which turns
//! them into pixels) alike.

use boxpaint::{PaintItem, Point, Rect};
use paintlist::{GraphicsContext, Path, TextPainting};

use crate::scene::Scene;
use crate::Error;

fn point(point: Point) -> gfxtypes::Point {
    gfxtypes::Point::new(point.x, point.y)
}

fn rect(rect: Rect) -> gfxtypes::Rect {
    gfxtypes::Rect::new(rect.x, rect.y, rect.width, rect.height)
}

/// Draws `items`, the painted form of `scene`, into `context`.
pub fn draw(items: &[PaintItem], scene: &Scene, context: &mut dyn GraphicsContext) -> Result<(), Error> {
    for item in items {
        match *item {
            PaintItem::Rect { rect: area, color } => context.fill_rect_with_color(rect(area), color.to_array()),
            PaintItem::Quad { points, color } => {
                let mut path = Path::new();
                path.move_to(point(points[0]));
                for corner in &points[1..] {
                    path.line_to(point(*corner));
                }
                path.close();
                context.set_fill_color(color.to_array());
                context.fill_path(&path);
            }
            PaintItem::Ellipse { bounds, color } => {
                let mut path = Path::new();
                path.add_ellipse_in_rect(rect(bounds));
                context.set_fill_color(color.to_array());
                context.fill_path(&path);
            }
            PaintItem::Text { text, fragment, origin, color } => {
                // The painter names the run; the scene has its characters and the font layout measured them in.
                // paintlist shapes the run into glyphs with the font and draws them (the engine's `FontCascade::drawText`).
                if let Some((font, run)) = scene.text_run(text, fragment) {
                    context.set_fill_color(color.to_array());
                    font.draw_text(context, &run.text, run.right_to_left, point(origin));
                }
            }
            // A clip lasts until the state it was set in is restored.
            PaintItem::PushClip { rect: area } => {
                context.save();
                context.clip_rect(rect(area));
            }
            PaintItem::PopClip => {
                context.restore();
            }
            // A group needs a transparency layer (the engine's `GraphicsContext::beginTransparencyLayer`), which
            // paintlist's Rust interface does not offer yet. Drawing the content without the group would be wrong
            // wherever boxes in it overlap, so the document is refused instead.
            PaintItem::PushOpacity { .. } | PaintItem::PopOpacity => {
                return Err(Error::NotSupported("`opacity` below 1 (paintlist's Rust interface has no transparency layers yet)".to_string()));
            }
        }
    }
    Ok(())
}
