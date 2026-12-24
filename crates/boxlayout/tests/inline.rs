//! Stage 3: inline layout of parsed HTML documents (CSS 2 sections 9.4.2 and 10.8, CSS Text): text wrapping into line
//! boxes, measured with the Ahem font, where every character is a square one em wide, so widths are exact. The common
//! style sheet sets the text at 10px with 10px lines.

mod common;

use common::{
    border_box, element, laid_out, laid_out_render_tree, laid_out_without_render_tree, lines, px, rect, text_fragments,
};

#[test]
fn text_wraps_at_spaces_into_lines_as_wide_as_the_block() {
    let (doc, layout) = laid_out("<div id=d style='width: 75px'>aaa bbb ccc dddddddd</div>");
    // "aaa bbb" is 70px and fits; " ccc" does not. The 80px word overflows a line of its own.
    assert_eq!(
        text_fragments(&doc, &layout, "#d"),
        vec![
            ((0.0, 0.0, 70.0, 10.0), (0, 7)),
            ((0.0, 10.0, 30.0, 10.0), (8, 11)),
            ((0.0, 20.0, 80.0, 10.0), (12, 20)),
        ]
    );
    assert_eq!(lines(&doc, &layout, "#d").len(), 3);
    assert_eq!(border_box(&doc, &layout, "#d"), (0.0, 0.0, 75.0, 30.0));
}

#[test]
fn white_space_collapses_and_trailing_space_is_not_measured() {
    let (doc, layout) = laid_out("<div id=d>  aa    bb  \n  cc  </div>");
    // One line: "aa bb cc", the runs of white space collapsed to one space and the leading and trailing ones removed.
    let fragments = text_fragments(&doc, &layout, "#d");
    let width = px(fragments.iter().map(|(r, _)| r.2).sum());
    assert_eq!(width, 80.0);
    assert_eq!(fragments.first().unwrap().0 .0, 0.0);
    assert_eq!(lines(&doc, &layout, "#d").len(), 1);
}

#[test]
fn preformatted_text_keeps_its_spaces_and_line_breaks() {
    let (doc, layout) = laid_out("<div id=d style='white-space: pre'>a  b\ncc\n</div>");
    let fragments = text_fragments(&doc, &layout, "#d");
    let on_line = |line: f32| px(fragments.iter().filter(|(r, _)| r.1 == line).map(|(r, _)| r.2).sum::<f32>());
    assert_eq!(on_line(0.0), 40.0);
    assert_eq!(on_line(10.0), 20.0);
    assert_eq!(border_box(&doc, &layout, "#d").3, 20.0);
}

#[test]
fn a_line_break_element_ends_the_line() {
    let (doc, layout) = laid_out("<div id=d>aa<br>bbb<br><br>c</div>");
    // Four lines: "aa", "bbb", an empty one, "c".
    assert_eq!(border_box(&doc, &layout, "#d").3, 40.0);
    let c = element(&doc, "#d").first_child().unwrap();
    let mut texts = Vec::new();
    let mut node = Some(c);
    while let Some(n) = node {
        if n.kind() == domtree::NodeKind::Text {
            texts.push(layout.fragments(&n).into_iter().map(|f| rect(f.rect)).collect::<Vec<_>>());
        }
        node = n.next_sibling();
    }
    assert_eq!(
        texts,
        vec![vec![(0.0, 0.0, 20.0, 10.0)], vec![(0.0, 10.0, 30.0, 10.0)], vec![(0.0, 30.0, 10.0, 10.0)]]
    );
}

#[test]
fn text_align_moves_the_content_of_each_line() {
    let (doc, layout) = laid_out(
        "<div id=c style='width: 100px; text-align: center'>aaaa</div>\
         <div id=r style='width: 100px; text-align: right'>aaaa bbbbbbb</div>",
    );
    assert_eq!(text_fragments(&doc, &layout, "#c")[0].0, (30.0, 0.0, 40.0, 10.0));
    let right = text_fragments(&doc, &layout, "#r");
    assert_eq!(right[0].0, (60.0, 10.0, 40.0, 10.0));
    assert_eq!(right[1].0, (30.0, 20.0, 70.0, 10.0));
}

#[test]
fn inline_boxes_take_their_padding_borders_and_margins_on_the_line() {
    let (doc, layout) = laid_out(
        "<div id=d>aa<span id=s style='margin-left: 3px; padding: 0 5px; border-right: 2px solid'>bb</span>cc</div>",
    );
    // "aa" (20px), then the span: 3px margin, 5px padding, "bb", 5px padding, 2px border.
    let span = layout.fragments(&element(&doc, "#s"));
    assert_eq!(span.len(), 1);
    assert_eq!((px(span[0].rect.x), px(span[0].rect.width)), (23.0, 32.0));
    let bb = text_fragments(&doc, &layout, "#s");
    assert_eq!(bb[0].0, (28.0, 0.0, 20.0, 10.0));
    // "cc" follows the span's right border.
    let cc = layout.fragments(&element(&doc, "#s").next_sibling().unwrap());
    assert_eq!(px(cc[0].rect.x), 55.0);
}

#[test]
fn an_inline_box_split_across_lines_has_a_fragment_on_each() {
    let (doc, layout) = laid_out("<div id=d style='width: 70px'>aa <span id=s>bbb ccc</span></div>");
    // "aa bbb" fits on the first line, "ccc" goes to the second.
    let span: Vec<_> = layout.fragments(&element(&doc, "#s")).into_iter().map(|f| (f.line, rect(f.rect))).collect();
    assert_eq!(span, vec![(0, (30.0, 0.0, 30.0, 10.0)), (1, (0.0, 10.0, 30.0, 10.0))]);
}

#[test]
fn larger_text_makes_taller_lines() {
    let (doc, layout) = laid_out("<div id=d>aa<span style='font-size: 20px; line-height: 20px'>bb</span></div>");
    // Both line heights share the baseline: the 10px text's baseline is 8px from its top, the 20px text's 16px. The
    // line goes from the top of the larger text (16px above the baseline) to the bottom of either (4px below it).
    assert_eq!(lines(&doc, &layout, "#d"), vec![(0.0, 0.0, 800.0, 20.0)]);
    assert_eq!(border_box(&doc, &layout, "#d").3, 20.0);
    assert_eq!(text_fragments(&doc, &layout, "#d")[0].0, (0.0, 8.0, 20.0, 10.0));
}

#[test]
fn an_inline_block_is_laid_out_as_a_block_and_placed_on_the_line() {
    let content = "<div id=d><span id=ib style='display: inline-block; width: 30px; height: 20px; margin-left: 4px'></span>bb</div>\
         <div id=e><span id=shrink style='display: inline-block; padding: 1px'>xx yyy</span>a</div>";
    let (doc, layout) = laid_out_without_render_tree(content);
    // An empty inline-block sits on the baseline with its bottom margin edge: 20px above it, the text's 2px descent below.
    assert_eq!(border_box(&doc, &layout, "#ib"), (4.0, 0.0, 30.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#d").3, 22.0);
    let bb = layout.fragments(&element(&doc, "#ib").next_sibling().unwrap());
    assert_eq!((px(bb[0].rect.x), px(bb[0].rect.y)), (34.0, 12.0));
    // An inline-block with an auto width shrinks to fit its content: "xx yyy" on one line, 60px.
    let shrink = common::geometry(&doc, &layout, "#shrink");
    assert_eq!(shrink.content_box().width, 60.0);
    assert_eq!((shrink.border_box.x, shrink.border_box.width, shrink.border_box.height), (0.0, 62.0, 12.0));

    // The baseline of an inline-block with text is that of its last line (CSS 2 10.8.1), so the "a" after it is on the same
    // baseline, 1px down for the padding. The render tree has it; layout() without one puts the baseline at the bottom edge.
    let (doc, layout) = laid_out_render_tree(content);
    assert_eq!(rect(layout.box_geometry(&element(&doc, "#ib")).unwrap().border_box), (4.0, 0.0, 30.0, 20.0));
    assert_eq!(rect(layout.box_geometry(&element(&doc, "#shrink")).unwrap().border_box), (0.0, 22.0, 62.0, 12.0));
    let a = layout.fragments(&element(&doc, "#shrink").next_sibling().unwrap());
    assert_eq!(rect(a[0].rect), (62.0, 23.0, 10.0, 10.0));
    assert_eq!(rect(layout.box_geometry(&element(&doc, "#e")).unwrap().border_box), (0.0, 22.0, 800.0, 12.0));
}

#[test]
fn anonymous_block_boxes_wrap_inline_content_next_to_blocks() {
    let (doc, layout) = laid_out("<div id=d>before<div id=block style='height: 5px'></div>after</div>");
    // The text before the block is on a line of an anonymous block, the block follows, then the text after it.
    let before = layout.fragments(&element(&doc, "#d").first_child().unwrap());
    assert_eq!(rect(before[0].rect), (0.0, 0.0, 60.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#block"), (0.0, 10.0, 800.0, 5.0));
    let after = layout.fragments(&element(&doc, "#block").next_sibling().unwrap());
    assert_eq!(rect(after[0].rect), (0.0, 15.0, 50.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#d").3, 25.0);
}

/// The width of the text of `#d`, an inline block with the given style. The same with and without a render tree (the line around
/// it is not: see the baseline of an inline-block above).
fn text_width(style: &str, content: &str) -> f32 {
    let markup = format!("<div id=d style='display: inline-block; {style}'>{content}</div>");
    let (doc, layout) = laid_out_without_render_tree(&markup);
    let width = border_box(&doc, &layout, "#d").2;
    let (doc, layout) = laid_out_render_tree(&markup);
    assert_eq!(rect(layout.box_geometry(&element(&doc, "#d")).unwrap().border_box).2, width, "{markup}");
    width
}

#[test]
fn text_autospace_adds_space_between_ideographs_and_letters() {
    // Ahem has the ideograph U+4E00, a 10px square like the letters. The space is 0.125 of its advance by default.
    for content in ["\u{4E00}A", "A\u{4E00}", "<span>\u{4E00}</span><span>A</span>"] {
        for (style, width) in [
            ("", 20.0),
            ("text-autospace: no-autospace", 20.0),
            ("text-autospace: normal", 21.25),
            ("text-autospace: ideograph-alpha", 21.25),
            ("text-autospace: ideograph-numeric", 20.0),
            ("text-autospace: normal; text-autospace-size: 0.5", 25.0),
            ("text-autospace: normal; text-autospace-size: 0", 20.0),
            ("text-autospace-size: 0.5", 20.0),
        ] {
            assert_eq!(text_width(style, content), width, "{content}: {style}");
        }
    }
    assert_eq!(text_width("text-autospace: normal", "\u{4E00}1\u{4E00}"), 32.5);
    assert_eq!(text_width("text-autospace: normal", "AA"), 20.0);
}

#[test]
fn text_combined_upright_gets_no_text_autospace() {
    let content = "\u{4E00}<span style=\"text-combine-upright: all\">11</span>\u{4E00}";
    let height = |style: &str| {
        let markup = format!("<div id=d style='writing-mode: vertical-rl; display: inline-block; {style}'>{content}</div>");
        // The "11" stands upright in one square, so the text is three squares tall. Only the render tree combines the
        // characters, and only it turns the box of a vertical block.
        let (doc, layout) = laid_out_render_tree(&markup);
        assert_eq!(rect(layout.box_geometry(&element(&doc, "#d")).unwrap().border_box), (0.0, 0.0, 10.0, 30.0), "{style}");
        let (doc, layout) = laid_out_without_render_tree(&markup);
        border_box(&doc, &layout, "#d").3
    };
    assert_eq!(height("text-autospace: normal"), height("text-autospace: no-autospace"));
}
