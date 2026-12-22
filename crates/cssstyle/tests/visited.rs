// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors

//! Visited-link privacy: whatever the selectors say about `:link` and `:visited`, also inside `:is()`, `:where()` and
//! `:not()`, the style that script reads (`getComputedStyle`, the computed value) is the style of an unvisited link.
//!
//! The style system builds a second style for a link, its visited style, which is only used to paint a visited link and
//! only takes colours. A rule with `:visited` inside a functional pseudo-class is matched once as an unvisited link and
//! once as a visited link; these tests check that what the visited match adds never reaches the computed style, so a
//! page cannot read its visitor's history from it. A link with an empty `href` is treated as visited (it points to the
//! document itself); `href="unvisited"` is not visited.

use cssstyle::cssom::get_computed_style;
use cssstyle::{computed_value, set_viewport};
use domtree::{Document, Node};

/// A document parsed from `markup` with an 800 x 600 viewport.
fn document(markup: &str) -> Document {
    let doc = Document::new("http://example.test/");
    set_viewport(&doc, 800, 600);
    markdom::parse_html_document(&doc, markup).unwrap();
    doc
}

fn element(doc: &Document, selector: &str) -> Node {
    doc.node().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

/// The style sheet of the tests: each property is set by one kind of rule, so a wrong value names the rule.
const STYLE: &str = "<style>\
    a { color: rgb(0, 0, 1) }\
    :visited { color: rgb(255, 0, 0); margin-left: 1px }\
    :is(:visited) { color: rgb(255, 0, 1); margin-top: 2px }\
    :where(:visited) { border-bottom-color: rgb(255, 0, 2); margin-right: 3px }\
    :is(:link) { background-color: rgb(0, 128, 0); padding-left: 4px }\
    a:not(:visited) { border-left-color: rgb(0, 128, 1); padding-top: 5px }\
    a:not(:link) { border-right-color: rgb(255, 0, 3); padding-right: 6px }\
    :is(.before + :visited, .other:link) { column-rule-color: rgb(255, 0, 4); padding-bottom: 7px }\
    :is(a:visited > span) { color: rgb(255, 0, 5); margin-bottom: 8px }\
    :is(a:link > span) { background-color: rgb(0, 128, 2); padding-left: 9px }\
    :is(a:is(:link, :visited) > :where(span)) { border-top-color: rgb(0, 128, 3); padding-top: 10px }\
    </style>";

/// The two links of the tests, the same markup apart from the `href`: the first is visited, the second is not.
const LINKS: &str = "<p><i class=before></i><a id=visited href=\"\">v<span id=visited-span>s</span></a></p>\
    <p><i class=before></i><a id=unvisited href=\"unvisited\">u<span id=unvisited-span>s</span></a></p>";

/// What an unvisited link gets from `STYLE`, read the way script reads it. A visited link must read exactly the same.
const UNVISITED_LINK: &[(&str, &str)] = &[
    ("color", "rgb(0, 0, 1)"),
    ("margin-left", "0px"),
    ("margin-top", "0px"),
    ("margin-right", "0px"),
    ("border-bottom-color", "rgb(0, 0, 1)"),
    ("background-color", "rgb(0, 128, 0)"),
    ("padding-left", "4px"),
    ("border-left-color", "rgb(0, 128, 1)"),
    ("padding-top", "5px"),
    ("border-right-color", "rgb(0, 0, 1)"),
    ("padding-right", "0px"),
    ("column-rule-color", "rgb(0, 0, 1)"),
    ("padding-bottom", "0px"),
];

/// What the span inside an unvisited link gets from `STYLE`.
const SPAN_IN_UNVISITED_LINK: &[(&str, &str)] = &[
    ("color", "rgb(0, 0, 1)"),
    ("margin-bottom", "0px"),
    ("background-color", "rgb(0, 128, 2)"),
    ("padding-left", "9px"),
    ("border-top-color", "rgb(0, 128, 3)"),
    ("padding-top", "10px"),
];

fn assert_reads(doc: &Document, selector: &str, expected: &[(&str, &str)]) {
    let node = element(doc, selector);
    let computed = get_computed_style(&node, "").unwrap();
    for (property, value) in expected {
        assert_eq!(computed_value(&node, property).unwrap(), *value, "{property} of {selector}");
        assert_eq!(computed.property(property).unwrap(), *value, "getComputedStyle {property} of {selector}");
    }
}

#[test]
fn an_unvisited_link_takes_the_link_rules_and_not_the_visited_rules() {
    let doc = document(&format!("<!DOCTYPE html>{STYLE}{LINKS}"));
    assert_reads(&doc, "#unvisited", UNVISITED_LINK);
    assert_reads(&doc, "#unvisited-span", SPAN_IN_UNVISITED_LINK);
}

#[test]
fn a_visited_link_reads_as_an_unvisited_link() {
    let doc = document(&format!("<!DOCTYPE html>{STYLE}{LINKS}"));
    // :visited, also inside :is(), :where() and :not(), never shows: the visited link reads like the unvisited one.
    assert_reads(&doc, "#visited", UNVISITED_LINK);
    assert_reads(&doc, "#visited-span", SPAN_IN_UNVISITED_LINK);
}

#[test]
fn a_visited_link_reads_as_an_unvisited_link_after_a_change() {
    // Restyled after the link changes, the visited link still reads as unvisited (no state is kept from a first match).
    let doc = document(&format!("<!DOCTYPE html>{STYLE}{LINKS}"));
    let link = element(&doc, "#unvisited");
    link.set_attribute("href", "").unwrap();
    assert_reads(&doc, "#unvisited", UNVISITED_LINK);
    assert_reads(&doc, "#unvisited-span", SPAN_IN_UNVISITED_LINK);
    link.set_attribute("class", "other").unwrap();
    // .other:link inside the :is() list now applies, as it does to an unvisited link of that class.
    assert_eq!(computed_value(&link, "padding-bottom").unwrap(), "7px");
    assert_eq!(computed_value(&link, "column-rule-color").unwrap(), "rgb(255, 0, 4)");
}

#[test]
fn selector_queries_treat_every_link_as_unvisited() {
    let doc = document(&format!("<!DOCTYPE html>{LINKS}"));
    let root = doc.node();
    // querySelectorAll() and matches() never match :visited, so a visited and an unvisited link answer alike.
    assert_eq!(root.query_selector_all_count(":visited").unwrap(), 0);
    assert_eq!(root.query_selector_all_count(":is(:visited)").unwrap(), 0);
    assert_eq!(root.query_selector_all_count(":where(a:visited > span)").unwrap(), 0);
    assert_eq!(root.query_selector_all_count(":link").unwrap(), 2);
    assert_eq!(root.query_selector_all_count(":is(:link)").unwrap(), 2);
    assert_eq!(root.query_selector_all_count("a:not(:visited)").unwrap(), 2);
    assert_eq!(root.query_selector_all_count(":is(a:link > span)").unwrap(), 2);
    let visited = element(&doc, "#visited");
    assert!(!visited.matches(":is(:visited)").unwrap());
    assert!(visited.matches(":is(:link, :visited)").unwrap());
}
