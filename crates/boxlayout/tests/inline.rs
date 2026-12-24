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

/// How much wider `content` is on one line than `without_break`; a space of the 10px Ahem font is 10px wide.
fn difference(content: &str, without_break: &str) -> f32 {
    px(text_width("", content) - text_width("", without_break))
}

#[test]
fn a_line_feed_between_east_asian_characters_is_removed() {
    // https://drafts.csswg.org/css-text-4/#line-break-transform
    assert_eq!(difference("水\n火", "水火"), 0.0);
    assert_eq!(difference("水 \n\t 火", "水火"), 0.0);
    assert_eq!(difference("<span>水</span>\n<span>火</span>", "水火"), 0.0);
    // A zero width space on either side does the same for any script.
    assert_eq!(difference("a\u{200b}\nb", "a\u{200b}b"), 0.0);
    assert_eq!(difference("a\n\u{200b}b", "a\u{200b}b"), 0.0);
}

#[test]
fn a_line_feed_next_to_letters_or_hangul_becomes_a_space() {
    assert_eq!(difference("a\nb", "ab"), 10.0);
    assert_eq!(difference("水\nb", "水b"), 10.0);
    assert_eq!(difference("언\n문", "언문"), 10.0);
    // Spaces alone are never removed.
    assert_eq!(difference("水 火", "水火"), 10.0);
}

#[test]
fn an_ideographic_space_hangs_at_the_end_of_a_line() {
    // https://drafts.csswg.org/css-text-4/#white-space-phase-2
    let (doc, layout) = laid_out("<div id=d style='width: 20px'>aa\u{3000}\u{3000}bb</div>");
    assert_eq!(lines(&doc, &layout, "#d").len(), 2);
    assert_eq!(border_box(&doc, &layout, "#d").3, 20.0);
    // It is not measured for the width of the content or the alignment of the line.
    assert_eq!(text_width("", "aa\u{3000}"), 20.0);
    assert_eq!(text_width("width: min-content", "\u{3000}"), 0.0);
    let (doc, layout) = laid_out("<div id=d style='width: 40px; text-align: right'>aa\u{3000}</div>");
    assert_eq!(text_fragments(&doc, &layout, "#d")[0].0 .0, 20.0);
    // In the middle of a line it is a character like any other.
    assert_eq!(text_width("", "a\u{3000}b"), 30.0);
}

#[test]
fn an_ideographic_space_wraps_with_break_spaces() {
    let (doc, layout) = laid_out("<div id=d style='width: 20px; white-space: break-spaces'>aa\u{3000}\u{3000}bb</div>");
    // There is a soft wrap opportunity after each of them, not before the first: "aa" with a space that overflows, the other one, "bb".
    assert_eq!(border_box(&doc, &layout, "#d").3, 30.0);
}

#[test]
fn preserved_spaces_at_the_end_of_the_last_line_hang_as_far_as_they_do_not_fit() {
    let left = |width: u32| {
        let (doc, layout) =
            laid_out(&format!("<div id=d style='width: {width}px; text-align: right; white-space: pre-wrap'>aa   </div>"));
        text_fragments(&doc, &layout, "#d")[0].0 .0
    };
    assert_eq!(left(80), 30.0);
    assert_eq!(left(50), 0.0);
    assert_eq!(left(30), 0.0);
}

/// The character ranges of the lines `content` wraps into.
fn wrapped(style: &str, content: &str) -> Vec<(u32, u32)> {
    let (doc, layout) = laid_out(&format!("<div id=d style='{style}'>{content}</div>"));
    text_fragments(&doc, &layout, "#d").into_iter().map(|(_, range)| range).collect()
}

#[test]
fn keep_all_takes_away_the_breaks_between_letters_only() {
    // https://drafts.csswg.org/css-text-4/#valdef-word-break-keep-all
    let keep_all = |content| wrapped("width: 1px; word-break: keep-all", content);
    assert_eq!(keep_all("水火水火"), vec![(0, 4)]);
    assert_eq!(keep_all("水火、水火"), vec![(0, 3), (3, 5)]);
    assert_eq!(keep_all("水（火）水"), vec![(0, 5)]);
    assert_eq!(keep_all("ab-cd"), vec![(0, 3), (3, 5)]);
}

#[test]
fn break_all_leaves_the_rules_for_punctuation_alone() {
    let break_all = |content| wrapped("width: 30px; word-break: break-all", content);
    assert_eq!(break_all("aabb"), vec![(0, 3), (3, 4)]);
    // No break after an opening bracket, although "aa(" fits the line, nor after a prefix like the backslash.
    assert!(break_all("aa(bb").iter().all(|&(_, end)| end != 3));
    assert_eq!(break_all("aa\\bb"), vec![(0, 2), (2, 5)]);
}

#[test]
fn a_line_separator_ends_the_line_whatever_white_space_says() {
    let (doc, layout) = laid_out("<div id=d>a\u{2028}b</div>");
    assert_eq!(border_box(&doc, &layout, "#d").3, 20.0);
}

#[test]
fn justified_text_keeps_its_tab_stops() {
    // https://drafts.csswg.org/css-text-4/#text-align-property
    let (doc, layout) = laid_out(
        "<div id=d style='width: 100px; white-space: pre-wrap; tab-size: 4; text-align: justify; text-align-last: justify'>a b\tc d</div>",
    );
    let fragments = text_fragments(&doc, &layout, "#d");
    assert!(fragments.iter().any(|(r, _)| px(r.0) == 40.0), "{fragments:?}");
    let right = fragments.iter().map(|(r, _)| px(r.0 + r.2)).fold(0.0, f32::max);
    assert_eq!(right, 100.0);
}

#[test]
fn a_space_inside_unbreakable_content_does_not_make_it_fit() {
    // "aa " and "b c" are 60px together. Only the space between them can go away at the end of the line, the one in "b c" stays.
    let height = |width: u32| {
        let (doc, layout) =
            laid_out(&format!("<div id=d style='width: {width}px'>aa <span style='white-space: nowrap'>b c</span></div>"));
        border_box(&doc, &layout, "#d").3
    };
    assert_eq!(height(60), 10.0);
    assert_eq!(height(55), 20.0);
}

#[test]
fn the_same_text_hangs_its_spaces_whatever_style_it_had_before() {
    // Where a text can break is remembered for other boxes with the same text. In the "pre" box no space hangs, in the second one they do.
    let text = "aa\u{3000}\u{3000}bb\u{3000}cc dd";
    let first_line_left = |before: &str| {
        let (doc, layout) =
            laid_out(&format!("{before}<div id=d style='width: 40px; text-align: right; white-space: pre-wrap'>{text}</div>"));
        text_fragments(&doc, &layout, "#d")[0].0 .0
    };
    assert_eq!(first_line_left(&format!("<div style='white-space: pre'>{text}</div>")), 20.0);
    assert_eq!(first_line_left(""), 20.0);
}

#[test]
fn a_long_text_with_space_separators_and_no_break_is_laid_out_in_linear_time() {
    // U+202F is a space that does not break. The text may not be searched to its end for every one of them, which takes many minutes here.
    let height = |style: &str| {
        let start = std::time::Instant::now();
        let text = "a\u{202f}".repeat(100_000);
        let (doc, layout) = laid_out_render_tree(&format!("<div id=d style='width: 100px; {style}'>{text}</div>"));
        assert!(start.elapsed().as_secs() < 60, "{style}: {:?}", start.elapsed());
        border_box(&doc, &layout, "#d").3
    };
    assert_eq!(height(""), 10.0);
    // Not even one line for every ten letters: the spaces take room too.
    assert!(height("overflow-wrap: anywhere") > 100_000.0);
}
