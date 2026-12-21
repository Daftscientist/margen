//! Errors: status codes, the thread's last error, and DomException.
mod common;
use common::*;
use margen_abi::{check, set_last_error, status_name, DomException, ErrorCode};

#[test]
fn failing_constructor_reports_name_and_message() {
    on_document_thread(|| {
        let error = new_object("").unwrap_err();
        assert_eq!(error.code, ErrorCode::Syntax);
        assert_eq!(error.name, "SyntaxError");
        assert_eq!(error.message, "The name is empty.");
        assert_eq!(error.to_string(), "SyntaxError: The name is empty.");
    });
}

#[test]
fn failing_constructor_leaves_out_parameter_untouched() {
    on_document_thread(|| {
        let sentinel = 0x1000 as *mut margen_test_object;
        let mut result = sentinel;
        let status = unsafe { margen_test_object_new(margen_abi::Str::new("has space"), &mut result) };
        assert_eq!(status, ErrorCode::InvalidCharacter.status());
        assert_eq!(result, sentinel);
    });
}

#[test]
fn failing_setter_changes_nothing() {
    on_document_thread(|| {
        let object = new_object("ok").unwrap();
        let error = set_name(&object, "two words").unwrap_err();
        assert_eq!(error.code, ErrorCode::InvalidCharacter);
        assert_eq!(error.message, "The name contains whitespace.");
        assert_eq!(name(&object), "ok");
    });
}

#[test]
fn success_keeps_the_last_error() {
    on_document_thread(|| {
        let _ = new_object("");
        let object = new_object("fine").unwrap();
        set_name(&object, "still-fine").unwrap();
        let last = DomException::last().expect("a failure happened on this thread");
        assert_eq!(last.code, ErrorCode::Syntax);
        let missing = fire(&object, 1).unwrap_err();
        assert_eq!(missing.code, ErrorCode::NotFound);
        assert_eq!(DomException::last().unwrap(), missing, "the next failure replaces it");
    });
}

#[test]
fn last_error_is_per_thread() {
    on_document_thread(|| {
        let _ = new_object("");
    });
    // This test's own thread has never failed.
    assert_eq!(DomException::last(), None);
    std::thread::spawn(|| {
        assert_eq!(DomException::last(), None);
        set_last_error(ErrorCode::Range, "only here");
        assert_eq!(DomException::last().unwrap().message, "only here");
    })
    .join()
    .unwrap();
    assert_eq!(DomException::last(), None);
}

#[test]
fn set_last_error_from_rust() {
    let status = set_last_error(ErrorCode::Type, "not a number");
    assert_eq!(status, 200);
    let error = check(status).unwrap_err();
    assert_eq!(error, DomException { code: ErrorCode::Type, name: "TypeError".into(), message: "not a number".into() });
    assert_eq!(check(0), Ok(()));
}

#[test]
fn a_status_without_its_message_still_has_a_name() {
    // The last error on this thread is a different failure, so its message is not attached to this one.
    set_last_error(ErrorCode::Range, "a range problem");
    let error = DomException::from_status(ErrorCode::NotFound.status());
    assert_eq!((error.code, error.name.as_str(), error.message.as_str()), (ErrorCode::NotFound, "NotFoundError", ""));
    assert_eq!(error.to_string(), "NotFoundError");
}

#[test]
fn rust_and_library_agree_on_every_status() {
    for status in -1..1000 {
        let code = ErrorCode::from_status(status);
        assert_eq!(code.status(), status);
        match status_name(status) {
            Some(name) => {
                assert_eq!(code.name(), name, "status {status}");
                let reverse = unsafe { margen_abi::sys::margen_status_from_name(margen_abi::Str::new(name)) };
                assert_eq!(reverse, status);
            }
            None => assert!(matches!(code, ErrorCode::Other(_)), "status {status} is known to Rust but not to the library"),
        }
    }
    let unknown = unsafe { margen_abi::sys::margen_status_from_name(margen_abi::Str::new("NoSuchError")) };
    assert_eq!(unknown, ErrorCode::Unknown.status());
}

#[test]
fn header_and_rust_agree_on_every_status() {
    // Every `#define MARGEN_<NAME> <number>` error code in abi.h has the same number and name in Rust.
    let header = std::fs::read_to_string(concat!(env!("CARGO_MANIFEST_DIR"), "/include/margen/abi.h")).unwrap();
    let mut seen = 0;
    for line in header.lines() {
        let mut words = line.split_whitespace();
        let (Some("#define"), Some(macro_name), Some(value)) = (words.next(), words.next(), words.next()) else { continue };
        let is_code = macro_name.ends_with("_ERR") || macro_name.ends_with("_ERROR");
        let Ok(status) = value.parse::<i32>() else { continue };
        if !is_code {
            continue;
        }
        let code = ErrorCode::from_status(status);
        assert!(!matches!(code, ErrorCode::Other(_)), "{macro_name} = {status} is missing in Rust");
        assert_eq!(status_name(status), Some(code.name()), "{macro_name}");
        seen += 1;
    }
    assert_eq!(seen, 35, "every error code in abi.h was checked");
}
