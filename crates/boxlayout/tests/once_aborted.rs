// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! Boxes that once ended the program in `boxlayout::layout()`, with the geometry they have now. Each is also compared with the layout of
//! the render tree. The documents of any_document.rs look for more of them.

mod common;

use common::{border_box, element, laid_out};

#[test]
fn a_block_in_the_flow_is_as_wide_as_its_content_asks() {
    let (doc, layout) = laid_out(
        "<div style='width: 40px'>\
           <div id=min style='width: min-content'>xx xxx</div>\
           <div id=max style='width: max-content'>xx xxx</div>\
           <div id=fit style='width: fit-content'>xx xxx</div>\
           <div id=at-least style='width: 5px; min-width: min-content'><p style='margin: 0 0 0 10px'>xx xxx</p></div>\
           <div id=at-most style='max-width: max-content'>x</div>\
           <div id=empty style='width: max-content; height: 5px'></div>\
           <div id=floats style='width: max-content; height: 5px'><b style='float: left; width: 15px'></b><b style='float: left; width: 20px'></b></div>\
         </div>",
    );
    let width = |id: &str| border_box(&doc, &layout, id).2;
    assert_eq!((width("#min"), width("#max"), width("#fit")), (30.0, 60.0, 40.0));
    assert_eq!((width("#at-least"), width("#at-most"), width("#empty"), width("#floats")), (40.0, 10.0, 0.0, 35.0));
}

#[test]
fn margins_and_floats_around_a_block_as_wide_as_its_content() {
    let (doc, layout) = laid_out(
        "<div style='width: 200px'><b style='float: left; width: 30px; height: 30px'></b>\
           <div id=a style='width: min-content; margin: 0 auto'>xxx xx</div>\
           <div id=b style='width: max-content; padding: 0 5%; border: 1px solid'>xx</div></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#a"), (85.0, 0.0, 30.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 20.0, 42.0, 12.0));
}

#[test]
fn paint_containment_holds_the_boxes_out_of_the_flow() {
    let (doc, layout) = laid_out(
        "<div style='height: 7px'></div><div id=c style='contain: paint; width: 100px; height: 50px; margin-top: 20px'>\
           <div id=a style='position: absolute; right: 0; bottom: 0; width: 10px; height: 10px'></div>\
           <div id=f style='position: fixed; left: 5px; top: 5px; width: 10px; height: 10px'></div></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 27.0, 100.0, 50.0));
    assert_eq!(border_box(&doc, &layout, "#a"), (90.0, 67.0, 10.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#f"), (5.0, 32.0, 10.0, 10.0));
}

#[test]
fn boxes_out_of_the_flow_of_an_inline_block_a_float_and_a_cell() {
    let (doc, layout) = laid_out(
        "<style>i { position: absolute; width: 5px; height: 5px }</style>\
         <div style='position: relative; height: 30px'><span style='display: inline-block; width: 50px; height: 20px; position: relative'><i id=a style='right: 0; top: 3px'></i></span></div>\
         <div style='height: 30px'>x<b style='float: right; width: 40px; height: 20px; position: relative'><i id=b style='left: 0; bottom: 0'></i></b></div>\
         <table style='border-spacing: 0'><tr><td style='position: relative; width: 60px; height: 20px; padding: 0'><i id=c style='right: 0; bottom: 0'></i></td></tr></table>",
    );
    assert_eq!(border_box(&doc, &layout, "#a"), (45.0, 3.0, 5.0, 5.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (760.0, 45.0, 5.0, 5.0));
    assert_eq!(border_box(&doc, &layout, "#c"), (55.0, 75.0, 5.0, 5.0));
}

#[test]
fn a_box_out_of_the_flow_inside_an_inline_box_that_contains_it() {
    let (doc, layout) = laid_out(
        "<div style='padding: 20px'>xx<span style='position: relative'>x<span style='display: inline-block; width: 40px; height: 10px'>\
         <i id=a style='position: absolute; width: 5px; height: 5px'></i></span></span></div>",
    );
    // Where it would be in the flow: at the start of the inline-block.
    assert_eq!(border_box(&doc, &layout, "#a"), (50.0, 20.0, 5.0, 5.0));
}

#[test]
fn a_replaced_box_out_of_the_flow_that_hangs_on_its_bottom() {
    let (doc, layout) = laid_out(
        "<div style='position: relative; height: 100px'><img id=a src=x style='position: absolute; bottom: 10px; margin: auto 0; width: 20px; height: 30px'>\
         <img id=b src=x style='position: absolute; bottom: 10px; margin-bottom: 5px; width: 20px; height: 30px'></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#a"), (0.0, 60.0, 20.0, 30.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 55.0, 20.0, 30.0));
}

#[test]
fn a_collapsed_table_with_places_that_no_cell_starts_in() {
    let (doc, layout) = laid_out(
        "<style>table { border-collapse: collapse } td { border: 2px solid; padding: 0; width: 20px; height: 10px }</style>\
         <table id=t><tr><td id=a rowspan=2><td id=b></tr><tr><td id=c></tr><tr><td id=d></tr></table>",
    );
    // The last row has no second cell: the anonymous one there has no border.
    assert_eq!(border_box(&doc, &layout, "#t"), (0.0, 0.0, 46.0, 38.0));
    assert_eq!(border_box(&doc, &layout, "#d"), (0.0, 24.0, 24.0, 14.0));
    assert!(layout.box_geometry(&element(&doc, "#c")).is_some());
}

#[test]
fn a_row_that_the_cells_above_cover() {
    let (doc, layout) = laid_out(
        "<style>table { border-spacing: 0 } td { padding: 0 }</style>\
         <table id=t><tr><td id=a rowspan=2 style='width: 10px; height: 40px'><td rowspan=2 style='width: 10px'></tr><tr id=covered></tr><tr><td id=b style='height: 10px'></tr></table>",
    );
    assert_eq!(border_box(&doc, &layout, "#t"), (0.0, 0.0, 20.0, 50.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 40.0, 10.0, 10.0));
}

#[test]
fn the_root_element_holds_floats_alone() {
    let (doc, layout) = laid_out("<style>html, body { float: left }</style><p style='float: left; margin: 0'>xx</p>");
    assert_eq!(border_box(&doc, &layout, "p"), (0.0, 0.0, 20.0, 10.0));
}

#[test]
fn tables_and_inline_blocks_nested_deep_take_no_time() {
    // Each level was laid out, or measured, twice for every time its container was.
    let table = format!("{}x{}", "<table><tr><td>".repeat(40), "</table>".repeat(40));
    let inline = format!("{}x{}", "<span style='display: inline-block'>".repeat(60), "</span>".repeat(60));
    for markup in [table, inline] {
        let doc = common::ahem_document(&markup);
        assert!(boxlayout::layout(&doc).is_ok());
    }
}

#[test]
fn too_many_boxes_inside_each_other_are_an_error() {
    let doc = common::ahem_document("");
    let mut parent = element(&doc, "body");
    for _ in 0..200_000 {
        let child = doc.create_element("div").unwrap();
        parent.append_child(&child).unwrap();
        parent = child;
    }
    match boxlayout::layout(&doc) {
        Err(boxlayout::LayoutError::Unsupported(what)) => assert!(what.starts_with("<div>: "), "{what}"),
        Err(error) => panic!("{error}"),
        Ok(_) => panic!("laid out"),
    }
}
