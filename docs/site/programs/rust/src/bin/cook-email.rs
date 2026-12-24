// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::dom::Element;
use margen::html::ElementHtml;
use margen::{DomException, Engine, Window, WindowInit};

const MAIL: &str = "<style>p { color: teal } .big { font-size: 2em }</style><p class=big>Hi</p><p>Bye</p>";

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit { html: Some(MAIL.into()), engines: vec![Engine::Style], ..Default::default() })?;
    let body = window.document().query_selector("body")?.unwrap();

    let all = body.query_selector_all("*")?;
    for index in 0..all.length() {
        let element = Element::downcast(&all.item(index)?.unwrap()).unwrap();
        let style = window.get_computed_style(&element, None)?;
        let (color, size) = (style.get_property_value("color")?, style.get_property_value("font-size")?);
        element.set_attribute("style", &format!("color: {color}; font-size: {size}"))?;
    }
    println!("{}", body.inner_html());
    Ok(())
}
