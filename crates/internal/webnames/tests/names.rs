//! Every test here calls the engine's generated tables through the crate's C shim.

use webnames::{attribute, element, event_type, generic_font_families, is_event_handler_attribute, tag, Namespace, QualifiedName};

#[test]
fn html_svg_and_mathml_elements_are_found_in_their_namespace() {
    let div = element(Namespace::Html, "div").expect("div");
    assert_eq!(div.namespace(), Namespace::Html);
    assert_eq!(div.local_name(), "div");

    let circle = element(Namespace::Svg, "circle").expect("circle");
    assert_eq!(circle.namespace(), Namespace::Svg);
    // SVG keeps its camel-case element names.
    assert_eq!(element(Namespace::Svg, "foreignObject").expect("foreignObject").local_name(), "foreignObject");

    let mi = element(Namespace::MathMl, "mi").expect("mi");
    assert_eq!(mi.namespace(), Namespace::MathMl);

    // The same local name in two namespaces is two entries.
    let html_a = element(Namespace::Html, "a").expect("html a");
    let svg_a = element(Namespace::Svg, "a").expect("svg a");
    assert_ne!(html_a, svg_a);
}

#[test]
fn unknown_and_misplaced_elements_are_not_found() {
    assert_eq!(element(Namespace::Html, "no-such-element"), None);
    assert_eq!(element(Namespace::Html, "circle"), None);
    assert_eq!(element(Namespace::Svg, "div"), None);
    // Lookups are case-sensitive: the tokenizer lowercases HTML names before they get here.
    assert_eq!(element(Namespace::Html, "DIV"), None);
    assert_eq!(element(Namespace::Svg, "foreignobject"), None);
    // Namespaces without elements.
    assert_eq!(element(Namespace::Null, "div"), None);
    assert_eq!(element(Namespace::XLink, "href"), None);
}

#[test]
fn attributes_are_found_in_their_namespace() {
    let class = attribute(Namespace::Null, "class").expect("class");
    assert_eq!(class.namespace(), Namespace::Null);
    assert_eq!(class.qualified_name(), QualifiedName { prefix: None, local_name: "class".into(), namespace_uri: None });

    // SVG presentation attributes and camel-case SVG attributes are no-namespace attributes too.
    assert!(attribute(Namespace::Null, "viewBox").is_some());
    assert!(attribute(Namespace::Null, "stroke-width").is_some());

    // The tables hold names without a prefix: xlink:href is `href` in the XLink namespace.
    let xlink_href = attribute(Namespace::XLink, "href").expect("xlink:href");
    assert_eq!(
        xlink_href.qualified_name(),
        QualifiedName { prefix: None, local_name: "href".into(), namespace_uri: Some("http://www.w3.org/1999/xlink".into()) }
    );
    assert_eq!(xlink_href.namespace(), Namespace::XLink);
    // A plain href is a different attribute from xlink:href.
    assert_ne!(attribute(Namespace::Null, "href").expect("href"), xlink_href);

    let xml_lang = attribute(Namespace::Xml, "lang").expect("xml:lang").qualified_name();
    assert_eq!(xml_lang.local_name, "lang");
    assert_eq!(xml_lang.namespace_uri.as_deref(), Some("http://www.w3.org/XML/1998/namespace"));
    // `lang` without a namespace is the HTML attribute, a different entry.
    assert_ne!(attribute(Namespace::Null, "lang"), attribute(Namespace::Xml, "lang"));
    assert_eq!(attribute(Namespace::Xmlns, "xmlns").expect("xmlns").namespace(), Namespace::Xmlns);
}

#[test]
fn unknown_and_misplaced_attributes_are_not_found() {
    assert_eq!(attribute(Namespace::Null, "no-such-attribute"), None);
    assert_eq!(attribute(Namespace::Null, "CLASS"), None);
    // HTML, SVG and MathML attributes are not in the element namespaces.
    assert_eq!(attribute(Namespace::Html, "class"), None);
    assert_eq!(attribute(Namespace::Svg, "viewBox"), None);
    assert_eq!(attribute(Namespace::XLink, "class"), None);
}

#[test]
fn element_qualified_names_carry_the_namespace_uri() {
    let body = element(Namespace::Html, "body").expect("body").qualified_name();
    assert_eq!(body.prefix, None);
    assert_eq!(body.local_name, "body");
    assert_eq!(body.namespace_uri.as_deref(), Some("http://www.w3.org/1999/xhtml"));

    let svg = element(Namespace::Svg, "svg").expect("svg").qualified_name();
    assert_eq!(svg.namespace_uri.as_deref(), Some("http://www.w3.org/2000/svg"));
}

#[test]
fn namespace_uris_round_trip_through_the_engine_tables() {
    let expected = [
        (Namespace::Null, ""),
        (Namespace::Html, "http://www.w3.org/1999/xhtml"),
        (Namespace::MathMl, "http://www.w3.org/1998/Math/MathML"),
        (Namespace::Svg, "http://www.w3.org/2000/svg"),
        (Namespace::XLink, "http://www.w3.org/1999/xlink"),
        (Namespace::Xml, "http://www.w3.org/XML/1998/namespace"),
        (Namespace::Xmlns, "http://www.w3.org/2000/xmlns/"),
    ];
    for (namespace, uri) in expected {
        assert_eq!(namespace.uri(), uri, "{namespace:?}");
        assert_eq!(Namespace::from_uri(uri), Some(namespace), "{uri}");
    }
    assert_eq!(Namespace::from_uri("http://example.com/ns"), None);
}

#[test]
fn tag_names_are_shared_across_namespaces() {
    let div = tag("div").expect("div");
    assert_eq!(div.name(), "div");
    // The tree builder looks up lowercased names; SVG's mixed-case tags are then adjusted to their SVG spelling.
    let foreign_object = tag("foreignobject").expect("foreignobject");
    assert_eq!(foreign_object.name(), "foreignobject");
    assert_eq!(foreign_object.adjusted_for_svg().name(), "foreignObject");
    assert_eq!(tag("foreignObject"), None);
    assert_eq!(div.adjusted_for_svg(), div);
    // `a` and `title` exist in HTML and SVG but have one tag id each.
    assert_eq!(tag("a").expect("a").name(), "a");
    assert_ne!(tag("a"), tag("title"));
    assert_eq!(tag("no-such-tag"), None);
}

#[test]
fn event_types_are_found_by_name() {
    let click = event_type("click").expect("click");
    assert_eq!(click.name(), "click");
    assert_eq!(event_type("DOMContentLoaded").expect("DOMContentLoaded").name(), "DOMContentLoaded");
    assert_ne!(event_type("click"), event_type("dblclick"));
    assert_eq!(event_type("no-such-event"), None);
    assert_eq!(event_type("Click"), None);
}

#[test]
fn event_handler_attributes_are_recognized() {
    assert!(is_event_handler_attribute("onclick"));
    assert!(is_event_handler_attribute("onload"));
    assert!(!is_event_handler_attribute("onnosuchevent"));
    assert!(!is_event_handler_attribute("click"));
}

#[test]
fn generic_font_families_come_from_the_engine_table() {
    let families = generic_font_families();
    assert_eq!(families.len(), 9);
    for family in ["-webkit-serif", "-webkit-sans-serif", "-webkit-monospace", "-webkit-cursive", "-webkit-fantasy", "math"] {
        assert!(families.iter().any(|f| f == family), "{family} in {families:?}");
    }
}

#[test]
fn lookups_from_many_threads_agree() {
    let expected = element(Namespace::Html, "span").expect("span");
    let threads: Vec<_> = (0..8).map(|_| std::thread::spawn(|| element(Namespace::Html, "span"))).collect();
    for thread in threads {
        assert_eq!(thread.join().unwrap(), Some(expected));
    }
}
