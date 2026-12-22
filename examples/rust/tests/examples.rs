// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Runs every example program. Each one checks what it prints and stops with an error if the engine disagrees, so a
//! program that exits normally has passed. They run as programs of their own, not as tests in this process, because
//! the first window a process makes fixes its document thread for good.

use std::process::Command;

fn run(program: &str) -> String {
    let output = Command::new(program).output().unwrap_or_else(|error| panic!("{program} did not start: {error}"));
    let stdout = String::from_utf8_lossy(&output.stdout).into_owned();
    assert!(output.status.success(), "{program} failed\n--- stdout\n{stdout}\n--- stderr\n{}", String::from_utf8_lossy(&output.stderr));
    assert!(!stdout.is_empty(), "{program} printed nothing");
    stdout
}

#[test]
fn parse_and_read() {
    assert!(run(env!("CARGO_BIN_EXE_parse_and_read")).contains("link property href: https://example.com/users/ada\n"));
}

#[test]
fn computed_style() {
    assert!(run(env!("CARGO_BIN_EXE_computed_style")).contains("card color: rgb(102, 51, 153)\n"));
}

#[test]
fn change_document() {
    assert!(run(env!("CARGO_BIN_EXE_change_document")).contains("color=rgb(255, 99, 71)\n"));
}

#[test]
fn threads() {
    assert!(run(env!("CARGO_BIN_EXE_threads")).contains("InvalidStateError\n"));
}

#[test]
fn errors() {
    assert!(run(env!("CARGO_BIN_EXE_errors")).contains("SyntaxError\n"));
}
