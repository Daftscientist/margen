// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::loader::{hook, Request, Response};
use margen::{DomException, Engine, Load, Window, WindowInit};

const SITE: &str = "https://example.com/";

fn main() -> Result<(), DomException> {
    let answer = hook::from_fn(|request: &Request| match request.url.strip_prefix(SITE) {
        Some("theme.css") => Ok(Response::ok("text/css", std::fs::read("theme.css").unwrap())),
        _ => Ok(Response::with_status(404, "")),
    });
    let window = Window::new(WindowInit {
        html: Some("<link rel=stylesheet href=theme.css><h1>Hello</h1>".into()),
        base_url: Some(SITE.into()),
        engines: vec![Engine::Style, Engine::Load(Load::new(answer))],
        ..Default::default()
    })?;
    window.loaded()?;

    let title = window.document().query_selector("h1")?.unwrap();
    println!("{}", window.get_computed_style(&title, None)?.get_property_value("color")?);
    Ok(())
}
