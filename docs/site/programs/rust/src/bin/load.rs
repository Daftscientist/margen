// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::{DomException, Engine, Window, WindowInit};

/// Your own source of files: a folder, a cache, an HTTP client.
fn fetch(name: &str) -> String {
    std::fs::read_to_string(name).unwrap()
}

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit {
        html: Some("<link rel=stylesheet href=theme.css><h1>Hello</h1>".into()),
        engines: vec![Engine::Style],
        ..Default::default()
    })?;
    let document = window.document();

    while let Some(link) = document.query_selector("link[rel=stylesheet]")? {
        let style = document.create_element("style", None)?;
        style.set_text_content(Some(&fetch(&link.get_attribute("href")?.unwrap())))?;
        link.parent_node().unwrap().replace_child(&style, &link)?;
    }

    let title = document.query_selector("h1")?.unwrap();
    println!("{}", window.get_computed_style(&title, None)?.get_property_value("color")?);
    Ok(())
}
