// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors

//! Shadow trees made by the program: the style sheets of a shadow root, `:host`, `::slotted()`, `:has-slotted`, and style
//! that follows the nodes of a slot.

use cssstyle::cssom::{adopted_style_sheets, get_computed_style, set_adopted_style_sheets, style_sheets, StyleSheet, StyleSheetInit};
use cssstyle::computed_value;
use domtree::web::dom::{Element, ShadowRootInit, ShadowRootMode};
use domtree::{Document, Node, DOM};

const RED: &str = "rgb(255, 0, 0)";
const GREEN: &str = "rgb(0, 128, 0)";
const BLUE: &str = "rgb(0, 0, 255)";
const BLACK: &str = "rgb(0, 0, 0)";

fn document(markup: &str) -> Document {
    let doc = Document::new("http://example.test/");
    cssstyle::set_viewport(&doc, 800, 600);
    markdom::parse_html_document(&doc, markup).unwrap();
    doc
}

fn element(root: &Node, selector: &str) -> Node {
    root.query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

fn color(node: &Node) -> String {
    computed_value(node, "color").unwrap()
}

/// `element.attachShadow({ mode: "open" })` of the web API, on a node of the document API.
fn attach_shadow(host: &Node) -> Node {
    DOM.run(|| {
        // Both APIs name a node by the same pointer, and each handle owns one reference to it.
        let host = unsafe { Element::from_borrowed(host.as_ptr().cast()) }.unwrap();
        let root = host.attach_shadow(&ShadowRootInit { mode: ShadowRootMode::Open, ..Default::default() }).unwrap();
        let raw = root.as_raw();
        std::mem::forget(root);
        unsafe { Node::from_raw(raw.cast()) }
    })
}

/// A host with the children `light`, in a document with `sheet`, and its shadow root with the content `shadow`.
fn host_with_shadow(sheet: &str, light: &str, shadow: &str) -> (Document, Node) {
    let doc = document(&format!("<!DOCTYPE html><style>{sheet}</style><div id=host>{light}</div>"));
    let root = attach_shadow(&element(&doc.node(), "#host"));
    let holder = doc.create_element("div").unwrap();
    markdom::set_inner_html(&holder, shadow).unwrap();
    while let Some(child) = holder.first_child() {
        root.append_child(&child).unwrap();
    }
    (doc, root)
}

#[test]
fn an_attached_shadow_tree_has_its_own_rules() {
    let (doc, root) = host_with_shadow(
        "p { color: red } #host { --accent: blue }",
        "<i>slotted</i>",
        "<style>p { color: green } :host { margin-left: 3px } ::slotted(i) { color: var(--accent) }</style><p>in</p><slot></slot>",
    );
    assert_eq!(color(&element(&root, "p")), GREEN);
    let host = element(&doc.node(), "#host");
    assert_eq!(computed_value(&host, "margin-left").unwrap(), "3px");
    assert_eq!(color(&element(&host, "i")), BLUE);
}

#[test]
fn a_highlight_inherits_through_the_slot() {
    let (doc, _root) = host_with_shadow(
        "#host::selection { background-color: rgb(4, 5, 6) } b { color: blue }",
        "<i>slotted</i><b>also slotted</b>",
        "<style>b { color: yellow }</style><slot></slot>",
    );
    let selection = get_computed_style(&element(&doc.node(), "i"), "::selection").unwrap();
    assert_eq!(selection.property("background-color").unwrap(), "rgb(4, 5, 6)");
    // A rule of the shadow tree does not see the slotted children.
    assert_eq!(color(&element(&doc.node(), "b")), BLUE);
}

#[test]
fn a_shadow_root_lists_and_adopts_its_own_sheets() {
    let (doc, root) = host_with_shadow("p { color: red }", "", "<style>p { margin-left: 1px }</style><p>in</p>");
    let p = element(&root, "p");
    assert_eq!(style_sheets(&root).len(), 1);
    assert_eq!(style_sheets(&doc.node()).len(), 1);
    assert_eq!(color(&p), BLACK);

    let sheet = StyleSheet::new(&doc, &StyleSheetInit::default()).unwrap();
    sheet.replace_sync("p { color: green }").unwrap();
    set_adopted_style_sheets(&root, &[sheet.clone()]).unwrap();
    assert_eq!(adopted_style_sheets(&root), [sheet.clone()]);
    assert!(adopted_style_sheets(&doc.node()).is_empty());
    assert_eq!(color(&p), GREEN);
    assert_eq!(computed_value(&p, "margin-left").unwrap(), "1px");

    // A change to the sheet is seen in the shadow tree; without the sheet its rules are gone.
    sheet.replace_sync("p { color: blue }").unwrap();
    assert_eq!(color(&p), BLUE);
    set_adopted_style_sheets(&root, &[]).unwrap();
    assert_eq!(color(&p), BLACK);
}

#[test]
fn style_follows_the_nodes_of_a_slot() {
    let (doc, root) = host_with_shadow(
        "",
        "",
        "<style>slot { color: red } slot:has-slotted { color: green } slot:has-slotted + p { color: blue }</style>\
         <slot></slot><p>after</p>",
    );
    let (host, slot, p) = (element(&doc.node(), "#host"), element(&root, "slot"), element(&root, "p"));
    assert_eq!((color(&slot).as_str(), color(&p).as_str()), (RED, BLACK));

    let child = doc.create_element("b").unwrap();
    host.append_child(&child).unwrap();
    assert_eq!((color(&slot).as_str(), color(&p).as_str()), (GREEN, BLUE));

    // The child now asks for a slot that the tree does not have.
    child.set_attribute("slot", "other").unwrap();
    assert_eq!((color(&slot).as_str(), color(&p).as_str()), (RED, BLACK));
}

#[test]
fn children_of_a_shadow_root_count_as_siblings() {
    let (_doc, root) = host_with_shadow(
        "",
        "",
        "<style>p { margin-left: calc(sibling-index() * 1px); margin-right: calc(sibling-count() * 1px) }</style><p>1</p><p id=last>2</p>",
    );
    let last = element(&root, "#last");
    // The <style> element is a sibling too.
    assert_eq!(computed_value(&last, "margin-left").unwrap(), "3px");
    assert_eq!(computed_value(&last, "margin-right").unwrap(), "3px");
}

#[test]
fn an_exported_part_takes_the_rules_of_every_tree_it_is_exported_to() {
    let (doc, middle) = host_with_shadow(
        "#host::part(base) { letter-spacing: 1px !important } #host::part(child-base) { letter-spacing: 2px }",
        "",
        "<style>\
           x-child::part(base) { color: green; letter-spacing: 3px }\
           x-child::part(child-base) { color: red !important }\
         </style>\
         <x-child exportparts='base:child-base'></x-child>",
    );
    let inner = attach_shadow(&element(&middle, "x-child"));
    let style = doc.create_element("style").unwrap();
    style.set_text_content(":host::part(base) { color: red; word-spacing: 4px } :host::part(child-base) { color: red !important }").unwrap();
    inner.append_child(&style).unwrap();
    let part = doc.create_element("span").unwrap();
    part.set_attribute("part", "base").unwrap();
    inner.append_child(&part).unwrap();
    // The outer tree wins, and each tree uses the name that it can see.
    assert_eq!(color(&part), GREEN);
    assert_eq!(computed_value(&part, "letter-spacing").unwrap(), "2px");
    assert_eq!(computed_value(&part, "word-spacing").unwrap(), "4px");
}

#[test]
fn host_can_ask_for_its_light_children() {
    let (doc, root) = host_with_shadow(
        "",
        "<section><h1></h1></section>",
        "<style>div { color: red } :host(:has(h1)) div { color: green }</style><div></div><slot></slot>",
    );
    let div = element(&root, "div");
    assert_eq!(color(&div), GREEN);
    let h1 = element(&doc.node(), "h1");
    element(&doc.node(), "section").remove_child(&h1).unwrap();
    assert_eq!(color(&div), RED);
}
