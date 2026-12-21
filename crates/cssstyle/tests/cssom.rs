//! Edits made through the CSSOM (`insertRule`, `deleteRule`, a rule's or an element's `style`, a sheet's `disabled`) change
//! no node of the tree, yet the next read of a style that was already computed must show them.

use cssstyle::computed_value;
use cssstyle::cssom::{inline_style, StyleSheet};
use domtree::{Document, DomError, Node};

const RED: &str = "rgb(255, 0, 0)";
const GREEN: &str = "rgb(0, 128, 0)";
const BLUE: &str = "rgb(0, 0, 255)";
const BLACK: &str = "rgb(0, 0, 0)";

/// A document parsed from `markup` with an 800 x 600 viewport.
fn document(markup: &str) -> Document {
    let doc = Document::new("http://example.test/");
    // Gives the viewport first, which also registers the style layer before the parser inserts the style sheets.
    cssstyle::set_viewport(&doc, 800, 600);
    markdom::parse_html_document(&doc, markup).unwrap();
    doc
}

fn element(doc: &Document, selector: &str) -> Node {
    doc.node().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

fn value(node: &Node, property: &str) -> String {
    computed_value(node, property).unwrap()
}

#[test]
fn an_inserted_rule_is_seen_by_styles_already_computed() {
    let doc = document("<!DOCTYPE html><style>p { color: red }</style><div id=d><p id=p>text</p></div>");
    let (p, d) = (element(&doc, "#p"), element(&doc, "#d"));
    assert_eq!(value(&p, "color"), RED);
    assert_eq!(value(&d, "color"), BLACK);

    let style_element = element(&doc, "style");
    let sheet = StyleSheet::of(&style_element).unwrap();
    assert_eq!(sheet.rule_count().unwrap(), 1);
    // Appended after the first rule, so it wins; a rule of its own specificity at the front would lose.
    assert_eq!(sheet.insert_rule("p { color: blue }", 1).unwrap(), 1);
    assert_eq!(sheet.rule_count().unwrap(), 2);
    assert_eq!(value(&p, "color"), BLUE);
    assert_eq!(sheet.insert_rule("p { color: green }", 0).unwrap(), 0);
    assert_eq!(value(&p, "color"), BLUE);
    // Another property, on an element that had its style computed before: the ancestor's rule reaches it too.
    sheet.insert_rule("#d { color: green }", 3).unwrap();
    assert_eq!(value(&d, "color"), GREEN);
    sheet.insert_rule("#d { display: none }", 4).unwrap();
    assert_eq!(value(&d, "display"), "none");
}

#[test]
fn an_inserted_rule_can_hold_an_at_rule() {
    let doc = document("<!DOCTYPE html><style>p { color: red }</style><p id=p>text</p>");
    let p = element(&doc, "#p");
    assert_eq!(value(&p, "color"), RED);
    let style_element = element(&doc, "style");
    let sheet = StyleSheet::of(&style_element).unwrap();
    // The viewport is 800 wide: the media rule applies; the one for narrower screens does not.
    sheet.insert_rule("@media (min-width: 700px) { p { color: green } }", 1).unwrap();
    assert_eq!(value(&p, "color"), GREEN);
    sheet.insert_rule("@media (max-width: 700px) { p { color: blue } }", 2).unwrap();
    assert_eq!(value(&p, "color"), GREEN);
    cssstyle::set_viewport(&doc, 600, 600);
    assert_eq!(value(&p, "color"), BLUE);
}

#[test]
fn a_deleted_rule_is_forgotten_by_styles_already_computed() {
    let doc = document("<!DOCTYPE html><style>p { color: red } p { color: blue } .gone { display: none }</style><p id=p class=gone>text</p>");
    let p = element(&doc, "#p");
    assert_eq!(value(&p, "color"), BLUE);
    assert_eq!(value(&p, "display"), "none");
    let style_element = element(&doc, "style");
    let sheet = StyleSheet::of(&style_element).unwrap();
    sheet.delete_rule(1).unwrap();
    assert_eq!(value(&p, "color"), RED);
    sheet.delete_rule(1).unwrap();
    assert_eq!(value(&p, "display"), "block");
    sheet.delete_rule(0).unwrap();
    assert_eq!(value(&p, "color"), BLACK);
    assert_eq!(sheet.rule_count().unwrap(), 0);
}

#[test]
fn changing_the_declarations_of_a_rule_is_seen_by_every_element_it_matches() {
    let doc = document("<!DOCTYPE html><style>p { color: red; margin-left: 2em } .x { padding-left: 4px }</style><p id=a>a</p><p id=b>b</p><div class=x id=x></div>");
    let (a, b, x) = (element(&doc, "#a"), element(&doc, "#b"), element(&doc, "#x"));
    assert_eq!((value(&a, "color"), value(&b, "color")), (RED.to_string(), RED.to_string()));

    let style_element = element(&doc, "style");
    let sheet = StyleSheet::of(&style_element).unwrap();
    let rule = sheet.rule_style(0);
    assert_eq!(rule.property("color").unwrap(), "red");
    rule.set_property("color", "green").unwrap();
    assert_eq!((value(&a, "color"), value(&b, "color")), (GREEN.to_string(), GREEN.to_string()));
    assert_eq!(rule.property("color").unwrap(), "green");

    // A new declaration, an important one over an inline one, and the removal of one.
    rule.set_property("padding-left", "10px").unwrap();
    assert_eq!(value(&a, "padding-left"), "10px");
    inline_style(&a).set_property("color", "blue").unwrap();
    assert_eq!(value(&a, "color"), BLUE);
    rule.set_property_with_priority("color", "red", "important").unwrap();
    assert_eq!(value(&a, "color"), RED);
    rule.remove_property("color").unwrap();
    assert_eq!(value(&a, "color"), BLUE);
    assert_eq!(value(&b, "color"), BLACK);

    // Em units use the font size, which a declaration of the same rule changes.
    assert_eq!(value(&a, "margin-left"), "32px");
    rule.set_property("font-size", "10px").unwrap();
    assert_eq!(value(&a, "margin-left"), "20px");
    // The second rule is a different block.
    sheet.rule_style(1).set_property("padding-left", "8px").unwrap();
    assert_eq!(value(&x, "padding-left"), "8px");
}

#[test]
fn a_changed_custom_property_reaches_the_values_that_use_it() {
    let doc = document("<!DOCTYPE html><style>:root { --accent: red } p { color: var(--accent) }</style><div><p id=p>text</p></div>");
    let p = element(&doc, "#p");
    assert_eq!(value(&p, "color"), RED);
    let style_element = element(&doc, "style");
    let sheet = StyleSheet::of(&style_element).unwrap();
    sheet.rule_style(0).set_property("--accent", "blue").unwrap();
    assert_eq!(value(&p, "--accent"), "blue");
    assert_eq!(value(&p, "color"), BLUE);
}

#[test]
fn a_disabled_sheet_takes_no_part_in_the_cascade() {
    let doc = document("<!DOCTYPE html><style id=one>p { color: red; margin-left: 4px }</style><style id=two>p { color: blue }</style><p id=p>text</p>");
    let p = element(&doc, "#p");
    assert_eq!(value(&p, "color"), BLUE);
    let (first, second) = (element(&doc, "#one"), element(&doc, "#two"));
    let (one, two) = (StyleSheet::of(&first).unwrap(), StyleSheet::of(&second).unwrap());
    assert!(!two.disabled().unwrap());
    two.set_disabled(true).unwrap();
    assert!(two.disabled().unwrap());
    assert_eq!(value(&p, "color"), RED);
    one.set_disabled(true).unwrap();
    assert_eq!((value(&p, "color"), value(&p, "margin-left")), (BLACK.to_string(), "0px".to_string()));
    one.set_disabled(false).unwrap();
    two.set_disabled(false).unwrap();
    assert_eq!(value(&p, "color"), BLUE);
    assert_eq!(value(&p, "margin-left"), "4px");
}

#[test]
fn element_style_changes_are_seen_by_the_element_and_what_inherits_from_it() {
    let doc = document("<!DOCTYPE html><style>#a { color: red }</style><div id=a><span id=b>text</span></div>");
    let (a, b) = (element(&doc, "#a"), element(&doc, "#b"));
    assert_eq!((value(&a, "color"), value(&b, "color")), (RED.to_string(), RED.to_string()));

    let style = inline_style(&a);
    style.set_property("color", "green").unwrap();
    assert_eq!((value(&a, "color"), value(&b, "color")), (GREEN.to_string(), GREEN.to_string()));
    style.set_property("display", "none").unwrap();
    assert_eq!(value(&a, "display"), "none");
    style.remove_property("display").unwrap();
    style.remove_property("color").unwrap();
    assert_eq!((value(&a, "display"), value(&a, "color"), value(&b, "color")), ("block".to_string(), RED.to_string(), RED.to_string()));
    assert_eq!(style.property("color").unwrap(), "");
    // The attribute reflects what the style holds.
    style.set_property("margin-left", "3px").unwrap();
    assert_eq!(a.attribute("style").unwrap(), "margin-left: 3px;");
    assert_eq!(value(&a, "margin-left"), "3px");
}

#[test]
fn edits_that_do_not_apply_are_refused_with_the_codes_of_the_web() {
    let doc = document("<!DOCTYPE html><style>p { color: red }</style><p id=p>text</p>");
    let style_element = element(&doc, "style");
    let sheet = StyleSheet::of(&style_element).unwrap();
    // SyntaxError, IndexSizeError (the index is past the end).
    assert_eq!(sheet.insert_rule("not a rule", 0), Err(DomError(12)));
    assert_eq!(sheet.insert_rule("p { color: blue }", 2), Err(DomError(1)));
    assert_eq!(sheet.delete_rule(1), Err(DomError(1)));
    assert_eq!(sheet.rule_count().unwrap(), 1);
    // Only `<style>` elements have a sheet; only style rules have declarations.
    let paragraph = element(&doc, "#p");
    assert!(StyleSheet::of(&paragraph).is_none());
    assert_eq!(sheet.rule_style(7).set_property("color", "red"), Err(DomError(-1)));
    // A value that does not parse is ignored, as `style.color = "nonsense"` is.
    inline_style(&paragraph).set_property("color", "nonsense").unwrap();
    assert_eq!(value(&paragraph, "color"), RED);
}
