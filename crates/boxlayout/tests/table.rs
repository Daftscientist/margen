//! Tables (CSS 2 section 17): the table wrapper and table boxes, rows, row groups and cells laid out by WebKit's table
//! formatting context, column widths, spans, the anonymous table boxes around misplaced table parts, and the vertical
//! alignment of cell content.

mod common;

use boxlayout::LayoutError;
use common::{border_box, document, geometry, laid_out, laid_out_without_render_tree, text_fragments};

#[test]
fn cells_rows_and_row_groups_form_a_grid() {
    let (doc, layout) = laid_out(
        "<style>table { border-spacing: 0 } td { padding: 0 }</style>\
         <table id=t><tr id=r1><td id=a style='width: 50px; height: 20px'></td><td id=b style='width: 30px'></td></tr>\
         <tr id=r2><td id=c style='height: 10px'></td><td id=d></td></tr></table>",
    );
    assert_eq!(border_box(&doc, &layout, "#t"), (0.0, 0.0, 80.0, 30.0));
    // The parser puts the rows in a row group.
    assert_eq!(border_box(&doc, &layout, "tbody"), (0.0, 0.0, 80.0, 30.0));
    assert_eq!(border_box(&doc, &layout, "#r1"), (0.0, 0.0, 80.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#r2"), (0.0, 20.0, 80.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#a"), (0.0, 0.0, 50.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (50.0, 0.0, 30.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 20.0, 50.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#d"), (50.0, 20.0, 30.0, 10.0));
}

#[test]
fn columns_fit_their_content_with_the_default_spacing_and_padding() {
    let (doc, layout) = laid_out("<table id=t><tr style='height: 30px'><td id=a>ab</td><td id=b>c</td></tr></table>");
    // The user agent style sheet: 2px between and around the cells, 1px of padding in them.
    assert_eq!(border_box(&doc, &layout, "#t"), (0.0, 0.0, 2.0 + 22.0 + 2.0 + 12.0 + 2.0, 2.0 + 30.0 + 2.0));
    assert_eq!(border_box(&doc, &layout, "#a"), (2.0, 2.0, 22.0, 30.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (26.0, 2.0, 12.0, 30.0));
    // The rows' vertical-align: middle centers the line in the cell: (30 - 2 - 10) / 2 below the padding.
    assert_eq!(text_fragments(&doc, &layout, "#a"), vec![((3.0, 12.0, 20.0, 10.0), (0, 2))]);
    assert_eq!(text_fragments(&doc, &layout, "#b"), vec![((27.0, 12.0, 10.0, 10.0), (0, 1))]);
}

#[test]
fn a_table_with_a_width_and_auto_margins_is_centered() {
    let (doc, layout) = laid_out(
        "<div style='height: 5px'></div>\
         <table id=t style='width: 200px; margin: 10px auto; border-spacing: 0'><tr><td id=a style='padding: 0'>x</td></tr></table>",
    );
    assert_eq!(border_box(&doc, &layout, "#t"), (300.0, 15.0, 200.0, 10.0));
    let t = geometry(&doc, &layout, "#t");
    assert_eq!((t.margin.top, t.margin.right, t.margin.bottom, t.margin.left), (10.0, 300.0, 10.0, 300.0));
    assert_eq!(border_box(&doc, &layout, "#a"), (300.0, 15.0, 200.0, 10.0));
}

#[test]
fn cells_span_columns_and_rows() {
    let (doc, layout) = laid_out(
        "<style>table { border-spacing: 0 } td { padding: 0; height: 10px }</style>\
         <table id=t><tr><td id=a colspan=2></td><td id=b rowspan=2 style='width: 20px'></td></tr>\
         <tr><td id=c style='width: 30px'></td><td id=d style='width: 70px'></td></tr></table>",
    );
    assert_eq!(border_box(&doc, &layout, "#t"), (0.0, 0.0, 120.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#a"), (0.0, 0.0, 100.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (100.0, 0.0, 20.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 10.0, 30.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#d"), (30.0, 10.0, 70.0, 10.0));
}

#[test]
fn the_header_group_comes_first_and_the_footer_group_last() {
    let (doc, layout) = laid_out(
        "<style>table { border-spacing: 0 } td { padding: 0; width: 10px }</style>\
         <table><tfoot><tr><td id=f style='height: 10px'></td></tr></tfoot>\
         <tbody><tr><td id=b style='height: 20px'></td></tr></tbody>\
         <thead><tr><td id=h style='height: 5px'></td></tr></thead></table>",
    );
    assert_eq!(border_box(&doc, &layout, "#h").1, 0.0);
    assert_eq!(border_box(&doc, &layout, "#b").1, 5.0);
    assert_eq!(border_box(&doc, &layout, "#f").1, 25.0);
    assert_eq!(border_box(&doc, &layout, "tfoot"), (0.0, 25.0, 10.0, 10.0));
}

#[test]
fn table_cells_outside_a_table_get_an_anonymous_table() {
    let (doc, layout) = laid_out(
        "<div id=x style='display: table-cell; width: 100px; height: 20px'></div>\n\
         <div id=y style='display: table-cell; width: 50px'></div>\
         <div id=after style='height: 5px'></div>",
    );
    // One anonymous table, row group and row hold both cells; the white space between them is not content.
    assert_eq!(border_box(&doc, &layout, "#x"), (0.0, 0.0, 100.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#y"), (100.0, 0.0, 50.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#after").1, 20.0);
}

#[test]
fn rows_with_fewer_cells_are_filled_with_empty_cells() {
    let (doc, layout) = laid_out(
        "<style>table { border-spacing: 0 } td { padding: 0 }</style>\
         <table id=t><tr><td style='width: 10px; height: 10px'></td><td style='width: 20px'></td></tr>\
         <tr><td id=b style='height: 5px'></td></tr></table>",
    );
    assert_eq!(border_box(&doc, &layout, "#t"), (0.0, 0.0, 30.0, 15.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 10.0, 10.0, 5.0));
}

#[test]
fn cell_content_is_aligned_to_the_top_bottom_middle_or_baseline() {
    let (doc, layout) = laid_out(
        "<style>table { border-spacing: 0 } td { padding: 0 }</style>\
         <table><tr style='height: 40px'><td id=t style='vertical-align: top'>a</td>\
         <td id=b style='vertical-align: bottom'>b</td><td id=m>c</td></tr></table>\
         <table><tr><td id=p style='vertical-align: baseline; padding-top: 10px'>a</td>\
         <td id=q style='vertical-align: baseline'>b</td></tr></table>",
    );
    assert_eq!(text_fragments(&doc, &layout, "#t")[0].0 .1, 0.0);
    assert_eq!(text_fragments(&doc, &layout, "#b")[0].0 .1, 30.0);
    assert_eq!(text_fragments(&doc, &layout, "#m")[0].0 .1, 15.0);
    // Both lines sit on the row's baseline: Ahem's ascent is 8px, 18px below the top of #p with its padding.
    let p = text_fragments(&doc, &layout, "#p")[0].0;
    let q = text_fragments(&doc, &layout, "#q")[0].0;
    assert_eq!((p.1, q.1), (50.0, 50.0));
    assert_eq!(border_box(&doc, &layout, "#q"), (10.0, 40.0, 10.0, 20.0));
}

#[test]
fn a_column_width_sizes_its_column() {
    let (doc, layout) = laid_out(
        "<table style='border-spacing: 0'><colgroup><col width=60><col></colgroup>\
         <tr><td id=a style='padding: 0'>x</td><td id=b style='padding: 0'>y</td></tr></table>",
    );
    assert_eq!(border_box(&doc, &layout, "#a").2, 60.0);
    assert_eq!(border_box(&doc, &layout, "#b"), (60.0, 0.0, 10.0, 10.0));
}

#[test]
fn tables_and_sections_without_rows_are_laid_out() {
    // Not compared with the render tree, where a section without rows has a box one spacing tall: `layout()` gives an empty
    // table body no box. What counts here is that nothing is read from a list of rows or columns that is empty.
    for table in [
        "<table><tbody></tbody></table>",
        "<table><thead></thead><tbody><tr><td>x</td></tr></tbody></table>",
        "<table><colgroup><col></colgroup></table>",
        // A part of a table outside a table gets an anonymous table.
        "<div style='display: table-row-group'></div>",
        "<div style='display: table-header-group'></div>",
        "<div style='display: table-footer-group'></div>",
        "<div style='display: table-column-group'></div>",
        "<div style='display: table-column'></div>",
    ] {
        let (doc, layout) = laid_out_without_render_tree(&format!("<div>{table}</div><div id=after style='height: 10px'></div>"));
        assert_eq!(border_box(&doc, &layout, "#after").3, 10.0, "{table}");
    }
}

#[test]
fn tables_this_layout_does_not_build_yet_are_reported() {
    for (html, element) in [
        ("<table><caption>c</caption><tr><td>x</td></tr></table>", "<caption>"),
        ("<span>a <table id=t style='display: inline-table'><tr><td>x</td></tr></table></span>", "<table>"),
        ("<span><table id=t><tr><td>x</td></tr></table></span>", "<table>"),
    ] {
        let doc = document(&format!("<!DOCTYPE html>{html}"), 800, 600);
        match boxlayout::layout(&doc) {
            Err(LayoutError::Unsupported(text)) => assert!(text.starts_with(element), "{html}: {text}"),
            other => panic!("{html}: {:?}", other.map(|_| ())),
        }
    }
}
