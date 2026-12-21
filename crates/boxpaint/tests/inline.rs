// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Inline content: lines, inline boxes broken over lines, inline-blocks, text and its decoration lines.

mod common;

use boxpaint::{paint, BorderSide, Color, Edges, InlineFragment, PaintBox, PaintItem, PaintOptions, Point, Position, Rect, TextDecoration, TextFragment};
use common::*;

fn inline_fragment(line: u32, left_edge: bool, right_edge: bool) -> InlineFragment {
    InlineFragment { rect: Rect::new(10.0, 10.0 + 20.0 * line as f32, 80.0, 20.0), line, left_edge, right_edge }
}

#[test]
fn inline_content_is_painted_line_by_line() {
    let mut tree = tree();
    let paragraph = tree.append(tree.root(), block(WHITE));
    // A <span> with a background that starts on the first line and ends on the second, holding the text of both.
    let mut span = PaintBox::inline(vec![inline_fragment(0, true, false), inline_fragment(1, false, true)]);
    span.background = YELLOW;
    let span = tree.append(paragraph, span);
    let words = tree.append(span, PaintBox::text(vec![text_fragment(0), text_fragment(1)], BLACK, 16.0));
    let id = words.index();
    assert_eq!(painted(&tree), ["white", "yellow", &format!("text {id}.0"), "yellow", &format!("text {id}.1")]);
}

#[test]
fn an_inline_box_has_its_side_borders_only_where_it_starts_and_ends() {
    let mut tree = tree();
    let paragraph = tree.append(tree.root(), PaintBox::block(CANVAS));
    let mut span = PaintBox::inline(vec![
        InlineFragment { rect: Rect::new(100.0, 0.0, 50.0, 20.0), line: 0, left_edge: true, right_edge: false },
        InlineFragment { rect: Rect::new(0.0, 20.0, 30.0, 20.0), line: 1, left_edge: false, right_edge: true },
    ]);
    span.border = Edges::all(BorderSide::solid(2.0, RED));
    tree.append(paragraph, span);
    let rect = |x, y, width, height| PaintItem::Rect { rect: Rect::new(x, y, width, height), color: RED };
    assert_eq!(
        paint(&tree, &PaintOptions::default()),
        [
            // First line: top, bottom and left; open to the right.
            rect(100.0, 0.0, 50.0, 2.0),
            rect(100.0, 18.0, 50.0, 2.0),
            rect(100.0, 2.0, 2.0, 16.0),
            // Second line: top, right and bottom; open to the left.
            rect(0.0, 20.0, 30.0, 2.0),
            rect(28.0, 22.0, 2.0, 16.0),
            rect(0.0, 38.0, 30.0, 2.0),
        ]
    );
}

#[test]
fn an_inline_block_is_painted_as_a_whole_in_its_place_on_the_line() {
    let mut tree = tree();
    let paragraph = tree.append(tree.root(), block(WHITE));
    let before = tree.append(paragraph, text_on_line(0));
    let mut badge = PaintBox::inline_block(Rect::new(100.0, 10.0, 50.0, 20.0), 0);
    badge.background = RED;
    let badge = tree.append(paragraph, badge);
    let badge_block = tree.append(badge, block(YELLOW));
    let badge_text = tree.append(badge_block, text_on_line(0));
    let after = tree.append(paragraph, text_on_line(0));
    let next_line = tree.append(paragraph, text_on_line(1));
    assert_eq!(painted(&tree), ["white", &text(before), "red", "yellow", &text(badge_text), &text(after), &text(next_line)]);
}

#[test]
fn inline_content_between_blocks_is_painted_run_by_run() {
    let mut tree = tree();
    let container = tree.append(tree.root(), block(WHITE));
    // Text, a block, more text: the two pieces of text are in separate anonymous blocks, each with its own line 0
    // and line 1. The first block's second line is still painted before the last text's first line.
    let first = tree.append(container, PaintBox::text(vec![text_fragment(0), text_fragment(1)], BLACK, 16.0));
    let middle = tree.append(container, block(BLUE));
    let middle_text = tree.append(middle, text_on_line(0));
    let last = tree.append(container, text_on_line(0));
    let first_id = first.index();
    assert_eq!(painted(&tree), ["white", "blue", &format!("text {first_id}.0"), &format!("text {first_id}.1"), &text(middle_text), &text(last)]);
}

#[test]
fn a_positioned_inline_box_is_painted_as_a_whole_above_the_other_lines() {
    let mut tree = tree();
    let paragraph = tree.append(tree.root(), block(WHITE));
    let mut span = PaintBox::inline(vec![inline_fragment(0, true, true)]);
    span.background = YELLOW;
    span.position = Position::Relative;
    let span = tree.append(paragraph, span);
    let span_text = tree.append(span, text_on_line(0));
    let plain = tree.append(paragraph, text_on_line(0));
    assert_eq!(painted(&tree), ["white", &text(plain), "yellow", &text(span_text)]);
}

#[test]
fn text_is_drawn_from_its_baseline_in_its_colour() {
    let mut tree = tree();
    let paragraph = tree.append(tree.root(), PaintBox::block(CANVAS));
    let fragment = TextFragment { rect: Rect::new(12.5, 20.0, 60.0, 20.0), baseline: 35.6, line: 0 };
    let words = tree.append(paragraph, PaintBox::text(vec![fragment], BLUE, 16.0));
    // The baseline goes to a whole pixel, so glyphs are sharp; the start of the run is left where layout put it.
    assert_eq!(paint(&tree, &PaintOptions::default()), [PaintItem::Text { text: words, fragment: 0, origin: Point::new(12.5, 36.0), color: BLUE }]);
}

#[test]
fn runs_without_width_and_transparent_text_are_not_drawn() {
    let mut tree = tree();
    let paragraph = tree.append(tree.root(), PaintBox::block(CANVAS));
    let collapsed = TextFragment { rect: Rect::new(10.0, 10.0, 0.0, 20.0), baseline: 26.0, line: 0 };
    tree.append(paragraph, PaintBox::text(vec![collapsed], BLACK, 16.0));
    tree.append(paragraph, PaintBox::text(vec![text_fragment(0)], Color::TRANSPARENT, 16.0));
    assert_eq!(paint(&tree, &PaintOptions::default()), []);
}

#[test]
fn decoration_lines_are_drawn_under_and_over_the_text() {
    let mut tree = tree();
    let paragraph = tree.append(tree.root(), PaintBox::block(CANVAS));
    let mut link = PaintBox::inline(vec![]);
    link.text_decoration = TextDecoration { underline: true, overline: true, line_through: true, color: BLUE };
    let link = tree.append(paragraph, link);
    // 32px text: the run is 40px tall from y = 10, with its baseline at 42.
    let fragment = TextFragment { rect: Rect::new(10.0, 10.0, 100.0, 40.0), baseline: 42.0, line: 0 };
    let words = tree.append(link, PaintBox::text(vec![fragment], BLACK, 32.0));
    let line = |y: f32| PaintItem::Rect { rect: Rect::new(10.0, y, 100.0, 2.0), color: BLUE };
    assert_eq!(
        paint(&tree, &PaintOptions::default()),
        [
            // Lines are a sixteenth of the font size thick. The underline sits just below the baseline and the
            // overline at the top of the run, both under the glyphs.
            line(43.0),
            line(10.0),
            PaintItem::Text { text: words, fragment: 0, origin: Point::new(10.0, 42.0), color: BLACK },
            // The line-through is drawn over the glyphs, a third of the ascent (32px) above the baseline.
            line(30.0),
        ]
    );
}

#[test]
fn decorations_reach_all_text_inside_the_box_that_sets_them() {
    let mut tree = tree();
    let mut section = block(WHITE);
    section.text_decoration = TextDecoration { underline: true, color: RED, ..TextDecoration::default() };
    let section = tree.append(tree.root(), section);
    let paragraph = tree.append(section, PaintBox::block(CANVAS));
    let mut emphasis = PaintBox::inline(vec![]);
    emphasis.text_decoration = TextDecoration { underline: true, color: GREEN, ..TextDecoration::default() };
    let emphasis = tree.append(paragraph, emphasis);
    let words = tree.append(emphasis, text_on_line(0));
    // The outer box's line first, in its colour, then the inner one's over it.
    assert_eq!(painted(&tree), ["white", "red", "green", &text(words)]);
}

#[test]
fn decorations_do_not_pass_into_floats_positioned_boxes_and_inline_blocks() {
    let build = |make_inner: fn() -> PaintBox| {
        let mut tree = tree();
        let mut outer = PaintBox::block(CANVAS);
        outer.text_decoration = TextDecoration { underline: true, color: RED, ..TextDecoration::default() };
        let outer = tree.append(tree.root(), outer);
        let inner = tree.append(outer, make_inner());
        tree.append(inner, text_on_line(0));
        painted(&tree)
    };
    let has_underline = |words: Vec<String>| words.contains(&"red".to_string());
    assert!(has_underline(build(|| PaintBox::block(CANVAS))));
    assert!(has_underline(build(|| PaintBox::inline(vec![]))));
    assert!(!has_underline(build(|| {
        let mut float = PaintBox::block(CANVAS);
        float.float = true;
        float
    })));
    assert!(!has_underline(build(|| {
        let mut absolute = PaintBox::block(CANVAS);
        absolute.position = Position::Absolute;
        absolute
    })));
    assert!(!has_underline(build(|| PaintBox::inline_block(CANVAS, 0))));
}

#[test]
fn an_inline_block_decorates_its_own_text() {
    let mut tree = tree();
    let paragraph = tree.append(tree.root(), PaintBox::block(CANVAS));
    let mut badge = PaintBox::inline_block(Rect::new(10.0, 10.0, 80.0, 20.0), 0);
    badge.text_decoration = TextDecoration { line_through: true, color: PURPLE, ..TextDecoration::default() };
    let badge = tree.append(paragraph, badge);
    let words = tree.append(badge, text_on_line(0));
    assert_eq!(painted(&tree), [&text(words), "purple"]);
}
