// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use html_to_png::{render, Options};

fn main() {
    let html = std::fs::read_to_string("invoice.html").unwrap();
    let options = Options { width: 520, height: 330, scale: 2.0, ..Default::default() };

    let picture = render(&html, &options).unwrap();
    std::fs::write(std::env::temp_dir().join("invoice.png"), picture.to_png()).unwrap();
    println!("{} by {} pixels", picture.width, picture.height);
}
