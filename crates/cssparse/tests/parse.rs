use cssparse::{parse_declarations, parse_selector_list, parse_stylesheet, parse_value};

#[test]
fn value_is_serialized_canonically() {
    assert_eq!(parse_value("color", "RED").as_deref(), Some("red"));
    assert_eq!(parse_value("margin", "1px  2px").as_deref(), Some("1px 2px"));
    assert_eq!(parse_value("width", "calc(1px + 2px)").as_deref(), Some("calc(3px)"));
}

#[test]
fn invalid_value_and_unknown_property_are_rejected() {
    assert_eq!(parse_value("color", "notacolor"), None);
    assert_eq!(parse_value("no-such-property", "1"), None);
}

#[test]
fn declaration_list_round_trips() {
    assert_eq!(parse_declarations("color:red;margin:0").as_deref(), Some("color: red; margin: 0px;"));
    assert_eq!(parse_declarations("color:red; bogus: ; width: 1px").as_deref(), Some("color: red; width: 1px;"));
}

#[test]
fn selector_list_is_normalized() {
    assert_eq!(parse_selector_list("a>b ,c").as_deref(), Some("a > b, c"));
    assert_eq!(parse_selector_list("div.x:hover::before").as_deref(), Some("div.x:hover::before"));
    assert_eq!(parse_selector_list("a >").as_deref(), None);
}

use cssparse::rule_type::{IMPORT, LAYER_BLOCK, LAYER_STATEMENT, MEDIA, NAMESPACE, STYLE, SUPPORTS};
use cssparse::Rule;

fn types(css: &str) -> Vec<u32> {
    parse_stylesheet(css).iter().map(|r| r.rule_type).collect()
}

fn layer(names: &[&[&str]]) -> Vec<Vec<String>> {
    names.iter().map(|n| n.iter().map(|s| s.to_string()).collect()).collect()
}

#[test]
fn stylesheet_rules_in_order() {
    // The ordered type sequence is the assertion: block rules and style rules keep source order.
    assert_eq!(types("@media print{b{margin:0}} a{color:red} @supports (display:grid){c{color:blue}} d{margin:0}"), [MEDIA, STYLE, SUPPORTS, STYLE]);
    let rules = parse_stylesheet("@media print{b{margin:0}} a{color:red} d>e{margin:0}");
    assert_eq!((rules[1].selector.as_str(), rules[1].declarations.as_str()), ("a", "color: red;"));
    assert_eq!((rules[2].selector.as_str(), rules[2].declarations.as_str()), ("d > e", "margin: 0px;"));
}

#[test]
fn charset_is_not_a_rule() {
    assert_eq!(types("@charset \"utf-8\"; a{color:red}"), [STYLE]);
}

#[test]
fn import_namespace_and_leading_layer_are_returned_in_order() {
    let rules = parse_stylesheet(
        "@charset \"utf-8\"; @layer reset; @import url(a.css); @namespace svg url(http://www.w3.org/2000/svg); a{color:red}",
    );
    assert_eq!(
        rules,
        [
            Rule { rule_type: LAYER_STATEMENT, layers: layer(&[&["reset"]]), ..Default::default() },
            Rule { rule_type: IMPORT, href: "a.css".into(), ..Default::default() },
            Rule {
                rule_type: NAMESPACE,
                namespace_prefix: "svg".into(),
                namespace_uri: "http://www.w3.org/2000/svg".into(),
                ..Default::default()
            },
            Rule { rule_type: STYLE, selector: "a".into(), declarations: "color: red;".into(), ..Default::default() },
        ]
    );
}

#[test]
fn default_namespace_has_an_empty_prefix() {
    let rules = parse_stylesheet("@namespace url(http://www.w3.org/1999/xhtml); a{}");
    assert_eq!(types("@namespace url(http://www.w3.org/1999/xhtml); a{}"), [NAMESPACE, STYLE]);
    assert_eq!((rules[0].namespace_prefix.as_str(), rules[0].namespace_uri.as_str()), ("", "http://www.w3.org/1999/xhtml"));
}

#[test]
fn imports_report_their_layer_clause_and_are_never_fetched() {
    // The URLs are unreachable: the standalone sheet has no loader, so the rule is only described.
    let rules = parse_stylesheet("@import \"x.css\" layer(l.m) screen; @import 'y.css' layer; @import url(\"z.css\") supports(display:grid) print; a{}");
    assert_eq!(types("@import \"x.css\" layer(l.m) screen; @import 'y.css' layer; a{}"), [IMPORT, IMPORT, STYLE]);
    assert_eq!(rules.iter().map(|r| r.rule_type).collect::<Vec<_>>(), [IMPORT, IMPORT, IMPORT, STYLE]);
    assert_eq!((rules[0].href.as_str(), rules[0].import_layer, &rules[0].layers), ("x.css", true, &layer(&[&["l", "m"]])));
    // the anonymous layer: a layer clause with no name
    assert_eq!((rules[1].href.as_str(), rules[1].import_layer, &rules[1].layers), ("y.css", true, &layer(&[&[]])));
    assert_eq!((rules[2].href.as_str(), rules[2].import_layer, rules[2].layers.len()), ("z.css", false, 0));
}

#[test]
fn layer_statements_and_blocks() {
    let rules = parse_stylesheet("@layer a, b.c; @layer d; @import \"x.css\"; @layer e { a{color:red} } @layer f; b{}");
    assert_eq!(rules.iter().map(|r| r.rule_type).collect::<Vec<_>>(), [LAYER_STATEMENT, LAYER_STATEMENT, IMPORT, LAYER_BLOCK, LAYER_STATEMENT, STYLE]);
    assert_eq!(rules[0].layers, layer(&[&["a"], &["b", "c"]]));
    assert_eq!(rules[1].layers, layer(&[&["d"]]));
    assert_eq!(rules[3].layers, layer(&[&["e"]]));
    assert_eq!(rules[4].layers, layer(&[&["f"]]));
}

#[test]
fn import_after_another_rule_is_ignored() {
    // CSS Cascade: an @import is valid only before every rule except @charset and leading @layer statements.
    assert_eq!(types("a{} @import \"b.css\"; c{}"), [STYLE, STYLE]);
    assert_eq!(types("@media print{} @import \"b.css\";"), [MEDIA]);
    assert_eq!(types("@import \"a.css\"; @layer x; @import \"b.css\"; c{}"), [IMPORT, LAYER_STATEMENT, STYLE]);
    assert_eq!(types("@import \"a.css\"; @namespace x url(u); @import \"b.css\"; c{}"), [IMPORT, NAMESPACE, STYLE]);
    assert_eq!(types("@namespace x url(u); @import \"late.css\"; c{}"), [NAMESPACE, STYLE]);
    // nested rules never hold an @import
    assert_eq!(types("@media print { @import \"n.css\"; } @import \"o.css\"; a{}"), [MEDIA, STYLE]);
    let kept = parse_stylesheet("@import \"a.css\"; @import \"b.css\"; a{}");
    assert_eq!(kept.iter().map(|r| r.href.as_str()).collect::<Vec<_>>(), ["a.css", "b.css", ""]);
}

#[test]
fn namespace_after_a_style_rule_is_ignored() {
    assert_eq!(types("a{} @namespace svg url(http://www.w3.org/2000/svg); b{}"), [STYLE, STYLE]);
    assert_eq!(types("@import \"a.css\"; @layer x; @namespace svg url(u); b{}"), [IMPORT, LAYER_STATEMENT, STYLE]);
    assert_eq!(types("@namespace a url(u); @namespace b url(v); c{}"), [NAMESPACE, NAMESPACE, STYLE]);
}

#[test]
fn property_names_that_are_not_ascii_or_are_too_long_are_rejected() {
    // The lookup of a property name is a perfect hash that indexes its tables with the bytes of the name; found by the
    // css_values fuzz target (docs/FUZZING.md). U+009F and U+FFFD are two and three bytes in UTF-8.
    assert_eq!(parse_value("clip-p\u{9f}\u{fffd}h", "none"), None);
    assert_eq!(parse_value("\u{e9}", "red"), None);
    assert_eq!(parse_value(&"a".repeat(1000), "red"), None);
    assert_eq!(parse_value("", "red"), None);
    // Property names are ASCII case-insensitive.
    assert_eq!(parse_value("COLOR", "red").as_deref(), Some("red"));
}

#[test]
fn alpha_function_needs_an_origin_color_and_a_slash_and_an_alpha() {
    // alpha() is relative colour syntax: "from <color> / <alpha-value>", and the alpha may be none or use the alpha keyword.
    for value in [
        "alpha(from red / 0.5)",
        "alpha(from red / none)",
        "alpha(from red / 50%)",
        // A sum is serialized with its number first.
        "alpha(from red / calc(0.25 + alpha))",
        "alpha(from alpha(from red / 0.5) / alpha)",
    ] {
        assert_eq!(parse_value("color", value).as_deref(), Some(value), "{value}");
    }
    // Without "/ <alpha-value>" there is nothing to replace, at the top or in the origin; with a bad alpha there is nothing either.
    for value in [
        "alpha(from red)",
        "alpha(from currentcolor)",
        "alpha(from rgba(255, 0, 0, 0.3))",
        "alpha(from alpha(from currentcolor / 0.5))",
        "alpha(from alpha(from currentcolor) / 0.5)",
        "alpha(red / 0.5)",
        "alpha(from red /)",
        "alpha(from red / r)",
        "alpha(from red / 0.5 0.5)",
    ] {
        assert_eq!(parse_value("color", value), None, "{value}");
    }
}

#[test]
fn cross_fade_takes_images_with_optional_percentages_in_either_order() {
    // The percentage is serialized after the image, a bare colour stays a bare colour and image() stays image().
    for (written, serialized) in [
        ("cross-fade( 1% red, green)", "cross-fade(red 1%, green)"),
        ("cross-fade(1% red , green)", "cross-fade(red 1%, green)"),
        ("cross-fade(1% red, green )", "cross-fade(red 1%, green)"),
        ("cross-fade(red 33%, white 33%, blue)", "cross-fade(red 33%, white 33%, blue)"),
        ("cross-fade(red)", "cross-fade(red)"),
        ("cross-fade(image(green), red)", "cross-fade(image(green), red)"),
        ("cross-fade(red 1%, cross-fade(red 2%, green))", "cross-fade(red 1%, cross-fade(red 2%, green))"),
        ("cross-fade(calc(10% + 5%) red, blue)", "cross-fade(red 15%, blue)"),
        (
            "cross-fade(blue, linear-gradient(90deg, rgb(2, 0, 36) 0%, rgb(0, 212, 255) 100%))",
            "cross-fade(blue, linear-gradient(90deg, rgb(2, 0, 36) 0%, rgb(0, 212, 255) 100%))",
        ),
    ] {
        assert_eq!(parse_value("background-image", written).as_deref(), Some(serialized), "{written}");
    }
}

#[test]
fn cross_fade_rejects_what_the_grammar_does_not_allow() {
    for value in [
        "cross-fade()",
        "cross-fade(none)",
        "cross-fade(auto blue, 50% red)",
        "cross-fade(1px red, green)",
        "cross-fade(calc(1% + 1px) red, green)",
        "cross-fade(-1% red, green)",
        "cross-fade(101% red, green)",
        "cross-fade(1% 2% red, green)",
        "cross-fade(red 1% 2%, green)",
        // The three-argument form of the first draft belongs to the prefixed function only.
        "cross-fade(linear-gradient(red, blue), linear-gradient(blue, red), 50%)",
    ] {
        assert_eq!(parse_value("background-image", value), None, "{value}");
    }
}

#[test]
fn prefixed_cross_fade_keeps_the_grammar_of_the_first_draft() {
    assert_eq!(
        parse_value("background-image", "-webkit-cross-fade(linear-gradient(red, blue), none, 25%)").as_deref(),
        Some("-webkit-cross-fade(linear-gradient(red, blue), none, 0.25)")
    );
    assert_eq!(parse_value("background-image", "-webkit-cross-fade(red 1%, green)"), None);
}

#[test]
fn light_dark_inside_image_set_takes_images_and_not_strings() {
    // A string is a URL in an image-set() option, and only there: the images of light-dark() are not options.
    assert!(parse_value("background-image", "image-set(\"a.png\" 1x)").is_some());
    assert!(parse_value("background-image", "image-set(light-dark(linear-gradient(red, blue), image(red)) 1x)").is_some());
    assert_eq!(parse_value("background-image", "image-set(light-dark(\"light.png\", \"dark.png\") 1x)"), None);
    assert_eq!(parse_value("background-image", "light-dark(\"light.png\", \"dark.png\")"), None);
}
