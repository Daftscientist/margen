use cssparse::{parse_component_values, parse_declarations, parse_selector_list, parse_stylesheet, parse_value, parse_value_components, ComponentValue, TokenKind};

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
fn features_that_a_document_has_are_on_without_one() {
    // The parser alone has the settings of a document (SettingsProfile.cpp). One property or value of each kind of switch: a
    // property, a keyword, a function, and a component of a value.
    for (property, value, serialized) in [
        ("line-clamp", "2", "2"),
        ("max-lines", "3", "3"),
        ("corner-shape", "scoop", "scoop"),
        ("text-spacing-trim", "trim-all", "trim-all"),
        ("overflow-clip-margin", "content-box 5px", "content-box 5px"),
        ("display", "ruby", "ruby"),
        ("display", "block ruby", "block ruby"),
        ("display", "ruby-text", "ruby-text"),
        ("word-break", "auto-phrase", "auto-phrase"),
        ("align-self", "anchor-center", "anchor-center"),
        ("object-view-box", "inset(1px)", "inset(1px)"),
        ("baseline-source", "last", "last"),
    ] {
        assert_eq!(parse_value(property, value).as_deref(), Some(serialized), "{property}: {value}");
    }
    // They still have a grammar.
    for (property, value) in [("line-clamp", "-1"), ("corner-shape", "round scoop notch bevel round"), ("display", "ruby ruby"), ("overflow-clip-margin", "50%")] {
        assert_eq!(parse_value(property, value), None, "{property}: {value}");
    }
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

#[test]
fn class_prefix_selectors_are_parsed_and_serialized() {
    for valid in [".foo-*", ".foo--*", ".foo---*", ".foo-bar-*", "h1.foo-*", "p.foo-*.bar-*", ".foo-*:hover", ".foo-* .bar", ":is(.foo-*)", ":not(.foo-*)", ".a:has(.foo-*)", ":has(> .foo-*)", ":has(~ .bar .foo-*)", ".foo- *"] {
        assert_eq!(parse_selector_list(valid).as_deref(), Some(valid), "{valid}");
    }
    // the universal selector may be dropped, as it may before a plain class
    assert!(matches!(parse_selector_list("*.foo-*").as_deref(), Some("*.foo-*" | ".foo-*")));
    // a class followed by an asterisk is a prefix only when the name ends with a hyphen and nothing comes between
    for invalid in [".foo*", ".foo-**", ".-*", ".*", ".foo-*foo", "foo-*"] {
        assert_eq!(parse_selector_list(invalid), None, "{invalid}");
    }
}

#[test]
fn selector_grammar_edge_cases() {
    // :nth-last-child(... of S) with no space before S
    assert_eq!(parse_selector_list(":nth-last-child(1 of.target)").as_deref(), Some(":nth-last-child(1 of .target)"));
    assert_eq!(parse_selector_list(":nth-last-child(1 of[target])").as_deref(), Some(":nth-last-child(1 of [target])"));
    // :host() and ::slotted() take a compound selector, so their :not() takes no complex selector; :is() keeps the item
    assert_eq!(parse_selector_list(":host(:not(.a))").as_deref(), Some(":host(:not(.a))"));
    assert_eq!(parse_selector_list(":host(:not(.a .b))"), None);
    assert_eq!(parse_selector_list("::slotted(:not(.a > .b))"), None);
    assert_eq!(parse_selector_list(":host(:is(.a, .b+.c, .d))").as_deref(), Some(":host(:is(.a, .b+.c, .d))"));
    // ::part() takes pseudo-classes that are not structural, and :is(), :where() and :not() with such an argument
    assert_eq!(parse_selector_list("::part(foo):is(:focus)").as_deref(), Some("::part(foo):is(:focus)"));
    assert_eq!(parse_selector_list("::part(foo):is(ul)").as_deref(), Some("::part(foo):is(ul)"));
    assert_eq!(parse_selector_list("::part(foo):is(nav ul)").as_deref(), Some("::part(foo):is(nav ul)"));
    assert_eq!(parse_selector_list("::part(foo):where(nav ul)").as_deref(), Some("::part(foo):where(nav ul)"));
    assert_eq!(parse_selector_list("::part(foo):not(ul)"), None);
    assert_eq!(parse_selector_list("::part(foo):has(li)"), None);
    // a forgiving list forgives an item that is not a selector, but not a stray closing token
    assert_eq!(parse_selector_list(":is(.a, 123)").as_deref(), Some(":is(.a, 123)"));
    assert_eq!(parse_selector_list(":is(.a [b)"), None);
    assert_eq!(parse_selector_list(":where(# x%=[y0)"), None);
}

#[test]
fn has_slotted_is_parsed_with_an_optional_argument() {
    for valid in [":has-slotted", ":has-slotted(bar)", ":has-slotted(*)", ":has-slotted(.class)", ":has-slotted(#id)", ":has-slotted([attr=\"foo\"])",
        ":has-slotted(:first-child)", ":has-slotted(div + div)", ":has-slotted(div ~ div)", ":has-slotted(div:has(> span))", ":has-slotted(foo):hover",
        ":has-slotted(foo):first-child", ":has-slotted(foo):lang(en)", ":has-slotted(foo) + :has-slotted(bar)", ":not(:has-slotted(foo))",
        ":has-slotted(:not(:nth-last-of-type(2)):not([slot=\"foo\"]))"] {
        assert_eq!(parse_selector_list(valid).as_deref(), Some(valid), "{valid}");
    }
    // a list of arguments is serialized with ", "
    assert_eq!(parse_selector_list(":has-slotted(a,b)").as_deref(), Some(":has-slotted(a, b)"));
    // the assigned nodes are siblings: no ">" or descendant combinator; the argument is not empty and not a pseudo-element
    for invalid in ["::has-slotted(foo)", ":has-slotted()", ":has-slotted(0)", ":has-slotted(div > span)", ":has-slotted(div span)", ":has-slotted(a, b > c)"] {
        assert_eq!(parse_selector_list(invalid), None, "{invalid}");
    }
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

#[test]
fn symbols_function_is_a_list_style_type() {
    let list_style_type = |value: &str| parse_value("list-style-type", value);
    // The type is kept except for symbolic, the default.
    assert_eq!(list_style_type(r#"symbols(cyclic "a" "b")"#).as_deref(), Some(r#"symbols(cyclic "a" "b")"#));
    assert_eq!(list_style_type(r#"SYMBOLS(Fixed "1")"#).as_deref(), Some(r#"symbols(fixed "1")"#));
    assert_eq!(list_style_type(r#"symbols(symbolic "a")"#).as_deref(), Some(r#"symbols("a")"#));
    assert_eq!(list_style_type(r#"symbols("a" "b")"#).as_deref(), Some(r#"symbols("a" "b")"#));
    // A symbol may be the empty string.
    assert_eq!(list_style_type(r#"symbols("")"#).as_deref(), Some(r#"symbols("")"#));
    // Alphabetic and numeric need two symbols, the others one.
    assert_eq!(list_style_type(r#"symbols(numeric "a" "b")"#).as_deref(), Some(r#"symbols(numeric "a" "b")"#));
    assert_eq!(list_style_type(r#"symbols(numeric "a")"#), None);
    assert_eq!(list_style_type(r#"symbols(alphabetic "a")"#), None);
    assert_eq!(list_style_type("symbols(cyclic)"), None);
    assert_eq!(list_style_type("symbols()"), None);
    // The type comes first and only strings are symbols (images are not supported yet).
    assert_eq!(list_style_type(r#"symbols("a" cyclic)"#), None);
    assert_eq!(list_style_type(r#"symbols(fixed url("https://example.test/"))"#), None);
    assert_eq!(list_style_type(r#"symbols(repeating "a" "b")"#), None);
    // Nothing may follow it.
    assert_eq!(list_style_type(r#"symbols("a") disc"#), None);
}

#[test]
fn symbols_function_is_a_part_of_the_list_style_shorthand() {
    let list_style = |value: &str| parse_value("list-style", value);
    assert_eq!(list_style(r#"symbols("a")"#).as_deref(), Some(r#"symbols("a")"#));
    assert_eq!(list_style(r#"symbols("a") inside"#).as_deref(), Some(r#"inside symbols("a")"#));
    assert_eq!(list_style(r#"inside symbols(numeric "a" "b")"#).as_deref(), Some(r#"inside symbols(numeric "a" "b")"#));
    assert_eq!(list_style(r#"symbols(numeric "a")"#), None);
    assert_eq!(list_style("symbols(fixed)"), None);
}

#[test]
fn counter_reset_takes_reversed_counters() {
    let counter_reset = |value: &str| parse_value("counter-reset", value);
    // A counter that is not reversed gets its default value, a reversed one has none.
    assert_eq!(counter_reset("reversed(chapter)").as_deref(), Some("reversed(chapter)"));
    assert_eq!(counter_reset("reversed(section) -1").as_deref(), Some("reversed(section) -1"));
    assert_eq!(counter_reset("chapter reversed(chapter)").as_deref(), Some("chapter 0 reversed(chapter)"));
    assert_eq!(counter_reset("reversed(chapter) 9 chapter").as_deref(), Some("reversed(chapter) 9 chapter 0"));
    assert_eq!(
        counter_reset("reversed(first) -1 reversed(second) third 99").as_deref(),
        Some("reversed(first) -1 reversed(second) third 99")
    );
    assert_eq!(counter_reset("REVERSED(chapter)").as_deref(), Some("reversed(chapter)"));
    // The name is a counter name: not none, not a number, not another function.
    assert_eq!(counter_reset("reversed(none)"), None);
    assert_eq!(counter_reset("reversed(3)"), None);
    assert_eq!(counter_reset("reversed(a b)"), None);
    assert_eq!(counter_reset("reversed()"), None);
    assert_eq!(counter_reset("reversed(chapter) none"), None);
    assert_eq!(counter_reset("99 reversed(chapter)"), None);
}

#[test]
fn only_counter_reset_takes_reversed_counters() {
    assert_eq!(parse_value("counter-increment", "reversed(chapter)"), None);
    assert_eq!(parse_value("counter-set", "reversed(chapter) 2"), None);
    // `none` is not a counter name.
    assert_eq!(parse_value("counter-increment", "chapter none"), None);
    assert_eq!(parse_value("counter-reset", "chapter none"), None);
}

/// Every pair parses for the property and is written as the second string.
fn assert_serializes(property: &str, pairs: &[(&str, &str)]) {
    for (written, serialized) in pairs {
        assert_eq!(parse_value(property, written).as_deref(), Some(*serialized), "{property}: {written}");
    }
}

/// Every value is accepted and written back as it is.
fn assert_round_trips(property: &str, values: &[&str]) {
    for value in values {
        assert_eq!(parse_value(property, value).as_deref(), Some(*value), "{property}: {value}");
    }
}

fn assert_rejects(property: &str, values: &[&str]) {
    for value in values {
        assert_eq!(parse_value(property, value), None, "{property}: {value}");
    }
}

#[test]
fn sizing_properties_take_fit_content_with_an_argument() {
    for property in ["width", "height", "min-width", "min-height", "max-width", "max-height", "inline-size", "flex-basis"] {
        assert_round_trips(property, &["fit-content", "fit-content(10px)", "fit-content(20%)", "fit-content(calc(10% - 0.5em))"]);
        assert_serializes(property, &[("fit-content( 0 )", "fit-content(0px)")]);
        assert_rejects(
            property,
            &["fit-content()", "fit-content(-10px)", "fit-content(auto)", "fit-content(10px 20px)", "fit-content(10px) 1px"],
        );
    }
}

#[test]
fn only_flex_basis_takes_stretch_with_an_argument() {
    assert_round_trips("flex-basis", &["stretch", "stretch(10px)", "stretch(10%)", "stretch(calc(10% - 0.5em))"]);
    assert_rejects("flex-basis", &["stretch()", "stretch(-10px)", "stretch(auto)"]);
    assert_rejects("width", &["stretch(10px)"]);
}

#[test]
fn flex_shorthand_takes_the_sizing_functions() {
    assert_serializes("flex", &[("1 fit-content(10px)", "1 1 fit-content(10px)"), ("2 3 stretch(10%)", "2 3 stretch(10%)")]);
    assert_rejects("flex", &["1 fit-content(-10px)", "1 fit-content()"]);
}

#[test]
fn scroll_marker_properties() {
    assert_round_trips("scroll-marker-group", &["none", "before", "after", "before links", "before tabs", "after links", "after tabs"]);
    assert_rejects("scroll-marker-group", &["links", "tabs before", "none links", "before after", "auto"]);
    assert_round_trips("scroll-target-group", &["none", "auto"]);
    assert_rejects("scroll-target-group", &["links", "none auto"]);
    assert_round_trips("scroll-axis-lock", &["auto", "none"]);
    assert_rejects("scroll-axis-lock", &["x", "auto none"]);
}

#[test]
fn hyphenate_limits() {
    // A third value equal to the second, and then a second auto, say nothing.
    assert_serializes(
        "hyphenate-limit-chars",
        &[
            ("auto", "auto"),
            ("5", "5"),
            ("5 2", "5 2"),
            ("5 2 3", "5 2 3"),
            ("5 2 2", "5 2"),
            ("5 auto", "5"),
            ("auto auto auto", "auto"),
            ("5 auto 2", "5 auto 2"),
        ],
    );
    assert_rejects("hyphenate-limit-chars", &["none", "0", "-1", "1.5", "5px", "1 2 3 4", "5, 2"]);
    assert_round_trips("hyphenate-limit-lines", &["no-limit", "0", "2"]);
    assert_rejects("hyphenate-limit-lines", &["auto", "-1", "1.5", "2 2"]);
    // The prefixed name is an alias.
    assert_eq!(parse_declarations("-webkit-hyphenate-limit-lines: 2").as_deref(), Some("hyphenate-limit-lines: 2;"));
}

#[test]
fn font_synthesis_has_a_position_longhand() {
    assert_round_trips("font-synthesis-position", &["auto", "none"]);
    assert_rejects("font-synthesis-position", &["position", "auto none"]);
    assert_serializes(
        "font-synthesis",
        &[("none", "none"), ("position", "position"), ("position weight", "weight position"), ("small-caps position style weight", "weight style small-caps position")],
    );
    assert_rejects("font-synthesis", &["none position", "position position", "auto", "weight none"]);
}

#[test]
fn text_fit() {
    assert_round_trips("text-fit", &["none", "grow", "shrink", "grow per-line", "shrink per-line-all 40%", "grow consistent 300%", "grow 200%"]);
    assert_rejects("text-fit", &["per-line", "200%", "none grow", "grow shrink", "grow -10%", "grow 10px", "per-line grow"]);
}

#[test]
fn multicol_height_and_wrap() {
    assert_round_trips("column-height", &["auto", "10px", "calc(1em + 10px)"]);
    assert_serializes("column-height", &[("0", "0px")]);
    assert_rejects("column-height", &["none", "-1px", "10%", "1px 2px"]);
    // https://drafts.csswg.org/css-multicol-2/#columns
    assert_round_trips(
        "columns",
        &["auto", "7", "10px 2", "10px 2 / 100px", "auto / 100px"],
    );
    assert_serializes(
        "columns",
        &[
            ("2 10px / 100px", "10px 2 / 100px"),
            ("10px / auto", "10px"),
            ("auto auto", "auto"),
        ],
    );
    assert_rejects("columns", &["/ 100px", "auto /", "2 100px /", "10px 20px"]);
    assert_round_trips("column-wrap", &["auto", "nowrap", "wrap"]);
    assert_rejects("column-wrap", &["none", "wrap nowrap"]);
}

#[test]
fn user_select_and_interactivity() {
    assert_round_trips("user-select", &["auto", "text", "none", "contain", "all"]);
    assert_rejects("user-select", &["element", "none all"]);
    // The prefixed name is an alias.
    assert_eq!(parse_declarations("-webkit-user-select: none").as_deref(), Some("user-select: none;"));
    assert_round_trips("interactivity", &["auto", "inert"]);
    assert_rejects("interactivity", &["none", "auto inert"]);
}

#[test]
fn text_align_all_writes_text_align() {
    assert_round_trips("text-align-all", &["start", "end", "left", "right", "center", "justify", "match-parent"]);
    // justify-all is a value of text-align only.
    assert_rejects("text-align-all", &["auto", "justify-all", "start end"]);
    assert_round_trips("text-align", &["justify-all"]);
    // Both names are written back as text-align.
    assert_eq!(parse_declarations("text-align-all: center").as_deref(), Some("text-align: center;"));
    assert_eq!(parse_declarations("text-align: center").as_deref(), Some("text-align: center;"));
}

#[test]
fn word_space_transform_keeps_the_written_order() {
    assert_round_trips("word-space-transform", &["none", "space", "ideographic-space", "space auto-phrase", "auto-phrase ideographic-space"]);
    assert_rejects("word-space-transform", &["auto", "auto-phrase", "none space", "space ideographic-space", "space space"]);
}

#[test]
fn values_added_by_newer_drafts() {
    assert_round_trips("outline-color", &["auto", "red"]);
    assert_round_trips("word-break", &["manual"]);
    // auto in the outline shorthand is still the style.
    assert_eq!(parse_declarations("outline: auto").as_deref(), Some("outline: auto;"));
}

#[test]
fn values_the_newer_drafts_leave_out() {
    // A cursor takes images with a URL only, and opacity: auto is in a tentative test that opacity-invalid.html contradicts.
    assert_rejects("cursor", &["radial-gradient(red, blue), pointer", "light-dark(linear-gradient(red), none), pointer"]);
    assert_rejects("opacity", &["auto"]);
}

#[test]
fn content_alignment_takes_a_baseline_across_the_block_axis_only() {
    assert_round_trips("align-content", &["baseline", "last baseline"]);
    assert_rejects("justify-content", &["baseline", "first baseline", "last baseline"]);
}

#[test]
fn place_content_fills_in_start_next_to_a_single_baseline() {
    // justify-content has no baseline values, so a lone baseline cannot be copied to it.
    assert_serializes(
        "place-content",
        &[("baseline", "baseline start"), ("first baseline", "baseline start"), ("last baseline", "last baseline start"), ("center", "center")],
    );
    assert_rejects("place-content", &["baseline baseline", "first baseline first baseline", "start baseline", "baseline safe"]);
}

#[test]
fn font_palette_takes_palette_mix() {
    // The normalization follows color-mix(); the values come from css/css-fonts/parsing/palette-mix-valid.html.
    assert_serializes(
        "font-palette",
        &[
            ("palette-mix(in oklab, 30% light, dark)", "palette-mix(light 30%, dark 70%)"),
            ("palette-mix(in xyz, light 10%, dark)", "palette-mix(in xyz-d65, light 10%, dark 90%)"),
            ("palette-mix(in hsl shorter hue, light 10%, dark)", "palette-mix(in hsl, light 10%, dark 90%)"),
            ("palette-mix(in oklch longer hue, light, dark 50%)", "palette-mix(in oklch longer hue, light, dark)"),
            ("palette-mix(in srgb, light calc(50%), dark)", "palette-mix(in srgb, light calc(50%), dark)"),
            ("palette-mix(in srgb, dark 100%)", "palette-mix(in srgb, dark)"),
            ("palette-mix(in srgb, dark 50%, light, --foo)", "palette-mix(in srgb, dark 50%, light 25%, --foo 25%)"),
            ("palette-mix(light 75%, dark 75%, --foo)", "palette-mix(light 75%, dark 75%, --foo 0%)"),
            ("palette-mix(palette-mix(in srgb, light 30%, normal) 20%, dark)", "palette-mix(palette-mix(in srgb, light 30%, normal 70%) 20%, dark 80%)"),
        ],
    );
    assert_rejects(
        "font-palette",
        &[
            "palette-mix()",
            "palette-mix(in srgb)",
            "palette-mix(in srgb, dark -10%)",
            "palette-mix(in srgb, dark 150%, light)",
            "palette-mix(in srgb dark, light)",
            "palette-mix(in srgb longer hue, dark, light)",
            "palette-mix(in oklch longer, dark, light)",
            "palette-mix(dark, , light)",
            "palette-mix(dark, light,)",
            "palette-mix(dark, light, in oklab)",
            "palette-mix(foo, light)",
        ],
    );
    // The functions nest, up to a limit.
    let nested = |depth: usize| format!("{}dark{}", "palette-mix(".repeat(depth), ")".repeat(depth));
    assert_round_trips("font-palette", &[&nested(64)]);
    assert_rejects("font-palette", &[&nested(65), &nested(20_000)]);
}

#[test]
fn text_autospace_and_its_size() {
    // The keywords are written in one order, whatever the order in the source.
    assert_serializes(
        "text-autospace",
        &[
            ("ideograph-numeric ideograph-alpha", "ideograph-alpha ideograph-numeric"),
            ("replace punctuation ideograph-alpha", "ideograph-alpha punctuation replace"),
            ("insert ideograph-numeric", "ideograph-numeric insert"),
        ],
    );
    assert_round_trips("text-autospace", &["normal", "auto", "no-autospace", "ideograph-alpha", "punctuation", "insert", "replace"]);
    assert_rejects(
        "text-autospace",
        &["none", "insert replace", "normal insert", "auto ideograph-alpha", "no-autospace punctuation", "punctuation punctuation"],
    );
    assert_round_trips("text-autospace-size", &["0", "0.125", "2", "-1"]);
    assert_rejects("text-autospace-size", &["auto", "1px", "10%", "1 2"]);
}

#[test]
fn box_decoration_break_has_its_standard_name() {
    // The prefixed name is an alias: it parses, and serializes under the standard name.
    assert_round_trips("box-decoration-break", &["slice", "clone"]);
    assert_rejects("box-decoration-break", &["none", "slice clone"]);
    assert_eq!(parse_declarations("-webkit-box-decoration-break: clone").as_deref(), Some("box-decoration-break: clone;"));
}

#[test]
fn initial_letter_has_its_standard_name() {
    // css/css-inline/initial-letter/initial-letter-{valid,invalid}.html, without the keywords `drop` and `raise`.
    assert_round_trips("initial-letter", &["normal", "1 2", "3", "1.23", "1.23 456", "1.23 calc(45.6)"]);
    assert_rejects("initial-letter", &["foobar", "-1", "0", "0.5", "1 -1", "1 0", "1 0.5", "1 1.5", "1 2 3", "1 foobar 3"]);
    assert_eq!(parse_declarations("-webkit-initial-letter: 3 4").as_deref(), Some("initial-letter: 3 4;"));
}

#[test]
fn margin_trim_has_block_edges_only() {
    // css/css-box/parsing/margin-trim.html
    assert_round_trips("margin-trim", &["none", "block", "block-start", "block-end"]);
    assert_serializes("margin-trim", &[("block-start block-end", "block"), ("block-end block-start", "block")]);
    assert_rejects(
        "margin-trim",
        &["inline", "inline-start", "inline-end", "inline-start inline-end", "block inline", "block-start inline-start"],
    );
    assert_rejects("margin-trim", &["block block", "block-start block-start", "block-start block-end block", "none block", "auto"]);
}

#[test]
fn background_clip_takes_border_area_with_text() {
    // css/css-backgrounds/parsing/background-clip-valid.html and background-shorthand-serialization.html
    assert_round_trips("background-clip", &["border-area", "text", "border-area text", "border-area text, content-box"]);
    assert_serializes("background-clip", &[("text border-area", "border-area text")]);
    assert_rejects("background-clip", &["border-area border-area", "text border-area text", "border-area border-box"]);
    assert_serializes("background", &[("text border-area", "border-area text"), ("border-area text", "border-area text")]);
}

#[test]
fn caret_color_takes_a_second_color_for_the_text() {
    // css/css-ui/parsing/caret-color-valid.html and caret-color-invalid.html
    assert_round_trips(
        "caret-color",
        &["auto", "red", "rgba(10, 20, 30, 0.4) auto", "currentcolor currentcolor", "transparent transparent", "red blue"],
    );
    assert_rejects("caret-color", &["auto auto", "auto red", "red green blue", "red, green", "red none", "red /"]);
}

#[test]
fn ime_mode_takes_its_keywords() {
    assert_round_trips("ime-mode", &["auto", "normal", "active", "inactive", "disabled"]);
    assert_rejects("ime-mode", &["none", "auto active"]);
}

#[test]
fn path_length_is_a_length_or_none() {
    assert_round_trips("path-length", &["none", "0px", "10px", "2rem"]);
    assert_serializes("path-length", &[("calc(10px + 1em)", "calc(1em + 10px)"), ("0", "0px")]);
    assert_rejects("path-length", &["auto", "-10px", "10%", "10", "10px 20px"]);
}

#[test]
fn text_overflow_takes_a_string() {
    // css/css-overflow/parsing/text-overflow-valid.html
    assert_round_trips("text-overflow", &["clip", "ellipsis", "\"\"", "\"-\"", "\"marker string\""]);
    assert_rejects("text-overflow", &["auto", "clip ellipsis", "\"a\" \"b\""]);
}

#[test]
fn size_is_a_shorthand_of_width_and_height() {
    // css/css-sizing/parsing/size-valid.html
    assert_serializes("size", &[("100px 100px", "100px"), ("640px 480px", "640px 480px"), ("auto", "auto"), ("inherit", "inherit")]);
    assert_eq!(parse_declarations("width: 10px; height: 20px").as_deref(), parse_declarations("size: 10px 20px").as_deref());
    // The values and the internal name of the @page descriptor are not for style rules.
    assert_rejects("size", &["a4", "portrait", "a4 landscape", "10px 20px 30px"]);
    assert_rejects("page-size", &["10px", "a4"]);
}

#[test]
fn a_counter_takes_a_symbols_function_as_its_style() {
    assert_round_trips("content", &[r#"counter(item, symbols("a" "b"))"#, r#"counters(item, ".", symbols(cyclic "a"))"#]);
    // `symbolic` is the default type and is left out.
    assert_serializes("content", &[(r#"counter(item, symbols(symbolic "a"))"#, r#"counter(item, symbols("a"))"#)]);
    assert_rejects("content", &["counter(item, symbols())", r#"counter(item, symbols(numeric "a"))"#]);
}

#[test]
fn offset_path_takes_a_box_beside_a_url() {
    // css/motion/parsing/offset-path-parsing-valid.html
    assert_round_trips("offset-path", &[r##"url("#path")"##, r##"url("#path") padding-box"##]);
    assert_serializes(
        "offset-path",
        &[(r##"padding-box url("#path")"##, r##"url("#path") padding-box"##), (r##"url("#path") border-box"##, r##"url("#path")"##)],
    );
    assert_rejects("offset-path", &[r##"url("#a") url("#b")"##, r##"url("#a") ray(45deg)"##, r##"url("#a") padding-box content-box"##]);
}

#[test]
fn rules_inside_rules() {
    use cssparse::rule_type::*;
    let rules = parse_stylesheet(
        "@media print and (width>100px) { a { color: RED } @supports (display:grid) { b { margin:0 } } c {} } \
         @layer x.y { d { top: 0 } @layer z; } \
         e { color: red; &:hover { color: blue } @media screen { left: 0 } right: 0 } f {}",
    );
    assert_eq!(rules.iter().map(|r| r.rule_type).collect::<Vec<_>>(), [MEDIA, LAYER_BLOCK, STYLE_WITH_NESTING, STYLE]);
    let media = &rules[0];
    assert_eq!(media.prelude, "print and (width > 100px)");
    assert_eq!(media.rules.iter().map(|r| r.rule_type).collect::<Vec<_>>(), [STYLE, SUPPORTS, STYLE]);
    assert_eq!((media.rules[0].selector.as_str(), media.rules[0].declarations.as_str()), ("a", "color: red;"));
    assert_eq!(media.rules[1].prelude, "(display:grid)");
    assert_eq!(media.rules[1].rules[0].declarations, "margin: 0px;");
    assert_eq!(rules[1].layers, layer(&[&["x", "y"]]));
    assert_eq!(rules[1].rules.iter().map(|r| r.rule_type).collect::<Vec<_>>(), [STYLE, LAYER_STATEMENT]);
    let nested = &rules[2];
    assert_eq!((nested.selector.as_str(), nested.declarations.as_str()), ("e", "color: red;"));
    assert_eq!(nested.rules.iter().map(|r| r.rule_type).collect::<Vec<_>>(), [STYLE_WITH_NESTING, MEDIA, NESTED_DECLARATIONS]);
    assert_eq!(nested.rules[0].selector, "&:hover");
    assert_eq!(nested.rules[1].rules[0].rule_type, NESTED_DECLARATIONS);
    assert_eq!(nested.rules[1].rules[0].declarations, "left: 0px;");
    assert_eq!((nested.rules[2].selector.as_str(), nested.rules[2].declarations.as_str()), ("", "right: 0px;"));
    assert!(rules[3].rules.is_empty());
}

#[test]
fn every_at_rule_has_its_prelude_and_its_declarations() {
    use cssparse::rule_type::*;
    let one = |css: &str| {
        let mut rules = parse_stylesheet(css);
        assert_eq!(rules.len(), 1, "{css}");
        let rule = rules.remove(0);
        (rule.rule_type, rule.prelude, rule.declarations, rule.rules)
    };
    let (kind, prelude, _, frames) = one("@keyframes slide { from { left: 0 } 50%, to { left: 10px } }");
    assert_eq!((kind, prelude.as_str()), (KEYFRAMES, "slide"));
    assert_eq!(frames.iter().map(|f| (f.rule_type, f.prelude.as_str(), f.declarations.as_str())).collect::<Vec<_>>(), [
        (KEYFRAME, "0%", "left: 0px;"),
        (KEYFRAME, "50%, 100%", "left: 10px;"),
    ]);
    for (css, kind, prelude, declarations) in [
        ("@font-face { font-family: X; src: url(x.woff) }", FONT_FACE, "", "font-family: X; src: url(\"x.woff\");"),
        ("@page :first { margin: 1cm }", PAGE, ":first", "margin: 1cm;"),
        ("@counter-style box { system: cyclic; symbols: a b; suffix: ' ' }", COUNTER_STYLE, "box", "system: cyclic; symbols: a b; suffix: \" \";"),
        ("@property --x { syntax: '<length>'; inherits: false; initial-value: 1px }", PROPERTY, "--x", "syntax: \"<length>\"; inherits: false; initial-value: 1px;"),
        ("@font-palette-values --p { font-family: Y; base-palette: 2; override-colors: 0 red }", FONT_PALETTE_VALUES, "--p", "font-family: Y; base-palette: 2; override-colors: 0 rgb(255, 0, 0);"),
        ("@font-feature-values Font One { @styleset { nice: 12 } }", FONT_FEATURE_VALUES, "Font One", "@styleset { nice: 12; }"),
        ("@container box (width > 1px) {}", CONTAINER, "box (width > 1px)", ""),
        ("@container style(--x:) {}", CONTAINER, "style(--x: )", ""),
        ("@container style(--x: a) {}", CONTAINER, "style(--x: a)", ""),
        ("@scope (.a) to (.b) {}", SCOPE, "(.a) to (.b)", ""),
        ("@import 'x.css' supports(display:grid) print;", IMPORT, "supports(display:grid) print", ""),
    ] {
        let rule = one(css);
        assert_eq!((rule.0, rule.1.as_str(), rule.2.as_str()), (kind, prelude, declarations), "{css}");
    }
}

#[test]
fn component_values() {
    // A short way to write a tree: tokens as their text, functions and blocks with their contents.
    fn show(values: &[ComponentValue]) -> String {
        values
            .iter()
            .map(|value| match value {
                ComponentValue::Token(token) if token.kind == TokenKind::Whitespace => "_".to_string(),
                ComponentValue::Token(token) if token.kind == TokenKind::Comma => ",".to_string(),
                ComponentValue::Token(token) => match (token.number, &token.unit) {
                    (Some(number), Some(unit)) => format!("{number}{unit}"),
                    (Some(number), None) => format!("{number}"),
                    _ if token.text.is_empty() => format!("{:?}", token.kind),
                    _ => token.text.clone(),
                },
                ComponentValue::Function { name, arguments } => format!("{name}<{}>", show(arguments)),
                ComponentValue::Block { open, contents } => format!("{open}<{}>", show(contents)),
            })
            .collect()
    }
    assert_eq!(show(&parse_component_values("a f(1px, g(2)) [b {c}] (d)")), "a_f<1px,_g<2>>_[<b_{<c>>_(<d>");
    // What is not closed ends with the text; what closes nothing is a token.
    assert_eq!(show(&parse_component_values("f(a [b")), "f<a_[<b>>");
    assert_eq!(show(&parse_component_values("a) f(b])")), "aRightParenthesis_f<bRightBracket>");
    assert_eq!(parse_component_values(""), []);
    // The tree has a greatest depth; what is deeper stays a list of tokens, and what follows it is right again.
    let deep = parse_component_values(&format!("{}x{} y", "(".repeat(100_000), ")".repeat(100_000)));
    assert_eq!(deep.len(), 3);
    let (mut level, mut inside) = (1, &deep[0]);
    while let ComponentValue::Block { contents, .. } = inside {
        if contents.len() > 1 {
            assert_eq!(contents.len(), 2 * (100_000 - level) + 1);
        }
        (level, inside) = (level + 1, &contents[0]);
    }
    assert_eq!(level - 1, cssparse::MAX_DEPTH);
    let colour = parse_value_components("color", "RGB(1 2 3 / 50%)").unwrap();
    assert_eq!(show(&colour), "rgba<1,_2,_3,_0.5>");
    assert_eq!(parse_value_components("color", "12px"), None);
}

#[test]
fn a_view_transition_name_can_be_an_escaped_star() {
    assert_eq!(parse_selector_list("::view-transition-group(*)").as_deref(), Some("::view-transition-group(*)"));
    assert_eq!(parse_selector_list(r"::view-transition-group(\*)").as_deref(), Some(r"::view-transition-group(\*)"));
    assert_eq!(parse_selector_list(r"::view-transition-group(*.\*)").as_deref(), Some(r"::view-transition-group(*.\*)"));
}

/// What a forgiving list does not know is kept up to the next comma of the list, not up to a comma inside a function.
#[test]
fn forgiving_selector_lists_keep_unknown_functions_whole() {
    assert_eq!(parse_selector_list(":is(:unknown(a, b), .c)").as_deref(), Some(":is(:unknown(a, b), .c)"));
}

#[test]
fn background_leaves_out_initial_components() {
    assert_serializes(
        "background",
        &[
            ("none", "none"),
            ("0% 0% / auto repeat scroll", "none"),
            ("repeat red", "red"),
            ("linear-gradient(red, blue), none", "linear-gradient(red, blue), none"),
            ("0% 0% / contain", "0% 0% / contain"),
            // An offset from an edge on one axis only: the other one is written with its edge too.
            ("right 10px top 0%", "right 10px top 0%"),
            ("left 0% bottom 20px", "left 0% bottom 20px"),
            ("left 10px center", "left 10px center"),
        ],
    );
}

#[test]
fn rotate_around_a_negative_axis_is_the_opposite_turn() {
    assert_serializes(
        "rotate",
        &[
            ("1 0 0 400grad", "x 400grad"),
            ("-1 0 0 400grad", "x -400grad"),
            ("0 -0.5 0 400grad", "y -400grad"),
            ("0 0 -1 400grad", "-400grad"),
            ("-1 0 1 45deg", "-1 0 1 45deg"),
        ],
    );
}

/// `clip-path-valid.html` of web-platform-tests wants `ellipse(closest-side)`, and `ellipse-function-invalid.html` forbids it.
/// WebKit takes the side of the second.
#[test]
fn ellipse_takes_two_radii_or_none() {
    assert_serializes("clip-path", &[("ellipse(10px 20px)", "ellipse(10px 20px)"), ("ellipse()", "ellipse()")]);
    assert_rejects("clip-path", &["ellipse(closest-side)", "ellipse(10px)", "ellipse(1px 2px 3px)"]);
}

#[test]
fn color_mix_percentages_above_100_leave_nothing_for_the_other_color() {
    assert_serializes("color", &[("color-mix(in srgb, red 100%, blue)", "color-mix(in srgb, red 100%, blue 0%)")]);
}

/// A shorthand is not used in a declaration list where a logical property stands between its longhands: which one wins
/// depends on their order.
#[test]
fn a_shorthand_does_not_move_a_longhand_over_a_logical_property() {
    let kept = "margin-left: 1px; margin-inline-start: 5px; margin-top: 1px; margin-right: 1px; margin-bottom: 1px;";
    assert_eq!(parse_declarations(kept).as_deref(), Some(kept));
    assert_eq!(
        parse_declarations("margin-left: 1px; margin-top: 1px; margin-right: 1px; margin-bottom: 1px; margin-inline-start: 5px")
            .as_deref(),
        Some("margin: 1px; margin-inline-start: 5px;"),
    );
}

/// Both axes of a position are written when one of them is not the initial value: `background: 10px` would be the horizontal one.
#[test]
fn a_background_position_is_written_with_both_axes() {
    let background = |position: &str| parse_declarations(&format!("background: none; {position}"));
    assert_eq!(background("background-position-y: 10px").as_deref(), Some("background: 0% 10px;"));
    assert_eq!(background("background-position-y: bottom 20px").as_deref(), Some("background: left 0% bottom 20px;"));
    assert_eq!(background("background-position-x: right 10px").as_deref(), Some("background: right 10px top 0%;"));
}

#[test]
fn the_font_shorthand_is_used_in_a_declaration_list() {
    assert_eq!(parse_declarations("font: 16px serif").as_deref(), Some("font: 16px serif;"));
}

#[test]
fn what_can_follow_a_pseudo_element() {
    for valid in ["::details-content:lang(en)", "::details-content::before", "::slotted(*)::details-content"] {
        assert_eq!(parse_selector_list(valid).as_deref(), Some(valid), "{valid}");
    }
    assert_eq!(parse_selector_list("::details-content::part(a)"), None);
}

/// `grid-template` gives every row of areas a size, so a value with fewer sizes than rows has no shorthand.
#[test]
fn grid_template_needs_a_size_for_every_row_of_areas() {
    let longhands = "grid-template-rows: auto; grid-template-columns: auto; grid-template-areas: \"a a\" \"b b\";";
    assert_eq!(parse_declarations(longhands).as_deref(), Some(longhands));
    assert_eq!(
        parse_declarations("grid-template-rows: auto 1fr; grid-template-columns: auto; grid-template-areas: \"a\" \"b\"").as_deref(),
        Some("grid-template: \"a\" \"b\" 1fr / auto;"),
    );
}

#[test]
fn gap_rule_longhands_take_lists_with_repeat() {
    for axis in ["column", "row"] {
        let width = format!("{axis}-rule-width");
        assert_round_trips(&width, &["medium", "10px", "1px, thick", "repeat(3, 1px)", "repeat(auto, 1px, 2px)", "1px, repeat(auto, 2px), 3px, repeat(2, 4px, 5px)"]);
        assert_serializes(&width, &[("0", "0px"), ("REPEAT( 2,1px,2px ),thin", "repeat(2, 1px, 2px), thin")]);
        assert_rejects(
            &width,
            &["-20px", "30%", "auto", "1px 2px", "1px,", ", 1px", "repeat(0, 1px)", "repeat(-1, 1px)", "repeat(1.5, 1px)", "repeat(2)", "repeat(2,)", "repeat(auto,)", "repeat(auto)", "repeat(2, repeat(2, 1px))", "repeat(auto, 1px), repeat(auto, 2px)"],
        );

        let style = format!("{axis}-rule-style");
        assert_round_trips(&style, &["none", "dotted", "solid, double", "repeat(auto, solid, hidden), ridge"]);
        assert_rejects(&style, &["auto", "solid dashed", "repeat(auto, solid), repeat(auto, solid)"]);

        let color = format!("{axis}-rule-color");
        assert_round_trips(&color, &["currentcolor", "red, blue", "repeat(4, red, rgb(1, 2, 3)), transparent"]);
        assert_rejects(&color, &["auto", "red blue", "repeat(auto, red), repeat(auto, blue)"]);
    }
}

#[test]
fn gap_rule_lists_are_kept_as_written() {
    // A repeat count is a number to keep and not an amount of values to make, however large it is.
    assert_round_trips("column-rule-width", &["repeat(2147483647, 1px, 2px)"]);
    let long_list = vec!["1px"; 50_000].join(", ");
    assert_eq!(parse_value("row-rule-width", &long_list).as_deref(), Some(long_list.as_str()));
}

#[test]
fn gap_rule_shorthands_leave_out_initial_parts() {
    for shorthand in ["column-rule", "row-rule", "rule"] {
        assert_serializes(
            shorthand,
            &[
                ("dotted", "dotted"),
                ("medium hidden currentcolor", "hidden"),
                ("currentcolor none medium", "medium"),
                ("red 10px solid", "10px solid red"),
                ("5px dashed red, solid", "5px dashed red, solid"),
                ("repeat(2, red solid 1px, blue), 3px", "repeat(2, 1px solid red, blue), 3px"),
                ("1px, repeat(auto, blue 6px, 5px solid red)", "1px, repeat(auto, 6px blue, 5px solid red)"),
            ],
        );
        assert_rejects(shorthand, &["auto", "red red", "1px solid blue 2px", "1px solid, ", "repeat(auto, red), repeat(auto, blue)", "repeat(0, red)", "1px / 2px"]);
    }
}

#[test]
fn gap_rule_shorthands_fill_in_the_lists_of_their_longhands() {
    let longhands = "column-rule-width: medium, 5px; column-rule-style: solid, none; column-rule-color: red, blue";
    let text = parse_declarations(&format!("row-rule: solid red, 5px blue; {longhands}")).unwrap();
    // The two axes now have the same values, which `rule` writes for both.
    assert!(text.contains("rule: solid red, 5px blue"), "{text}");
    // Lists of different shapes have no shorthand.
    let mismatched = "column-rule-width: 1px, 2px; column-rule-style: solid; column-rule-color: red; ";
    let text = parse_declarations(mismatched).unwrap();
    assert!(!text.contains("column-rule:"), "{text}");
}

#[test]
fn gap_rule_shorthands_for_both_axes() {
    assert_round_trips("rule-width", &["1px", "1px, repeat(auto, 2px)"]);
    assert_round_trips("rule-style", &["solid", "repeat(2, solid, none)"]);
    assert_round_trips("rule-color", &["red", "red, blue"]);
    assert_round_trips("rule-break", &["none", "normal", "intersection"]);
    assert_round_trips("rule-visibility-items", &["all", "around", "between", "normal"]);
    assert_round_trips("rule-overlap", &["row-over-column", "column-over-row"]);
    assert_rejects("rule-break", &["auto", "none normal", "none, none"]);
    assert_rejects("rule-overlap", &["row", "row-over-column column-over-row"]);
}

#[test]
fn gap_rule_insets() {
    for axis in ["column-", "row-", ""] {
        for longhand in ["inset-start", "inset-end"] {
            let property = format!("{axis}rule-{longhand}");
            assert_round_trips(&property, &["0px", "-5px", "50%", "calc(50% + 3px)", "overlap-join"]);
            assert_rejects(&property, &["auto", "5px 5px", "none"]);
        }
        for pair in ["inset-cap", "inset-junction"] {
            assert_serializes(&format!("{axis}rule-{pair}"), &[("5px 5px", "5px"), ("5px overlap-join", "5px overlap-join"), ("0 10%", "0px 10%")]);
            assert_rejects(&format!("{axis}rule-{pair}"), &["1px 2px 3px", "1px / 2px"]);
        }
        let property = format!("{axis}rule-inset");
        assert_serializes(
            &property,
            &[
                ("10px", "10px"),
                ("10px 10px / 10px", "10px"),
                ("10px 20px", "10px 20px / 10px 20px"),
                ("10px / 20px", "10px 10px / 20px 20px"),
                ("1px overlap-join / 3% 4px", "1px overlap-join / 3% 4px"),
            ],
        );
        assert_rejects(&property, &["1px 2px 3px", "1px /", "/ 1px", "1px / 2px / 3px", "1px / 2px 3px 4px"]);
    }
    for axis in ["column", "row"] {
        for corner in ["cap-start", "cap-end", "junction-start", "junction-end"] {
            assert_round_trips(&format!("{axis}-rule-inset-{corner}"), &["0px", "-5px", "50%", "overlap-join"]);
        }
    }
}

#[test]
fn alphabetic_alone_is_a_text_edge() {
    assert_round_trips("text-box-edge", &["alphabetic", "cap alphabetic", "ideographic alphabetic", "text"]);
    assert_serializes("text-box-edge", &[("text alphabetic", "alphabetic")]);
    assert_rejects("text-box-edge", &["alphabetic text", "alphabetic alphabetic", "alphabetic cap"]);
    assert_serializes("text-box", &[("trim-both alphabetic", "alphabetic"), ("text alphabetic trim-end", "trim-end alphabetic")]);
    assert_rejects("text-box", &["cap trim-both alphabetic", "alphabetic text"]);
}

#[test]
fn a_number_in_webkit_perspective_is_in_pixels() {
    assert_serializes("-webkit-perspective", &[("1000", "1000px"), ("0", "0px"), ("25px", "25px"), ("none", "none")]);
    assert_rejects("-webkit-perspective", &["-10", "calc(1000)", "10 10", "10%"]);
    // the standard property takes lengths only
    assert_rejects("perspective", &["1000", "calc(1000)"]);
}
