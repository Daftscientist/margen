// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::{DomException, Engine};
use margen::{Window, WindowInit};

fn main() -> Result<(), DomException> {
    let html = "
      <style>.on { color: red }</style>
      <h1>Hello</h1>";
    let window = Window::new(WindowInit {
        html: Some(html.into()),
        engines: vec![Engine::Style],
        ..Default::default()
    })?;

    let page = window.document();
    let title = page.query_selector("h1")?.unwrap();
    title.set_text_content(Some("Hello from Rust"))?;
    title.class_list().add(&["on"])?;

    let style = window.get_computed_style(&title, None)?;
    println!("{}", title.text_content().unwrap());
    println!("{}", style.get_property_value("color")?);
    Ok(())
}
