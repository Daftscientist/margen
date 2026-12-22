//! A program that gives the engine a thread of its own (`margen_init_document_thread`): calls on that thread are
//! direct, and a call from any other thread fails with an error instead of waiting for a thread that cannot serve it.
//!
//! The choice holds for the whole process, so this file has one test.

use margen::dom::Document;
use margen::{Window, WindowInit};
use std::panic::AssertUnwindSafe;
use std::sync::mpsc;
use std::thread;
use std::time::Duration;

/// Runs `f` on another thread, and fails instead of hanging if it never returns.
fn elsewhere<T: Send + 'static>(f: impl FnOnce() -> T + Send + 'static) -> T {
    let (sender, receiver) = mpsc::channel();
    thread::spawn(move || sender.send(f()));
    receiver.recv_timeout(Duration::from_secs(30)).expect("the call from the other thread returned")
}

#[test]
fn a_thread_of_the_programs_own_can_be_the_document_thread() {
    assert!(margen_abi::init_document_thread());
    assert!(margen_abi::is_document_thread());

    // Another thread comes first, before anything has run on this one: it gets an answer, not a wait.
    assert!(elsewhere(|| margen_abi::run_on_document_thread(|| ())).is_none());
    assert!(!elsewhere(margen::init));

    // This thread has the whole library, the window included.
    let window = Window::new(WindowInit { html: Some("<p id=mine></p>".into()), ..Default::default() }).unwrap();
    let id = |document: &Document| document.query_selector("p").unwrap().unwrap().id();
    assert_eq!(id(&window.document()), "mine");
    assert_eq!(window.batch(id).unwrap(), "mine");

    // Copying a handle there would take no reference and still release one: it panics instead.
    let (document, copy) = (window.document(), window.clone());
    assert!(elsewhere(move || std::panic::catch_unwind(AssertUnwindSafe(|| document.clone())).is_err()));
    assert!(elsewhere(move || std::panic::catch_unwind(AssertUnwindSafe(|| copy.clone())).is_err()));
    let batched = window.clone();
    assert!(elsewhere(move || batched.batch(|_| ()).is_err()), "batch reports that it cannot run, without panicking");
    assert_eq!(id(&window.document()), "mine");

    let document = window.document();
    let error = elsewhere(move || document.query_selector("p").err()).expect("a call from another thread fails");
    assert_eq!(error.name, "InvalidStateError");
    let error = elsewhere(|| Window::new(WindowInit::default()).err()).expect("so does making a window");
    assert_eq!(error.name, "InvalidStateError");
    assert_eq!(id(&window.document()), "mine");
}
