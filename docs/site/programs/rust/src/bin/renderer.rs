// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use html_to_png::{display_list, Options};

fn main() {
    let html = "<body style='margin: 0'>
        <div style='background: gold; width: 80px; height: 40px'></div>
        <div style='background: teal; width: 40px; height: 40px'></div>";

    let (list, _) = display_list(html, &Options::default()).unwrap();
    for name in list.item_names() {
        println!("{name}");
    }
}
