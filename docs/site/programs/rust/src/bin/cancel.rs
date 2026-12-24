// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::dom::{Event, EventInit, EventListener};
use margen::{DomException, Window, WindowInit};

fn main() -> Result<(), DomException> {
    let html = Some("<form></form>".into());
    let window = Window::new(WindowInit { html, ..Default::default() })?;
    let form = window.document().query_selector("form")?.unwrap();

    let refuse = EventListener::new(|event| event.prevent_default().unwrap());
    form.add_event_listener("submit", Some(&refuse), None)?;

    let init = EventInit { cancelable: true, ..Default::default() };
    let allowed = form.dispatch_event(&Event::new("submit", Some(&init))?)?;
    println!("submit allowed: {allowed}");
    Ok(())
}
