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
fn currentcolor_in_a_highlight_is_the_color_of_the_element() {
    let doc = document(
        "<!DOCTYPE html><style>
           div { color: lime } b { color: teal }
           div::selection { color: cyan; background-color: blue }
           span::selection { color: currentcolor; background-color: currentcolor }
         </style><div><span>text<b>bold</b></span></div>",
    );
    for property in ["color", "background-color"] {
        assert_eq!(computed(&doc, "span", "::selection", property), "rgb(0, 255, 0)", "{property}");
        // The keyword is what the highlights below inherit.
        assert_eq!(computed(&doc, "b", "::selection", property), "rgb(0, 128, 128)", "{property}");
    }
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

#[test]
fn accent_color_can_be_the_color_of_the_element() {
    let doc = document(
        "<!DOCTYPE html><style>div { color: rgb(1, 2, 3) }
           b { color: rgb(9, 8, 7); accent-color: currentcolor; background-color: AccentColor }
           i { color: color-mix(in srgb, AccentColor 50%, rgb(101, 102, 103)); accent-color: currentcolor }
         </style><div><b>own</b><i>parent</i></div>",
    );
    assert_eq!(computed(&doc, "b", "", "background-color"), "rgb(9, 8, 7)");
    // `color` cannot refer to itself, so there it is the color of the parent.
    assert_eq!(computed(&doc, "i", "", "color"), "color(srgb 0.2 0.203922 0.207843)");
}

#[test]
fn links_keep_their_colors_with_an_accent_color() {
    // Inside a link a declaration applies once for each state of the link, and one must not undo the other.
    let body = "<a id=plain href=''>link <b>bold</b></a>
                <a id=author href='' style='color: green'>link <b>inherits</b> <i style='color: blue'>own</i></a>
                <a id=keyword href='' style='color: AccentColor'>link</a>
                <a id=accent href='' style='accent-color: rgb(4, 5, 6)'>link <u style='background-color: AccentColor'>text</u></a>";
    let without = document(&format!("<!DOCTYPE html><body style='color: rgb(9, 9, 9)'>{body}"));
    let link_color = computed(&without, "#plain", "", "color");
    assert_ne!(link_color, "rgb(9, 9, 9)", "the user agent's style sheet colors links");

    let doc = document(&format!(
        "<!DOCTYPE html><style>:root {{ accent-color: rgb(1, 2, 3) }}</style><body style='color: rgb(9, 9, 9)'>{body}"
    ));
    assert_eq!(computed(&doc, "#plain", "", "color"), link_color);
    assert_eq!(computed(&doc, "#plain b", "", "color"), link_color);
    assert_eq!(computed(&doc, "#author", "", "color"), "rgb(0, 128, 0)");
    assert_eq!(computed(&doc, "#author b", "", "color"), "rgb(0, 128, 0)");
    assert_eq!(computed(&doc, "#author i", "", "color"), "rgb(0, 0, 255)");
    assert_eq!(computed(&doc, "#keyword", "", "color"), "rgb(1, 2, 3)");

    // The accent-color of the link itself, and what it is inside the link.
    for doc in [&without, &doc] {
        assert_eq!(computed(doc, "#accent", "", "color"), link_color);
        assert_eq!(computed(doc, "#accent", "", "accent-color"), "rgb(4, 5, 6)");
        assert_eq!(computed(doc, "#accent u", "", "background-color"), "rgb(4, 5, 6)");
    }
}

#[test]
fn a_visited_link_as_a_scoping_limit_does_not_show() {
    // Script reads the style that the link has while it is not visited, and then :visited is no limit.
    let doc = document(
        "<!DOCTYPE html><style>@scope (main) to (:visited) { a { color: green } b { color: green } }
           @scope (main) to (:link) { a { margin-left: 1px } }
         </style><main><b>text</b><a href=''>link</a></main>",
    );
    assert_eq!(computed(&doc, "a", "", "color"), "rgb(0, 128, 0)");
    assert_eq!(computed(&doc, "b", "", "color"), "rgb(0, 128, 0)");
    assert_eq!(computed(&doc, "a", "", "margin-left"), "0px");
}

#[test]
fn the_element_is_the_container_of_style_queries_for_its_pseudo_elements() {
    let doc = document(
        "<!DOCTYPE html><style>
           @property --c { syntax: '<color>'; inherits: true; initial-value: transparent }
           div::before { content: 'x'; color: red }
           @container style(--c: black) { div::before { color: green } p::after { content: 'y' } }
         </style><div id=a style='--c: #000'></div><div id=b style='--c: white'></div>
         <p id=c style='--c: black'></p><p id=d></p>",
    );
    assert_eq!(computed(&doc, "#a", "::before", "color"), "rgb(0, 128, 0)");
    assert_eq!(computed(&doc, "#b", "::before", "color"), "rgb(255, 0, 0)");
    assert_eq!(computed(&doc, "#c", "::after", "content"), "\"y\"");
    assert_eq!(computed(&doc, "#d", "::after", "content"), "none");
}
