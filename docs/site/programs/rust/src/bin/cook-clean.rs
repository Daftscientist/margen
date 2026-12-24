// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::dom::Element;
use margen::html::ElementHtml;
use margen::{DomException, Window, WindowInit};

const COMMENT: &str = "<p onclick=steal()>Nice <b>lemons</b><script>steal()</script></p>";

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit { html: Some(COMMENT.into()), ..Default::default() })?;
    let body = window.document().query_selector("body")?.unwrap();

    while let Some(script) = body.query_selector("script, style, iframe")? {
        script.remove()?;
    }
    let all = body.query_selector_all("*")?;
    for index in 0..all.length() {
        let element = Element::downcast(&all.item(index)?.unwrap()).unwrap();
        for name in ["onclick", "onload", "onerror", "style"] {
            element.remove_attribute(name)?;
        }
    }
    println!("{}", body.inner_html());
    Ok(())
}
