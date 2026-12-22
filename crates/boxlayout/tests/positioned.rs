//! Positioned boxes (CSS 2 sections 9.3, 9.6 and 10.3.7 and 10.6.4; CSS Positioned Layout 3): absolutely positioned
//! boxes placed against their containing block, fixed positioned boxes against the viewport, and the static position
//! of a box whose insets are `auto`.

mod common;

use common::{border_box, geometry, laid_out};

#[test]
fn an_absolutely_positioned_box_is_placed_against_the_padding_box_of_its_positioned_ancestor() {
    let (doc, layout) = laid_out(
        "<div id=cb style='position: relative; margin: 10px; border: 5px solid; padding: 20px; height: 100px'>\
           <div id=abs style='position: absolute; top: 7px; left: 3px; width: 50px; height: 40px'></div>\
         </div>",
    );
    // The containing block is the padding box of #cb: its border box starts at (10, 10), its padding box 5px inside.
    assert_eq!(border_box(&doc, &layout, "#cb"), (10.0, 10.0, 780.0, 150.0));
    assert_eq!(border_box(&doc, &layout, "#abs"), (18.0, 22.0, 50.0, 40.0));
}

#[test]
fn right_and_bottom_insets_place_the_box_from_the_far_edges() {
    let (doc, layout) = laid_out(
        "<div style='position: relative; width: 400px; height: 300px'>\
           <div id=abs style='position: absolute; right: 10px; bottom: 20px; width: 50px; height: 40px'></div>\
         </div>",
    );
    assert_eq!(border_box(&doc, &layout, "#abs"), (340.0, 240.0, 50.0, 40.0));
}

#[test]
fn opposite_insets_with_an_auto_size_stretch_the_box() {
    let (doc, layout) = laid_out(
        "<div style='position: relative; width: 400px; height: 300px'>\
           <div id=abs style='position: absolute; inset: 10px 20px 30px 40px; padding: 5px'></div>\
         </div>",
    );
    // 400 - 20 - 40 wide and 300 - 10 - 30 tall, padding included.
    assert_eq!(border_box(&doc, &layout, "#abs"), (40.0, 10.0, 340.0, 260.0));
}

#[test]
fn auto_margins_center_a_box_between_its_insets() {
    let (doc, layout) = laid_out(
        "<div style='position: relative; width: 400px; height: 300px'>\
           <div id=abs style='position: absolute; inset: 0; margin: auto; width: 100px; height: 50px'></div>\
         </div>",
    );
    assert_eq!(border_box(&doc, &layout, "#abs"), (150.0, 125.0, 100.0, 50.0));
    let abs = geometry(&doc, &layout, "#abs");
    assert_eq!((abs.margin.left, abs.margin.top), (150.0, 125.0));
}

#[test]
fn an_auto_width_shrinks_to_fit_the_content() {
    let (doc, layout) = laid_out(
        "<div style='position: relative; width: 400px; height: 300px'>\
           <div id=abs style='position: absolute; top: 0; left: 0'>abc de</div>\
         </div>",
    );
    // The widest line its content can have: six Ahem characters at 10px.
    assert_eq!(border_box(&doc, &layout, "#abs"), (0.0, 0.0, 60.0, 10.0));
}

#[test]
fn percentage_insets_and_sizes_resolve_against_the_containing_block() {
    let (doc, layout) = laid_out(
        "<div style='position: relative; width: 400px; height: 200px'>\
           <div id=abs style='position: absolute; top: 10%; left: 25%; width: 50%; height: 50%'></div>\
         </div>",
    );
    assert_eq!(border_box(&doc, &layout, "#abs"), (100.0, 20.0, 200.0, 100.0));
}

#[test]
fn with_auto_insets_a_box_stays_at_its_static_position() {
    let (doc, layout) = laid_out(
        "<div style='position: relative'>\
           <div style='height: 30px'></div>\
           <div id=abs style='position: absolute; margin-left: 15px; width: 20px; height: 20px'></div>\
           <div id=after style='height: 10px'></div>\
         </div>",
    );
    // Where it would have been in the flow, and it takes no space there.
    assert_eq!(border_box(&doc, &layout, "#abs"), (15.0, 30.0, 20.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#after").1, 30.0);
}

#[test]
fn without_a_positioned_ancestor_the_containing_block_is_the_initial_containing_block() {
    let (doc, layout) = laid_out(
        "<div style='margin: 50px'><div id=abs style='position: absolute; bottom: 0; right: 0; width: 10px; height: 10px'></div></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#abs"), (790.0, 590.0, 10.0, 10.0));
}

#[test]
fn a_fixed_positioned_box_is_placed_against_the_viewport() {
    let (doc, layout) = laid_out(
        "<div style='position: relative; margin: 40px; height: 100px'>\
           <div id=fixed style='position: fixed; top: 5px; right: 5px; width: 30px; height: 20px'></div>\
           <div id=abs style='position: absolute; top: 5px; right: 5px; width: 30px; height: 20px'></div>\
         </div>",
    );
    // The fixed box ignores its positioned ancestor; the absolute one does not.
    assert_eq!(border_box(&doc, &layout, "#fixed"), (765.0, 5.0, 30.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#abs"), (725.0, 45.0, 30.0, 20.0));
}

#[test]
fn a_transformed_ancestor_contains_fixed_positioned_descendants() {
    let (doc, layout) = laid_out(
        "<div style='margin: 40px; height: 100px; transform: translateX(0)'>\
           <div id=fixed style='position: fixed; top: 5px; left: 5px; width: 30px; height: 20px'></div>\
         </div>",
    );
    assert_eq!(border_box(&doc, &layout, "#fixed"), (45.0, 45.0, 30.0, 20.0));
}

#[test]
fn nested_positioned_boxes_are_placed_against_their_own_containing_blocks() {
    let (doc, layout) = laid_out(
        "<div id=outer style='position: absolute; top: 100px; left: 100px; width: 300px; height: 200px; border: 10px solid'>\
           <div id=inner style='position: absolute; top: 20px; left: 30px; width: 50px; height: 50px'>\
             <div id=innermost style='position: absolute; bottom: 0; right: 0; width: 10px; height: 10px'></div>\
           </div>\
         </div>",
    );
    assert_eq!(border_box(&doc, &layout, "#outer"), (100.0, 100.0, 320.0, 220.0));
    assert_eq!(border_box(&doc, &layout, "#inner"), (140.0, 130.0, 50.0, 50.0));
    assert_eq!(border_box(&doc, &layout, "#innermost"), (180.0, 170.0, 10.0, 10.0));
}
