// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::cssom::HtmlElementCssom;
use margen::cssom_view::{ElementCssomView, HtmlElementCssomView};
use margen::html::HtmlElement;
use margen::{DomException, Engine, Window, WindowInit};

const PAGE: &str = "<!doctype html>
<style>body { margin: 20px } div { width: 50%; padding: 10px; height: 40px }</style>
<div>Lemon</div>";

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit {
        html: Some(PAGE.into()),
        width: 800,
        engines: vec![Engine::Style, Engine::Layout],
        ..Default::default()
    })?;
    let div = window.document().query_selector("div")?.unwrap();
    let place = div.get_bounding_client_rect()?;
    println!("at {} {}", place.x(), place.y());
    println!("{} by {}", place.width(), place.height());

    let div = HtmlElement::downcast(&div).unwrap();
    div.style().set_property("width", "100px", None)?;
    println!("now {} wide", div.offset_width()?);
    Ok(())
}
