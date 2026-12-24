// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::html::ElementHtml;
use margen::{DomException, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let html = Some("<main></main>".into());
    let window = Window::new(WindowInit { html, ..Default::default() })?;
    let main = window.document().query_selector("main")?.unwrap();

    main.set_inner_html("<h1>Lemons<p>Back in stock")?;
    println!("{}", main.inner_html());
    Ok(())
}
