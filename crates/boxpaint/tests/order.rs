// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The painting order of CSS 2, Appendix E: which box is drawn on top of which.

mod common;

use boxpaint::{paint, BoxTree, Color, PaintBox, PaintItem, PaintOptions, Position, Rect};
use common::*;

#[test]
fn a_float_covers_the_background_of_a_later_block_but_not_its_text() {
    let mut tree = tree();
    let mut float = block(RED);
    float.float = true;
    tree.append(tree.root(), float);
    let paragraph = tree.append(tree.root(), block(BLUE));
    let words = tree.append(paragraph, text_on_line(0));
    // The float comes first in the document, yet the paragraph's background is under it and its text over it.
    assert_eq!(painted(&tree), ["blue", "red", &text(words)]);
}

#[test]
fn block_backgrounds_come_before_all_inline_content() {
    let mut tree = tree();
    let first = tree.append(tree.root(), block(RED));
    let first_text = tree.append(first, text_on_line(0));
    let second = tree.append(tree.root(), block(BLUE));
    let nested = tree.append(second, block(GREEN));
    let nested_text = tree.append(nested, text_on_line(0));
    assert_eq!(painted(&tree), ["red", "blue", "green", &text(first_text), &text(nested_text)]);
}

#[test]
fn positioned_boxes_are_layered_by_z_index() {
    let mut tree = tree();
    let positioned = |color: Color, z_index: Option<i32>| {
        let mut paint_box = block(color);
        paint_box.position = Position::Relative;
        paint_box.z_index = z_index;
        paint_box
    };
    tree.append(tree.root(), positioned(PURPLE, Some(2)));
    tree.append(tree.root(), positioned(GREEN, Some(1)));
    tree.append(tree.root(), positioned(YELLOW, None));
    tree.append(tree.root(), block(BLUE));
    tree.append(tree.root(), positioned(RED, Some(-1)));
    tree.append(tree.root(), positioned(WHITE, Some(0)));
    // Negative first, then the flow, then auto and zero in document order, then positive from low to high.
    assert_eq!(painted(&tree), ["red", "blue", "yellow", "white", "green", "purple"]);
}

#[test]
fn boxes_with_the_same_z_index_keep_document_order() {
    let mut tree = tree();
    for color in [RED, GREEN, BLUE] {
        let mut paint_box = block(color);
        paint_box.position = Position::Absolute;
        paint_box.z_index = Some(5);
        tree.append(tree.root(), paint_box);
    }
    assert_eq!(painted(&tree), ["red", "green", "blue"]);
}

#[test]
fn z_index_has_no_effect_on_a_box_that_is_not_positioned() {
    let mut tree = tree();
    let mut high = block(RED);
    high.z_index = Some(10);
    tree.append(tree.root(), high);
    tree.append(tree.root(), block(BLUE));
    assert_eq!(painted(&tree), ["red", "blue"]);
}

#[test]
fn only_a_stacking_context_keeps_its_positioned_descendants() {
    // A relatively positioned box holds an absolutely positioned one with a negative z-index.
    let build = |outer_z_index: Option<i32>| {
        let mut tree = tree();
        let mut outer = block(BLUE);
        outer.position = Position::Relative;
        outer.z_index = outer_z_index;
        let outer = tree.append(tree.root(), outer);
        let mut inner = block(RED);
        inner.position = Position::Absolute;
        inner.z_index = Some(-1);
        tree.append(outer, inner);
        tree
    };
    // With z-index: auto the outer box is no stacking context: the inner one goes below everything in the root's.
    assert_eq!(painted(&build(None)), ["red", "blue"]);
    // With z-index: 0 it is one, and the inner box is only below the outer box's own content, above its background.
    assert_eq!(painted(&build(Some(0))), ["blue", "red"]);
}

#[test]
fn a_float_is_painted_as_a_whole_but_its_positioned_descendants_are_not() {
    let mut tree = tree();
    let mut float = block(RED);
    float.float = true;
    let float = tree.append(tree.root(), float);
    let float_child = tree.append(float, block(YELLOW));
    let float_text = tree.append(float_child, text_on_line(0));
    let mut positioned = block(PURPLE);
    positioned.position = Position::Relative;
    tree.append(float, positioned);
    let paragraph = tree.append(tree.root(), block(BLUE));
    let paragraph_text = tree.append(paragraph, text_on_line(0));
    assert_eq!(painted(&tree), ["blue", "red", "yellow", &text(float_text), &text(paragraph_text), "purple"]);
}

#[test]
fn a_float_among_inline_content_is_painted_before_the_lines() {
    let mut tree = tree();
    let paragraph = tree.append(tree.root(), block(BLUE));
    let before = tree.append(paragraph, text_on_line(0));
    let span = tree.append(paragraph, PaintBox::inline(vec![]));
    let mut float = block(RED);
    float.float = true;
    tree.append(span, float);
    let after = tree.append(paragraph, text_on_line(0));
    assert_eq!(painted(&tree), ["blue", "red", &text(before), &text(after)]);
}

#[test]
fn a_box_that_is_not_opaque_is_a_group_painted_after_the_flow() {
    let mut tree = tree();
    let mut faded = block(RED);
    faded.opacity = 0.5;
    let faded = tree.append(tree.root(), faded);
    let faded_text = tree.append(faded, text_on_line(0));
    let paragraph = tree.append(tree.root(), block(BLUE));
    let paragraph_text = tree.append(paragraph, text_on_line(0));
    assert_eq!(painted(&tree), ["blue", &text(paragraph_text), "opacity 0.5 {", "red", &text(faded_text), "}"]);
}

#[test]
fn groups_nest() {
    let mut tree = tree();
    let mut outer = block(RED);
    outer.opacity = 0.5;
    let outer = tree.append(tree.root(), outer);
    let mut inner = block(BLUE);
    inner.opacity = 0.25;
    tree.append(outer, inner);
    assert_eq!(painted(&tree), ["opacity 0.5 {", "red", "opacity 0.25 {", "blue", "}", "}"]);
}

#[test]
fn the_root_background_covers_the_canvas() {
    let mut root = PaintBox::block(Rect::new(0.0, 0.0, 400.0, 50.0));
    root.background = YELLOW;
    let tree = BoxTree::new(CANVAS, root);
    // Once, on the whole canvas: not again on the root's own, smaller box.
    assert_eq!(paint(&tree, &PaintOptions::default()), [PaintItem::Rect { rect: CANVAS, color: YELLOW }]);
}

#[test]
fn the_body_background_covers_the_canvas_when_the_root_has_none() {
    let mut tree = BoxTree::new(CANVAS, PaintBox::block(Rect::new(0.0, 0.0, 400.0, 66.0)));
    let mut body = PaintBox::block(Rect::new(8.0, 8.0, 384.0, 50.0));
    body.background = GREEN;
    body.border = boxpaint::Edges::all(boxpaint::BorderSide::solid(1.0, RED));
    let body = tree.append(tree.root(), body);
    tree.set_body(body);
    let items = paint(&tree, &PaintOptions::default());
    assert_eq!(items[0], PaintItem::Rect { rect: CANVAS, color: GREEN });
    // The body keeps its border; its background is not painted a second time.
    assert_eq!(summary(&items), ["green", "red", "red", "red", "red"]);

    // A root with a background of its own keeps the canvas; the body then paints as any box.
    let mut root = PaintBox::block(Rect::new(0.0, 0.0, 400.0, 66.0));
    root.background = WHITE;
    let mut tree = BoxTree::new(CANVAS, root);
    let body = tree.append(tree.root(), block(GREEN));
    tree.set_body(body);
    assert_eq!(painted(&tree), ["white", "green"]);
}

#[test]
fn a_hidden_box_paints_nothing_but_its_visible_descendants_do() {
    let mut tree = tree();
    let mut hidden = block(RED);
    hidden.visible = false;
    hidden.border = boxpaint::Edges::all(boxpaint::BorderSide::solid(1.0, RED));
    let hidden = tree.append(tree.root(), hidden);
    let mut hidden_text = text_on_line(0);
    hidden_text.visible = false;
    tree.append(hidden, hidden_text);
    tree.append(hidden, block(GREEN));
    assert_eq!(painted(&tree), ["green"]);
}

#[test]
fn nothing_is_painted_for_boxes_without_area_or_colour() {
    let mut tree = tree();
    let mut empty = PaintBox::block(Rect::new(10.0, 10.0, 0.0, 50.0));
    empty.background = RED;
    tree.append(tree.root(), empty);
    tree.append(tree.root(), block(Color::TRANSPARENT));
    assert_eq!(paint(&tree, &PaintOptions::default()), []);
}

#[test]
fn edges_are_placed_on_device_pixels() {
    let mut tree = tree();
    let mut upper = PaintBox::block(Rect::new(0.25, 0.0, 100.0, 10.4));
    upper.background = RED;
    tree.append(tree.root(), upper);
    let mut lower = PaintBox::block(Rect::new(0.25, 10.4, 100.0, 10.4));
    lower.background = BLUE;
    tree.append(tree.root(), lower);

    let rects = |ratio: f32| {
        paint(&tree, &PaintOptions { device_pixel_ratio: ratio })
            .into_iter()
            .map(|item| match item {
                PaintItem::Rect { rect, .. } => rect,
                other => panic!("unexpected {other:?}"),
            })
            .collect::<Vec<_>>()
    };
    // On a 1x surface the shared edge at 10.4 goes to 10, and stays shared.
    assert_eq!(rects(1.0), [Rect::new(0.0, 0.0, 100.0, 10.0), Rect::new(0.0, 10.0, 100.0, 11.0)]);
    // On a 2x surface edges can sit on half CSS pixels.
    assert_eq!(rects(2.0), [Rect::new(0.5, 0.0, 100.0, 10.5), Rect::new(0.5, 10.5, 100.0, 10.5)]);
}
