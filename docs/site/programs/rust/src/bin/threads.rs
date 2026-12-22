// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use std::thread;

use margen::{DomException, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let html = Some("<h1>Lemon</h1><p>Plum</p>".into());
    let window = Window::new(WindowInit { html, ..Default::default() })?;
    let document = window.document();

    // Both threads use the same document. No lock is needed.
    let read = |selector| document.query_selector(selector).ok()??.text_content();
    let (title, text) = thread::scope(|scope| {
        let title = scope.spawn(|| read("h1"));
        let text = scope.spawn(|| read("p"));
        (title.join().unwrap(), text.join().unwrap())
    });

    println!("{} and {}", title.unwrap(), text.unwrap());
    Ok(())
}
