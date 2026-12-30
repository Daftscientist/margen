//! `getComputedStyle()` and `computedStyleMap()` through the DOM: WebKit's own `CSSComputedStyleDeclaration` and
//! `ComputedStylePropertyMapReadOnly`, answered by the style layer from the computed style when no render tree is behind it.

use cssstyle::cssom::{get_computed_style, computed_typed_value, inline_style, MathValue, TransformComponent, TypedValue};
use cssstyle::StyleError;
use domtree::{Document, DomError, Node};

/// A document parsed from `markup` with an 800 x 600 viewport.
fn document(markup: &str) -> Document {
    let doc = Document::new("http://example.test/");
    cssstyle::set_viewport(&doc, 800, 600);
    markdom::parse_html_document(&doc, markup).unwrap();
    doc
}

fn element(doc: &Document, selector: &str) -> Node {
    doc.node().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

#[test]
fn a_computed_style_reads_longhands_shorthands_and_custom_properties() {
    let doc = document(
        "<!DOCTYPE html><style>:root { --gap: 3px } p { color: green; margin: 1em 2px; font-size: 20px; padding: var(--gap) }</style><p id=p>text</p>",
    );
    let style = get_computed_style(&element(&doc, "#p"), "").unwrap();
    assert_eq!(style.property("color").unwrap(), "rgb(0, 128, 0)");
    assert_eq!(style.property("margin-top").unwrap(), "20px");
    assert_eq!(style.property("margin").unwrap(), "20px 2px");
    assert_eq!(style.property("padding-left").unwrap(), "3px");
    assert_eq!(style.property("--gap").unwrap(), "3px");
    assert_eq!(style.property("display").unwrap(), "block");
    // A computed style has no priorities, and an unknown name has no value.
    assert_eq!(style.property_priority("color"), "");
    assert_eq!(style.property("no-such-property").unwrap(), "");
}

#[test]
fn a_computed_style_lists_every_property_and_the_custom_ones_last() {
    let doc = document("<!DOCTYPE html><style>p { --one: 1; --two: 2 }</style><p id=p>text</p>");
    let style = get_computed_style(&element(&doc, "#p"), "").unwrap();
    let length = style.len();
    // Every exposed longhand, then the element's two custom properties.
    assert!(length > 200, "a computed style lists every property, got {length}");
    let names: Vec<String> = (0..length).map(|index| style.item(index).unwrap()).collect();
    assert!(names.iter().any(|name| name == "color"));
    assert!(names.iter().any(|name| name == "margin-left"));
    let mut custom: Vec<&str> = names[names.len() - 2..].iter().map(String::as_str).collect();
    custom.sort();
    assert_eq!(custom, ["--one", "--two"]);
    assert_eq!(style.item(length), None);
}

#[test]
fn font_relative_units_at_font_size_zero_are_zero() {
    // No font backend is installed here, so the units come from an empty face of size zero.
    let doc = document(
        "<!DOCTYPE html><p id=p style='font-size: 0; margin: 1ex 2ch 3cap 4ic'>text</p>",
    );
    let style = get_computed_style(&element(&doc, "#p"), "").unwrap();
    for side in ["margin-top", "margin-right", "margin-bottom", "margin-left"] {
        assert_eq!(style.property(side).unwrap(), "0px", "{side}");
    }
}

#[test]
fn a_computed_style_stays_up_to_date() {
    let doc = document("<!DOCTYPE html><style>#d { color: red }</style><div id=d><span id=s>text</span></div>");
    let (d, s) = (element(&doc, "#d"), element(&doc, "#s"));
    let style = get_computed_style(&s, "").unwrap();
    assert_eq!(style.property("color").unwrap(), "rgb(255, 0, 0)");
    // The same object answers again after a change to an ancestor's inline style and to the tree.
    inline_style(&d).set_property("color", "blue").unwrap();
    assert_eq!(style.property("color").unwrap(), "rgb(0, 0, 255)");
    d.set_attribute("style", "color: green").unwrap();
    assert_eq!(style.property("color").unwrap(), "rgb(0, 128, 0)");
    cssstyle::set_viewport(&doc, 400, 300);
    s.set_attribute("style", "width: 10vw").unwrap();
    assert_eq!(style.property("width").unwrap(), "40px");
}

#[test]
fn a_computed_style_is_read_only() {
    let doc = document("<!DOCTYPE html><p id=p>text</p>");
    let style = get_computed_style(&element(&doc, "#p"), "").unwrap();
    // NoModificationAllowedError, as on the web.
    assert_eq!(style.set_property("color", "red"), Err(DomError(7)));
    assert_eq!(style.remove_property("color"), Err(DomError(7)));
    assert_eq!(style.set_css_text("color: red"), Err(DomError(7)));
    assert_eq!(style.property("color").unwrap(), "rgb(0, 0, 0)");
}

#[test]
fn pseudo_elements_have_their_own_computed_style() {
    let doc = document(
        "<!DOCTYPE html><style>p { color: blue } p::before { content: 'x'; color: green } p::after { content: 'y' } \
         li::marker { color: red }</style><p id=p>text</p><ul><li id=l>item</li></ul>",
    );
    let p = element(&doc, "#p");
    let before = get_computed_style(&p, "::before").unwrap();
    assert_eq!(before.property("color").unwrap(), "rgb(0, 128, 0)");
    assert_eq!(before.property("content").unwrap(), "\"x\"");
    // ::after inherits from the element; the old single-colon syntax is accepted, as on the web.
    let after = get_computed_style(&p, ":after").unwrap();
    assert_eq!(after.property("color").unwrap(), "rgb(0, 0, 255)");
    assert_eq!(after.property("content").unwrap(), "\"y\"");
    let marker = get_computed_style(&element(&doc, "#l"), "::marker").unwrap();
    assert_eq!(marker.property("color").unwrap(), "rgb(255, 0, 0)");
    // A string that does not start with a colon names the element itself; an unknown pseudo-element gives an empty block.
    assert_eq!(get_computed_style(&p, "before").unwrap().property("color").unwrap(), "rgb(0, 0, 255)");
    let unknown = get_computed_style(&p, "::nonsense").unwrap();
    assert_eq!(unknown.len(), 0);
    assert_eq!(unknown.property("color").unwrap(), "");
}

#[test]
fn only_elements_have_a_computed_style() {
    let doc = document("<!DOCTYPE html><p id=p>text</p>");
    let text = element(&doc, "#p").first_child().unwrap();
    assert_eq!(get_computed_style(&text, "").err(), Some(StyleError::NotStyled));
    // An element that is not in the document has an empty computed style.
    let detached = doc.create_element("div").unwrap();
    assert_eq!(get_computed_style(&detached, "").unwrap().property("display").unwrap(), "");
}

/// The computed value of a property of an element.
fn value(element: &Node, property: &str) -> String {
    get_computed_style(element, "").unwrap().property(property).unwrap()
}

#[test]
fn units_of_the_root_on_the_root_itself_are_its_own() {
    let doc = document(
        "<!DOCTYPE html><style>html { font-size: 20px; line-height: 73px; padding-left: 2rlh; margin-left: 2rem }
         html::before { content: ''; width: 2rem }</style>",
    );
    let root = element(&doc, "html");
    assert_eq!(value(&root, "padding-left"), "146px");
    assert_eq!(value(&root, "margin-left"), "40px");
    assert_eq!(get_computed_style(&root, "::before").unwrap().property("width").unwrap(), "40px");
    // In its font and its line height they would refer to themselves, so they mean the initial values.
    let doc = document("<!DOCTYPE html><style>html { font-size: 2rem; line-height: 1rlh }</style>");
    let root = element(&doc, "html");
    assert_eq!(value(&root, "font-size"), "32px");
    assert_ne!(value(&root, "line-height"), "1px");
}

#[test]
fn a_change_of_the_root_font_reaches_every_element() {
    // The element between does not inherit the change.
    let doc = document("<!DOCTYPE html><div style='font-size: 16px; line-height: 1'><p style='width: 10rem; height: 1rlh'>");
    let (root, p) = (element(&doc, "html"), element(&doc, "p"));
    root.set_attribute("style", "font-size: 16px; line-height: 20px").unwrap();
    assert_eq!(value(&p, "width"), "160px");
    assert_eq!(value(&p, "height"), "20px");
    root.set_attribute("style", "font-size: 16.25px; line-height: 21px").unwrap();
    assert_eq!(value(&p, "width"), "162.5px");
    assert_eq!(value(&p, "height"), "21px");
}

#[test]
fn typed_values_carry_numbers_with_their_unit_and_keywords() {
    let doc = document(
        "<!DOCTYPE html><style>p { width: 120px; opacity: 0.5; color: rgb(1, 2, 3); line-height: normal; --x: 5 }</style><p id=p>text</p>",
    );
    let p = element(&doc, "#p");
    assert_eq!(computed_typed_value(&p, "width").unwrap(), Some(TypedValue::Unit { value: 120.0, unit: "px".into() }));
    assert_eq!(computed_typed_value(&p, "opacity").unwrap(), Some(TypedValue::Unit { value: 0.5, unit: "number".into() }));
    assert_eq!(computed_typed_value(&p, "display").unwrap(), Some(TypedValue::Keyword("block".into())));
    assert_eq!(computed_typed_value(&p, "line-height").unwrap(), Some(TypedValue::Keyword("normal".into())));
    assert_eq!(computed_typed_value(&p, "color").unwrap(), Some(TypedValue::Other("rgb(1, 2, 3)".into())));
    // An unregistered custom property is unparsed tokens; one that is not set has no value.
    assert!(matches!(computed_typed_value(&p, "--x").unwrap(), Some(TypedValue::Unparsed(text)) if text.trim() == "5"));
    assert_eq!(computed_typed_value(&p, "--unset").unwrap(), None);
    // A name that is not a property is a TypeError, which has no legacy code.
    assert!(computed_typed_value(&p, "no-such-property").unwrap_err().0 >= DomError::NO_LEGACY_CODE);
}

#[test]
fn symbols_function_is_a_computed_list_style_type() {
    let doc = document(
        r#"<!DOCTYPE html><style>#a { list-style-type: symbols(cyclic "x" "y") } #b { list-style: symbols("z") inside } #c { list-style-type: symbols(symbolic "w") }</style>
        <p id=a>a</p><p id=b>b</p><p id=c>c</p><p id=d>d</p>"#,
    );
    let list_style_type = |id: &str| get_computed_style(&element(&doc, id), "").unwrap().property("list-style-type").unwrap();
    assert_eq!(list_style_type("#a"), r#"symbols(cyclic "x" "y")"#);
    assert_eq!(list_style_type("#b"), r#"symbols("z")"#);
    // The default type is not part of the computed value.
    assert_eq!(list_style_type("#c"), r#"symbols("w")"#);
    assert_eq!(list_style_type("#d"), "disc");
}

#[test]
fn symbols_function_is_inherited_as_a_list_style_type() {
    let doc = document(r#"<!DOCTYPE html><style>#a { list-style-type: symbols(fixed "1" "2") }</style><div id=a><p id=b>b</p></div>"#);
    let style = get_computed_style(&element(&doc, "#b"), "").unwrap();
    assert_eq!(style.property("list-style-type").unwrap(), r#"symbols(fixed "1" "2")"#);
}

#[test]
fn counter_reset_computes_reversed_counters() {
    let doc = document(
        "<!DOCTYPE html><style>#a { counter-reset: reversed(c) } #b { counter-reset: d reversed(e) 5 reversed(f) g -2 }</style><p id=a>a</p><p id=b>b</p>",
    );
    let counter_reset = |id: &str| get_computed_style(&element(&doc, id), "").unwrap().property("counter-reset").unwrap();
    assert_eq!(counter_reset("#a"), "reversed(c)");
    assert_eq!(counter_reset("#b"), "d 0 reversed(e) 5 reversed(f) g -2");
}

fn unit(value: f64, unit: &str) -> MathValue {
    MathValue::Unit { value, unit: unit.into() }
}

#[test]
fn a_calculation_that_needs_the_layout_keeps_its_parts() {
    let doc = document(
        "<!DOCTYPE html><style>p { width: calc(50% + 2em); height: min(10px, 20%); margin-left: clamp(10px, 5%, 30px); \
         padding-left: calc(1px + 2px) }</style><p id=p>text</p>",
    );
    let p = element(&doc, "#p");
    let typed = |property: &str| computed_typed_value(&p, property).unwrap().unwrap();
    assert_eq!(typed("width"), TypedValue::Math(MathValue::Sum(vec![unit(50.0, "percent"), unit(32.0, "px")])));
    assert_eq!(typed("height"), TypedValue::Math(MathValue::Min(vec![unit(10.0, "px"), unit(20.0, "percent")])));
    assert_eq!(
        typed("margin-left"),
        TypedValue::Math(MathValue::Clamp { lower: Box::new(unit(10.0, "px")), value: Box::new(unit(5.0, "percent")), upper: Box::new(unit(30.0, "px")) })
    );
    // One that does not is a number.
    assert_eq!(typed("padding-left"), TypedValue::Unit { value: 3.0, unit: "px".into() });
}

#[test]
fn a_transform_is_a_list_of_functions() {
    let doc = document(
        "<!DOCTYPE html><style>p { transform: translate(10px, 50%) rotate(45deg) scale(2) skewX(10deg) perspective(100px) \
         matrix(1, 2, 3, 4, 5, 6) translate3d(1px, 2px, 3px) }</style><p id=p>text</p><b>none</b>",
    );
    let Some(TypedValue::Transform(functions)) = computed_typed_value(&element(&doc, "#p"), "transform").unwrap() else { panic!("a transform") };
    let [translate, rotate, scale, skew, perspective, matrix, translate_3d] = functions.as_slice() else { panic!("{functions:?}") };
    assert_eq!(*translate, TransformComponent::Translate { x: unit(10.0, "px"), y: unit(50.0, "percent"), z: unit(0.0, "px"), is_2d: true });
    assert!(matches!(rotate, TransformComponent::Rotate { angle, is_2d: true, .. } if *angle == unit(45.0, "deg")));
    assert!(matches!(scale, TransformComponent::Scale { x, y, is_2d: true, .. } if *x == unit(2.0, "number") && *y == unit(2.0, "number")));
    assert_eq!(*skew, TransformComponent::SkewX { ax: unit(10.0, "deg") });
    assert_eq!(*perspective, TransformComponent::Perspective { length: Some(unit(100.0, "px")) });
    assert!(matches!(matrix, TransformComponent::Matrix { values, is_2d: true } if values[..2] == [1.0, 2.0] && values[12..14] == [5.0, 6.0]));
    assert_eq!(*translate_3d, TransformComponent::Translate { x: unit(1.0, "px"), y: unit(2.0, "px"), z: unit(3.0, "px"), is_2d: false });
    assert_eq!(computed_typed_value(&element(&doc, "b"), "transform").unwrap(), Some(TypedValue::Keyword("none".into())));
}

#[test]
fn images_and_colours_are_named_and_serialized() {
    let doc = document("<!DOCTYPE html><style>p { list-style-image: url(http://example.test/a.png); color: red }</style><p id=p>text</p>");
    let p = element(&doc, "#p");
    assert_eq!(computed_typed_value(&p, "list-style-image").unwrap(), Some(TypedValue::Image("url(\"http://example.test/a.png\")".into())));
    assert_eq!(computed_typed_value(&p, "color").unwrap(), Some(TypedValue::Other("rgb(255, 0, 0)".into())));
}

/// The value of a property of the first element that matches, as `getComputedStyle()` gives it.
fn resolved(doc: &Document, selector: &str, property: &str) -> String {
    value(&element(doc, selector), property)
}

#[test]
fn a_computed_line_height_is_a_length() {
    let doc = document(
        "<!DOCTYPE html><div style='font-size: 40px'><p id=n style='line-height: 2'></p><p id=p style='line-height: 137.5%'></p>\
         <p id=s style='line-height: 0.5%'></p><p id=k style='line-height: normal'></p><p id=f style='font: 10px/1.5 serif'></p></div>",
    );
    assert_eq!(resolved(&doc, "#n", "line-height"), "80px");
    assert_eq!(resolved(&doc, "#p", "line-height"), "55px");
    assert_eq!(resolved(&doc, "#s", "line-height"), "0.2px");
    assert_eq!(resolved(&doc, "#k", "line-height"), "normal");
    assert_eq!(resolved(&doc, "#f", "font"), "10px / 15px serif");
    // The computed value itself stays the number: a child multiplies it with its own font size.
    let n = element(&doc, "#n");
    assert_eq!(computed_typed_value(&n, "line-height").unwrap(), Some(TypedValue::Unit { value: 2.0, unit: "number".into() }));
    assert_eq!(cssstyle::computed_value(&n, "line-height").unwrap(), "2");
}

#[test]
fn an_automatic_minimum_size_is_zero_except_where_it_has_a_meaning() {
    let doc = document(
        "<!DOCTYPE html><style>div::before { content: ''; min-width: auto }</style>
         <div id=block><i id=inline></i><p id=ratio style='aspect-ratio: 1/1'></p></div>
         <div id=flex style='display: flex'><p id=item></p><p id=out style='position: absolute'></p>
           <span style='display: contents'><p id=nested></p></span></div>
         <div style='display: none'><p id=hiddenratio style='aspect-ratio: 2/1'></p><div style='display: grid'><p id=hiddenitem></p></div></div>
         <p id=none style='display: none; aspect-ratio: 2/1'></p>",
    );
    for id in ["block", "inline", "out", "hiddenratio", "hiddenitem", "none"] {
        for property in ["min-width", "min-height", "min-inline-size"] {
            assert_eq!(resolved(&doc, &format!("#{id}"), property), "0px", "{property} of #{id}");
        }
    }
    for id in ["ratio", "item", "nested"] {
        for property in ["min-width", "min-height", "min-block-size"] {
            assert_eq!(resolved(&doc, &format!("#{id}"), property), "auto", "{property} of #{id}");
        }
    }
    let before = |id: &str| get_computed_style(&element(&doc, id), "::before").unwrap().property("min-width").unwrap();
    assert_eq!(before("#flex"), "auto");
    assert_eq!(before("#block"), "0px");
}

#[test]
fn a_computed_mask_leaves_out_its_initial_values() {
    let doc = document("<!DOCTYPE html><p id=p></p>");
    let p = element(&doc, "#p");
    for (written, computed) in [
        ("none", "none"),
        ("border-box", "none"),
        ("none alpha", "alpha"),
        ("repeat-y", "repeat-y"),
        ("url(https://example.com/) add", "url(\"https://example.com/\")"),
        ("url(https://example.com/) 1px 2px / contain", "url(\"https://example.com/\") 1px 2px / contain"),
        ("url(https://example.com/) 0 0 / contain", "url(\"https://example.com/\") 0px 0px / contain"),
        ("content-box content-box", "content-box"),
        ("border-box content-box", "border-box content-box"),
        ("content-box border-box", "content-box border-box"),
        ("border-box no-clip", "no-clip"),
        ("content-box no-clip", "content-box no-clip"),
        ("intersect no-clip space round 1px 2px / contain, padding-box luminance", "1px 2px / contain space round no-clip intersect, padding-box luminance"),
        ("none, alpha", "none, alpha"),
    ] {
        p.set_attribute("style", &format!("mask: {written}")).unwrap();
        assert_eq!(value(&p, "mask"), computed, "mask: {written}");
        // What is written means the same value again.
        p.set_attribute("style", &format!("mask: {computed}")).unwrap();
        assert_eq!(value(&p, "mask"), computed, "mask: {computed}");
    }
    // A longhand with fewer values than there are images starts again from its first value.
    p.set_attribute("style", "mask-image: none, none, none; mask-mode: alpha, luminance").unwrap();
    assert_eq!(value(&p, "mask"), "alpha, luminance, alpha");
}

#[test]
fn two_properties_are_read_back_with_another_keyword() {
    let doc = document(
        "<!DOCTYPE html><p id=box style='display: -webkit-box; -webkit-box-orient: vertical; -webkit-line-clamp: 3'></p>
         <p id=inline style='display: -webkit-inline-box; -webkit-box-orient: vertical; -webkit-line-clamp: 3'></p>
         <p id=horizontal style='display: -webkit-box; -webkit-line-clamp: 3'></p>
         <p id=unlimited style='display: -webkit-box; -webkit-box-orient: vertical'></p>
         <i id=zero style='vertical-align: 0'></i><i id=raised style='vertical-align: 2px'></i><i id=percent style='vertical-align: 0%'></i>",
    );
    assert_eq!(resolved(&doc, "#box", "display"), "flow-root");
    assert_eq!(resolved(&doc, "#inline", "display"), "inline-block");
    assert_eq!(resolved(&doc, "#horizontal", "display"), "-webkit-box");
    assert_eq!(resolved(&doc, "#unlimited", "display"), "-webkit-box");
    assert_eq!(resolved(&doc, "#zero", "vertical-align"), "baseline");
    assert_eq!(resolved(&doc, "#raised", "vertical-align"), "2px");
    assert_eq!(resolved(&doc, "#percent", "vertical-align"), "0%");
    // Typed OM has the computed value, which is still the length.
    assert_eq!(computed_typed_value(&element(&doc, "#zero"), "vertical-align").unwrap(), Some(TypedValue::Unit { value: 0.0, unit: "px".into() }));
}

#[test]
fn computed_shorthands_leave_out_what_is_implied() {
    let doc = document("<!DOCTYPE html><p id=p></p>");
    let p = element(&doc, "#p");
    for (property, written, computed) in [
        ("list-style", "outside none none", "none"),
        ("list-style", "inside none disc", "inside"),
        ("list-style", "outside url(https://example.com/) disc", "url(\"https://example.com/\")"),
        ("list-style", "outside none square", "square"),
        ("list-style", "inside url(https://example.com/) square", "inside url(\"https://example.com/\") square"),
        // All three are written unless exactly one of them differs from its initial value.
        ("list-style", "outside url(https://example.com/) square", "outside url(\"https://example.com/\") square"),
        ("list-style", "initial", "outside none disc"),
        // The end of the range is the end of `entry` when it is left out, and the end of the timeline when it is `normal`.
        ("animation-range", "entry normal", "entry normal"),
        ("animation-range", "entry 10% normal", "entry 10% normal"),
        ("animation-range", "entry", "entry"),
        ("animation-range", "10% normal", "10%"),
        ("animation-range", "normal", "normal"),
    ] {
        p.set_attribute("style", &format!("{property}: {written}")).unwrap();
        assert_eq!(value(&p, property), computed, "{property}: {written}");
    }
}

#[test]
fn a_document_has_the_css_that_webkit_ships_switched_off() {
    // The settings of every document are in SettingsProfile.cpp of the cssparse crate.
    let doc = document(
        "<!DOCTYPE html><style>#a { line-clamp: 2; corner-shape: scoop bevel; text-spacing-trim: trim-all; overflow: clip; \
           overflow-clip-margin: content-box 5px; text-justify: inter-word; word-break: auto-phrase; block-step-size: 10px }\
         #b { display: ruby } #c { display: block ruby } #d { display: ruby-base } #e { display: ruby-text }</style>\
         <p id=a>text</p><p id=b><i id=d>a</i><i id=e>b</i></p><p id=c>c</p>",
    );
    let value = |selector: &str, property: &str| get_computed_style(&element(&doc, selector), "").unwrap().property(property).unwrap();
    for (property, expected) in [
        ("max-lines", "2"),
        ("block-ellipsis", "ellipsis"),
        ("continue", "collapse"),
        ("corner-top-left-shape", "superellipse(-1)"),
        ("corner-top-right-shape", "superellipse(0)"),
        ("text-spacing-trim", "trim-all"),
        ("overflow-clip-margin", "content-box 5px"),
        ("text-justify", "inter-word"),
        ("word-break", "auto-phrase"),
        ("block-step-size", "10px"),
    ] {
        assert_eq!(value("#a", property), expected, "{property}");
    }
    for (selector, expected) in [("#b", "ruby"), ("#c", "block ruby"), ("#d", "ruby-base"), ("#e", "ruby-text")] {
        assert_eq!(value(selector, "display"), expected, "{selector}");
    }
}
