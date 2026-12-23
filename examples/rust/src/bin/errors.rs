// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Handle errors.
//!
//! A call that can fail returns `Result<T, DomException>`. The exception has the web's `name` (`"SyntaxError"`), the
//! legacy `code` and a `message` that says what went wrong. Nothing that is merely absent is an error: a selector that
//! matches nothing gives `None`, as `querySelector` gives `null`.
//!
//! Run it with `cargo run -p margen-examples --bin errors`.

use margen::{DomException, Engine, Window, WindowInit};

#[path = "../common.rs"]
mod common;
use common::{expect, PAGE};

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit { html: Some(PAGE.into()), width: 800, height: 600, ..Default::default() })?;
    let document = window.document();
    let card = document.query_selector(".card")?.expect("the page has a card");
    let heading = card.query_selector("h1")?.expect("the card has a heading");

    // Absent is not an error.
    let missing = document.query_selector(".missing")?;
    expect("query_selector(\".missing\")", if missing.is_none() { "no match, no error" } else { "found" }, "no match, no error");

    // These are errors, each with the name a browser gives it.
    expect("query_selector(\"!!\")", name_of(document.query_selector("!!")), "SyntaxError");
    expect("create_element(\"not a name\")", name_of(document.create_element("not a name", None)), "InvalidCharacterError");
    expect("appending the card to its own heading", name_of(heading.append_child(&card)), "HierarchyRequestError");

    // The window's engines are checked too. This window runs none, so it has no computed styles; the error names what to add.
    let error = window.get_computed_style(&card, None).err().expect("a window without the Style engine");
    expect("get_computed_style without the Style engine", error.name.clone(), "NotSupportedError");
    println!("  the message says: {}", error.message);
    assert!(error.message.contains("MARGEN_ENGINE_STYLE"), "the message names the engine to add");

    // A setting the window refuses is refused when it is made, with the error of the web for it.
    let sepia = WindowInit { color_scheme: Some("sepia".into()), ..Default::default() };
    expect("a colour scheme of \"sepia\"", name_of(Window::new(sepia)), "TypeError");
    // Layout works from computed styles, so a window that lists it must list Style too.
    let layout = WindowInit { engines: vec![Engine::Layout], ..Default::default() };
    expect("the Layout engine without the Style engine", name_of(Window::new(layout)), "NotSupportedError");
    Ok(())
}

/// The name of the error a call returned; a call that did not fail is a mistake in this example.
fn name_of<T>(result: Result<T, DomException>) -> String {
    match result {
        Ok(_) => panic!("the call was expected to fail"),
        Err(error) => error.name,
    }
}
