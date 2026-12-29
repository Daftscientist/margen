//! Stage 2: computed style of parsed HTML documents with style sheets, read by property name.

use cssstyle::{computed_value, set_viewport, StyleError};
use domtree::{Document, Node};

/// A document parsed from `markup`, with a viewport of `width` x `height` CSS pixels.
fn document(markup: &str, width: u32, height: u32) -> Document {
    let doc = Document::new("http://example.test/");
    // Gives the viewport first, which also registers the style layer before the parser inserts the style sheets.
    set_viewport(&doc, width, height);
    markdom::parse_html_document(&doc, markup).unwrap();
    doc
}

fn element(doc: &Document, selector: &str) -> Node {
    doc.node().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

fn value(doc: &Document, selector: &str, property: &str) -> String {
    computed_value(&element(doc, selector), property).unwrap()
}

#[test]
fn text_autospace_and_its_size_are_inherited() {
    let doc = document(
        "<!DOCTYPE html><p id=initial></p>\
        <div style='text-autospace: replace punctuation; text-autospace-size: 0.25'><p id=child></p>\
        <p id=reset style='text-autospace: initial; text-autospace-size: initial'></p></div>",
        800,
        600,
    );
    // The initial value of text-autospace is WebKit's, not the one of the draft (docs/DECISIONS.md, 2026-12-22).
    for (selector, autospace, size) in
        [("#initial", "no-autospace", "0.125"), ("#child", "punctuation replace", "0.25"), ("#reset", "no-autospace", "0.125")]
    {
        assert_eq!(value(&doc, selector, "text-autospace"), autospace, "{selector}");
        assert_eq!(value(&doc, selector, "text-autospace-size"), size, "{selector}");
    }
}

#[test]
fn text_box_edge_takes_alphabetic_alone() {
    let doc = document(
        "<!DOCTYPE html><p id=alone style='text-box-edge: alphabetic'></p><p id=both style='text-box-edge: text alphabetic'></p>\
        <p id=cap style='text-box-edge: cap alphabetic'></p>",
        800,
        600,
    );
    for (selector, expected) in [("#alone", "alphabetic"), ("#both", "alphabetic"), ("#cap", "cap alphabetic")] {
        assert_eq!(value(&doc, selector, "text-box-edge"), expected, "{selector}");
    }
}

#[test]
fn display_of_elements_comes_from_the_user_agent_style_sheet() {
    let doc = document(
        "<!DOCTYPE html><title>t</title><div id=d></div><span id=s></span><ul><li id=l></li></ul>\
         <table id=t><tr id=r><td id=c></td></tr></table><p id=hidden hidden></p>",
        800,
        600,
    );
    assert_eq!(value(&doc, "#d", "display"), "block");
    assert_eq!(value(&doc, "#s", "display"), "inline");
    assert_eq!(value(&doc, "#l", "display"), "list-item");
    assert_eq!(value(&doc, "#t", "display"), "table");
    assert_eq!(value(&doc, "#r", "display"), "table-row");
    assert_eq!(value(&doc, "#c", "display"), "table-cell");
    assert_eq!(value(&doc, "head", "display"), "none");
    assert_eq!(value(&doc, "#hidden", "display"), "none");
}

#[test]
fn author_style_sheets_set_display_and_colour() {
    let doc = document(
        "<!DOCTYPE html><style>.flex { display: flex } p { color: #336699; background-color: hsl(120, 100%, 25%) } \
         .none { display: none }</style><div class=flex id=f><p id=p>text</p></div><span class=none id=n></span>",
        800,
        600,
    );
    assert_eq!(value(&doc, "#f", "display"), "flex");
    assert_eq!(value(&doc, "#n", "display"), "none");
    assert_eq!(value(&doc, "#p", "color"), "rgb(51, 102, 153)");
    assert_eq!(value(&doc, "#p", "background-color"), "rgb(0, 128, 0)");
    // An element with no author colour has the initial one.
    assert_eq!(value(&doc, "#f", "color"), "rgb(0, 0, 0)");
}

#[test]
fn font_sizes_and_families_resolve_through_the_font_settings() {
    let doc = document(
        "<!DOCTYPE html><style>html { font-size: 20px } .em { font-size: 1.5em } .rem { font-size: 2rem } \
         .small { font-size: small } .pct { font-size: 50% } .family { font-family: \"DejaVu Sans\", serif } \
         </style><body><h1 id=h>h</h1><div class=em id=em><span id=inherited>i</span><span class=em id=nested>n</span></div>\
         <div class=rem id=rem></div><div class=small id=small></div><div class=pct id=pct></div>\
         <div class=family id=family><code id=code>c</code></div><pre id=pre>p</pre></body>",
        800,
        600,
    );
    assert_eq!(value(&doc, "html", "font-size"), "20px");
    // h1 is 2em in the user agent style sheet.
    assert_eq!(value(&doc, "#h", "font-size"), "40px");
    assert_eq!(value(&doc, "#em", "font-size"), "30px");
    assert_eq!(value(&doc, "#inherited", "font-size"), "30px");
    assert_eq!(value(&doc, "#nested", "font-size"), "45px");
    assert_eq!(value(&doc, "#rem", "font-size"), "40px");
    assert_eq!(value(&doc, "#pct", "font-size"), "10px");
    // Keyword sizes come from the font size table for the default size of 16px.
    assert_eq!(value(&doc, "#small", "font-size"), "13px");
    // Family names made of identifiers serialize without quotes.
    assert_eq!(value(&doc, "#family", "font-family"), "DejaVu Sans, serif");
    assert_eq!(value(&doc, "#code", "font-family"), "monospace");
    // An author size on an ancestor applies to monospace text too.
    assert_eq!(value(&doc, "#pre", "font-size"), "20px");

    // With the default sizes, monospace text takes the default fixed font size (13px); `larger` scales by 1.2.
    let doc = document(
        "<!DOCTYPE html><style>.mono { font-family: monospace } .larger { font-size: larger }</style>\
         <pre id=pre>p</pre><div class=mono id=mono><span class=larger id=larger>l</span></div><div id=plain></div>",
        800,
        600,
    );
    assert_eq!(value(&doc, "#plain", "font-size"), "16px");
    assert_eq!(value(&doc, "#pre", "font-family"), "monospace");
    assert_eq!(value(&doc, "#pre", "font-size"), "13px");
    assert_eq!(value(&doc, "#mono", "font-size"), "13px");
    assert_eq!(value(&doc, "#larger", "font-size"), "15.6px");
}

#[test]
fn lengths_in_relative_units_compute_to_pixels() {
    let doc = document(
        "<!DOCTYPE html><style>html { font-size: 10px } #a { font-size: 20px; margin-left: 2em; margin-top: 1.5rem; \
         padding-left: 10%; padding-top: 10vw; padding-bottom: 5vh; margin-bottom: 10vmin; margin-right: 10vmax; \
         width: 50%; border-left: 3px solid; border-right-width: 0.5em }</style><div id=a></div>",
        800,
        600,
    );
    assert_eq!(value(&doc, "#a", "margin-left"), "40px");
    assert_eq!(value(&doc, "#a", "margin-top"), "15px");
    // Percentages stay percentages: they resolve against a containing block only at layout.
    assert_eq!(value(&doc, "#a", "padding-left"), "10%");
    assert_eq!(value(&doc, "#a", "width"), "50%");
    assert_eq!(value(&doc, "#a", "padding-top"), "80px");
    assert_eq!(value(&doc, "#a", "padding-bottom"), "30px");
    assert_eq!(value(&doc, "#a", "margin-bottom"), "60px");
    assert_eq!(value(&doc, "#a", "margin-right"), "80px");
    assert_eq!(value(&doc, "#a", "border-left-width"), "3px");
    assert_eq!(value(&doc, "#a", "border-right-width"), "0px");
    // A shorthand serializes from its longhands.
    assert_eq!(value(&doc, "#a", "margin"), "15px 80px 60px 40px");
}

#[test]
fn viewport_units_follow_the_viewport() {
    let doc = document("<!DOCTYPE html><style>#a { margin-left: 50vw; margin-top: 25vh }</style><div id=a></div>", 1000, 400);
    assert_eq!(value(&doc, "#a", "margin-left"), "500px");
    assert_eq!(value(&doc, "#a", "margin-top"), "100px");
    set_viewport(&doc, 200, 800);
    assert_eq!(value(&doc, "#a", "margin-left"), "100px");
    assert_eq!(value(&doc, "#a", "margin-top"), "200px");
}

#[test]
fn inheritance_follows_the_property_definitions() {
    let doc = document(
        "<!DOCTYPE html><style>#parent { color: rgb(10, 20, 30); margin-left: 7px; font-style: italic; \
         text-align: center; border-top: 2px solid } #explicit { margin-left: inherit; color: initial }</style>\
         <div id=parent><p id=child>c</p><p id=explicit>e</p></div>",
        800,
        600,
    );
    // Inherited properties.
    assert_eq!(value(&doc, "#child", "color"), "rgb(10, 20, 30)");
    assert_eq!(value(&doc, "#child", "font-style"), "italic");
    assert_eq!(value(&doc, "#child", "text-align"), "center");
    // Not inherited.
    assert_eq!(value(&doc, "#child", "margin-left"), "0px");
    assert_eq!(value(&doc, "#child", "border-top-width"), "0px");
    // The explicit keywords.
    assert_eq!(value(&doc, "#explicit", "margin-left"), "7px");
    assert_eq!(value(&doc, "#explicit", "color"), "rgb(0, 0, 0)");
}

#[test]
fn the_cascade_orders_by_importance_specificity_and_order() {
    let doc = document(
        "<!DOCTYPE html><style>\
         #id { color: rgb(1, 0, 0) } .cls { color: rgb(2, 0, 0) } p { color: rgb(3, 0, 0) } \
         p.cls { margin-left: 1px } .cls { margin-left: 2px } \
         .late { margin-top: 1px } .late { margin-top: 2px } \
         .important { color: rgb(4, 0, 0) !important } #imp { color: rgb(5, 0, 0) } \
         .beats-inline { margin-bottom: 9px !important }\
         </style>\
         <p id=id class=cls>a</p><p id=cls class=cls>b</p><p id=late class=late>c</p>\
         <p id=imp class=important style=\"color: rgb(6, 0, 0)\">d</p>\
         <p id=inline class=cls style=\"color: rgb(7, 0, 0)\">e</p>\
         <p id=both class=beats-inline style=\"margin-bottom: 1px\">f</p>",
        800,
        600,
    );
    // An id selector beats a class, a class beats a type.
    assert_eq!(value(&doc, "#id", "color"), "rgb(1, 0, 0)");
    assert_eq!(value(&doc, "#cls", "color"), "rgb(2, 0, 0)");
    // A more specific selector wins over a later, less specific one.
    assert_eq!(value(&doc, "#cls", "margin-left"), "1px");
    // With equal specificity, the later declaration wins.
    assert_eq!(value(&doc, "#late", "margin-top"), "2px");
    // !important beats specificity and the style attribute.
    assert_eq!(value(&doc, "#imp", "color"), "rgb(4, 0, 0)");
    assert_eq!(value(&doc, "#both", "margin-bottom"), "9px");
    // The style attribute beats any selector of normal importance.
    assert_eq!(value(&doc, "#inline", "color"), "rgb(7, 0, 0)");
}

#[test]
fn structural_and_attribute_pseudo_classes_match() {
    let doc = document(
        "<!DOCTYPE html><style>\
         li:first-child { margin-left: 1px } li:last-child { margin-left: 2px } li:nth-child(2n+3) { margin-top: 3px } \
         li:not(.skip) { color: rgb(0, 0, 255) } div:empty { margin-left: 4px } :root { margin-top: 5px } \
         a[href$=\".pdf\"] { margin-left: 6px } input:disabled { margin-left: 7px } input:checked { margin-top: 8px } \
         p:nth-of-type(2) { margin-left: 9px } li:only-child { margin-bottom: 10px } section > p + p { margin-right: 11px }\
         </style>\
         <ul><li id=one>1</li><li id=two class=skip>2</li><li id=three>3</li><li id=four>4</li></ul>\
         <ol><li id=only>o</li></ol><div id=empty></div><div id=full>x</div>\
         <a id=pdf href=\"file.pdf\">p</a><a id=html href=\"file.html\">h</a>\
         <input id=off disabled><input id=box type=checkbox checked>\
         <section><p id=p1>a</p><p id=p2>b</p></section>",
        800,
        600,
    );
    assert_eq!(value(&doc, "#one", "margin-left"), "1px");
    assert_eq!(value(&doc, "#four", "margin-left"), "2px");
    assert_eq!(value(&doc, "#two", "margin-left"), "0px");
    assert_eq!(value(&doc, "#three", "margin-top"), "3px");
    assert_eq!(value(&doc, "#two", "margin-top"), "0px");
    assert_eq!(value(&doc, "#one", "color"), "rgb(0, 0, 255)");
    assert_eq!(value(&doc, "#two", "color"), "rgb(0, 0, 0)");
    assert_eq!(value(&doc, "#only", "margin-bottom"), "10px");
    assert_eq!(value(&doc, "#empty", "margin-left"), "4px");
    assert_eq!(value(&doc, "#full", "margin-left"), "0px");
    assert_eq!(value(&doc, "html", "margin-top"), "5px");
    assert_eq!(value(&doc, "#pdf", "margin-left"), "6px");
    assert_eq!(value(&doc, "#html", "margin-left"), "0px");
    assert_eq!(value(&doc, "#off", "margin-left"), "7px");
    assert_eq!(value(&doc, "#box", "margin-top"), "8px");
    assert_eq!(value(&doc, "#p2", "margin-left"), "9px");
    assert_eq!(value(&doc, "#p2", "margin-right"), "11px");
    assert_eq!(value(&doc, "#p1", "margin-right"), "0px");
}

#[test]
fn media_queries_evaluate_against_the_viewport_width() {
    let doc = document(
        "<!DOCTYPE html><style>\
         #a { color: rgb(0, 0, 0) } \
         @media (min-width: 700px) { #a { color: rgb(1, 0, 0) } } \
         @media (max-width: 699px) { #a { color: rgb(2, 0, 0) } } \
         @media (orientation: portrait) { #a { margin-left: 1px } } \
         @media screen and (width > 300px) and (width <= 900px) { #a { margin-top: 3px } } \
         @media print { #a { margin-bottom: 4px } }\
         </style><div id=a></div>",
        800,
        600,
    );
    assert_eq!(value(&doc, "#a", "color"), "rgb(1, 0, 0)");
    assert_eq!(value(&doc, "#a", "margin-left"), "0px");
    assert_eq!(value(&doc, "#a", "margin-top"), "3px");
    assert_eq!(value(&doc, "#a", "margin-bottom"), "0px");
    // A narrower, portrait viewport.
    set_viewport(&doc, 500, 900);
    assert_eq!(value(&doc, "#a", "color"), "rgb(2, 0, 0)");
    assert_eq!(value(&doc, "#a", "margin-left"), "1px");
    assert_eq!(value(&doc, "#a", "margin-top"), "3px");
    set_viewport(&doc, 1000, 900);
    assert_eq!(value(&doc, "#a", "margin-top"), "0px");
}

#[test]
fn custom_properties_and_var_substitute() {
    let doc = document(
        "<!DOCTYPE html><style>\
         :root { --accent: rgb(1, 2, 3); --gap: 4px } \
         #a { color: var(--accent); margin-left: calc(var(--gap) * 2); margin-top: var(--missing, 7px) } \
         #b { --accent: rgb(9, 9, 9); color: var(--accent) } \
         #c { margin-left: var(--missing) }\
         </style><div id=a><div id=b><span id=inner>i</span></div></div><div id=c></div>",
        800,
        600,
    );
    assert_eq!(value(&doc, "#a", "color"), "rgb(1, 2, 3)");
    assert_eq!(value(&doc, "#a", "margin-left"), "8px");
    assert_eq!(value(&doc, "#a", "margin-top"), "7px");
    assert_eq!(value(&doc, "#a", "--accent"), "rgb(1, 2, 3)");
    // Custom properties inherit, and an element can redefine one for its subtree.
    assert_eq!(value(&doc, "#b", "color"), "rgb(9, 9, 9)");
    assert_eq!(value(&doc, "#inner", "--accent"), "rgb(9, 9, 9)");
    assert_eq!(value(&doc, "#inner", "--gap"), "4px");
    // An undefined custom property without a fallback makes the declaration invalid at computed-value time.
    assert_eq!(value(&doc, "#c", "margin-left"), "0px");
    assert_eq!(value(&doc, "#c", "--missing"), "");
}

#[test]
fn changes_to_the_tree_are_seen_by_the_next_read() {
    let doc = document(
        "<!DOCTYPE html><style>.on { color: rgb(0, 128, 0) } .on > span { margin-left: 3px }</style>\
         <div id=a><span id=s>s</span></div>",
        800,
        600,
    );
    assert_eq!(value(&doc, "#a", "color"), "rgb(0, 0, 0)");
    assert_eq!(value(&doc, "#s", "margin-left"), "0px");
    element(&doc, "#a").set_attribute("class", "on").unwrap();
    assert_eq!(value(&doc, "#a", "color"), "rgb(0, 128, 0)");
    assert_eq!(value(&doc, "#s", "color"), "rgb(0, 128, 0)");
    assert_eq!(value(&doc, "#s", "margin-left"), "3px");
    element(&doc, "style").set_text_content(".on { color: rgb(0, 0, 128) }").unwrap();
    assert_eq!(value(&doc, "#s", "color"), "rgb(0, 0, 128)");
    assert_eq!(value(&doc, "#s", "margin-left"), "0px");
}

/// What `.foo-*` matches as an element's classes change: the prefix rule follows the element's own class and an
/// ancestor's. A document read here has no renderer, and such a document discards its computed styles whenever the tree
/// changes, so this test does not depend on the style invalidation. Whether a class change restyles a render tree is
/// seen only in a document with one (a layout after each class change), which this crate's tests do not have.
#[test]
fn a_class_prefix_rule_follows_changes_to_the_class_attribute() {
    let doc = document(
        "<!DOCTYPE html><style>.foo-* { color: rgb(0, 128, 0) } .bar-* > span { margin-left: 3px }</style>\
         <div id=a class=other><span id=s>s</span></div>",
        800,
        600,
    );
    assert_eq!(value(&doc, "#a", "color"), "rgb(0, 0, 0)");
    // A class that starts with the prefix turns the rule on, and one that no longer does turns it off again.
    element(&doc, "#a").set_attribute("class", "other foo-bar").unwrap();
    assert_eq!(value(&doc, "#a", "color"), "rgb(0, 128, 0)");
    element(&doc, "#a").set_attribute("class", "other").unwrap();
    assert_eq!(value(&doc, "#a", "color"), "rgb(0, 0, 0)");
    // `foo` and `afoo-x` do not start with the prefix `foo-`, and in `foo-` nothing is left after it
    // (https://drafts.csswg.org/selectors-5/#class-prefix).
    element(&doc, "#a").set_attribute("class", "foo afoo-x").unwrap();
    assert_eq!(value(&doc, "#a", "color"), "rgb(0, 0, 0)");
    element(&doc, "#a").set_attribute("class", "foo-").unwrap();
    assert_eq!(value(&doc, "#a", "color"), "rgb(0, 0, 0)");
    // The prefix rule is an ancestor of the subject: the child's style follows the parent's class.
    assert_eq!(value(&doc, "#s", "margin-left"), "0px");
    element(&doc, "#a").set_attribute("class", "bar-1").unwrap();
    assert_eq!(value(&doc, "#s", "margin-left"), "3px");
    element(&doc, "#a").remove_attribute("class").unwrap();
    assert_eq!(value(&doc, "#s", "margin-left"), "0px");
}

#[test]
fn unknown_properties_and_unstyled_nodes_are_errors() {
    let doc = document("<!DOCTYPE html><p id=p>text</p>", 800, 600);
    let p = element(&doc, "#p");
    assert_eq!(computed_value(&p, "no-such-property"), Err(StyleError::UnknownProperty));
    let text = p.first_child().unwrap();
    assert_eq!(computed_value(&text, "color"), Err(StyleError::NotStyled));
    let detached = doc.create_element("div").unwrap();
    assert_eq!(computed_value(&detached, "display"), Err(StyleError::NotStyled));
}

/// Every computed value is a string the native side allocates; the crate copies it and hands it back to
/// `margen_cssstyle_string_free`, the native side's own free, instead of freeing it from Rust. Reading many long values
/// makes a free with the wrong allocator, or a double free, show up as a crash or heap corruption here.
#[test]
fn returned_strings_are_freed_by_the_side_that_allocated_them() {
    let long = "x".repeat(4096);
    let doc = document(&format!("<!DOCTYPE html><style>p {{ --long: {long} }}</style><p>text</p>"), 800, 600);
    let p = element(&doc, "p");
    for _ in 0..2000 {
        assert_eq!(computed_value(&p, "--long").unwrap(), long);
        assert_eq!(computed_value(&p, "display").unwrap(), "block");
    }
}

mod visited_links {
    //! Visited-link privacy: whatever the selectors say about `:link` and `:visited`, also inside `:is()`, `:where()` and
    //! `:not()`, the style that script reads (`getComputedStyle`, the computed value) is the style of an unvisited link.
    //!
    //! The style system builds a second style for a link, its visited style, which is only used to paint a visited link and
    //! only takes colours. These tests check that nothing a rule gives to the visited style reaches the computed style, so
    //! a page cannot read its visitor's history from it. A link with an empty `href` is treated as visited (it points to
    //! the document itself); `href="unvisited"` is not visited.

    use super::{computed_value, document, element};
    use cssstyle::cssom::get_computed_style;
    use domtree::Document;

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
        a:nth-child(1 of :link) { text-indent: 11px }\
        a:nth-child(1 of :visited) { text-decoration-color: rgb(255, 0, 6); letter-spacing: 12px }\
        @scope (:visited) { :is(:link, a):scope { outline-color: rgb(255, 0, 7); outline-offset: 13px } }\
        @scope (:is(:visited)) { :scope { text-emphasis-color: rgb(255, 0, 8); word-spacing: 14px } }\
        @scope (:is(:link)) { :scope { caret-color: rgb(0, 128, 4); perspective: 15px } }\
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
        ("text-indent", "11px"),
        ("text-decoration-color", "rgb(0, 0, 1)"),
        ("letter-spacing", "normal"),
        ("outline-offset", "0px"),
        ("text-emphasis-color", "rgb(0, 0, 1)"),
        ("word-spacing", "0px"),
        ("caret-color", "rgb(0, 128, 4)"),
        ("perspective", "15px"),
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
        let doc = document(&format!("<!DOCTYPE html>{STYLE}{LINKS}"), 800, 600);
        assert_reads(&doc, "#unvisited", UNVISITED_LINK);
        assert_reads(&doc, "#unvisited-span", SPAN_IN_UNVISITED_LINK);
    }

    #[test]
    fn a_visited_link_reads_as_an_unvisited_link() {
        let doc = document(&format!("<!DOCTYPE html>{STYLE}{LINKS}"), 800, 600);
        // :visited, also inside :is(), :where() and :not(), never shows: the visited link reads like the unvisited one.
        assert_reads(&doc, "#visited", UNVISITED_LINK);
        assert_reads(&doc, "#visited-span", SPAN_IN_UNVISITED_LINK);
    }

    #[test]
    fn a_visited_link_reads_as_an_unvisited_link_after_a_change() {
        // Restyled after the link changes, the visited link still reads as unvisited (no state is kept from a first match).
        let doc = document(&format!("<!DOCTYPE html>{STYLE}{LINKS}"), 800, 600);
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
        let doc = document(&format!("<!DOCTYPE html>{LINKS}"), 800, 600);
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
}
