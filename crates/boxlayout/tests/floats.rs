//! Stage 3: floats (CSS 2 section 9.5): placement against the edges of the containing block and against other floats,
//! lines of text shortened beside them, clearance, and block formatting context roots that contain them. Text is Ahem
//! at 10px with 10px lines, so every character is a 10px square.

mod common;

use common::{border_box, element, laid_out, rect, text_fragments};

#[test]
fn floats_go_to_the_left_and_right_edges_and_next_to_each_other() {
    let (doc, layout) = laid_out(
        "<style>.f { width: 50px; height: 20px }</style><div id=c style='width: 300px'>\
         <div id=l1 class=f style='float: left'></div><div id=l2 class=f style='float: left; margin-left: 5px'></div>\
         <div id=r1 class=f style='float: right'></div><div id=r2 class=f style='float: right; width: 20px'></div></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#l1"), (0.0, 0.0, 50.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#l2"), (55.0, 0.0, 50.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#r1"), (250.0, 0.0, 50.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#r2"), (230.0, 0.0, 20.0, 20.0));
    // Floats are out of the flow: a container of floats only is empty.
    assert_eq!(border_box(&doc, &layout, "#c").3, 0.0);
}

#[test]
fn a_float_that_does_not_fit_beside_others_moves_down() {
    let (doc, layout) = laid_out(
        "<div style='width: 100px'><div id=a style='float: left; width: 60px; height: 20px'></div>\
         <div id=b style='float: left; width: 60px; height: 10px'></div></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 20.0, 60.0, 10.0));
}

#[test]
fn lines_beside_a_float_are_shortened() {
    let (doc, layout) = laid_out(
        "<div id=d style='width: 100px'><div id=f style='float: left; width: 30px; height: 25px; margin-right: 10px'></div>\
         aaaa bbbb cccc dddd</div>",
    );
    assert_eq!(border_box(&doc, &layout, "#f"), (0.0, 0.0, 30.0, 25.0));
    let text = element(&doc, "#f").next_sibling().unwrap();
    let fragments: Vec<_> = layout.fragments(&text).into_iter().map(|f| rect(f.rect)).collect();
    // The float's margin box is 40px wide and 25px tall: the first three lines start at 40px and have 60px of room
    // ("aaaa" fits, "aaaa bbbb" does not); the fourth is below the float and has the full 100px.
    assert_eq!(
        fragments,
        vec![(40.0, 0.0, 40.0, 10.0), (40.0, 10.0, 40.0, 10.0), (40.0, 20.0, 40.0, 10.0), (0.0, 30.0, 40.0, 10.0)]
    );
    assert_eq!(border_box(&doc, &layout, "#d").3, 40.0);
}

#[test]
fn a_float_in_the_text_is_placed_on_the_current_line() {
    let (doc, layout) = laid_out(
        "<div id=d style='width: 100px'>aaa <span id=f style='float: right; width: 20px; height: 20px'></span>bbb ccc dd</div>",
    );
    // The float goes to the right edge of the first line; that line and the next are 80px wide.
    assert_eq!(border_box(&doc, &layout, "#f"), (80.0, 0.0, 20.0, 20.0));
    let lines: Vec<_> = layout.lines(&element(&doc, "#d")).into_iter().map(|l| (l.y, l.height)).collect();
    assert_eq!(lines.len(), 2);
    // The space before the float is measured: the text after the float continues the line.
    let texts = text_fragments(&doc, &layout, "#d");
    assert_eq!(texts[0].0, (0.0, 0.0, 40.0, 10.0));
}

#[test]
fn clearance_moves_a_block_below_floats() {
    let (doc, layout) = laid_out(
        "<div id=l style='float: left; width: 10px; height: 30px'></div>\
         <div id=r style='float: right; width: 10px; height: 50px'></div>\
         <div id=cl style='clear: left; height: 5px'></div><div id=cb style='clear: both; height: 5px'></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#cl"), (0.0, 30.0, 800.0, 5.0));
    assert_eq!(border_box(&doc, &layout, "#cb"), (0.0, 50.0, 800.0, 5.0));
}

#[test]
fn a_block_formatting_context_root_contains_its_floats() {
    let (doc, layout) = laid_out(
        "<div id=open><div style='float: left; width: 10px; height: 30px'></div></div>\
         <div id=root style='overflow: hidden'><div style='float: left; width: 10px; height: 30px'></div></div>\
         <div id=flow-root style='display: flow-root'><div style='float: left; width: 10px; height: 40px'></div>aa</div>",
    );
    // A float does not make its parent taller, unless the parent establishes a block formatting context.
    assert_eq!(border_box(&doc, &layout, "#open").3, 0.0);
    // A block formatting context root does not overlap the floats around it either: it goes beside the first float.
    assert_eq!(border_box(&doc, &layout, "#root"), (10.0, 0.0, 790.0, 30.0));
    assert_eq!(border_box(&doc, &layout, "#flow-root"), (0.0, 30.0, 800.0, 40.0));
    // The text of the flow-root goes beside its own float.
    let text = element(&doc, "#flow-root").first_child().unwrap().next_sibling().unwrap();
    assert_eq!(rect(layout.fragments(&text)[0].rect), (10.0, 30.0, 20.0, 10.0));
}

#[test]
fn a_float_with_an_auto_width_shrinks_to_fit_its_content() {
    let (doc, layout) = laid_out(
        "<div style='width: 200px; display: flow-root'><div id=short style='float: left; padding: 0 3px'>aa bbb</div></div>\
         <div style='width: 50px; display: flow-root'><div id=long style='float: left; border-left: 5px solid'>aa bbb cc</div></div>",
    );
    // (Each container is a block formatting context root, so the floats of one do not narrow the other.)
    // Its preferred width, the text on one line.
    let short = common::geometry(&doc, &layout, "#short");
    assert_eq!((short.content_box().width, short.border_box.width, short.border_box.height), (60.0, 66.0, 10.0));
    // No wider than the containing block leaves after its border: lines broken to 45px ("aa", "bbb", "cc"), but no
    // narrower than its longest word.
    let long = common::geometry(&doc, &layout, "#long");
    assert_eq!((long.content_box().width, long.border_box.height), (45.0, 30.0));
}

#[test]
fn floats_from_an_earlier_block_shorten_the_lines_of_a_later_one() {
    let (doc, layout) = laid_out(
        "<div id=f style='float: left; width: 20px; height: 15px'></div>\
         <p id=p style='margin: 0; width: 100px'>aaa bbb ccc</p>",
    );
    // The paragraph's box starts at the left edge, under the float; its two lines, both beside the float, start after
    // it and have 80px of room.
    assert_eq!(border_box(&doc, &layout, "#p"), (0.0, 0.0, 100.0, 20.0));
    let fragments: Vec<_> = text_fragments(&doc, &layout, "#p").into_iter().map(|(r, _)| r).collect();
    assert_eq!(fragments, vec![(20.0, 0.0, 70.0, 10.0), (20.0, 10.0, 30.0, 10.0)]);
}
