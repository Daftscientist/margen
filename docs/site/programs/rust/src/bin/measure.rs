// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use domtree::Document;

fn main() {
    let page = Document::new("about:blank");
    cssstyle::set_viewport(&page, 800, 600);
    markdom::parse_html_document(&page, "<!doctype html>
        <style>body { margin: 20px } div { width: 50%; padding: 10px; height: 40px }</style>
        <div>Lemon</div>").unwrap();

    let layout = boxlayout::layout(&page).unwrap();
    let div = page.node().query_selector("div").unwrap().unwrap();
    let place = layout.box_geometry(&div).unwrap().border_box;
    println!("at {}, {}", place.x, place.y);
    println!("{} by {}", place.width, place.height);
}
