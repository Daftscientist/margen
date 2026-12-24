// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::cssom::{CssStyleRule, CssStyleSheet, DocumentCssom};
use margen::{DomException, Engine, Window, WindowInit};

const PAGE: &str = "<style>h1 { color: teal } .old { color: red } p a { color: blue }</style>
<h1>Lemons</h1><p>Fresh.</p>";

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit { html: Some(PAGE.into()), engines: vec![Engine::Style], ..Default::default() })?;
    let document = window.document();
    let sheet = document.style_sheets().item(0)?.unwrap();
    let sheet = CssStyleSheet::downcast(&sheet).unwrap();

    let rules = sheet.css_rules();
    for index in 0..rules.length() {
        let Some(rule) = rules.item(index)?.as_ref().and_then(CssStyleRule::downcast) else { continue };
        if document.query_selector(&rule.selector_text())?.is_none() {
            println!("unused: {}", rule.selector_text());
        }
    }
    Ok(())
}
