// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::{DomException, Engine, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit {
        html: Some("<style>.on { color: tomato }</style><h1>Hello</h1>".into()),
        engines: vec![Engine::Style],
        ..Default::default()
    })?;

    let title = window.document().query_selector("h1")?.unwrap();
    title.set_text_content(Some("Hello from Rust"))?;
    title.class_list().add(&["on"])?;

    let style = window.get_computed_style(&title, None)?;
    println!("{}", title.text_content().unwrap());
    println!("{}", style.get_property_value("color")?);
    Ok(())
}
