// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::{DomException, Engine, Window, WindowInit};

const PAGE: &str = "
<style>
  p { color: teal; width: 50vw; margin-left: 2em }
  @media (prefers-color-scheme: dark) { p { color: gold } }
</style>
<p>Lemon</p>";

fn main() -> Result<(), DomException> {
    for scheme in ["light", "dark"] {
        let window = Window::new(WindowInit {
            html: Some(PAGE.into()),
            width: 800,
            color_scheme: Some(scheme.into()),
            engines: vec![Engine::Style],
            ..Default::default()
        })?;
        let p = window.document().query_selector("p")?.unwrap();
        let style = window.get_computed_style(&p, None)?;
        let get = |name| style.get_property_value(name);
        println!("{scheme}: {} {} {}", get("color")?, get("width")?, get("margin-left")?);
    }
    Ok(())
}
