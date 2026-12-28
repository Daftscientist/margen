// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors

//! The styles of pseudo-elements: which properties `::first-line` and `::first-letter` take, what highlight
//! pseudo-elements inherit, and how rules in a shadow tree reach the host and its slotted children.

use cssstyle::cssom::{adopted_style_sheets, get_computed_style, inline_style, set_adopted_style_sheets, StyleSheet, StyleSheetInit};
use domtree::{Document, Node};

fn document(markup: &str) -> Document {
    let doc = Document::new("http://example.test/");
    cssstyle::set_viewport(&doc, 800, 600);
    markdom::parse_html_document(&doc, markup).unwrap();
    doc
}

fn element(doc: &Document, selector: &str) -> Node {
    doc.node().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

fn computed(doc: &Document, selector: &str, pseudo: &str, property: &str) -> String {
    get_computed_style(&element(doc, selector), pseudo).unwrap().property(property).unwrap()
}

#[test]
fn first_line_and_first_letter_take_their_own_properties_only() {
    let doc = document(
        "<!DOCTYPE html><style>
           p::first-line, p::first-letter { color: green; position: absolute; margin-left: 7px; opacity: 0.5 }
         </style><p>text</p>",
    );
    assert_eq!(computed(&doc, "p", "::first-line", "color"), "rgb(0, 128, 0)");
    assert_eq!(computed(&doc, "p", "::first-line", "position"), "static");
    assert_eq!(computed(&doc, "p", "::first-line", "margin-left"), "0px");
    assert_eq!(computed(&doc, "p", "::first-letter", "color"), "rgb(0, 128, 0)");
    assert_eq!(computed(&doc, "p", "::first-letter", "position"), "static");
    // ::first-letter has a box of its own, so it takes margins.
    assert_eq!(computed(&doc, "p", "::first-letter", "margin-left"), "7px");
}

#[test]
fn a_highlight_inherits_from_the_highlight_of_the_parent() {
    let doc = document(
        "<!DOCTYPE html><style>
           div { background-color: yellow; color: teal }
           div::selection { background-color: green; color: white }
           span { color: blue }
         </style><div><span>text</span></div><p>other</p>",
    );
    assert_eq!(computed(&doc, "span", "::selection", "background-color"), "rgb(0, 128, 0)");
    assert_eq!(computed(&doc, "span", "::selection", "color"), "rgb(255, 255, 255)");
    // The element itself is not affected, and neither is an element outside.
    assert_eq!(computed(&doc, "span", "", "background-color"), "rgba(0, 0, 0, 0)");
    assert_eq!(computed(&doc, "p", "::selection", "background-color"), "rgba(0, 0, 0, 0)");
}

#[test]
fn a_highlight_without_a_color_has_the_color_of_its_element() {
    let doc = document(
        "<!DOCTYPE html><style>
           div { color: red } span { color: blue }
           div::selection { background-color: yellow }
         </style><div><span>text</span></div>",
    );
    assert_eq!(computed(&doc, "div", "::selection", "color"), "rgb(255, 0, 0)");
    assert_eq!(computed(&doc, "span", "::selection", "color"), "rgb(0, 0, 255)");
    assert_eq!(computed(&doc, "span", "::selection", "background-color"), "rgb(255, 255, 0)");
}

#[test]
fn a_scope_rule_without_a_start_follows_its_sheet() {
    let doc = document(
        "<!DOCTYPE html><div id=box><style id=sheet>i { width: 1px }</style><i>in</i></div><i id=out>out</i>",
    );
    let sheet = StyleSheet::of(&element(&doc, "#sheet")).unwrap();
    // The scoping root of a <style> element's sheet is the parent of the element, for an inserted rule too.
    sheet.insert_rule("@scope { i { color: green } }", 0).unwrap();
    assert_eq!(computed(&doc, "#box i", "", "color"), "rgb(0, 128, 0)");
    assert_eq!(computed(&doc, "#out", "", "color"), "rgb(0, 0, 0)");

    // The scoping root of an adopted sheet is the root element.
    let adopted = StyleSheet::new(&doc, &StyleSheetInit::default()).unwrap();
    adopted.replace_sync("@scope { :scope { --is-root: yes } i { background-color: blue } }").unwrap();
    set_adopted_style_sheets(&doc.node(), &[adopted]).unwrap();
    assert_eq!(adopted_style_sheets(&doc.node()).len(), 1);
    assert_eq!(computed(&doc, "#out", "", "background-color"), "rgb(0, 0, 255)");
    assert_eq!(computed(&doc, "html", "", "--is-root"), "yes");
}

#[test]
fn accent_color_keywords_follow_the_element() {
    let doc = document("<!DOCTYPE html><div style='accent-color: rgb(1, 2, 3)'><p>text</p></div>");
    let style = inline_style(&element(&doc, "p"));
    style.set_property("background-color", "AccentColor").unwrap();
    style.set_property("color", "AccentColorText").unwrap();
    assert_eq!(computed(&doc, "p", "", "background-color"), "rgb(1, 2, 3)");
    assert_eq!(computed(&doc, "p", "", "color"), "rgb(255, 255, 255)");
    // The element's own accent-color wins, also for `color`, which applies early.
    style.set_property("accent-color", "rgb(250, 240, 230)").unwrap();
    assert_eq!(computed(&doc, "p", "", "background-color"), "rgb(250, 240, 230)");
    assert_eq!(computed(&doc, "p", "", "color"), "rgb(0, 0, 0)");
}
