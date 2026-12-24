// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::{DomException, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let html = Some("<ul></ul>".into());
    let window = Window::new(WindowInit { html, ..Default::default() })?;

    let count = window.batch(|document| {
        let list = document.query_selector("ul")?.unwrap();
        for _ in 0..1000 {
            let item = document.create_element("li", None)?;
            list.append_child(&item)?;
        }
        Ok::<_, DomException>(list.child_element_count())
    })??;
    println!("{count} items");
    Ok(())
}
