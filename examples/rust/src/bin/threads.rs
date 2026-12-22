// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The thread rules: one thread owns the document, and other threads get plain data.
//!
//! The thread that creates the first `Window` is the document thread. The engine does no locking, so every call on
//! every object of that document is made there, and the engine calls your listeners there too, from inside your own
//! call. Other threads cannot make a window, and what they work on is plain values (strings, numbers) that the
//! document thread hands them and takes back.
//!
//! Rust enforces this for you: the handles (`Window`, `Element`, ...) are not `Send`, so
//! `thread::spawn(move || element.tag_name())` does not compile.
//!
//! Run it with `cargo run -p margen-examples --bin threads`.

use std::cell::Cell;
use std::rc::Rc;
use std::thread::{self, ThreadId};

use margen::dom::{Event, EventListener};
use margen::{DomException, Window, WindowInit};

#[path = "../common.rs"]
mod common;
use common::{expect, PAGE};

fn main() -> Result<(), DomException> {
    // This thread makes the first window, so it is the document thread from here on.
    let document_thread = thread::current().id();
    let window = Window::new(WindowInit { html: Some(PAGE.into()), width: 800, height: 600, ..Default::default() })?;
    let document = window.document();
    let card = document.query_selector(".card")?.expect("the page has a card");

    // A listener runs on the document thread, synchronously, inside the call that dispatches the event. A closure that
    // only the document thread ever sees can share state the ordinary way, here an `Rc`.
    let ran_on: Rc<Cell<Option<ThreadId>>> = Rc::new(Cell::new(None));
    let listener = {
        let ran_on = Rc::clone(&ran_on);
        EventListener::new(move |_event| ran_on.set(Some(thread::current().id())))
    };
    card.add_event_listener("profile-viewed", Some(&listener), None)?;
    assert_eq!(ran_on.get(), None, "nothing has happened yet");
    card.dispatch_event(&Event::new("profile-viewed", None)?)?;
    // `dispatch_event` has returned, and the listener has already run.
    expect("the listener ran inside dispatch_event, on the document thread", (ran_on.get() == Some(document_thread)).to_string(), "true");

    // Another thread cannot make a window: the engine belongs to this one. Rust reports it as an error value.
    let refused = thread::spawn(|| Window::new(WindowInit::default()).err().map(|error| error.name)).join().expect("the thread ran");
    expect("a window made on another thread", refused.unwrap_or_else(|| "allowed".into()), "InvalidStateError");

    // What a worker can do: take a plain value, work on it, and hand a plain value back. The document thread reads
    // the text out, the worker counts, and the document thread writes the result in.
    let heading = card.query_selector("h1")?.expect("the card has a heading");
    let text = heading.text_content().unwrap_or_default();
    let words = thread::spawn(move || text.split_whitespace().count()).join().expect("the worker ran");
    expect("a worker counted the words in the heading", words.to_string(), "2");
    card.set_attribute("data-words", &words.to_string())?;
    expect("data-words, written on the document thread", card.get_attribute("data-words")?.unwrap_or_default(), "2");
    Ok(())
}
