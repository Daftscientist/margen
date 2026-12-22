// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Change the document and its styles through the web API, and see the result.
//!
//! The document is live. A computed style you hold follows every change to the document, so reading it again shows
//! what the change did to the cascade, without asking the window anything.
//!
//! Run it with `cargo run -p margen-examples --bin change_document`.

use margen::cssom::{CssStyleProperties, HtmlElementCssom};
use margen::dom::Element;
use margen::html::HtmlElement;
use margen::{DomException, Engine, Window, WindowInit};

#[path = "../common.rs"]
mod common;
use common::{child_tags, expect, PAGE};

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit {
        html: Some(PAGE.into()),
        base_url: Some("https://example.com/users/".into()),
        width: 800,
        height: 600,
        engines: vec![Engine::Style],
        ..Default::default()
    })?;
    let document = window.document();
    let card = document.query_selector(".card")?.expect("the page has a card");

    // Take the card's computed style once. It is live, so it shows the card as it is whenever it is read.
    let style = window.get_computed_style(&card, None)?;
    expect("before", format!("class={} color={}", card.class_name(), style.get_property_value("color")?), "class=card color=rgb(102, 51, 153)");

    // Change the document: a class turns on the `.card.active` rule.
    card.class_list().add(&["active"])?;
    expect("after class_list.add", format!("class={} color={}", card.class_name(), style.get_property_value("color")?), "class=card active color=rgb(255, 99, 71)");

    // Change a style: an HTML element's `style` is a `CSSStyleDeclaration` over its `style` attribute, and an inline style
    // beats the style sheet's rules. Removing the property gives the sheet's rule back.
    let inline = inline_style(&card);
    inline.set_property("color", "teal", None)?;
    expect("after style.set_property", format!("class={} color={}", card.class_name(), style.get_property_value("color")?), "class=card active color=rgb(0, 128, 128)");
    inline.remove_property("color")?;
    expect("after style.remove_property", format!("class={} color={}", card.class_name(), style.get_property_value("color")?), "class=card active color=rgb(255, 99, 71)");

    // Change text.
    let heading = card.query_selector("h1")?.expect("the card has a heading");
    heading.set_text_content(Some("Ada, Countess of Lovelace"))?;
    expect("heading", heading.text_content().unwrap_or_default(), "Ada, Countess of Lovelace");

    // Add an element: create it, give it text and a style, and append it to the card.
    let note = document.create_element("p", None)?;
    note.set_text_content(Some("Wrote the first program."))?;
    inline_style(&note).set_property("font-weight", "bold", None)?;
    card.append_child(&note)?;
    expect("children after appending", child_tags(&card)?, "H1, P, A, P");
    expect("new paragraph font-weight", window.get_computed_style(&note, None)?.get_property_value("font-weight")?, "700");

    // Remove an element: it leaves the document and `query_selector` no longer finds it.
    let link = card.query_selector("a")?.expect("the card has a link");
    link.remove()?;
    expect("children after removing the link", child_tags(&card)?, "H1, P, P");
    assert!(card.query_selector("a")?.is_none(), "the link is gone");
    Ok(())
}

/// The element's `style` property, which only HTML elements have: `Element` is viewed as an `HTMLElement` first.
fn inline_style(element: &Element) -> CssStyleProperties {
    HtmlElement::downcast(element).expect("the page's elements are HTML elements").style()
}
