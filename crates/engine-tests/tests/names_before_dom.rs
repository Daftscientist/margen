//! The order that used to stop a program: crates that had engine threads of their own used first, then the DOM.
//!
//! When `webnames`, `cssparse` and `textshape` each started their own thread and made it WebKit's main thread, a program
//! that used one of them before `domtree` stopped at the first DOM call ("another thread is already WebKit's main
//! thread"). Now they all share the one engine thread, so the order does not matter. This program has one test, so
//! the order is the one written here.

mod common;

use common::{ahem_width, private_fonts};

#[test]
fn the_dom_works_after_the_other_crates_started_the_engine() {
    private_fonts();
    // The first native calls of the process: the name tables, the CSS parser and the font layer start the engine.
    assert_eq!(webnames::tag("textarea").unwrap().name(), "textarea");
    assert_eq!(cssparse::parse_declarations("COLOR: Red; margin: 0").as_deref(), Some("color: red; margin: 0px;"));
    assert!((ahem_width("AB", 8.0) - 16.0).abs() < 0.01);
    assert_eq!(webdata::origin("https://example.test:443/x").serialization, "https://example.test");

    // Then the DOM, which builds on the same name tables in the same atom table.
    let document = domtree::Document::new("https://example.test/");
    markdom::parse_html_document(&document, "<!doctype html><textarea>text</textarea>").unwrap();
    let textarea = document.node().query_selector("textarea").unwrap().unwrap();
    assert_eq!(textarea.node_name(), "TEXTAREA");
    assert_eq!(textarea.text_content(), "text");
}
