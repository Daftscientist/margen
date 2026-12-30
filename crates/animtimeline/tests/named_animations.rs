// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Whether a style of the document names a transition, an animation or a timeline. Only then is a style read an event for the
//! whole document, so each read asks. The answer must not cost a search of the document after every change, and it must not miss a
//! name, whichever way it comes in.

mod common;

use animtimeline::update;
use common::{begin, document, element, value};
use cssstyle::cssom::{inline_style, set_adopted_style_sheets, style_sheets, StyleSheet, StyleSheetInit};
use domtree::{Document, ShadowRootMode};

/// How many style rules and inline styles were searched for a name so far.
fn searched(doc: &Document) -> u64 {
    unsafe { animtimeline::sys::margen_animtimeline_searched_styles(doc.node().as_ptr()) }
}

#[test]
fn a_change_does_not_search_the_document_again() {
    let _test = begin("a_change_does_not_search_the_document_again");
    let rules: String = (0..200).map(|i| format!(".c{i} {{ color: red }} ")).collect();
    let boxes: String = (0..300).map(|i| format!("<p id=p{i} style='margin: {i}px'>text</p>")).collect();
    let doc = document(&format!("<!DOCTYPE html><style>{rules}</style><style id=small>#p1 {{ color: blue }}</style>{boxes}<div id=b></div>"));
    update(&doc, 0.0);
    value(&doc, "#b", "color");
    // The first question looks at everything once.
    assert_eq!(searched(&doc), 200 + 1 + 300);

    let work_of = |change: &dyn Fn()| {
        let before = searched(&doc);
        change();
        value(&doc, "#b", "color");
        value(&doc, "#p1", "margin-left");
        searched(&doc) - before
    };
    // Changes that touch no style cost nothing.
    for i in 0..20 {
        assert_eq!(work_of(&|| element(&doc, "#p1").set_attribute("class", &format!("c{i}")).unwrap()), 0);
        assert_eq!(work_of(&|| element(&doc, "#p2").set_text_content("other").unwrap()), 0);
    }
    assert_eq!(work_of(&|| element(&doc, "body").append_child(&doc.create_element("p").unwrap()).unwrap()), 0);
    // A changed inline style is looked at, and no other.
    assert_eq!(work_of(&|| element(&doc, "#p1").set_attribute("style", "margin: 5px").unwrap()), 1);
    assert_eq!(work_of(&|| inline_style(&element(&doc, "#p1")).set_property("margin-left", "9px").unwrap()), 1);
    assert_eq!(value(&doc, "#p1", "margin-left"), "9px");
    assert_eq!(work_of(&|| markdom::set_inner_html(&element(&doc, "#b"), "<i style='color: red'></i><i></i>").unwrap()), 1);
    // Style sheets are looked at when they change.
    assert_eq!(work_of(&|| element(&doc, "#small").set_text_content("#p1 { color: green }").unwrap()), 201);

    // Once there is a name nothing is searched any more.
    assert_eq!(work_of(&|| element(&doc, "#p1").set_attribute("style", "transition: color 1s").unwrap()), 1);
    assert_eq!(work_of(&|| element(&doc, "#small").set_text_content("#p1 { color: red }").unwrap()), 0);
    assert_eq!(work_of(&|| element(&doc, "#p2").set_attribute("style", "margin: 5px").unwrap()), 0);
}

/// Whether the whole document has a style change event when the style of another element is read. The value that #a has for a
/// moment only counts as the start of its transition when it does.
fn a_read_is_an_event_for_all(doc: &Document) -> bool {
    let a = element(doc, "#a");
    a.set_attribute("style", "margin-left: 100px").unwrap();
    value(doc, "#b", "color");
    a.set_attribute("style", "margin-left: 200px; transition: margin-left 1s linear").unwrap();
    value(doc, "#b", "color");
    update(doc, 0.0);
    update(doc, 500.0);
    let left = value(doc, "#a", "margin-left");
    assert!(left == "150px" || left == "100px", "{left}");
    left == "150px"
}

#[test]
fn a_name_is_found_whichever_way_it_comes_in() {
    let _test = begin("a_name_is_found_whichever_way_it_comes_in");
    const NAMES: &str = "transition: opacity 1s";
    type Change = fn(&Document);
    let changes: &[(&str, Change, bool)] = &[
        ("nothing", |_| {}, false),
        ("a style without a name", |doc| element(doc, "#c").set_attribute("style", "opacity: 0.5; transition-property: opacity").unwrap(), false),
        ("a style attribute", |doc| element(doc, "#c").set_attribute("style", NAMES).unwrap(), true),
        ("a declaration", |doc| inline_style(&element(doc, "#c")).set_property("animation-name", "x").unwrap(), true),
        ("cssText", |doc| inline_style(&element(doc, "#c")).set_css_text("view-timeline: --t").unwrap(), true),
        ("markup", |doc| markdom::set_inner_html(&element(doc, "#c"), "<i><b style='animation: x 1s'></b></i>").unwrap(), true),
        (
            "an element that had it before it was inserted",
            |doc| {
                let made = doc.create_element("i").unwrap();
                made.set_attribute("style", NAMES).unwrap();
                value(doc, "#b", "color");
                element(doc, "#c").append_child(&made).unwrap();
            },
            true,
        ),
        (
            "a copy",
            |doc| {
                let made = doc.create_element("i").unwrap();
                made.set_attribute("style", NAMES).unwrap();
                element(doc, "#c").append_child(&made.clone_node(true).unwrap()).unwrap();
            },
            true,
        ),
        (
            "an element of another document",
            |doc| {
                let other = document("<i style='scroll-timeline: --t'></i>");
                element(doc, "#c").append_child(&element(&other, "i")).unwrap();
            },
            true,
        ),
        ("a style element", |doc| markdom::set_inner_html(&element(doc, "#c"), "<style>i { timeline-scope: --t }</style>").unwrap(), true),
        ("the text of a style element", |doc| element(doc, "style").set_text_content("@media print { i { animation: x 1s } }").unwrap(), true),
        ("a rule", |doc| style_sheets(&doc.node())[0].insert_rule("i { b & { animation-name: x } }", 0).map(drop).unwrap(), true),
        ("a declaration of a rule", |doc| style_sheets(&doc.node())[0].rule_style(0).unwrap().set_property("transition-delay", "1s").unwrap(), true),
        (
            "a constructed style sheet",
            |doc| {
                let sheet = StyleSheet::new(doc, &StyleSheetInit::default()).unwrap();
                sheet.insert_rule(&format!("i {{ {NAMES} }}"), 0).unwrap();
                set_adopted_style_sheets(&doc.node(), &[sheet]).unwrap();
            },
            true,
        ),
        (
            "a shadow tree",
            |doc| {
                let root = element(doc, "#c").attach_shadow(ShadowRootMode::Open).unwrap();
                markdom::set_inner_html(&root, &format!("<i style='{NAMES}'></i>")).unwrap();
            },
            true,
        ),
        (
            "a style sheet of a shadow tree that was made before it was inserted",
            |doc| {
                let host = doc.create_element("div").unwrap();
                let root = host.attach_shadow(ShadowRootMode::Open).unwrap();
                let sheet = StyleSheet::new(doc, &StyleSheetInit::default()).unwrap();
                sheet.insert_rule(":host { animation: x 1s }", 0).unwrap();
                set_adopted_style_sheets(&root, &[sheet]).unwrap();
                value(doc, "#b", "color");
                element(doc, "#c").append_child(&host).unwrap();
            },
            true,
        ),
    ];
    for (way, change, expected) in changes {
        let doc = document("<!DOCTYPE html><style>#b { color: red }</style><div id=a></div><div id=b></div><div id=c></div>");
        update(&doc, 0.0);
        value(&doc, "#b", "color");
        change(&doc);
        assert_eq!(a_read_is_an_event_for_all(&doc), *expected, "{way}");
    }
}
