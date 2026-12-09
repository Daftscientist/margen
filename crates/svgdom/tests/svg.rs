//! The SVG DOM on its own: element classes, attribute reflection and length resolution with no renderer, filter or rasteriser.
use domtree::Document;
use svgdom::{create_svg_element, kind, normalize_length, resolve_length, transform, view_box, LengthMode};

#[test]
fn element_classes_and_serialisation() {
    let doc = Document::new("http://example.test/");
    let svg = create_svg_element(&doc, "svg").unwrap();
    let rect = create_svg_element(&doc, "rect").unwrap();
    rect.set_attribute("width", "10").unwrap();
    svg.append_child(&rect).unwrap();
    assert_eq!(kind(&svg), 2);
    assert_eq!(kind(&rect), 1);
    assert_eq!(kind(&doc.node()), 0);
    assert_eq!(svg.serialize_node(), "<svg><rect width=\"10\"></rect></svg>");
    assert_eq!(rect.node_name(), "rect");
    assert!(rect.matches("svg > rect").unwrap());
}

#[test]
fn view_box_follows_the_attribute() {
    let doc = Document::new("http://example.test/");
    let svg = create_svg_element(&doc, "svg").unwrap();
    assert_eq!(view_box(&svg), None);
    svg.set_attribute("viewBox", "0 0 100 50").unwrap();
    assert_eq!(view_box(&svg), Some([0.0, 0.0, 100.0, 50.0]));
    svg.set_attribute("viewBox", "-5, 10 20,30").unwrap();
    assert_eq!(view_box(&svg), Some([-5.0, 10.0, 20.0, 30.0]));
    svg.set_attribute("viewBox", "0 0 -1 5").unwrap();
    assert_eq!(view_box(&svg), None);
    svg.remove_attribute("viewBox").unwrap();
    assert_eq!(view_box(&svg), None);
}

#[test]
fn transform_attribute_is_a_matrix() {
    let doc = Document::new("http://example.test/");
    let g = create_svg_element(&doc, "g").unwrap();
    assert_eq!(transform(&g), Some([1.0, 0.0, 0.0, 1.0, 0.0, 0.0]));
    g.set_attribute("transform", "translate(10 20) scale(2)").unwrap();
    assert_eq!(transform(&g), Some([2.0, 0.0, 0.0, 2.0, 10.0, 20.0]));
    g.set_attribute("transform", "rotate(90)").unwrap();
    let m = transform(&g).unwrap();
    assert!((m[0]).abs() < 1e-9 && (m[1] - 1.0).abs() < 1e-9 && (m[2] + 1.0).abs() < 1e-9 && (m[3]).abs() < 1e-9);
    assert_eq!(transform(&doc.create_element("div").unwrap()), None);
}

#[test]
fn lengths_resolve_to_user_units() {
    let doc = Document::new("http://example.test/");
    let svg = create_svg_element(&doc, "svg").unwrap();
    assert_eq!(resolve_length(&svg, "10", LengthMode::Width), Some(10.0));
    assert_eq!(resolve_length(&svg, "10px", LengthMode::Width), Some(10.0));
    assert_eq!(resolve_length(&svg, "1in", LengthMode::Other), Some(96.0));
    assert_eq!(resolve_length(&svg, "72pt", LengthMode::Other), Some(96.0));
    assert_eq!(resolve_length(&svg, "2.54cm", LengthMode::Other), Some(96.0));
    assert_eq!(resolve_length(&svg, "25.4mm", LengthMode::Other), Some(96.0));
    assert_eq!(resolve_length(&svg, "ten", LengthMode::Width), None);
    assert_eq!(normalize_length("10px").as_deref(), Some("10px"));
    assert_eq!(normalize_length("1e1").as_deref(), Some("10"));
    assert_eq!(normalize_length("50%").as_deref(), Some("50%"));
    assert_eq!(normalize_length("x"), None);
}
