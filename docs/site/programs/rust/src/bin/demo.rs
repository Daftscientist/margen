// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use std::process::Command;

use margen::dom::{Event, EventListener};
use margen::{DomException, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let html = std::fs::read_to_string("shop.html").unwrap();
    let init = WindowInit { html: Some(html), ..Default::default() };

    // [step open]
    let window = Window::new(init)?;
    // [step draw]
    Command::new("html-to-png").args(["--scale", "2", "shop.html", "shop.png"]).status().unwrap();
    // [step add]
    let lemon = window.document().create_element("button", None)?;
    // [step end]

    let button = lemon.clone();
    let sell_out = EventListener::new(move |_| button.class_list().add(&["sold"]).unwrap());
    // [step tap]
    lemon.add_event_listener("click", Some(&sell_out), None)?;
    // [step end]

    lemon.set_id("lemon")?;
    window.document().query_selector("body")?.unwrap().append_child(&lemon)?;
    lemon.dispatch_event(&Event::new("click", None)?)?;
    println!("{} {}", lemon.id(), lemon.class_name());
    Ok(())
}
