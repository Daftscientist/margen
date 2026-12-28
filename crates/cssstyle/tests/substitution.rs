// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors

//! The functions that are replaced before a value is parsed: `var()`, `env()`, `attr()`, `if()` and custom functions, and
//! registered custom properties.

use cssstyle::computed_value;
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

/// The computed value of a property of the `<p>` that `css` is the inline style of.
fn value_of(sheet: &str, css: &str, property: &str) -> String {
    let doc = document(&format!("<!DOCTYPE html><style>{sheet}</style><div><p style='{css}'>text</p></div>"));
    computed_value(&element(&doc, "p"), property).unwrap()
}

#[test]
fn a_fallback_in_braces_loses_them() {
    assert_eq!(value_of("", "font-family: var(--missing, {Arial, Ahem})", "font-family"), "Arial, Ahem");
    assert_eq!(value_of("", "--x: env(no-such-name, {1px 2px})", "--x"), "1px 2px");
}

#[test]
fn a_custom_function_keeps_the_types_of_its_parameters() {
    let sheet = "@function --double(--x <length>) returns <length> { result: calc(2 * var(--x)) }";
    assert_eq!(value_of(sheet, "font-size: 20px; width: --double(1em)", "width"), "40px");
}

#[test]
fn a_default_can_use_the_parameters_before_it() {
    let sheet = "@function --pair(--a, --b: var(--a)) { result: var(--a) var(--b) }";
    assert_eq!(value_of(sheet, "margin: --pair(3px)", "margin-top"), "3px");
    assert_eq!(value_of(sheet, "margin: --pair(3px, 4px)", "margin-left"), "4px");
}

#[test]
fn a_function_that_calls_itself_is_invalid() {
    let sheet = "@function --loop() { result: --loop() }";
    assert_eq!(value_of(sheet, "--x: --loop()", "--x"), "");
}

#[test]
fn units_of_a_registered_property_in_a_font_property_mean_the_parent() {
    let sheet = "@property --w { syntax: \"<length>\"; inherits: false; initial-value: 0px }
                 div { font-size: 20px } p { font-size: 10px }";
    assert_eq!(value_of(sheet, "--w: 2em; width: var(--w)", "width"), "20px");
    // font-weight resolves the unit before the font of the element is known.
    assert_eq!(value_of(sheet, "font-weight: calc(100 * sign(1em - 15px) + 200)", "font-weight"), "300");
}

#[test]
fn random_keeps_its_value_for_an_element() {
    // With a maximum below the minimum, the result is the minimum.
    assert_eq!(value_of("", "width: random(300px, 100px)", "width"), "300px");
    let doc = document("<!DOCTYPE html><p style='width: random(--key, 1px, 1000px); height: random(--key, 1px, 1000px)'>");
    let p = element(&doc, "p");
    let width = computed_value(&p, "width").unwrap();
    // The same key gives the same number, and a change of the page does not draw a new one.
    assert_eq!(computed_value(&p, "height").unwrap(), width);
    cssstyle::set_viewport(&doc, 400, 300);
    assert_eq!(computed_value(&p, "width").unwrap(), width);
}

#[test]
fn an_empty_custom_property_is_told_from_one_without_a_value() {
    assert_eq!(value_of("", "--x: ;", "--x"), " ");
    assert_eq!(value_of("", "--x: var(--missing)", "--x"), "");
    assert_eq!(value_of("", "--x: ; --y: a var(--x)b", "--y"), "a b");
}

#[test]
fn a_reference_without_a_value_makes_its_test_in_if_false() {
    assert_eq!(value_of("", "--r: if(style(--x: var(--missing)): yes; else: no)", "--r"), "no");
    assert_eq!(value_of("", "--x: 1; --r: if(style(not (--x: var(--missing))): yes; else: no)", "--r"), "yes");
    // Not even when the property has no value either.
    assert_eq!(value_of("", "--r: if(style(--missing: var(--missing)): yes; else: no)", "--r"), "no");
}

#[test]
fn attr_cannot_choose_the_file_of_an_image_set() {
    for name in ["image-set", "-webkit-image-set"] {
        let doc = document(&format!(
            "<!DOCTYPE html><p data-x=1x data-c=red style='background-image: {name}(url(a.png) attr(data-x type(<resolution>)))'>\
             <b data-c=red style='background-image: {name}(linear-gradient(attr(data-c type(<color>)), black) 1x, url(a.png) 2x)'>"
        ));
        assert_eq!(computed_value(&element(&doc, "p"), "background-image").unwrap(), "none", "{name}");
        // A gradient loads nothing, so an attribute can be used in it.
        let gradient = computed_value(&element(&doc, "b"), "background-image").unwrap();
        assert!(gradient.starts_with("image-set(linear-gradient(rgb(255, 0, 0), rgb(0, 0, 0))"), "{name}: {gradient}");
    }
}

#[test]
fn a_cycle_of_revert_rule_and_revert_layer_is_unset() {
    let sheet = "div { color: green; margin-left: 9px; --x: outer }
                 @layer base { p { color: red; margin-left: 5px; --x: base } }
                 @layer a { p { color: revert-rule !important; margin-left: revert-rule !important; --x: revert-rule !important } }
                 @layer b { p { color: revert-layer; margin-left: revert-layer; --x: revert-layer } }";
    assert_eq!(value_of(sheet, "", "color"), "rgb(0, 128, 0)");
    assert_eq!(value_of(sheet, "", "margin-left"), "0px");
    assert_eq!(value_of(sheet, "", "--x"), "outer");

    // Without a cycle each keyword goes on to the next declaration, also in the same layer.
    let sheet = "@layer base { p { color: green } }
                 @layer a { p { color: revert-layer } body p { color: revert-rule } }";
    assert_eq!(value_of(sheet, "", "color"), "rgb(0, 128, 0)");
}
