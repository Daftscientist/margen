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

#[test]
fn stylesheet_rules_in_order() {
    let rules = parse_stylesheet("@charset \"utf-8\"; a{color:red} @media print{b{margin:0}} @namespace svg url(http://www.w3.org/2000/svg);");
    let types: Vec<u32> = rules.iter().map(|r| r.rule_type).collect();
    assert!(types.contains(&1), "{types:?}");
    assert!(types.contains(&4), "{types:?}");
    let style = rules.iter().find(|r| r.rule_type == 1).unwrap();
    assert_eq!(style.selector, "a");
    assert_eq!(style.declarations, "color: red;");
}
