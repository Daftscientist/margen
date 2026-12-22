// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::cssom::HtmlElementCssom;
use margen::html::HtmlElement;
use margen::{DomException, Engine, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit {
        html: Some("<style>.sale { color: red }</style><p>Lemon</p>".into()),
        engines: vec![Engine::Style],
        ..Default::default()
    })?;
    let p = window.document().query_selector("p")?.unwrap();
    let style = window.get_computed_style(&p, None)?;
    println!("{}", style.get_property_value("color")?);

    p.class_list().add(&["sale"])?;
    println!("{}", style.get_property_value("color")?);

    let inline = HtmlElement::downcast(&p).unwrap().style();
    inline.set_property("color", "blue", None)?;
    println!("{}", style.get_property_value("color")?);
    Ok(())
}
