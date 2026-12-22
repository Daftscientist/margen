//! Recording a page needs the painters, which are a crate above this one. On its own this crate has the display
//! list and the recorder, and `record` says which engine is missing instead of painting nothing. This file is its
//! own test process, and nothing in this crate installs a page painter.

use paintlist::{has_page_painter, record, RecordError};

#[test]
fn recording_without_the_painters_names_what_is_missing() {
    assert!(!has_page_painter());

    // Without a page painter the target is not read, so no document is needed to ask.
    // SAFETY: no page painter is installed, so the pointer is never followed.
    let answer = unsafe { record(std::ptr::null_mut()) };
    let error = answer.expect_err("nothing in this crate can paint a page");
    assert_eq!(error, RecordError::NoPagePainter);
    assert!(error.to_string().contains("paintcompose"), "the message names the engine to add: {error}");
}

#[test]
fn the_errors_are_told_apart() {
    assert_ne!(RecordError::NoPagePainter, RecordError::NotPaintable);
    assert!(RecordError::NotPaintable.to_string().contains("window or an element"));
}
