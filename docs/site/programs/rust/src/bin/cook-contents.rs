// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::dom::Element;
use margen::html::ElementHtml;
use margen::{DomException, Window, WindowInit};

const PAGE: &str = "<nav></nav><h2>Lemon tart</h2><p>...</p><h2>Plum jam</h2><p>...</p>";

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit { html: Some(PAGE.into()), ..Default::default() })?;
    let document = window.document();
    let nav = document.query_selector("nav")?.unwrap();

    let headings = document.query_selector_all("h2")?;
    for index in 0..headings.length() {
        let heading = Element::downcast(&headings.item(index)?.unwrap()).unwrap();
        let text = heading.text_content().unwrap();
        let id = text.to_lowercase().replace(' ', "-");
        heading.set_attribute("id", &id)?;

        let link = document.create_element("a", None)?;
        link.set_attribute("href", &format!("#{id}"))?;
        link.set_text_content(Some(&text))?;
        nav.append_child(&link)?;
    }
    println!("{}", nav.inner_html());
    Ok(())
}
