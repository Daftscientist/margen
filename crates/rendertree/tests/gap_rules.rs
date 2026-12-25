// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The geometry of the rules in the gaps of a container (CSS Gap Decorations): which pieces of a rule are painted, and
//! where each starts and ends. The containers are described in `fixture/gap_rules_fixture.cpp`.

// The code under test is in this crate's static library.
extern crate rendertree;

use std::ffi::{c_char, c_void};
use std::time::{Duration, Instant};

#[link(name = "margen_rendertree_gap_rules_fixture", kind = "static")]
extern "C" {
    fn margen_test_gap_rules(name: *const c_char, length: usize, write: extern "C" fn(*mut c_void, *const c_char, usize), context: *mut c_void);
}

/// The rules of the container called `name`, one piece per line: "axis gap/gaps at middle: start to end".
fn rules(name: &str) -> String {
    extern "C" fn write(context: *mut c_void, text: *const c_char, length: usize) {
        // SAFETY: `context` is the string below, and the fixture passes `length` bytes that live until this returns.
        let (result, bytes) = unsafe { (&mut *context.cast::<String>(), std::slice::from_raw_parts(text.cast::<u8>(), length)) };
        result.push_str(std::str::from_utf8(bytes).unwrap());
    }
    let mut result = String::new();
    // SAFETY: the name is passed with its length, and `write` is only called before the function returns.
    unsafe { margen_test_gap_rules(name.as_ptr().cast(), name.len(), write, (&raw mut result).cast()) };
    result
}

#[track_caller]
fn assert_rules(name: &str, expected: &[&str]) {
    assert_eq!(rules(name).lines().collect::<Vec<_>>(), expected, "{name}");
}

#[test]
fn a_spanning_item_breaks_the_rules_it_covers() {
    let rows = ["row 0/2 at 60: 0 to 120", "row 1/2 at 130: 0 to 120"];
    assert_rules("grid: normal", &[&["column 0/1 at 60: 0 to 50", "column 0/1 at 60: 140 to 190"][..], &rows[..]].concat());
    assert_rules("grid: none", &[&["column 0/1 at 60: 0 to 190"][..], &rows[..]].concat());
}

#[test]
fn rules_that_break_at_intersections_leave_the_crossing_gap_free() {
    assert_rules(
        "grid: intersection",
        &[
            "column 0/1 at 60: 0 to 50",
            "column 0/1 at 60: 140 to 190",
            "row 0/2 at 60: 0 to 50",
            "row 0/2 at 60: 70 to 120",
            "row 1/2 at 130: 0 to 50",
            "row 1/2 at 130: 70 to 120",
        ],
    );
}

#[test]
fn insets_differ_at_the_container_edge_and_at_a_crossing_gap() {
    // 5 pixels at the edge, half of the crossing gap of 20 pixels at the junctions.
    assert_rules(
        "grid: insets",
        &["column 0/1 at 60: 5 to 40", "column 0/1 at 60: 150 to 185", "row 0/2 at 60: 0 to 120", "row 1/2 at 130: 0 to 120"],
    );
    // Rules of 4 pixels that go on to the far side of the rule they cross.
    assert_rules(
        "grid: overlap-join",
        &["column 0/1 at 60: 0 to 62", "column 0/1 at 60: 58 to 120", "row 0/1 at 60: 0 to 62", "row 0/1 at 60: 58 to 120"],
    );
}

#[test]
fn rules_next_to_empty_cells_can_be_left_out() {
    assert_rules("grid: around", &["column 0/2 at 60: 0 to 120", "column 1/2 at 130: 0 to 50", "row 0/1 at 60: 0 to 120"]);
    assert_rules("grid: between", &["column 0/2 at 60: 0 to 50", "row 0/1 at 60: 0 to 50"]);
}

#[test]
fn a_page_break_cuts_column_rules_and_removes_the_row_gap_it_falls_in() {
    assert_rules(
        "grid: broken in a row and in a gap",
        &[
            "column 0/1 at 50: 1 to 99",
            "column 0/1 at 50: 101 to 199",
            "column 0/1 at 50: 201 to 249",
            "row 0/3 at 60: 0 to 100",
            // The gap at 190 is gone, and still takes the third of the listed rules.
            "row 1/3 at 130: 0 to 100",
        ],
    );
    assert_rules("flex: broken", &["column 0/2 at 60: 1 to 49", "column 1/2 at 47.5: 71 to 99", "column 1/2 at 47.5: 101 to 119"]);
}

#[test]
fn a_column_spanner_breaks_the_column_rules() {
    let rows = ["row 0/2 at 65: 0 to 200", "row 1/2 at 135: 0 to 200"];
    let mut columns = Vec::new();
    for column in ["column 0/2 at 65", "column 1/2 at 135"] {
        columns.extend(["0 to 40", "58 to 60", "70 to 130", "140 to 200"].map(|part| format!("{column}: {part}")));
    }
    let columns: Vec<&str> = columns.iter().map(String::as_str).collect();
    assert_rules("columns: normal", &[&columns[..], &rows[..]].concat());
    assert_rules("columns: none", &[&["column 0/2 at 65: 0 to 200", "column 1/2 at 135: 0 to 200"][..], &rows[..]].concat());
}

#[test]
fn every_flex_line_has_gaps_of_its_own() {
    assert_rules(
        "flex: rows",
        &["row 0/1 at 60: 0 to 40", "row 0/1 at 60: 70 to 120", "column 0/2 at 60: 0 to 50", "column 1/2 at 47.5: 70 to 120"],
    );
}

#[test]
fn an_aligned_item_leaves_the_gaps_of_its_lanes_where_they_were() {
    assert_rules(
        "lanes: aligned spanner",
        &["column 0/1 at 70: 0 to 100", "column 0/1 at 70: 160 to 200", "row 0/1 at 50: 0 to 60", "row 0/1 at 50: 80 to 140"],
    );
}

#[test]
fn rules_next_to_empty_parts_of_lanes_can_be_left_out() {
    assert_rules("lanes: around", &["column 0/2 at 70: 0 to 20", "column 1/2 at 150: 0 to 200"]);
    assert_rules(
        "lanes: between, aligned across",
        &["column 0/2 at 70: 0 to 100", "column 1/2 at 150: 60 to 100", "row 0/1 at 50: 80 to 140", "row 0/1 at 50: 160 to 220"],
    );
}

#[test]
fn a_rule_between_flex_lines_does_not_paint_over_itself() {
    assert_rules("flex: overlapping insets", &["row 0/1 at 60: -20 to 140", "column 0/2 at 60: 0 to 50", "column 1/2 at 60: 70 to 120"]);
}

#[test]
fn containers_with_very_many_cells_take_bounded_time() {
    let start = Instant::now();
    // Over the limit the items are not looked at, so that the rules run on under them.
    let unbroken = ["column 0/1 at 60: 0 to 1.04858e+06", "row 0/524288 at 1.5: 0 to 120"];
    assert_rules("limit: grid", &unbroken);
    assert_rules("limit: grid with breaks", &unbroken);
    assert_rules("limit: spanning items", &[]);
    assert_rules("limit: flex with breaks", &["column 0/1000 at 7.5: 0 to 100000"]);
    assert_rules("limit: lanes", &["column 0/999 at 1.5: 0 to 5000"]);
    // It takes a fraction of a second; without the limits it would take minutes.
    assert!(start.elapsed() < Duration::from_secs(30), "took {:?}", start.elapsed());
}
