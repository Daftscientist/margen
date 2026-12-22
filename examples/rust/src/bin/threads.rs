// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Threads: any thread may use any object, and a listener runs on the thread that dispatched.
//!
//! The engine runs on a thread of its own, the document thread. A call from any other thread is handed to it and waits
//! for the result, so the handles (`Window`, `Element`, ...) are `Send` and `Sync`. `window.batch` runs many calls in
//! one hand-over.
//!
//! Run it with `cargo run -p margen-examples --bin threads`.

use std::sync::{Arc, Mutex};
use std::thread::{self, ThreadId};

use margen::dom::{Event, EventListener};
use margen::{DomException, Window, WindowInit};

#[path = "../common.rs"]
mod common;
use common::{expect, PAGE};

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit { html: Some(PAGE.into()), width: 800, height: 600, ..Default::default() })?;
    let document = window.document();
    let card = document.query_selector(".card")?.expect("the page has a card");

    // A listener runs synchronously, inside the call that dispatches the event, on the thread that made that call. So
    // its closure must be `Send`, and what it shares is an `Arc` and a `Mutex`.
    let ran_on: Arc<Mutex<Option<ThreadId>>> = Arc::default();
    let listener = {
        let ran_on = Arc::clone(&ran_on);
        EventListener::new(move |_event| *ran_on.lock().unwrap() = Some(thread::current().id()))
    };
    card.add_event_listener("profile-viewed", Some(&listener), None)?;
    assert_eq!(*ran_on.lock().unwrap(), None, "nothing has happened yet");
    card.dispatch_event(&Event::new("profile-viewed", None)?)?;
    // `dispatch_event` has returned, and the listener has already run.
    expect("the listener ran inside dispatch_event, on the thread that dispatched", (*ran_on.lock().unwrap() == Some(thread::current().id())).to_string(), "true");

    // Another thread uses the same document. A scoped thread borrows the handle; nothing needs a lock.
    let heading = card.query_selector("h1")?.expect("the card has a heading");
    thread::scope(|scope| {
        scope.spawn(|| {
            let words = heading.text_content().unwrap_or_default().split_whitespace().count();
            card.set_attribute("data-words", &words.to_string()).expect("the attribute is set");
        });
    });
    expect("another thread counted the words in the heading and wrote them in", card.get_attribute("data-words")?.unwrap_or_default(), "2");

    // Dispatched from another thread, the listener runs there.
    let dispatcher = thread::scope(|scope| {
        scope
            .spawn(|| {
                card.dispatch_event(&Event::new("profile-viewed", None).expect("an event")).expect("dispatched");
                thread::current().id()
            })
            .join()
            .expect("the thread ran")
    });
    expect("a listener dispatched by another thread ran on that thread", (*ran_on.lock().unwrap() == Some(dispatcher)).to_string(), "true");

    let made = thread::spawn(|| Window::new(WindowInit::default()).err().map(|error| error.name)).join().expect("the thread ran");
    expect("a window made on another thread", made.unwrap_or_else(|| "allowed".into()), "allowed");

    // Many calls in a row: one hand-over for all of them.
    let count = window.batch(|_| {
        for n in 0..100 {
            card.set_attribute("data-count", &(n + 1).to_string()).expect("the attribute is set");
        }
        card.get_attribute("data-count").expect("the attribute is read").unwrap_or_default()
    })?;
    expect("data-count after a batch of 100 updates", count, "100");
    Ok(())
}
