// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::html::ElementHtml;
use margen::{DomException, Window, WindowInit};

const PAGE: &str = "<ul><li><b>Name</b> <i>Price</i></li></ul>";

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit { html: Some(PAGE.into()), ..Default::default() })?;
    let list = window.document().query_selector("ul")?.unwrap();
    let row = list.query_selector("li")?.unwrap();

    for (name, price) in [("Lemon", "0.40"), ("Plum & lime", "0.30")] {
        let copy = list.append_child(&row.clone_node(true)?)?;
        let copy = margen::dom::Element::downcast(&copy).unwrap();
        copy.query_selector("b")?.unwrap().set_text_content(Some(name))?;
        copy.query_selector("i")?.unwrap().set_text_content(Some(price))?;
    }
    row.remove()?;
    println!("{}", list.inner_html());
    Ok(())
}
