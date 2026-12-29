//! Shared helpers of the fuzz targets.
//!
//! Every target takes raw bytes from libFuzzer and turns them into the text its crate's API takes. Invalid UTF-8
//! is replaced rather than rejected: rejecting it would throw away every input that mutation makes slightly
//! invalid, and the engines receive text as UTF-8 anyway (their Rust APIs take `&str`).

use domtree::{Document, Node, NodeKind};
use std::sync::OnceLock;

/// Inputs longer than this are not interesting to the targets: the parsers are linear in the input except where a
/// bug is, and long inputs make each run slow. The same cap is in `fuzz/fuzz.options` for OSS-Fuzz and in
/// `scripts/gha-build/security.sh`.
pub const MAX_INPUT_LEN: usize = 64 * 1024;

/// The input as text. Invalid UTF-8 becomes U+FFFD.
pub fn text(data: &[u8]) -> std::borrow::Cow<'_, str> {
    String::from_utf8_lossy(data)
}

/// Splits the input at its first NUL byte into the text before it and, when there is a NUL, the text after it.
/// Targets that need two strings (a selector and a page, a style sheet and a page) use this so that one corpus
/// file holds both, and mutation can change either.
pub fn split_nul(data: &[u8]) -> (std::borrow::Cow<'_, str>, Option<std::borrow::Cow<'_, str>>) {
    match data.iter().position(|&b| b == 0) {
        Some(at) => (text(&data[..at]), Some(text(&data[at + 1..]))),
        None => (text(data), None),
    }
}

/// Lets the engine do the work it queued while the input ran: WebKit frees documents, style sheets and caches from tasks on its
/// run loop, which a host drives and the engine thread does not drive by itself (`margen_wtf::engine::run_pending`). A target
/// that did not would measure memory that a real host gives back.
pub fn settle() {
    let _ = margen_wtf::engine::run_pending(std::time::Instant::now());
}

/// The page the selector and style targets run against when the input brings none of its own: a little of every
/// kind of element that has special rules (forms, tables, lists, SVG, shadow-tree-backed controls, templates).
pub const FIXTURE_BODY: &str = "<body class=a id=b lang=en><div class='a b' style='width:100px;height:80px' data-x=1 hidden>\
<p>text <b>bold</b> <i>it</i> <a href=#l title=t>link</a> <a>no href</a></p>\
<ul><li>one<li class=c>two<ul><li>nested</ul></ul>\
<table><caption>c</caption><tr><th>h<td>c1<td colspan=2>c2</table>\
<form id=f><input type=text value=v required><input type=checkbox checked><input type=radio name=r disabled>\
<button>b</button><select><optgroup label=g><option selected>o<option>p</select><textarea>t</textarea>\
<fieldset disabled><legend>l</legend><input></fieldset><progress value=1></progress><meter value=.5></meter></form>\
<img alt=x width=10 height=10><span>s</span><details open><summary>s</summary>d</details><dialog open>d</dialog>\
<template><p>in template</p></template><svg width=20 height=20><rect width=10 height=10 /><text>t</text></svg>\
<math><mi>x</mi></math><iframe></iframe><video controls></video><slot name=s></slot></div>\
<section><h1>h</h1><article><p>q</p></article></section></body>";

/// A document parsed from `html` (a whole document), with the style layer registered first (see
/// [`cssstyle::set_viewport`]) so that style sheets the page inserts are seen, and a viewport of 800 x 600.
pub fn styled_document(html: &str) -> Document {
    let doc = Document::new("http://fuzz.test/");
    cssstyle::set_viewport(&doc, 800, 600);
    // A parse error is a normal answer for hostile input; only a crash or a hang is a finding.
    let _ = markdom::parse_html_document(&doc, html);
    doc
}

/// The document of [`FIXTURE_BODY`], built once per process and not modified afterwards.
pub fn fixture_document() -> &'static Document {
    static FIXTURE: OnceLock<Document> = OnceLock::new();
    FIXTURE.get_or_init(|| styled_document(&format!("<!DOCTYPE html><html><head><title>t</title></head>{FIXTURE_BODY}</html>")))
}

/// Calls `visit` on every element of the tree under `root`, in document order, at most `limit` of them (deep or huge
/// inputs would otherwise make one run slow without exercising anything new). Iterative, so a deeply nested page
/// cannot overflow the stack here.
pub fn for_each_element(root: &Node, limit: usize, mut visit: impl FnMut(&Node)) {
    let mut visited = 0;
    let mut current = root.first_child();
    while let Some(node) = current {
        if node.kind() == NodeKind::Element {
            visit(&node);
            visited += 1;
            if visited >= limit {
                return;
            }
        }
        current = next_in_document_order(&node, root);
    }
}

/// The node after `node` in document order, below `root`.
fn next_in_document_order(node: &Node, root: &Node) -> Option<Node> {
    if let Some(child) = node.first_child() {
        return Some(child);
    }
    let mut sibling = node.next_sibling();
    let mut up = node.parent();
    while sibling.is_none() {
        let parent = up?;
        if parent.as_ptr() == root.as_ptr() {
            return None;
        }
        sibling = parent.next_sibling();
        up = parent.parent();
    }
    sibling
}

/// A short list of property names found in `css`: every identifier directly followed by a colon. The style target
/// reads these back, so that whatever properties the fuzzer invents or mutates into existence get computed too.
pub fn property_names(css: &str, limit: usize) -> Vec<String> {
    let bytes = css.as_bytes();
    let mut names: Vec<String> = Vec::new();
    let mut i = 0;
    while i < bytes.len() && names.len() < limit {
        let start = i;
        while i < bytes.len() && (bytes[i].is_ascii_alphanumeric() || bytes[i] == b'-' || bytes[i] == b'_') {
            i += 1;
        }
        let end = i;
        let mut j = i;
        while j < bytes.len() && bytes[j].is_ascii_whitespace() {
            j += 1;
        }
        if end > start && j < bytes.len() && bytes[j] == b':' && end - start <= 64 {
            let name = &css[start..end];
            if !names.iter().any(|n| n == name) {
                names.push(name.to_owned());
            }
        }
        i = if i == start { i + 1 } else { j.max(i) };
    }
    names
}
