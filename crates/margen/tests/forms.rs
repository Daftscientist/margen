// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! Submitting a form in a window. Nothing is sent, because a window goes to no other page, but the events come as in a browser, and the
//! values of the form are collected for the formdata event.

use std::sync::{Arc, Mutex, MutexGuard};

use margen::dom::{Document, Element, EventListener};
use margen::html::{DomImplementationHtml, FormData, FormDataEvent, HtmlElement, HtmlFormElement};
use margen::{Engine, Window, WindowInit};

/// The tests count the blobs of the whole process, so they take turns.
static TURN: Mutex<()> = Mutex::new(());

fn turn() -> MutexGuard<'static, ()> {
    TURN.lock().unwrap_or_else(|poisoned| poisoned.into_inner())
}

/// How many blobs (files and the like) the engine holds. An empty file input adds an empty file to the form's values.
fn blobs() -> usize {
    margen_wtf::engine::run(|| unsafe { domtree::sys::margen_dom_blob_count() })
}

const FORM: &str = "<!doctype html><form><input name=text value=words><input type=file name=file><input type=file name=files multiple>\
                    <button name=button value=pressed>Send</button></form>";

fn element(document: &Document, selector: &str) -> Element {
    document.query_selector(selector).unwrap().unwrap()
}

fn form(document: &Document) -> HtmlFormElement {
    HtmlFormElement::downcast(&element(document, "form")).unwrap()
}

/// Submits the form of a window with a listener for each event, and says which events came and what the formdata event held.
fn events_of(submit: impl Fn(&Document), engines: &[Engine]) -> Vec<String> {
    let window = Window::new(WindowInit { html: Some(FORM.into()), engines: engines.to_vec(), ..Default::default() }).unwrap();
    let document = window.document();
    let seen = Arc::new(Mutex::new(Vec::new()));
    for name in ["submit", "formdata"] {
        let seen = seen.clone();
        let listener = EventListener::new(move |event| {
            let mut text = event.type_();
            if let Some(event) = FormDataEvent::downcast(event) {
                let data = event.form_data();
                for name in ["text", "file", "files", "button"] {
                    if data.has(name).unwrap() {
                        text.push(' ');
                        text.push_str(name);
                    }
                }
            }
            seen.lock().unwrap().push(text);
        });
        document.add_event_listener(name, Some(&listener), None).unwrap();
    }
    submit(&document);
    let seen = seen.lock().unwrap().clone();
    seen
}

#[test]
fn a_form_with_a_file_input_can_be_submitted() {
    let _turn = turn();
    let before = blobs();
    for engines in [&[][..], &[Engine::Style, Engine::Layout]] {
        // submit() asks nobody: no submit event, and no button.
        assert_eq!(events_of(|document| form(document).submit().unwrap(), engines), ["formdata text file files"]);
        assert_eq!(events_of(|document| form(document).request_submit(None).unwrap(), engines), ["submit", "formdata text file files"]);
        let button = |document: &Document| HtmlElement::downcast(&element(document, "button")).unwrap();
        assert_eq!(
            events_of(|document| form(document).request_submit(Some(&button(document))).unwrap(), engines),
            ["submit", "formdata text file files button"]
        );
        assert_eq!(events_of(|document| button(document).click().unwrap(), engines), ["submit", "formdata text file files button"]);
    }
    assert_eq!(blobs(), before, "a file of the form's values stayed behind");
}

#[test]
fn form_data_holds_the_empty_file_of_a_file_input() {
    let _turn = turn();
    let before = blobs();
    let window = Window::new(WindowInit { html: Some(FORM.into()), ..Default::default() }).unwrap();
    let document = window.document();
    // A document without a window has forms too.
    let other = document.implementation().create_html_document(Some("")).unwrap();
    let other: &Document = &other;
    let copy = other.import_node(&element(&document, "form"), Some(&margen::dom::BoolOrImportNodeOptions::Bool(true))).unwrap();
    element(other, "body").append_child(&copy).unwrap();
    for document in [&document, other] {
        let data = FormData::new(document, Some(&form(document)), None).unwrap();
        assert!(data.has("file").unwrap() && data.has("files").unwrap() && !data.has("button").unwrap());
        assert_eq!(blobs(), before + 2, "one empty file for each input");
        data.delete("file").unwrap();
        assert!(!data.has("file").unwrap());
        drop(data);
        assert_eq!(blobs(), before);
        form(document).submit().unwrap();
        assert_eq!(blobs(), before);
    }
}

#[test]
fn a_submitted_form_goes_with_its_window() {
    let _turn = turn();
    let alive = Arc::new(());
    let watch = Arc::downgrade(&alive);
    let window = Window::new(WindowInit { html: Some(FORM.into()), ..Default::default() }).unwrap();
    let form = form(&window.document());
    form.add_event_listener("x", Some(&EventListener::new(move |_| drop(alive.clone()))), None).unwrap();
    form.submit().unwrap();
    form.request_submit(None).unwrap();
    drop(form);
    drop(window);
    assert!(watch.upgrade().is_none(), "the submission kept the document alive");
}
