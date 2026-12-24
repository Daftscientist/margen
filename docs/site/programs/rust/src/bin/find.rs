// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::{DomException, Window, WindowInit};

const PAGE: &str = "
<ul id=basket>
  <li class=fruit>Lemon</li>
  <li class=fruit>Plum</li>
  <li>Bread</li>
</ul>";

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit { html: Some(PAGE.into()), ..Default::default() })?;
    let document = window.document();

    let first = document.query_selector(".fruit")?.unwrap();
    println!("{}", first.text_content().unwrap());

    let fruit = document.query_selector_all("#basket .fruit")?;
    for i in 0..fruit.length() {
        println!("{i}: {}", fruit.item(i)?.unwrap().text_content().unwrap());
    }

    println!("{}", first.closest("ul")?.unwrap().id());
    println!("{}", document.query_selector("table")?.is_none());
    Ok(())
}
