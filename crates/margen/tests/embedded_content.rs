// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! The room that a <canvas>, <iframe>, <video>, <embed> and <object> take in a window with layout, and how it follows a change. The
//! shared geometry cases (bindings/conformance/geometry.json) hold the sizes themselves.

use margen::cssom_view::HtmlElementCssomView;
use margen::dom::Document;
use margen::html::HtmlElement;
use margen::{Engine, Window, WindowInit};

fn window(body: &str) -> Window {
    let html = format!("<!doctype html><style>body {{ margin: 0 }} canvas, iframe, video, embed, object {{ display: block }}</style>{body}");
    Window::new(WindowInit { html: Some(html), width: 800, height: 600, engines: vec![Engine::Style, Engine::Layout], ..Default::default() }).unwrap()
}

fn element(document: &Document, selector: &str) -> HtmlElement {
    HtmlElement::downcast(&document.query_selector(selector).unwrap().unwrap()).unwrap()
}

fn size(document: &Document, selector: &str) -> (i32, i32) {
    let element = element(document, selector);
    (element.offset_width().unwrap(), element.offset_height().unwrap())
}

#[test]
fn a_canvas_follows_its_attributes() {
    let document = window("<canvas width=120 height=40></canvas><div style='float: left'><canvas id=inner></canvas></div>").document();
    let canvas = element(&document, "canvas");
    assert_eq!(size(&document, "canvas"), (120, 40));
    canvas.set_attribute("width", "200").unwrap();
    assert_eq!(size(&document, "canvas"), (200, 40));
    // What is no number, or a negative one, is the default.
    canvas.set_attribute("width", "wide").unwrap();
    canvas.set_attribute("height", "-3").unwrap();
    assert_eq!(size(&document, "canvas"), (300, 150));
    canvas.set_attribute("height", "0").unwrap();
    assert_eq!(size(&document, "canvas"), (300, 0));
    canvas.remove_attribute("width").unwrap();
    canvas.remove_attribute("height").unwrap();
    assert_eq!(size(&document, "canvas"), (300, 150));
    // The box around one that is as wide as its content follows too.
    element(&document, "#inner").set_attribute("width", "77").unwrap();
    assert_eq!(size(&document, "div"), (77, 150));
}

#[test]
fn an_iframe_and_a_video_follow_their_attributes() {
    let document = window("<iframe width=100 height=50></iframe><video width=160 height=90></video>").document();
    assert_eq!((size(&document, "iframe"), size(&document, "video")), ((104, 54), (160, 90)));
    element(&document, "iframe").set_attribute("frameborder", "0").unwrap();
    element(&document, "iframe").set_attribute("width", "25%").unwrap();
    element(&document, "video").remove_attribute("height").unwrap();
    assert_eq!((size(&document, "iframe"), size(&document, "video")), ((200, 50), (160, 80)));
    element(&document, "video").remove_attribute("width").unwrap();
    assert_eq!(size(&document, "video"), (300, 150));
}

#[test]
fn an_object_and_an_embed_follow_what_they_show() {
    let document = window("<object><div style='height: 20px'></div></object><embed>").document();
    assert_eq!((size(&document, "object"), size(&document, "div"), size(&document, "embed")), ((800, 20), (800, 20), (0, 0)));
    element(&document, "object").set_attribute("data", "drawing.svg").unwrap();
    element(&document, "embed").set_attribute("type", "image/png").unwrap();
    assert_eq!((size(&document, "object"), size(&document, "div"), size(&document, "embed")), ((300, 150), (0, 0), (300, 150)));
    element(&document, "embed").set_attribute("hspace", "10").unwrap();
    assert_eq!(element(&document, "embed").offset_left().unwrap(), 10);
    element(&document, "embed").set_attribute("hidden", "").unwrap();
    assert_eq!(size(&document, "embed"), (0, 0));
    element(&document, "object").remove_attribute("data").unwrap();
    assert_eq!((size(&document, "object"), size(&document, "div")), ((800, 20), (800, 20)));
}

#[test]
fn the_page_flows_around_embedded_content() {
    let document = window(
        "<div id=line style='font-size: 0'><canvas width=50 height=20 style='display: inline'></canvas><video width=30 height=60 style='display: inline'></video></div>\
         <div id=flex style='display: flex; width: 400px'><canvas width=100 height=10 style='flex: 1; min-width: 0; align-self: start'></canvas><iframe style='flex: 1; min-width: 0; border: 0'></iframe></div>\
         <div id=grid style='display: grid; width: 200px'><video style='width: 100%; aspect-ratio: 1'></video></div>\
         <canvas id=contained width=10 height=10 style='contain: size'></canvas>",
    )
    .document();
    assert_eq!(size(&document, "#line"), (800, 60));
    assert_eq!(element(&document, "#line video").offset_left().unwrap(), 50);
    assert_eq!((size(&document, "#flex canvas"), size(&document, "#flex iframe")), ((200, 20), (200, 150)));
    assert_eq!((size(&document, "#grid"), size(&document, "#grid video")), ((200, 200), (200, 200)));
    assert_eq!(size(&document, "#contained"), (0, 0));
}

#[test]
fn computed_style_gives_the_used_size() {
    let window = window("<canvas width=120 height=40></canvas>");
    let canvas = element(&window.document(), "canvas");
    let style = window.get_computed_style(&canvas, None).unwrap();
    assert_eq!(style.get_property_value("width").unwrap(), "120px");
    assert_eq!(style.get_property_value("height").unwrap(), "40px");
    assert_eq!(style.get_property_value("aspect-ratio").unwrap(), "auto 120 / 40");
}
