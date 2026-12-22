// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! What the Rust examples share: the page they all read, and the little functions that check what they print.
//! None of it is Margen's API; the programs in `bin/` are the part to copy.
//!
//! Each program includes this file with `#[path = "../common.rs"] mod common;`.

#![allow(dead_code)] // every program uses some of it

use margen::dom::Element;
use margen::DomException;

/// The page every example reads. Nothing is fetched: the style sheet is inside the page.
pub const PAGE: &str = r#"<!doctype html>
<title>Ada Lovelace</title>
<style>
  .card { color: rebeccapurple; width: 50vw }
  .card.active { color: tomato }
  @media (prefers-color-scheme: dark) { .card { color: white } }
  h1 { font-size: 2em; margin-left: 1em }
  a { color: inherit }
</style>
<article class="card" id="profile">
  <h1>Ada Lovelace</h1>
  <p>Mathematician and <em>first programmer</em>.</p>
  <a href="ada">Profile</a>
</article>"#;

/// Prints `label: actual` and stops the program if it is not what the example says it should be.
pub fn expect(label: &str, actual: impl AsRef<str>, expected: &str) {
    let actual = actual.as_ref();
    println!("{label}: {actual}");
    assert_eq!(actual, expected, "{label}");
}

/// The tag names of an element's children, as "H1, P, A".
pub fn child_tags(parent: &Element) -> Result<String, DomException> {
    let children = parent.children();
    let mut tags = Vec::new();
    for index in 0..children.length() {
        tags.push(children.item(index)?.expect("the index is in range").tag_name());
    }
    Ok(tags.join(", "))
}
