//! Replaced elements whose natural size needs no loaded resource: canvases, iframes, and images whose width and height
//! are both given. The layout core sizes them (CSS 2 10.3.2 and 10.6.2) and places them on lines or as blocks.

mod common;

use common::{border_box, laid_out};

#[test]
fn a_canvas_takes_its_size_from_its_attributes() {
    let (doc, layout) = laid_out("<canvas id=c width=120 height=40></canvas>");
    // An inline-level box on a line: the line is as tall as the canvas, which sits on the baseline.
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 0.0, 120.0, 40.0));
}

#[test]
fn a_canvas_without_attributes_is_300_by_150() {
    let (doc, layout) = laid_out("<canvas id=c style='display: block'>fallback text</canvas>");
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 0.0, 300.0, 150.0));
}

#[test]
fn a_canvas_keeps_its_ratio_when_one_size_is_given() {
    let (doc, layout) = laid_out("<canvas id=c width=100 height=50 style='display: block; width: 300px'></canvas>");
    assert_eq!(border_box(&doc, &layout, "#c"), (0.0, 0.0, 300.0, 150.0));
}

#[test]
fn an_iframe_is_300_by_150() {
    let (doc, layout) = laid_out("<iframe id=f style='display: block'>not rendered</iframe><div id=after style='height: 5px'></div>");
    assert_eq!(border_box(&doc, &layout, "#f"), (0.0, 0.0, 300.0, 150.0));
    assert_eq!(border_box(&doc, &layout, "#after").1, 150.0);
}

#[test]
fn an_iframe_has_no_ratio() {
    let (doc, layout) = laid_out("<iframe id=f style='display: block; border: 0; width: 600px'></iframe>");
    assert_eq!(border_box(&doc, &layout, "#f"), (0.0, 0.0, 600.0, 150.0));
}

#[test]
fn an_image_with_both_sizes_is_laid_out_without_loading_it() {
    let (doc, layout) = laid_out(
        "<div><img id=a src=x.png width=30 height=20>c</div><img id=b src=x.png style='display: block; width: 50px; height: 10px'>",
    );
    // On the line, its bottom margin edge on the baseline, which is 2px above the bottom of the line (Ahem's descent).
    assert_eq!(border_box(&doc, &layout, "#a"), (0.0, 0.0, 30.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 22.0, 50.0, 10.0));
}
