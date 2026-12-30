//! Replaced elements whose natural size needs no loaded resource: canvases, iframes, videos, embeds, objects with data, and
//! images whose width and height are both given. The layout core sizes them (CSS 2 10.3.2 and 10.6.2) and places them on lines or as blocks.
//!
//! None of them is drawn, and the render tree gives them the same sizes (docs/STUBS.md, "Embedded content").

mod common;

use common::{border_box, element, laid_out};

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

/// The ratio of a canvas 100 times as tall as it is wide does not fit in a layout unit, which holds 1/64 at the least.
#[test]
fn a_very_tall_or_wide_canvas_keeps_its_ratio() {
    for (canvas, size) in [
        ("width=1 height=100 style='width: 10px'", (10.0, 1000.0)),
        ("width=1 height=1000 style='width: 1px'", (1.0, 1000.0)),
        ("width=100 height=1 style='height: 10px'", (1000.0, 10.0)),
        ("width=1600 height=900 style='width: 900px'", (900.0, 506.25)),
        ("width=0 height=100 style='width: 10px'", (10.0, 100.0)),
    ] {
        let (doc, layout) = laid_out(&format!("<canvas id=c {canvas}></canvas>"));
        let (_, _, width, height) = border_box(&doc, &layout, "#c");
        assert_eq!((width, height), size, "{canvas}");
    }
}

#[test]
fn minimum_and_maximum_sizes_keep_the_ratio_of_a_canvas() {
    let (doc, layout) = laid_out(
        "<canvas id=a width=1600 height=900 style='display: block; max-width: 100%'></canvas>\
         <div id=b style='float: left'><canvas width=1600 height=900 style='display: block; height: 90px'></canvas></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#a"), (0.0, 0.0, 800.0, 450.0));
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 450.0, 160.0, 90.0));
}

/// Cases of web-platform-tests' css/css-sizing/aspect-ratio/replaced-element-043.html: the natural size is square, and the ratio
/// of the style decides.
#[test]
fn a_canvas_takes_the_aspect_ratio_of_its_style() {
    for (style, size) in [
        ("", (15.0, 7.5)),
        ("width: 20px", (20.0, 10.0)),
        ("height: 5px", (10.0, 5.0)),
        ("min-width: 30px", (30.0, 15.0)),
        ("min-height: 25px", (50.0, 25.0)),
        ("max-width: 10px", (10.0, 5.0)),
        ("max-height: 5px", (10.0, 5.0)),
        ("max-height: 10px", (15.0, 7.5)),
        ("min-width: 20px; min-height: 15px", (30.0, 15.0)),
        ("min-width: 10px; max-height: 0px", (10.0, 0.0)),
        ("min-width: 20px; max-height: 5px", (20.0, 5.0)),
        ("min-width: 20px; max-height: 15px", (20.0, 10.0)),
        ("max-width: 20px; min-height: 5px", (15.0, 7.5)),
        ("max-width: 20px; min-height: 25px", (20.0, 25.0)),
        ("max-width: 20px; max-height: 5px", (10.0, 5.0)),
    ] {
        let (doc, layout) = laid_out(&format!("<canvas id=c width=15 height=15 style='aspect-ratio: 2; {style}'></canvas>"));
        let (_, _, width, height) = border_box(&doc, &layout, "#c");
        assert_eq!((width, height), size, "{style}");
    }
}

#[test]
fn an_iframe_takes_the_aspect_ratio_of_its_style() {
    for (style, size) in [("aspect-ratio: 1", (300.0, 300.0)), ("aspect-ratio: auto 1", (300.0, 300.0)), ("aspect-ratio: 2; width: 600px", (600.0, 300.0))] {
        let (doc, layout) = laid_out(&format!("<iframe id=f style='display: block; border: 0; {style}'></iframe>"));
        let (_, _, width, height) = border_box(&doc, &layout, "#f");
        assert_eq!((width, height), size, "{style}");
    }
}

#[test]
fn an_iframe_is_300_by_150() {
    let (doc, layout) = laid_out("<iframe id=f style='display: block'>not rendered</iframe><div id=after style='height: 5px'></div>");
    // Inside the border of the user agent's style sheet, 2px.
    assert_eq!(border_box(&doc, &layout, "#f"), (0.0, 0.0, 304.0, 154.0));
    assert_eq!(border_box(&doc, &layout, "#after").1, 154.0);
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

#[test]
fn a_video_is_300_by_150_in_the_ratio_of_its_attributes() {
    for (video, size) in [
        ("", (300.0, 150.0)),
        ("style='width: 100px'", (100.0, 50.0)),
        ("width=160 height=90", (160.0, 90.0)),
        ("width=160 height=90 style='width: 320px; height: auto'", (320.0, 180.0)),
        ("width=160 height=90 style='width: auto; height: auto'", (300.0, 168.75)),
        ("style='aspect-ratio: 1; height: 40px'", (40.0, 40.0)),
        ("style='aspect-ratio: auto 1; height: 40px'", (40.0, 40.0)),
    ] {
        let (doc, layout) = laid_out(&format!("<video id=v {video}></video>"));
        let (_, _, width, height) = border_box(&doc, &layout, "#v");
        assert_eq!((width, height), size, "{video}");
    }
}

#[test]
fn an_embed_and_an_object_have_a_box_when_they_have_something_to_show() {
    let (doc, layout) = laid_out(
        "<embed id=e src=x width=50 height=20><embed id=none width=50 height=20><object id=o data=x style='display: block'><p id=hidden>x</p></object>\
         <object id=fallback data='' style='display: block'><div id=shown>x</div></object>",
    );
    assert_eq!(border_box(&doc, &layout, "#e"), (0.0, 0.0, 50.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#o"), (0.0, 22.0, 300.0, 150.0));
    assert_eq!(border_box(&doc, &layout, "#shown"), (0.0, 172.0, 800.0, 10.0));
    for without in ["#none", "#hidden"] {
        assert!(layout.box_geometry(&element(&doc, without)).is_none(), "{without}");
    }
}
