// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Apply CSS and read computed styles.
//!
//! The `Style` engine is one of the engines you list when you create the `Window`. With it, `get_computed_style` gives
//! what a browser gives a page's script: the value of every property after the cascade, with `em`, `vw`, `inherit` and
//! media queries resolved against the element and the window's settings.
//!
//! Run it with `cargo run -p margen-examples --bin computed_style`.

use margen::{DomException, Engine, Window, WindowInit};

#[path = "../common.rs"]
mod common;
use common::{expect, PAGE};

/// A window on the page with the given colour scheme, running the style engine.
fn open(color_scheme: &str) -> Result<Window, DomException> {
    Window::new(WindowInit {
        html: Some(PAGE.into()),
        base_url: Some("https://example.com/users/".into()),
        width: 800,
        height: 600,
        color_scheme: Some(color_scheme.into()),
        engines: vec![Engine::Style],
        ..Default::default()
    })
}

fn main() -> Result<(), DomException> {
    let window = open("light")?;
    let document = window.document();
    let card = document.query_selector(".card")?.expect("the page has a card");
    let heading = card.query_selector("h1")?.expect("the card has a heading");
    let link = card.query_selector("a")?.expect("the card has a link");

    // A computed style is a `CSSStyleDeclaration`; values come back as the web serializes them.
    let style = window.get_computed_style(&card, None)?;
    expect("card color", style.get_property_value("color")?, "rgb(102, 51, 153)");
    expect("card display", style.get_property_value("display")?, "block");
    // `50vw` is half of the 800 pixel wide window.
    expect("card width", style.get_property_value("width")?, "400px");

    // `2em` is twice the 16 pixel default font size, and `1em` of the margin is the heading's own font size.
    let style = window.get_computed_style(&heading, None)?;
    expect("heading font-size", style.get_property_value("font-size")?, "32px");
    expect("heading margin-left", style.get_property_value("margin-left")?, "32px");

    // `color: inherit` takes the card's colour.
    let style = window.get_computed_style(&link, None)?;
    expect("link color", style.get_property_value("color")?, "rgb(102, 51, 153)");

    // The window's settings take part in the cascade: the media query matches a window that prefers a dark scheme.
    let dark = open("dark")?;
    let dark_card = dark.document().query_selector(".card")?.expect("the page has a card");
    expect("card color in a dark window", dark.get_computed_style(&dark_card, None)?.get_property_value("color")?, "rgb(255, 255, 255)");
    Ok(())
}
