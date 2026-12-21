// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Clipping by `overflow`: a box cuts off its descendants wherever the painting order puts them.

mod common;

use boxpaint::{paint, BorderSide, Edges, PaintBox, PaintItem, PaintOptions, Position, Rect};
use common::*;

/// A box at (10, 10) of 100 x 50 with a 2px border that clips its content.
fn clipping_box() -> PaintBox {
    let mut paint_box = block(WHITE);
    paint_box.clips_overflow = true;
    paint_box.border = Edges::all(BorderSide::solid(2.0, BLACK));
    paint_box
}

#[test]
fn content_is_clipped_to_the_padding_box() {
    let mut tree = tree();
    let clipper = tree.append(tree.root(), clipping_box());
    tree.append(clipper, block(RED));
    let items = paint(&tree, &PaintOptions::default());
    // The box's own background and border are not clipped; its child is, to the area inside the border.
    assert_eq!(summary(&items), ["white", "black", "black", "black", "black", "clip {", "red", "}"]);
    assert_eq!(items[5], PaintItem::PushClip { rect: Rect::new(12.0, 12.0, 96.0, 46.0) });
}

#[test]
fn a_clip_follows_its_content_through_the_layers() {
    let mut tree = tree();
    let clipper = tree.append(tree.root(), clipping_box());
    let child = tree.append(clipper, block(RED));
    let child_text = tree.append(child, text_on_line(0));
    let mut raised = block(YELLOW);
    raised.position = Position::Relative;
    tree.append(clipper, raised);
    let after = tree.append(tree.root(), block(BLUE));
    let after_text = tree.append(after, text_on_line(0));
    assert_eq!(
        painted(&tree),
        [
            // Block backgrounds: the clipped child between two boxes that are not clipped.
            "white", "black", "black", "black", "black", "clip {", "red", "}", "blue",
            // Inline content: the clipped text, then the text after the box.
            "clip {", &text(child_text), "}", &text(after_text),
            // The positioned child, in the layer above, still clipped.
            "clip {", "yellow", "}",
        ]
    );
}

#[test]
fn clips_nest() {
    let mut tree = tree();
    let outer = tree.append(tree.root(), clipping_box());
    let mut inner = PaintBox::block(Rect::new(20.0, 20.0, 40.0, 20.0));
    inner.clips_overflow = true;
    let inner = tree.append(outer, inner);
    tree.append(inner, block(RED));
    tree.append(outer, block(BLUE));
    let items = paint(&tree, &PaintOptions::default());
    // Both clips for the inner content; back to the outer clip alone for the outer box's second child.
    assert_eq!(summary(&items[5..]), ["clip {", "clip {", "red", "}", "blue", "}"]);
    assert_eq!(items[6], PaintItem::PushClip { rect: Rect::new(20.0, 20.0, 40.0, 20.0) });
}

#[test]
fn an_absolutely_positioned_box_is_clipped_only_through_its_containing_block() {
    let build = |clipper_position: Position| {
        let mut tree = tree();
        let mut clipper = clipping_box();
        clipper.position = clipper_position;
        let clipper = tree.append(tree.root(), clipper);
        let wrapper = tree.append(clipper, PaintBox::block(CANVAS));
        let mut absolute = block(RED);
        absolute.position = Position::Absolute;
        tree.append(wrapper, absolute);
        painted(&tree)
    };
    // The clipping box is not positioned, so it is not the containing block of the absolute box: no clip.
    assert_eq!(build(Position::Static), ["white", "black", "black", "black", "black", "red"]);
    // A positioned clipping box is its containing block, and clips it.
    assert_eq!(build(Position::Relative), ["white", "black", "black", "black", "black", "clip {", "red", "}"]);
}

#[test]
fn a_fixed_box_is_never_clipped() {
    let mut tree = tree();
    let mut clipper = clipping_box();
    clipper.position = Position::Relative;
    let clipper = tree.append(tree.root(), clipper);
    let mut fixed = block(RED);
    fixed.position = Position::Fixed;
    tree.append(clipper, fixed);
    assert_eq!(painted(&tree), ["white", "black", "black", "black", "black", "red"]);
}

#[test]
fn a_clip_that_holds_nothing_leaves_no_items() {
    let mut tree = tree();
    let clipper = tree.append(tree.root(), clipping_box());
    // A child with a border of no style: it looks as if it might paint, but it does not.
    let mut child = PaintBox::block(Rect::new(20.0, 20.0, 10.0, 10.0));
    child.border = Edges::all(BorderSide::new(3.0, boxpaint::BorderStyle::None, RED));
    tree.append(clipper, child);
    assert_eq!(painted(&tree), ["white", "black", "black", "black", "black"]);
}

#[test]
fn no_clip_is_open_across_the_edge_of_an_opacity_group() {
    let mut tree = tree();
    let clipper = tree.append(tree.root(), clipping_box());
    tree.append(clipper, block(BLUE));
    let mut faded = block(RED);
    faded.opacity = 0.5;
    let faded = tree.append(clipper, faded);
    tree.append(faded, block(YELLOW));
    assert_eq!(
        painted(&tree),
        [
            "white", "black", "black", "black", "black",
            "clip {", "blue", "}",
            // The group starts with no clip open, and clips its content itself.
            "opacity 0.5 {", "clip {", "red", "yellow", "}", "}",
        ]
    );
}
