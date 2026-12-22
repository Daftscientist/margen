// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use std::sync::atomic::{AtomicU32, Ordering};
use std::sync::Arc;

use margen::dom::{Event, EventInit, EventListener};
use margen::{DomException, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let html = Some("<form><button>Buy</button></form>".into());
    let window = Window::new(WindowInit { html, ..Default::default() })?;
    let document = window.document();
    let form = document.query_selector("form")?.unwrap();
    let button = document.query_selector("button")?.unwrap();

    let clicks = Arc::new(AtomicU32::new(0));
    let seen = clicks.clone();
    let listener = EventListener::new(move |event| {
        seen.fetch_add(1, Ordering::Relaxed);
        println!("heard {}", event.type_());
    });
    form.add_event_listener("click", Some(&listener), None)?;

    let bubbling = EventInit { bubbles: true, ..Default::default() };
    button.dispatch_event(&Event::new("click", Some(&bubbling))?)?;
    println!("{} click", clicks.load(Ordering::Relaxed));
    Ok(())
}
