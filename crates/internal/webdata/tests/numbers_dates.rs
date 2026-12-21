//! The HTML number and date value types: `Decimal` (the exact decimal arithmetic of `<input type=number>` and
//! `step`), `DateComponents` (the values of date, time, month, week and datetime-local inputs) and
//! `DateTimeFormat` (the reader of LDML date patterns), through the test fixture `tests/fixture/values_fixture.cpp`.

use std::ffi::{c_char, c_long, CString};

#[link(name = "margen_webdata_test_fixture", kind = "static")]
extern "C" {
    fn margen_test_decimal(a: *const c_char, op: c_char, b: *const c_char, out: *mut c_char, size: usize) -> c_long;
    fn margen_test_decimal_compare(a: *const c_char, b: *const c_char) -> i32;
    fn margen_test_decimal_from_double(value: f64, out: *mut c_char, size: usize) -> c_long;
    fn margen_test_decimal_to_double(text: *const c_char) -> f64;
    fn margen_test_date_value(kind: u32, value: *const c_char, out: *mut c_char, size: usize) -> c_long;
    fn margen_test_date_number(kind: u32, value: *const c_char) -> f64;
    fn margen_test_date_from_number(kind: u32, number: f64, out: *mut c_char, size: usize) -> c_long;
    fn margen_test_ldml_tokens(pattern: *const c_char, out: *mut c_char, size: usize) -> c_long;
}

// Make sure the crate's own library (and WTF under it) is part of the link.
use webdata as _;

const DATE: u32 = 0;
const DATETIME_LOCAL: u32 = 1;
const MONTH: u32 = 2;
const TIME: u32 = 3;
const WEEK: u32 = 4;

fn c(text: &str) -> CString {
    CString::new(text).unwrap()
}

/// Call a fixture function that writes a string into a buffer; `None` when it has no result.
fn out(f: impl FnOnce(*mut c_char, usize) -> c_long) -> Option<String> {
    let mut buffer = vec![0u8; 256];
    let length = f(buffer.as_mut_ptr().cast(), buffer.len());
    if length < 0 {
        return None;
    }
    buffer.truncate(length as usize);
    Some(String::from_utf8(buffer).unwrap())
}

fn decimal(a: &str, op: char, b: &str) -> String {
    let (a, b) = (c(a), c(b));
    out(|o, n| unsafe { margen_test_decimal(a.as_ptr(), op as c_char, b.as_ptr(), o, n) }).unwrap()
}

fn date_value(kind: u32, value: &str) -> Option<String> {
    let value = c(value);
    out(|o, n| unsafe { margen_test_date_value(kind, value.as_ptr(), o, n) })
}

fn date_number(kind: u32, value: &str) -> f64 {
    let value = c(value);
    unsafe { margen_test_date_number(kind, value.as_ptr()) }
}

fn date_from_number(kind: u32, number: f64) -> Option<String> {
    out(|o, n| unsafe { margen_test_date_from_number(kind, number, o, n) })
}

fn ldml(pattern: &str) -> Option<String> {
    let pattern = c(pattern);
    out(|o, n| unsafe { margen_test_ldml_tokens(pattern.as_ptr(), o, n) })
}

#[test]
fn decimal_arithmetic_is_exact() {
    assert_eq!(decimal("0.1", '+', "0.2"), "0.3");
    assert_eq!(decimal("1.5", '*', "4"), "6");
    assert_eq!(decimal("1", '/', "4"), "0.25");
    assert_eq!(decimal("10", '%', "3"), "1");
    assert_eq!(decimal("0.3", '-', "0.1"), "0.2");
    assert_eq!(decimal("1e3", '+', "0"), "1000");
    assert_eq!(decimal("-2.5", 'f', "0"), "-3");
    assert_eq!(decimal("-2.5", 'c', "0"), "-2");
    assert_eq!(decimal("2.5", 'r', "0"), "3");
    assert_eq!(decimal("-2.5", 'r', "0"), "-3");
    assert_eq!(decimal("-2.5", 'a', "0"), "2.5");
    assert_eq!(decimal("2.5", 'n', "0"), "-2.5");
    assert_eq!(decimal("abc", '+', "1"), "NaN");

    let compare = |a: &str, b: &str| {
        let (a, b) = (c(a), c(b));
        unsafe { margen_test_decimal_compare(a.as_ptr(), b.as_ptr()) }
    };
    assert_eq!(compare("2", "10"), -1);
    assert_eq!(compare("1.0", "1"), 0);
    assert_eq!(compare("-1", "-2"), 1);

    assert_eq!(out(|o, n| unsafe { margen_test_decimal_from_double(0.1, o, n) }).unwrap(), "0.1");
    let quarter = c("0.25");
    assert_eq!(unsafe { margen_test_decimal_to_double(quarter.as_ptr()) }, 0.25);
}

#[test]
fn date_and_time_values_parse_and_serialise() {
    assert_eq!(date_value(DATE, "2026-12-17").as_deref(), Some("2026-12-17"));
    assert_eq!(date_value(DATE, "2026-13-01"), None);
    assert_eq!(date_value(DATE, "2026-02-29"), None);
    assert_eq!(date_value(MONTH, "2026-02").as_deref(), Some("2026-02"));
    assert_eq!(date_value(WEEK, "2026-W05").as_deref(), Some("2026-W05"));
    assert_eq!(date_value(WEEK, "2026-W54"), None);
    assert_eq!(date_value(TIME, "09:05:30").as_deref(), Some("09:05:30"));
    // Seconds that are zero are left out.
    assert_eq!(date_value(TIME, "09:05:00").as_deref(), Some("09:05"));
    assert_eq!(date_value(DATETIME_LOCAL, "2026-12-17T09:05").as_deref(), Some("2026-12-17T09:05"));
}

#[test]
fn date_and_time_values_convert_to_and_from_numbers() {
    assert_eq!(date_number(DATE, "2026-12-17"), 1_797_465_600_000.0);
    assert_eq!(date_number(DATETIME_LOCAL, "2026-12-17T09:05"), 1_797_498_300_000.0);
    assert_eq!(date_number(MONTH, "2026-02"), ((2026 - 1970) * 12 + 1) as f64);
    assert_eq!(date_number(TIME, "09:05"), ((9 * 60 + 5) * 60_000) as f64);
    assert!(date_number(DATE, "not a date").is_nan());

    assert_eq!(date_from_number(DATE, 0.0).as_deref(), Some("1970-01-01"));
    assert_eq!(date_from_number(DATE, 1_797_465_600_000.0).as_deref(), Some("2026-12-17"));
    assert_eq!(date_from_number(MONTH, 673.0).as_deref(), Some("2026-02"));
    assert_eq!(date_from_number(TIME, 32_700_000.0).as_deref(), Some("09:05"));
}

#[test]
fn ldml_patterns_are_read_into_fields_and_literals() {
    assert_eq!(ldml("yyyy-MM-dd").as_deref(), Some("y4 '-' M2 '-' d2"));
    assert_eq!(ldml("h:mm a").as_deref(), Some("h1 ':' m2 ' ' a1"));
    assert_eq!(ldml("MMMM y").as_deref(), Some("M4 ' ' y1"));
}
