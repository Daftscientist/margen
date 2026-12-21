// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Shared by the tests: short names for colours and boxes, and a one-word summary of each paint item, so that a test
//! can state the order things are painted in as a list of words.

#![allow(dead_code)]

use boxpaint::{paint, BoxId, BoxTree, Color, PaintBox, PaintItem, PaintOptions, Rect, TextFragment};

pub const WHITE: Color = Color::WHITE;
pub const RED: Color = Color::rgb(255, 0, 0);
pub const GREEN: Color = Color::rgb(0, 128, 0);
pub const BLUE: Color = Color::rgb(0, 0, 255);
pub const YELLOW: Color = Color::rgb(255, 255, 0);
pub const PURPLE: Color = Color::rgb(128, 0, 128);
pub const BLACK: Color = Color::BLACK;

pub const CANVAS: Rect = Rect::new(0.0, 0.0, 400.0, 300.0);

fn color_name(color: Color) -> &'static str {
    match color {
        WHITE => "white",
        RED => "red",
        GREEN => "green",
        BLUE => "blue",
        YELLOW => "yellow",
        PURPLE => "purple",
        BLACK => "black",
        _ => "other",
    }
}

/// A tree whose root covers the canvas and paints nothing.
pub fn tree() -> BoxTree {
    BoxTree::new(CANVAS, PaintBox::block(CANVAS))
}

/// A block with a background colour, somewhere on the canvas. Where exactly does not matter to the paint order.
pub fn block(background: Color) -> PaintBox {
    let mut paint_box = PaintBox::block(Rect::new(10.0, 10.0, 100.0, 50.0));
    paint_box.background = background;
    paint_box
}

/// One run of black text on line `line`.
pub fn text_on_line(line: u32) -> PaintBox {
    PaintBox::text(vec![text_fragment(line)], BLACK, 16.0)
}

/// A run of 16px text on line `line`: 20px lines, the baseline 16px below the top of the run.
pub fn text_fragment(line: u32) -> TextFragment {
    let top = 10.0 + 20.0 * line as f32;
    TextFragment { rect: Rect::new(10.0, top, 80.0, 20.0), baseline: top + 16.0, line }
}

/// What each item paints, in order: the colour of a filled shape, `text` and the index of the text's box, and
/// brackets for clips and opacity groups.
pub fn summary(items: &[PaintItem]) -> Vec<String> {
    items
        .iter()
        .map(|item| match item {
            PaintItem::Rect { color, .. } | PaintItem::Quad { color, .. } | PaintItem::Ellipse { color, .. } => color_name(*color).to_string(),
            PaintItem::Text { text, fragment, .. } => format!("text {}.{fragment}", text.index()),
            PaintItem::PushClip { .. } => "clip {".to_string(),
            PaintItem::PopClip => "}".to_string(),
            PaintItem::PushOpacity { opacity } => format!("opacity {opacity} {{"),
            PaintItem::PopOpacity => "}".to_string(),
        })
        .collect()
}

/// Paints `tree` at one device pixel per CSS pixel and summarises the items.
pub fn painted(tree: &BoxTree) -> Vec<String> {
    summary(&paint(tree, &PaintOptions::default()))
}

/// The summary word of the text box `id`'s first run.
pub fn text(id: BoxId) -> String {
    format!("text {}.0", id.index())
}
