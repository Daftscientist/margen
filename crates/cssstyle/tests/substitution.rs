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
fn an_argument_without_a_value_leaves_the_fallback() {
    // The fallback stands in for the argument, so it need not have the type of the parameter.
    let sheet = "@function --f(--x <length>) { result: var(--x, fallback) }
                 @function --local(--x <length>) { --x: initial; result: var(--x, fallback) }";
    assert_eq!(value_of(sheet, "--r: --f(var(--missing))", "--r"), "fallback");
    assert_eq!(value_of(sheet, "--r: --f(red)", "--r"), "fallback");
    // Nor does the property of that name on the element show through.
    assert_eq!(value_of(sheet, "--x: outer; --r: --f(red)", "--r"), "fallback");
    // `initial` in the body means the argument, and here there is none.
    assert_eq!(value_of(sheet, "--r: --local(1px)", "--r"), "1px");
    assert_eq!(value_of(sheet, "--r: --local(red)", "--r"), "fallback");
    // For a property registered in the document it must match.
    let registered = "@property --w { syntax: \"<length>\"; inherits: false; initial-value: 0px }";
    assert_eq!(value_of(registered, "--w: initial; --r: var(--w, fallback)", "--r"), "0px");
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
fn an_if_that_gives_nothing_is_the_empty_string() {
    assert_eq!(value_of("", "--x: 1; --r: if(style(--x: 2): yes)", "--r"), "");
    assert_eq!(value_of("", "--x: 1; --r: if(style(--x: 1): ; else: no)", "--r"), "");
    // It has a value all the same, so a fallback is not used.
    assert_eq!(value_of("", "--x: 1; --e: if(style(--x: 2): yes); --r: a var(--e, no)b", "--r"), "a b");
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

#[test]
fn a_cycle_makes_everything_in_it_invalid_and_nothing_else() {
    // font-size -> --y -> --x -> font-size, through the unit.
    let sheet = "@property --x { syntax: \"<length>\"; inherits: false; initial-value: 3px }";
    let css = "--x: 3em; --y: var(--x); font-size: var(--y); --zx: var(--x, 5px); --zy: var(--y, 5px)";
    assert_eq!(value_of(sheet, css, "--zx"), "3px");
    assert_eq!(value_of(sheet, css, "--zy"), "5px");
    // --a and --b are a cycle. --c is only in a fallback of it that is not looked at.
    let css = "--a: var(--b); --b: var(--a) var(--missing, var(--c)); --c: var(--b, 13px)";
    assert_eq!(value_of("", css, "--b"), "");
    assert_eq!(value_of("", css, "--c"), "13px");
}

/// The value of `--r` on a `<p>` with this inline style, whose parent has `--x: outer; --name: --x`.
fn value_below_a_parent(css: &str) -> String {
    let doc = document(&format!("<!DOCTYPE html><div style='--x: outer; --name: --x'><p style='{css}'>text</p></div>"));
    computed_value(&element(&doc, "p"), "--r").unwrap()
}

#[test]
fn inherit_reads_the_property_of_the_parent() {
    // Alone, and in the fallback of another function.
    for (start, end) in [("", ""), ("var(--missing, ", ")")] {
        let r = |value: &str| format!("--r: {start}{value}{end}");
        assert_eq!(value_below_a_parent(&format!("--x: own; {}", r("inherit(--x)"))), "outer");
        assert_eq!(value_below_a_parent(&r("inherit(--none, fallback)")), "fallback");
        assert_eq!(value_below_a_parent(&format!("--own: 1; {}", r("inherit(--own, fallback)"))), "fallback");
        assert_eq!(value_below_a_parent(&r("inherit(--none)")), "");
        // A property may refer to its own value on the parent; that is not a cycle.
        let doc = document(&format!(
            "<!DOCTYPE html><div style='--r: 1px'><p style='--r: calc({start}inherit(--r){end} + 2px); width: var(--r)'>"
        ));
        assert_eq!(computed_value(&element(&doc, "p"), "width").unwrap(), "3px");
    }
}

#[test]
fn the_name_of_a_reference_can_come_from_another_one() {
    assert_eq!(value_below_a_parent("--x: own; --r: inherit(var(--name))"), "outer");
    assert_eq!(value_below_a_parent("--x: own; --r: var(var(--name))"), "own");
    assert_eq!(value_below_a_parent("--r: var({--x})"), "outer");
    assert_eq!(value_below_a_parent("--n: no-such-name; --r: env(var(--n), fallback)"), "fallback");
    // What is not a name has no value, so the fallback is used.
    for name in ["1px", "x", "--x --name", "var(--missing)"] {
        assert_eq!(value_below_a_parent(&format!("--r: var({name}, fallback)")), "fallback", "{name}");
        assert_eq!(value_below_a_parent(&format!("--r: inherit({name}, fallback)")), "fallback", "{name}");
    }
}
