// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use domtree::Document;

fn main() {
    let page = Document::new("about:blank");
    cssstyle::set_viewport(&page, 800, 600);
    animtimeline::ANIMATION_LAYER.ensure();
    markdom::parse_html_document(&page, "<style>
        @keyframes fade { from { opacity: 0 } }
        p { animation: fade 1s linear }
        </style><p>Lemon</p>").unwrap();
    let p = page.node().query_selector("p").unwrap().unwrap();

    for time in [0.0, 250.0, 1000.0] {
        animtimeline::update(&page, time);
        println!("{time} ms: {}", cssstyle::computed_value(&p, "opacity").unwrap());
    }
}
