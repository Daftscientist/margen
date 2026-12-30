// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! `boxlayout::layout()` answers for every document: with its geometry, or with an error that names what it cannot lay out. It never
//! ends the program.

mod common;
#[path = "common/generated.rs"]
mod generated;

use boxlayout::LayoutError;
use common::*;
use std::io::{BufRead, BufReader};
use std::process::{Command, Stdio};
use std::sync::mpsc;
use std::time::Duration;

/// Lays `markup` out and reads everything there is to read of every node. Whether it was laid out.
fn lay_out_and_read(markup: &str) -> bool {
    let doc = document(markup, 800, 600);
    let layout = match boxlayout::layout(&doc) {
        Ok(layout) => layout,
        Err(LayoutError::Unsupported(what)) => {
            assert!(what.starts_with('<') && what.contains(">: "), "the error names no element: {what}");
            return false;
        }
        Err(error) => panic!("{error}"),
    };
    for node in all_nodes(&doc) {
        layout.box_geometry(&node);
        layout.fragments(&node);
        layout.lines(&node);
        layout.client_rects(&node);
        layout.element_metrics(&node);
    }
    true
}

const DOCUMENTS: u64 = 3000;
const FIRST_DOCUMENT: &str = "MARGEN_FIRST_DOCUMENT";

/// Lays out many documents made at random, in a process of its own: one that ends it is then named, with its markup, and so is one that
/// never ends.
#[test]
fn generated_documents_are_laid_out_or_refused() {
    if let Ok(first) = std::env::var(FIRST_DOCUMENT) {
        for number in first.parse().unwrap()..DOCUMENTS {
            eprintln!("document {number}");
            let laid_out = lay_out_and_read(&generated::markup(number));
            eprintln!("{}", if laid_out { "laid out" } else { "refused" });
        }
        return;
    }
    let (mut first, mut laid_out, mut failures) = (0, 0, Vec::new());
    while first < DOCUMENTS {
        let mut child = Command::new(std::env::current_exe().unwrap())
            .args(["--exact", "generated_documents_are_laid_out_or_refused", "--nocapture"])
            .env(FIRST_DOCUMENT, first.to_string())
            .stdout(Stdio::null())
            .stderr(Stdio::piped())
            .spawn()
            .unwrap();
        let (sender, lines) = mpsc::channel();
        let stderr = child.stderr.take().unwrap();
        std::thread::spawn(move || {
            for line in BufReader::new(stderr).split(b'\n').map_while(Result::ok) {
                if sender.send(String::from_utf8_lossy(&line).into_owned()).is_err() {
                    break;
                }
            }
        });
        let mut current = first;
        let mut said = Vec::new();
        let ended = loop {
            match lines.recv_timeout(Duration::from_secs(60)) {
                Ok(line) => match line.strip_prefix("document ") {
                    Some(number) => {
                        current = number.parse().unwrap();
                        said.clear();
                    }
                    None if line == "laid out" => laid_out += 1,
                    None => said.push(line),
                },
                Err(mpsc::RecvTimeoutError::Timeout) => {
                    let _ = child.kill();
                    break false;
                }
                Err(mpsc::RecvTimeoutError::Disconnected) => break true,
            }
        };
        let status = child.wait().unwrap();
        if status.success() {
            break;
        }
        let how = if ended { status.to_string() } else { "was still at it after a minute".into() };
        failures.push(format!("document {current}: {how}\n{}\n{}", said.join("\n"), generated::markup(current)));
        if failures.len() == 10 {
            break;
        }
        first = current + 1;
    }
    assert!(failures.is_empty(), "{}", failures.join("\n\n"));
    // Otherwise the test would say nothing about layout.
    assert!(laid_out > DOCUMENTS / 4, "only {laid_out} of {DOCUMENTS} documents were laid out");
}
