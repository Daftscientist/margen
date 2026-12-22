// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use std::thread;

use margen::{DomException, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let html = Some("<h1>Three small lemons</h1>".into());
    let window = Window::new(WindowInit { html, ..Default::default() })?;
    let title = window.document().query_selector("h1")?.unwrap();

    // A String can cross to another thread. A handle cannot.
    let text = title.text_content().unwrap();
    let words = thread::spawn(move || text.split(' ').count()).join().unwrap();

    title.set_attribute("data-words", &words.to_string())?;
    println!("{}", title.get_attribute("data-words")?.unwrap());
    Ok(())
}
