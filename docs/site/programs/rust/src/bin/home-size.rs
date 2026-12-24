// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// The size the home page shows under "Layout": the card of the "Style" picture, laid out.
use domtree::Document;

fn main() {
    let page = Document::new("about:blank");
    cssstyle::set_viewport(&page, 800, 600);
    markdom::parse_html_document(&page, "<style>div { width: 98px; height: 114px; padding: 13px 15px }</style><div>Lemon</div>").unwrap();
    let layout = boxlayout::layout(&page).unwrap();
    let card = page.node().query_selector("div").unwrap().unwrap();
    let place = layout.box_geometry(&card).unwrap().border_box;
    println!("{} × {}", place.width, place.height);
}
