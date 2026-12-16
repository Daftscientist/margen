//! Strings: UTF-8 with a length in both directions, null distinct from empty, invalid input replaced.
mod common;
use common::*;
use margen_abi::{with_str_slice, Str, StrSlice};

#[test]
fn round_trips_unicode() {
    on_document_thread(|| {
        let object = new_object("caf\u{e9}-\u{1f600}-\u{65e5}\u{672c}").unwrap();
        assert_eq!(name(&object), "caf\u{e9}-\u{1f600}-\u{65e5}\u{672c}");
    });
}

#[test]
fn embedded_nul_is_kept() {
    on_document_thread(|| {
        let object = new_object("a").unwrap();
        set_name(&object, "a\0b").unwrap();
        assert_eq!(name(&object), "a\0b");
    });
}

#[test]
fn invalid_utf8_becomes_replacement_character() {
    on_document_thread(|| {
        let object = new_object("a").unwrap();
        let status = unsafe { margen_test_object_set_name(object.as_ptr(), Str::from_bytes(b"x\xffy\xc3")) };
        assert_eq!(status, 0);
        assert_eq!(name(&object), "x\u{fffd}y\u{fffd}");
    });
}

#[test]
fn null_and_empty_are_different() {
    on_document_thread(|| {
        let object = new_object("a").unwrap();
        assert_eq!(nickname(&object), None);
        set_nickname(&object, Some("")).unwrap();
        assert_eq!(nickname(&object), Some(String::new()));
        set_nickname(&object, Some("bee")).unwrap();
        assert_eq!(nickname(&object), Some("bee".to_owned()));
        set_nickname(&object, None).unwrap();
        assert_eq!(nickname(&object), None);
    });
}

#[test]
fn owned_strings_are_nul_terminated() {
    on_document_thread(|| {
        let object = new_object("hello").unwrap();
        let owned = unsafe { margen_test_object_name(object.as_ptr()) };
        assert_eq!(owned.as_str(), Some("hello"));
        let terminated = unsafe { std::ffi::CStr::from_ptr(owned.as_str().unwrap().as_ptr().cast()) };
        assert_eq!(terminated.to_str(), Ok("hello"));
        assert_eq!(format!("{owned:?}"), "\"hello\"");
    });
}

#[test]
fn string_arrays_out() {
    on_document_thread(|| {
        let object = new_object("one-two-three").unwrap();
        assert_eq!(name_parts(&object).unwrap(), ["one", "two", "three"]);
        set_name(&object, "single").unwrap();
        assert_eq!(name_parts(&object).unwrap(), ["single"]);
    });
}

#[test]
fn string_slices_in() {
    on_document_thread(|| {
        let joined = with_str_slice(&["a", "", "\u{e9}"], |slice| unsafe { margen_test_join(slice) });
        assert_eq!(joined.as_str(), Some("a--\u{e9}"));
        let empty = unsafe { margen_test_join(StrSlice::NULL) };
        assert_eq!(empty.as_str(), Some(""));
    });
}

#[test]
fn str_constructors() {
    assert!(Str::NULL.is_null());
    assert_eq!(Str::NULL.as_bytes(), None);
    assert_eq!(Str::from("").as_bytes(), Some(&b""[..]));
    assert!(!Str::from("").is_null());
    assert_eq!(Str::from(Some("x")).as_bytes(), Some(&b"x"[..]));
    assert!(Str::from(None::<&str>).is_null());
    assert_eq!(format!("{:?}", Str::new("q")), "\"q\"");
    assert_eq!(format!("{:?}", Str::NULL), "null");
}
