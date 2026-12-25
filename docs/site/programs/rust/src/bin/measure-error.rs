// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::cssom_view::ElementCssomView;
use margen::{DomException, Engine, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit {
        html: Some("<!doctype html><div style='content-visibility: auto'>Lemon</div>".into()),
        engines: vec![Engine::Style, Engine::Layout],
        ..Default::default()
    })?;
    let div = window.document().query_selector("div")?.unwrap();
    if let Err(error) = div.get_bounding_client_rect() {
        println!("{error}");
    }
    Ok(())
}
