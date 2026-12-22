// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::html::ElementHtml;
use margen::{DomException, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let html = Some("<ul><li>Lemon</li></ul>".into());
    let window = Window::new(WindowInit { html, ..Default::default() })?;
    let document = window.document();
    let list = document.query_selector("ul")?.unwrap();

    let plum = document.create_element("li", None)?;
    plum.set_text_content(Some("Plum"))?;
    plum.set_attribute("data-price", "0.30")?;
    list.append_child(&plum)?;
    println!("{}", plum.get_attribute("data-price")?.unwrap());

    document.query_selector("li")?.unwrap().remove()?;
    println!("{}", list.outer_html());
    Ok(())
}
