// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use std::cell::Cell;
use std::rc::Rc;

use margen::dom::{Event, EventInit, EventListener};
use margen::{DomException, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let html = Some("<form><button>Buy</button></form>".into());
    let window = Window::new(WindowInit { html, ..Default::default() })?;
    let document = window.document();
    let form = document.query_selector("form")?.unwrap();
    let button = document.query_selector("button")?.unwrap();

    let clicks = Rc::new(Cell::new(0));
    let seen = clicks.clone();
    let listener = EventListener::new(move |event| {
        seen.set(seen.get() + 1);
        println!("heard {}", event.type_());
    });
    form.add_event_listener("click", Some(&listener), None)?;

    let bubbling = EventInit { bubbles: true, ..Default::default() };
    button.dispatch_event(&Event::new("click", Some(&bubbling))?)?;
    println!("{} click", clicks.get());
    Ok(())
}
