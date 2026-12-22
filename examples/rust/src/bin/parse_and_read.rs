// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Parse HTML and read the document with the web's DOM.
//!
//! A `Window` is the one object you create: it parses the page you give it, as a browser would, and from there on
//! everything is the standard DOM with the web's names in Rust's spelling (`querySelector` is `query_selector`).
//!
//! Run it with `cargo run -p margen-examples --bin parse_and_read`.

use margen::html::HtmlAnchorElement;
use margen::{DomException, Window, WindowInit};

#[path = "../common.rs"]
mod common;
use common::{child_tags, expect, PAGE};

fn main() -> Result<(), DomException> {
    // The content, the settings of a browser window and, here, no engines: the document is only parsed.
    let window = Window::new(WindowInit {
        html: Some(PAGE.into()),
        base_url: Some("https://example.com/users/".into()),
        width: 800,
        height: 600,
        ..Default::default()
    })?;
    let document = window.document();
    println!("viewport: {} x {}", window.inner_width(), window.inner_height());

    // `query_selector` returns `Ok(None)` when nothing matches, and an error only for a selector that is not valid.
    let title = document.query_selector("title")?.expect("the page has a title");
    expect("title", title.text_content().unwrap_or_default(), "Ada Lovelace");

    let card = document.query_selector(".card")?.expect("the page has a card");
    expect("card", format!("<{}> id={} class={}", card.tag_name(), card.id(), card.class_name()), "<ARTICLE> id=profile class=card");

    // Elements are searched like documents are, and `text_content` joins the text of everything inside.
    let heading = card.query_selector("h1")?.expect("the card has a heading");
    expect("heading", heading.text_content().unwrap_or_default(), "Ada Lovelace");
    let paragraph = card.query_selector("p")?.expect("the card has a paragraph");
    expect("paragraph", paragraph.text_content().unwrap_or_default(), "Mathematician and first programmer.");

    // An attribute is what the page says; the `href` property is what the page means, resolved against the base URL.
    let link = card.query_selector("a")?.expect("the card has a link");
    expect("link text", link.text_content().unwrap_or_default(), "Profile");
    expect("link attribute href", link.get_attribute("href")?.unwrap_or_default(), "ada");
    // `href` belongs to the `<a>` element's own interface, so the element is viewed as one first.
    let anchor = HtmlAnchorElement::downcast(&link).expect("an <a> is an HTMLAnchorElement");
    expect("link property href", anchor.href(), "https://example.com/users/ada");

    expect("children of the card", child_tags(&card)?, "H1, P, A");
    Ok(())
}
