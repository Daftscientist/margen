//! Style sheets as objects: `document.styleSheets`, sheets built with `new CSSStyleSheet()` and adopted, and the rules
//! of a sheet with their kinds and parts. Every change is seen by the next computed style read.

use cssstyle::computed_value;
use cssstyle::cssom::{self, adopted_style_sheets, set_adopted_style_sheets, style_sheets, RuleKind, StyleSheet, StyleSheetInit};
use domtree::{Document, DomError, Node};

const RED: &str = "rgb(255, 0, 0)";
const GREEN: &str = "rgb(0, 128, 0)";
const BLUE: &str = "rgb(0, 0, 255)";
const BLACK: &str = "rgb(0, 0, 0)";

/// A document parsed from `markup` with an 800 x 600 viewport.
fn document(markup: &str) -> Document {
    let doc = Document::new("http://example.test/dir/page.html");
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

fn constructed(doc: &Document, text: &str) -> StyleSheet {
    let sheet = StyleSheet::new(doc, &StyleSheetInit::default()).unwrap();
    sheet.replace_sync(text).unwrap();
    sheet
}

#[test]
fn document_style_sheets_lists_the_sheets_of_the_tree_in_order() {
    let doc = document(
        "<!DOCTYPE html><head><style id=a title=main>p { color: red }</style><style id=b media=print>p { color: blue }</style></head>\
         <body><p id=p>text</p><style id=c>p { margin-left: 4px }</style></body>",
    );
    let sheets = style_sheets(&doc.node());
    assert_eq!(sheets.len(), 3);
    let owners: Vec<String> = sheets.iter().map(|sheet| sheet.owner_node().unwrap().attribute("id").unwrap()).collect();
    assert_eq!(owners, ["a", "b", "c"]);
    assert_eq!(sheets[0], StyleSheet::of(&element(&doc, "#a")).unwrap());
    assert_eq!(sheets[0].title().as_deref(), Some("main"));
    assert_eq!(sheets[2].title(), None);
    assert_eq!(sheets[1].media_text(), "print");
    assert_eq!(sheets[0].href(), None);

    // The print sheet does not apply on a screen; changing its media list makes it apply.
    let p = element(&doc, "#p");
    assert_eq!(value(&p, "color"), RED);
    sheets[1].set_media_text("screen");
    assert_eq!(value(&p, "color"), BLUE);

    // A sheet added to the tree joins the list; one removed leaves it.
    let style = doc.create_element("style").unwrap();
    style.set_text_content("p { color: green }").unwrap();
    element(&doc, "body").append_child(&style).unwrap();
    assert_eq!(style_sheets(&doc.node()).len(), 4);
    assert_eq!(value(&p, "color"), GREEN);
    element(&doc, "body").remove_child(&style).unwrap();
    assert_eq!(style_sheets(&doc.node()).len(), 3);
    assert_eq!(value(&p, "color"), BLUE);
    // Other nodes have no list.
    assert!(style_sheets(&p).is_empty());
}

#[test]
fn a_constructed_sheet_applies_once_adopted_after_the_documents_own_sheets() {
    let doc = document("<!DOCTYPE html><style>p { color: red; margin-left: 1px }</style><p id=p>text</p>");
    let p = element(&doc, "#p");
    let sheet = StyleSheet::new(&doc, &StyleSheetInit::default()).unwrap();
    assert!(sheet.owner_node().is_none());
    assert_eq!(sheet.rule_count(), 0);
    sheet.replace_sync("p { color: green } p { padding-left: 2px }").unwrap();
    assert_eq!(sheet.rule_count(), 2);
    // Not adopted yet: no effect.
    assert_eq!(value(&p, "color"), RED);
    set_adopted_style_sheets(&doc.node(), &[sheet.clone()]).unwrap();
    assert_eq!(adopted_style_sheets(&doc.node()), [sheet.clone()]);
    // Adopted sheets come after the document's own: same specificity, later wins.
    assert_eq!(value(&p, "color"), GREEN);
    assert_eq!(value(&p, "padding-left"), "2px");
    assert_eq!(value(&p, "margin-left"), "1px");
    // Edits to an adopted sheet are seen.
    sheet.insert_rule("p { color: blue }", 2).unwrap();
    assert_eq!(value(&p, "color"), BLUE);
    sheet.replace_sync("p { padding-left: 5px }").unwrap();
    assert_eq!((value(&p, "color"), value(&p, "padding-left")), (RED.to_string(), "5px".to_string()));
    // Adopted sheets are not in document.styleSheets.
    assert_eq!(style_sheets(&doc.node()).len(), 1);
    // Taking it away again.
    set_adopted_style_sheets(&doc.node(), &[]).unwrap();
    assert!(adopted_style_sheets(&doc.node()).is_empty());
    assert_eq!(value(&p, "padding-left"), "0px");
}

#[test]
fn adopted_sheets_cascade_in_the_order_given() {
    let doc = document("<!DOCTYPE html><p id=p>text</p>");
    let p = element(&doc, "#p");
    let (green, blue) = (constructed(&doc, "p { color: green }"), constructed(&doc, "p { color: blue }"));
    set_adopted_style_sheets(&doc.node(), &[green.clone(), blue.clone()]).unwrap();
    assert_eq!(value(&p, "color"), BLUE);
    set_adopted_style_sheets(&doc.node(), &[blue.clone(), green.clone()]).unwrap();
    assert_eq!(value(&p, "color"), GREEN);
    // The same sheet may be adopted twice; its last place counts.
    set_adopted_style_sheets(&doc.node(), &[green.clone(), blue, green]).unwrap();
    assert_eq!(value(&p, "color"), GREEN);
}

#[test]
fn layers_of_adopted_sheets_follow_the_sheets() {
    let doc = document("<!DOCTYPE html><p id=p>text</p>");
    let p = element(&doc, "#p");
    // The layer statement of the first text does not outlive it.
    let sheet = constructed(&doc, "@layer second, first; @layer second { p { color: green } } @layer first { p { color: red } }");
    set_adopted_style_sheets(&doc.node(), &[sheet.clone()]).unwrap();
    assert_eq!(value(&p, "color"), RED);
    sheet.replace_sync("@layer first { p { color: red } } @layer second { p { color: green } }").unwrap();
    assert_eq!(value(&p, "color"), GREEN);

    // A sheet that is adopted twice counts where it is last.
    let (a, b) = (constructed(&doc, "@layer { p { color: green } }"), constructed(&doc, "@layer { p { color: red } }"));
    set_adopted_style_sheets(&doc.node(), &[a.clone(), b.clone()]).unwrap();
    assert_eq!(value(&p, "color"), RED);
    set_adopted_style_sheets(&doc.node(), &[a.clone(), b, a]).unwrap();
    assert_eq!(value(&p, "color"), GREEN);
}

#[test]
fn constructed_sheet_options_are_honoured() {
    let doc = document("<!DOCTYPE html><p id=p>text</p>");
    let p = element(&doc, "#p");
    let print = StyleSheet::new(&doc, &StyleSheetInit { media: "print".into(), ..Default::default() }).unwrap();
    print.replace_sync("p { color: red }").unwrap();
    let disabled = StyleSheet::new(&doc, &StyleSheetInit { disabled: true, ..Default::default() }).unwrap();
    disabled.replace_sync("p { color: red }").unwrap();
    set_adopted_style_sheets(&doc.node(), &[print.clone(), disabled.clone()]).unwrap();
    assert_eq!(print.media_text(), "print");
    assert!(disabled.disabled());
    assert_eq!(value(&p, "color"), BLACK);
    disabled.set_disabled(false);
    assert_eq!(value(&p, "color"), RED);

    // A base URL is resolved against the document's; one that is not a URL is refused with NotAllowedError, which has
    // no legacy code.
    StyleSheet::new(&doc, &StyleSheetInit { base_url: Some("../other/".into()), ..Default::default() }).unwrap();
    let refused = StyleSheet::new(&doc, &StyleSheetInit { base_url: Some("http://[".into()), ..Default::default() });
    assert!(refused.unwrap_err().0 >= DomError::NO_LEGACY_CODE);
}

#[test]
fn only_constructed_sheets_of_the_same_document_can_be_adopted() {
    let doc = document("<!DOCTYPE html><style>p { color: red }</style><p id=p>text</p>");
    let own = StyleSheet::of(&element(&doc, "style")).unwrap();
    // A sheet that belongs to a `<style>` element is neither adopted nor replaced.
    assert!(set_adopted_style_sheets(&doc.node(), &[own.clone()]).unwrap_err().0 >= DomError::NO_LEGACY_CODE);
    assert!(own.replace_sync("p { color: blue }").unwrap_err().0 >= DomError::NO_LEGACY_CODE);
    assert_eq!(value(&element(&doc, "#p"), "color"), RED);
    // A sheet constructed for another document is refused too.
    let other = document("<!DOCTYPE html><p>other</p>");
    let foreign = constructed(&other, "p { color: blue }");
    assert!(set_adopted_style_sheets(&doc.node(), &[foreign]).unwrap_err().0 >= DomError::NO_LEGACY_CODE);
    // Only documents (and shadow roots) adopt sheets.
    let mine = constructed(&doc, "p { color: blue }");
    assert_eq!(set_adopted_style_sheets(&element(&doc, "#p"), &[mine]), Err(cssom::NOT_APPLICABLE));
    // `@import` is dropped from a constructed sheet, as on the web.
    let imports = constructed(&doc, "@import url(x.css); p { color: blue }");
    assert_eq!(imports.rule_count(), 1);
    // An invalid rule inside replace_sync is skipped, the others kept.
    let partly = constructed(&doc, "p { color: blue } !!! { } div { color: green }");
    assert_eq!(partly.rule_count(), 2);
}

#[test]
fn rules_have_a_kind_and_the_parts_of_their_kind() {
    let doc = document(
        "<!DOCTYPE html><style>\
           p.a { color: red }\
           @media (min-width: 100px) { p { color: green } }\
           @supports (display: grid) { p { display: block } }\
           @layer base, theme;\
           @layer base { p { margin-left: 1px } }\
           @property --size { syntax: '<length>'; inherits: false; initial-value: 4px }\
           @keyframes spin { from { opacity: 0 } to { opacity: 1 } }\
           @font-face { font-family: Test; src: url(test.woff2) }\
           @container card (min-width: 10px) { p { color: blue } }\
         </style><p class=a>text</p>",
    );
    let sheet = StyleSheet::of(&element(&doc, "style")).unwrap();
    let rules = sheet.rules();
    let kinds: Vec<RuleKind> = rules.iter().map(|rule| rule.kind()).collect();
    assert_eq!(
        kinds,
        [
            RuleKind::Style,
            RuleKind::Media,
            RuleKind::Supports,
            RuleKind::LayerStatement,
            RuleKind::LayerBlock,
            RuleKind::Property,
            RuleKind::Keyframes,
            RuleKind::FontFace,
            RuleKind::Container,
        ]
    );
    // A style rule: selector, declarations, serialization.
    assert_eq!(rules[0].selector_text().as_deref(), Some("p.a"));
    assert_eq!(rules[0].style().unwrap().property("color").unwrap(), "red");
    assert_eq!(rules[0].css_text(), "p.a { color: red; }");
    assert_eq!(rules[0].parent_style_sheet(), Some(sheet.clone()));
    // Condition rules hold rules and their condition.
    assert_eq!(rules[1].condition_text().as_deref(), Some("(min-width: 100px)"));
    assert_eq!(rules[1].rules().len(), 1);
    assert_eq!(rules[1].rules()[0].selector_text().as_deref(), Some("p"));
    assert_eq!(rules[2].condition_text().as_deref(), Some("(display: grid)"));
    // A container rule's condition names its container.
    assert_eq!(rules[8].condition_text().as_deref(), Some("card (min-width: 10px)"));
    assert_eq!(rules[8].name().as_deref(), Some("card"));
    // Layers, properties, keyframes, font faces.
    assert_eq!(rules[3].name().as_deref(), Some("base, theme"));
    assert_eq!(rules[4].name().as_deref(), Some("base"));
    let property = rules[5].property_definition().unwrap();
    assert_eq!((property.name.as_str(), property.syntax.as_str(), property.inherits), ("--size", "<length>", false));
    assert_eq!(property.initial_value.as_deref(), Some("4px"));
    assert_eq!(rules[6].name().as_deref(), Some("spin"));
    let keyframes = rules[6].rules();
    assert_eq!(keyframes.iter().map(|k| k.name().unwrap()).collect::<Vec<_>>(), ["0%", "100%"]);
    assert_eq!(keyframes[1].style().unwrap().property("opacity").unwrap(), "1");
    assert_eq!(rules[7].style().unwrap().property("font-family").unwrap(), "Test");
    // What a kind does not have.
    assert_eq!(rules[1].selector_text(), None);
    assert!(rules[1].style().is_none());
    assert_eq!(rules[0].condition_text(), None);
    assert_eq!(rules[0].name(), None);
    assert!(rules[0].property_definition().is_none());
    assert_eq!(rules[5].delete_rule(0), Err(cssom::NOT_APPLICABLE));
}

#[test]
fn rules_inside_grouping_rules_and_selectors_can_be_edited() {
    let doc = document("<!DOCTYPE html><style>@media (min-width: 100px) { p { color: green } } .x { color: red }</style><p id=p>text</p>");
    let p = element(&doc, "#p");
    let sheet = StyleSheet::of(&element(&doc, "style")).unwrap();
    let media = sheet.rule(0).unwrap();
    assert_eq!(value(&p, "color"), GREEN);
    assert_eq!(media.insert_rule("p { color: blue }", 1).unwrap(), 1);
    assert_eq!(value(&p, "color"), BLUE);
    media.delete_rule(1).unwrap();
    media.delete_rule(0).unwrap();
    assert_eq!(value(&p, "color"), BLACK);
    assert_eq!(media.insert_rule("not a rule", 0), Err(DomError(12)));
    // A new selector makes a rule match other elements.
    let rule = sheet.rule(1).unwrap();
    rule.set_selector_text("#p").unwrap();
    assert_eq!(rule.selector_text().as_deref(), Some("#p"));
    assert_eq!(value(&p, "color"), RED);
    // A selector that does not parse is ignored.
    rule.set_selector_text("!!!").unwrap();
    assert_eq!(rule.selector_text().as_deref(), Some("#p"));
    // Nested style rules, edited through their parent.
    sheet.insert_rule("div { & > p { margin-left: 3px } }", 2).unwrap();
    let nesting = sheet.rule(2).unwrap();
    assert_eq!(nesting.rules().len(), 1);
    let div = doc.create_element("div").unwrap();
    element(&doc, "body").append_child(&div).unwrap();
    div.append_child(&p).unwrap();
    assert_eq!(value(&p, "margin-left"), "3px");
    nesting.insert_rule("& > p { margin-left: 6px }", 1).unwrap();
    assert_eq!(value(&p, "margin-left"), "6px");
    // A rule removed from its sheet has no sheet any more.
    sheet.delete_rule(2).unwrap();
    assert_eq!(nesting.parent_style_sheet(), None);
    assert_eq!(value(&p, "margin-left"), "0px");
}

#[test]
fn declaration_blocks_read_and_write_as_on_the_web() {
    let doc = document("<!DOCTYPE html><style>p { color: red !important; margin: 1px 2px }</style><p id=p style='padding-left: 1px'>text</p>");
    let p = element(&doc, "#p");
    let rule = StyleSheet::of(&element(&doc, "style")).unwrap().rule_style(0).unwrap();
    assert_eq!(rule.property_priority("color"), "important");
    assert_eq!(rule.property("margin").unwrap(), "1px 2px");
    // The block lists its longhands (WebKit keeps the important ones after the others).
    assert_eq!(rule.len(), 5);
    let mut names: Vec<String> = (0..rule.len()).map(|index| rule.item(index).unwrap()).collect();
    names.sort();
    assert_eq!(names, ["color", "margin-bottom", "margin-left", "margin-right", "margin-top"]);
    assert_eq!(rule.item(5), None);
    let text = rule.css_text();
    assert!(text.contains("color: red !important;") && text.contains("margin: 1px 2px;"), "{text}");
    // Removing returns the old value.
    assert_eq!(rule.remove_property("margin-left").unwrap(), "2px");
    assert_eq!(rule.remove_property("margin-left").unwrap(), "");
    // cssText replaces everything.
    rule.set_css_text("color: green; margin-left: 7px").unwrap();
    assert_eq!(rule.len(), 2);
    assert_eq!((value(&p, "color"), value(&p, "margin-left"), value(&p, "margin-right")), (GREEN.to_string(), "7px".to_string(), "0px".to_string()));

    let inline = cssom::inline_style(&p);
    assert_eq!(inline.css_text(), "padding-left: 1px;");
    inline.set_css_text("padding-left: 9px; color: blue").unwrap();
    assert_eq!(p.attribute("style").as_deref(), Some("padding-left: 9px; color: blue;"));
    assert_eq!((value(&p, "padding-left"), value(&p, "color")), ("9px".to_string(), BLUE.to_string()));
    // The same block, whichever way it is reached.
    assert_eq!(inline, cssom::inline_style(&p));
    // Nodes that are not elements have no style: an empty block that refuses changes.
    let none = cssom::inline_style(&doc.node());
    assert_eq!((none.len(), none.css_text()), (0, String::new()));
    assert_eq!(none.property("color"), Err(cssom::NOT_APPLICABLE));
    assert_eq!(none.set_property("color", "red"), Err(cssom::NOT_APPLICABLE));
    assert_eq!(none.remove_property("color"), Err(cssom::NOT_APPLICABLE));
    assert_eq!(none.set_css_text("color: red"), Err(cssom::NOT_APPLICABLE));
}

#[test]
fn size_in_a_page_rule_is_the_page_box() {
    // `size` is also a shorthand of `width` and `height` in a style rule. In @page it stays one descriptor with its own values.
    let doc = document("<!DOCTYPE html>");
    let sheet = constructed(&doc, "@page { size: a4 landscape; margin-top: 1in } p { size: 10px 20px }");
    let rules = sheet.rules();
    assert_eq!(rules[0].kind(), RuleKind::Page);
    let page = rules[0].style().unwrap();
    assert_eq!(page.property("size").unwrap(), "a4 landscape");
    assert_eq!(page.property("width").unwrap(), "");
    assert_eq!(page.property("page-size").unwrap(), "");
    assert_eq!(page.css_text(), "size: a4 landscape; margin-top: 1in;");

    page.set_property("size", "100px 200px").unwrap();
    assert_eq!(page.property("size").unwrap(), "100px 200px");
    assert_eq!(rules[0].css_text(), "@page { size: 100px 200px; margin-top: 1in; }");
    page.set_property("page-size", "a5").unwrap();
    assert_eq!(page.property("size").unwrap(), "100px 200px");
    page.remove_property("size").unwrap();
    assert_eq!(page.property("size").unwrap(), "");

    let paragraph = rules[1].style().unwrap();
    assert_eq!(paragraph.property("width").unwrap(), "10px");
    assert_eq!(paragraph.property("height").unwrap(), "20px");

    // The internal name is not one a sheet can use.
    let sheet = constructed(&doc, "@page { page-size: a4 }");
    assert_eq!(sheet.rules()[0].style().unwrap().css_text(), "");
}

#[test]
fn a_font_face_rule_keeps_its_font_variation_settings() {
    let doc = document(
        "<!DOCTYPE html><style>\
           @font-face { font-family: Test; src: url(test.woff2); font-variation-settings: 'wght' 700, 'wdth' 80 }\
           @font-face { font-family: Test; src: url(test.woff2); font-variation-settings: bold }\
         </style>",
    );
    let rules = StyleSheet::of(&element(&doc, "style")).unwrap().rules();
    let settings = |index: usize| rules[index].style().unwrap().property("font-variation-settings").unwrap();
    assert_eq!(settings(0), "\"wght\" 700, \"wdth\" 80");
    assert_eq!(settings(1), "", "a value that is not a list of axes is dropped");
}
