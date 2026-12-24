// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::html::HtmlAnchorElement;
use margen::{DomException, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit {
        html: Some("<a href=/fruit>Fruit</a> <a href=lemon>Lemon</a> <a>No link</a>".into()),
        base_url: Some("https://example.com/shop/".into()),
        ..Default::default()
    })?;

    let links = window.document().query_selector_all("a[href]")?;
    for index in 0..links.length() {
        let link = HtmlAnchorElement::downcast(&links.item(index)?.unwrap()).unwrap();
        println!("{}", link.href());
    }
    Ok(())
}
