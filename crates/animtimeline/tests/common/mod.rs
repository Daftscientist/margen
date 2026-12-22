//! Helpers the animation tests share: a styled document with the animation layer registered, and element and value readers.

#![allow(dead_code)]

use animtimeline::EventRecorder;
use cssstyle::{computed_value, set_viewport};
use domtree::{Document, Node};
use std::io::Write;
use std::sync::{Mutex, MutexGuard};

static ONE_AT_A_TIME: Mutex<()> = Mutex::new(());

/// Starts a test: the tests of one file run one after another, and the name of the one that starts is written straight to
/// standard error (past the test harness's capture), so that a crash in native code names the test that caused it.
pub fn begin(name: &str) -> MutexGuard<'static, ()> {
    static HOOK: std::sync::Once = std::sync::Once::new();
    // A failed assertion is written the same way, so that it is not lost when a later test crashes the process.
    HOOK.call_once(|| {
        let default = std::panic::take_hook();
        std::panic::set_hook(Box::new(move |info| {
            let _ = writeln!(std::io::stderr(), "  PANIC {info}");
            default(info);
        }));
    });
    let guard = ONE_AT_A_TIME.lock().unwrap_or_else(|poisoned| poisoned.into_inner());
    let _ = writeln!(std::io::stderr(), "test {name} starts");
    guard
}

/// A document parsed from `markup`, with an 800x600 viewport and the animation layer registered before the parser inserts
/// the style sheets, so that no style change is missed.
pub fn document(markup: &str) -> Document {
    animtimeline::ANIMATION_LAYER.ensure();
    let doc = Document::new("http://example.test/");
    set_viewport(&doc, 800, 600);
    markdom::parse_html_document(&doc, markup).unwrap();
    doc
}

pub fn element(doc: &Document, selector: &str) -> Node {
    doc.node().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

/// The computed value of `property` for the first element that matches `selector`.
pub fn value(doc: &Document, selector: &str, property: &str) -> String {
    computed_value(&element(doc, selector), property).unwrap()
}

/// The events recorded since the last call, as (type, target id, name, elapsed time in seconds).
pub fn events(recorder: &EventRecorder) -> Vec<(String, String, String, f64)> {
    recorder
        .take()
        .into_iter()
        .map(|event| {
            let id = event.target.as_ref().and_then(|target| target.attribute("id")).unwrap_or_default();
            (event.kind, id, event.name, event.elapsed_time)
        })
        .collect()
}

pub fn event(kind: &str, id: &str, name: &str, elapsed_time: f64) -> (String, String, String, f64) {
    (kind.to_string(), id.to_string(), name.to_string(), elapsed_time)
}
