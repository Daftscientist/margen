// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors

//! The SVG DOM through its web API (`svgdom::web::svg`), with no renderer and no style: every element has its own interface,
//! attributes and objects follow each other in both directions, and shapes know their own geometry.

use domtree::{Document, Node};
use svgdom::create_svg_element;
use svgdom::web::dom::{Element, EventTarget};
use svgdom::web::runtime::Handle;
use svgdom::web::svg::*;

fn document() -> Document {
    Document::new("http://example.test/")
}

/// A new element of the SVG namespace with these attributes.
fn element(document: &Document, name: &str, attributes: &[(&str, &str)]) -> Node {
    let node = create_svg_element(document, name).unwrap();
    for (attribute, value) in attributes {
        node.set_attribute(attribute, value).unwrap();
    }
    node
}

/// The node as the engine's event target, the root of every node interface.
fn target(node: &Node) -> EventTarget {
    // SAFETY: a node is an event target, and the two are the same pointer (docs/BINDINGS.md, section 12).
    unsafe { EventTarget::from_borrowed(node.as_ptr().cast()).unwrap() }
}

/// What the markup of the element says.
fn attribute(node: &Node, name: &str) -> Option<String> {
    Element::downcast(&target(node)).unwrap().get_attribute(name).unwrap()
}

/// The element as `$interface`.
macro_rules! view {
    ($node:expr, $interface:ident) => {
        $interface::downcast(&target(&$node)).unwrap_or_else(|| panic!("not a {}", stringify!($interface)))
    };
}

fn close(a: f32, b: f32) -> bool {
    (a - b).abs() < 0.01 * b.abs().max(1.0)
}

#[test]
fn every_element_has_its_own_interface() {
    let document = document();
    macro_rules! check {
        ($($name:literal: $interface:ident),* $(,)?) => {
            $(assert!($interface::downcast(&target(&element(&document, $name, &[]))).is_some(), "<{}>", $name);)*
        };
    }
    check! {
        "a": SvgAElement, "animate": SvgAnimateElement, "animateMotion": SvgAnimateMotionElement, "animateTransform": SvgAnimateTransformElement,
        "circle": SvgCircleElement, "clipPath": SvgClipPathElement, "defs": SvgDefsElement, "desc": SvgDescElement, "ellipse": SvgEllipseElement,
        "feBlend": SvgFeBlendElement, "feColorMatrix": SvgFeColorMatrixElement, "feComponentTransfer": SvgFeComponentTransferElement,
        "feComposite": SvgFeCompositeElement, "feConvolveMatrix": SvgFeConvolveMatrixElement, "feDiffuseLighting": SvgFeDiffuseLightingElement,
        "feDisplacementMap": SvgFeDisplacementMapElement, "feDistantLight": SvgFeDistantLightElement, "feDropShadow": SvgFeDropShadowElement,
        "feFlood": SvgFeFloodElement, "feFuncA": SvgFeFuncAElement, "feFuncB": SvgFeFuncBElement, "feFuncG": SvgFeFuncGElement,
        "feFuncR": SvgFeFuncRElement, "feGaussianBlur": SvgFeGaussianBlurElement, "feImage": SvgFeImageElement, "feMerge": SvgFeMergeElement,
        "feMergeNode": SvgFeMergeNodeElement, "feMorphology": SvgFeMorphologyElement, "feOffset": SvgFeOffsetElement,
        "fePointLight": SvgFePointLightElement, "feSpecularLighting": SvgFeSpecularLightingElement, "feSpotLight": SvgFeSpotLightElement,
        "feTile": SvgFeTileElement, "feTurbulence": SvgFeTurbulenceElement, "filter": SvgFilterElement, "foreignObject": SvgForeignObjectElement,
        "g": SvgGElement, "image": SvgImageElement, "line": SvgLineElement, "linearGradient": SvgLinearGradientElement, "marker": SvgMarkerElement,
        "mask": SvgMaskElement, "metadata": SvgMetadataElement, "mpath": SvgMpathElement, "path": SvgPathElement, "pattern": SvgPatternElement,
        "polygon": SvgPolygonElement, "polyline": SvgPolylineElement, "radialGradient": SvgRadialGradientElement, "rect": SvgRectElement,
        "script": SvgScriptElement, "set": SvgSetElement, "stop": SvgStopElement, "style": SvgStyleElement, "svg": SvgSvgElement,
        "switch": SvgSwitchElement, "symbol": SvgSymbolElement, "text": SvgTextElement, "textPath": SvgTextPathElement, "title": SvgTitleElement,
        "tspan": SvgTspanElement, "use": SvgUseElement, "view": SvgViewElement,
    }
    let unknown = element(&document, "unknown", &[]);
    assert!(SvgElement::downcast(&target(&unknown)).is_some());
    assert!(SvgGraphicsElement::downcast(&target(&unknown)).is_none());
    // In WebCore's classes a <clipPath> is a graphics element. In the interfaces it is not.
    assert!(SvgGraphicsElement::downcast(&target(&element(&document, "clipPath", &[]))).is_none());
    assert!(SvgGraphicsElement::downcast(&target(&element(&document, "g", &[]))).is_some());
    // An HTML element of the same name is another interface.
    assert!(SvgElement::downcast(&target(&document.create_element("a").unwrap())).is_none());
}

#[test]
fn animated_attributes_follow_the_markup_and_change_it() {
    let document = document();
    let node = element(&document, "rect", &[("width", "2cm"), ("class", "card"), ("transform", "translate(1 2) scale(3)")]);
    let rect = view!(node, SvgRectElement);

    let width = rect.width().base_val();
    assert_eq!(width.unit_type(), SvgLength::SVG_LENGTHTYPE_CM);
    assert_eq!(width.value_in_specified_units(), 2.0);
    width.convert_to_specified_units(SvgLength::SVG_LENGTHTYPE_MM).unwrap();
    assert_eq!(attribute(&node, "width").as_deref(), Some("20mm"));
    width.set_value_as_string("7").unwrap();
    assert_eq!(attribute(&node, "width").as_deref(), Some("7"));
    assert_eq!(width.set_value_as_string("seven").unwrap_err().name, "SyntaxError");

    assert_eq!(rect.class_name().base_val(), "card");
    rect.class_name().set_base_val("card active").unwrap();
    assert_eq!(attribute(&node, "class").as_deref(), Some("card active"));

    let transforms = rect.transform().base_val();
    assert_eq!(transforms.number_of_items(), 2);
    let translate = transforms.get_item(0).unwrap();
    assert_eq!(translate.type_(), SvgTransform::SVG_TRANSFORM_TRANSLATE);
    translate.set_translate(5.0, 6.0).unwrap();
    assert_eq!(attribute(&node, "transform").as_deref(), Some("translate(5 6) scale(3 3)"));
    let matrix = transforms.consolidate().unwrap().unwrap().matrix();
    assert_eq!([matrix.a(), matrix.b(), matrix.c(), matrix.d(), matrix.e(), matrix.f()], [3.0, 0.0, 0.0, 3.0, 5.0, 6.0]);
    assert_eq!(transforms.get_item(1).err().unwrap().name, "IndexSizeError");

    // The value scripts see during an animation is read-only.
    assert_eq!(rect.width().anim_val().set_value(1.0).unwrap_err().name, "NoModificationAllowedError");
}

#[test]
fn an_svg_element_makes_detached_values() {
    let document = document();
    let svg = view!(element(&document, "svg", &[]), SvgSvgElement);
    let length = svg.create_svg_length().unwrap();
    length.new_value_specified_units(SvgLength::SVG_LENGTHTYPE_IN, 1.0).unwrap();
    assert_eq!(length.value(), 96.0);
    assert_eq!(length.value_as_string(), "1in");
    let matrix = svg.create_svg_matrix().unwrap().translate(10.0, 0.0).unwrap().scale(2.0).unwrap();
    let point = svg.create_svg_point().unwrap();
    point.set_x(3.0).unwrap();
    assert_eq!(point.matrix_transform(&matrix).unwrap().x(), 16.0);
}

#[test]
fn an_outermost_svg_element_keeps_its_scale() {
    let document = document();
    let node = element(&document, "svg", &[]);
    let outer = view!(node, SvgSvgElement);
    assert_eq!(outer.current_scale(), 1.0);
    outer.set_current_scale(2.0).unwrap();
    assert_eq!(outer.current_scale(), 2.0);
    // An <svg> inside another one has no scale of its own (SVG 2, "Interface SVGSVGElement").
    let nested = element(&document, "svg", &[]);
    node.append_child(&nested).unwrap();
    let nested = view!(nested, SvgSvgElement);
    nested.set_current_scale(3.0).unwrap();
    assert_eq!([nested.current_scale(), outer.current_scale()], [1.0, 2.0]);
}

#[test]
fn an_svg_element_inside_another_one_has_a_fixed_translation() {
    let document = document();
    let node = element(&document, "svg", &[]);
    let outer = view!(node, SvgSvgElement);
    outer.current_translate().set_x(5.0).unwrap();
    assert_eq!(outer.current_translate().x(), 5.0);
    let nested = element(&document, "svg", &[]);
    node.append_child(&nested).unwrap();
    let nested = view!(nested, SvgSvgElement);
    assert_eq!(nested.current_translate().set_x(5.0).unwrap_err().name, "NoModificationAllowedError");
    assert_eq!((nested.current_translate().x(), nested.current_translate().y()), (0.0, 0.0));
}

#[test]
fn a_link_takes_its_address_apart() {
    let document = document();
    let node = element(&document, "a", &[("href", "http://me:secret@example.test:81/a/b?q#top"), ("referrerpolicy", "ORIGIN"), ("ping", "/count")]);
    let link = view!(node, SvgAElement);
    assert_eq!(
        [link.origin(), link.protocol(), link.username(), link.password(), link.host(), link.hostname(), link.port(), link.pathname(), link.search(), link.hash()],
        ["http://example.test:81", "http:", "me", "secret", "example.test:81", "example.test", "81", "/a/b", "?q", "#top"]
    );
    link.set_hash("end").unwrap();
    link.set_port("").unwrap();
    assert_eq!(attribute(&node, "href").as_deref(), Some("http://me:secret@example.test/a/b?q#end"));
    assert_eq!((link.referrer_policy().as_str(), link.ping().as_str()), ("origin", "/count"));
    link.set_referrer_policy("nonsense").unwrap();
    assert_eq!((link.referrer_policy().as_str(), attribute(&node, "referrerpolicy").as_deref()), ("", Some("nonsense")));

    // No address: nothing to take apart, and nothing to change.
    let node = element(&document, "a", &[]);
    let link = view!(node, SvgAElement);
    link.set_protocol("https").unwrap();
    assert_eq!((link.origin().as_str(), link.host().as_str(), attribute(&node, "href")), ("", "", None));
}

#[test]
fn an_address_is_written_to_the_attribute_that_holds_it() {
    const XLINK: Option<&str> = Some("http://www.w3.org/1999/xlink");
    let document = document();
    let node = element(&document, "use", &[]);
    let (instance, markup) = (view!(node, SvgUseElement), Element::downcast(&target(&node)).unwrap());
    markup.set_attribute_ns(XLINK, "xlink:href", "#old").unwrap();
    instance.href().set_base_val("#new").unwrap();
    assert_eq!((markup.get_attribute_ns(XLINK, "href").unwrap().as_deref(), attribute(&node, "href")), (Some("#new"), None));
    // With both, `href` counts and the other one stays as it is.
    node.set_attribute("href", "#a").unwrap();
    instance.href().set_base_val("#b").unwrap();
    assert_eq!((markup.get_attribute_ns(XLINK, "href").unwrap().as_deref(), attribute(&node, "href").as_deref()), (Some("#new"), Some("#b")));
}

#[test]
fn images_and_scripts_say_how_they_would_be_fetched() {
    let document = document();
    let image = view!(element(&document, "image", &[("fetchpriority", "HIGH"), ("referrerpolicy", "bad")]), SvgImageElement);
    assert_eq!((image.fetch_priority().as_str(), image.referrer_policy().as_str()), ("high", ""));
    let script = view!(element(&document, "script", &[]), SvgScriptElement);
    assert_eq!((script.fetch_priority().as_str(), script.cross_origin()), ("auto", None));
    script.set_cross_origin(Some("whatever")).unwrap();
    assert_eq!(script.cross_origin().as_deref(), Some("anonymous"));
    script.set_cross_origin(None).unwrap();
    assert_eq!(script.cross_origin(), None);
}

#[test]
fn a_length_that_only_the_cascade_knows_reads_as_zero() {
    let document = document();
    let node = element(&document, "rect", &[("width", "var(--w)"), ("height", "-5")]);
    let rect = view!(node, SvgRectElement);
    let width = rect.width().base_val();
    assert_eq!((width.value(), width.unit_type(), width.value_as_string().as_str()), (0.0, 0, "var(--w)"));
    assert_eq!(width.convert_to_specified_units(6).unwrap_err().name, "NotSupportedError");
    width.set_value(120.0).unwrap();
    assert_eq!((width.unit_type(), attribute(&node, "width").as_deref()), (1, Some("120")));
    // A negative number where none is allowed is an error, so it counts as no value at all.
    assert_eq!(rect.height().base_val().value(), 0.0);
}

#[test]
fn a_negative_length_from_a_program_counts_as_one_from_the_markup() {
    let document = document();
    let node = element(&document, "rect", &[("width", "20"), ("x", "20")]);
    let rect = view!(node, SvgRectElement);
    let width = rect.width().base_val();
    // The first write waits in the object; the second one must not lose the text that replaces it.
    width.set_value(30.0).unwrap();
    width.set_value(-20.0).unwrap();
    assert_eq!((attribute(&node, "width").as_deref(), width.value(), rect.width().anim_val().value()), (Some("-20"), 0.0, 0.0));
    width.set_value(5.0).unwrap();
    assert_eq!((attribute(&node, "width").as_deref(), width.value()), (Some("5"), 5.0));
    // `x` may be negative.
    rect.x().base_val().set_value(-20.0).unwrap();
    assert_eq!((attribute(&node, "x").as_deref(), rect.x().base_val().value()), (Some("-20"), -20.0));

    // The initial width of an <svg> is not 0.
    let node = element(&document, "svg", &[("width", "20")]);
    let svg = view!(node, SvgSvgElement);
    svg.width().base_val().set_value_as_string("-20px").unwrap();
    assert_eq!((attribute(&node, "width").as_deref(), svg.width().base_val().value_as_string().as_str()), (Some("-20px"), "100%"));
}

#[test]
fn the_items_of_a_list_follow_the_attribute() {
    let document = document();
    let node = element(&document, "polyline", &[("points", "1,2 3,4 5,6")]);
    let line = view!(node, SvgPolylineElement);
    let (points, shown) = (line.points(), line.animated_points());
    let (first, last) = (points.get_item(0).unwrap(), points.get_item(2).unwrap());
    assert_eq!(shown.number_of_items(), 3);
    node.set_attribute("points", "11,12 13,14").unwrap();
    assert_eq!((points.number_of_items(), shown.number_of_items()), (2, 2));
    assert_eq!((first.x(), shown.get_item(1).unwrap().y()), (11.0, 14.0));
    assert_eq!(points.get_item(0).unwrap().as_raw(), first.as_raw());
    first.set_x(7.0).unwrap();
    assert_eq!(attribute(&node, "points").as_deref(), Some("7 12 13 14"));
    // The item past the end left the list, with its value.
    last.set_x(9.0).unwrap();
    assert_eq!((last.x(), last.y(), attribute(&node, "points").as_deref()), (9.0, 6.0, Some("7 12 13 14")));
    node.set_attribute("points", "1,2 wrong").unwrap();
    assert_eq!((points.number_of_items(), first.x()), (0, 7.0));

    let node = element(&document, "g", &[("transform", "translate(1,2)")]);
    let transforms = view!(node, SvgGElement).transform().base_val();
    let held = transforms.get_item(0).unwrap();
    node.set_attribute("transform", "scale(4) rotate(90)").unwrap();
    assert_eq!((held.type_(), held.matrix().a(), held.matrix().e()), (SvgTransform::SVG_TRANSFORM_SCALE, 4.0, 0.0));
    assert_eq!(transforms.number_of_items(), 2);
}

#[test]
fn an_angle_stays_finite_and_reads_like_css() {
    let document = document();
    let angle = view!(element(&document, "svg", &[]), SvgSvgElement).create_svg_angle().unwrap();
    angle.new_value_specified_units(SvgAngle::SVG_ANGLETYPE_RAD, 1e38).unwrap();
    assert_eq!(angle.value(), f32::MAX);
    angle.convert_to_specified_units(SvgAngle::SVG_ANGLETYPE_DEG).unwrap();
    assert_eq!(angle.value_in_specified_units(), f32::MAX);
    // What it writes, it reads.
    let largest = angle.value_as_string();
    angle.set_value_as_string("0").unwrap();
    angle.set_value_as_string(&largest).unwrap();
    assert_eq!((angle.unit_type(), angle.value_as_string()), (SvgAngle::SVG_ANGLETYPE_DEG, largest));
    angle.set_value_as_string("-1e99rad").unwrap();
    assert_eq!(angle.value_in_specified_units(), -f32::MAX);
    assert_eq!(angle.set_value_as_string("1e99miles").unwrap_err().name, "SyntaxError");
    for (value, text) in [(90.5, "90.5"), (1e-7, "0"), (-0.0, "0")] {
        angle.new_value_specified_units(SvgAngle::SVG_ANGLETYPE_UNSPECIFIED, value).unwrap();
        assert_eq!(angle.value_as_string(), text);
    }
}

#[test]
fn text_stands_on_a_side_of_its_path() {
    let document = document();
    let node = element(&document, "textPath", &[]);
    let side = view!(node, SvgTextPathElement).side();
    assert_eq!(side.base_val(), SvgTextPathElement::TEXTPATH_SIDETYPE_LEFT);
    node.set_attribute("side", "right").unwrap();
    assert_eq!(side.base_val(), SvgTextPathElement::TEXTPATH_SIDETYPE_RIGHT);
    side.set_base_val(SvgTextPathElement::TEXTPATH_SIDETYPE_LEFT).unwrap();
    assert_eq!(attribute(&node, "side").as_deref(), Some("left"));
    assert_eq!(side.set_base_val(3).unwrap_err().name, "TypeError");
    node.set_attribute("side", "top").unwrap();
    assert_eq!(side.base_val(), SvgTextPathElement::TEXTPATH_SIDETYPE_LEFT);
}

#[test]
fn a_symbol_that_no_use_shows_is_no_viewport() {
    let document = document();
    let (svg, symbol, group) = (element(&document, "svg", &[]), element(&document, "symbol", &[]), element(&document, "g", &[]));
    symbol.append_child(&group).unwrap();
    svg.append_child(&symbol).unwrap();
    let viewport = view!(group, SvgElement).viewport_element().unwrap();
    assert_eq!(viewport.as_raw().cast(), svg.as_ptr());
}

#[test]
fn a_tab_index_that_is_no_number_counts_as_none() {
    let document = document();
    let node = element(&document, "g", &[("tabindex", "3")]);
    let group = view!(node, SvgElement);
    assert_eq!(group.tab_index(), 3);
    node.set_attribute("tabindex", "invalid").unwrap();
    assert_eq!(group.tab_index(), -1);
}

#[test]
fn shapes_measure_themselves_without_a_renderer() {
    let document = document();
    let shapes: [(&str, &[(&str, &str)], f32); 9] = [
        ("rect", &[("x", "10"), ("y", "20"), ("width", "30"), ("height", "40")], 140.0),
        ("rect", &[("width", "100"), ("height", "100"), ("rx", "10")], 320.0 + 62.83),
        ("rect", &[("width", "100"), ("height", "100"), ("rx", "500")], 314.16),
        ("circle", &[("cx", "5"), ("r", "10")], 62.83),
        ("ellipse", &[("rx", "10")], 62.83),
        ("line", &[("x2", "30"), ("y2", "40")], 50.0),
        ("polyline", &[("points", "0,0 10,0 10,10")], 20.0),
        ("polygon", &[("points", "0,0 10,0 10,10 0,10")], 40.0),
        ("path", &[("d", "M0 0H10V10")], 20.0),
    ];
    for (name, attributes, length) in shapes {
        let shape = view!(element(&document, name, attributes), SvgGeometryElement);
        let found = shape.get_total_length().unwrap();
        assert!(close(found, length), "<{name} {attributes:?}> is {found} long, not {length}");
    }

    let rect = view!(element(&document, "rect", &[("x", "10"), ("y", "20"), ("width", "30"), ("height", "40")]), SvgRectElement);
    for (distance, x, y) in [(-5.0, 10.0, 20.0), (5.0, 15.0, 20.0), (35.0, 40.0, 25.0), (500.0, 10.0, 20.0)] {
        let point = rect.get_point_at_length(distance).unwrap();
        assert!(close(point.x(), x) && close(point.y(), y), "at {distance}: {}, {}", point.x(), point.y());
    }

    // A percentage is of the drawing's view box.
    let svg = element(&document, "svg", &[("viewBox", "0 0 200 100")]);
    let line = element(&document, "line", &[("x2", "50%")]);
    svg.append_child(&line).unwrap();
    assert_eq!(view!(line, SvgLineElement).get_total_length().unwrap(), 100.0);
}

#[test]
fn a_shape_without_a_path_has_no_point_on_it() {
    let document = document();
    let empty: [(&str, &[(&str, &str)]); 6] =
        [("rect", &[("width", "10")]), ("circle", &[("r", "-1")]), ("ellipse", &[]), ("polygon", &[]), ("polyline", &[]), ("path", &[])];
    for (name, attributes) in empty {
        let shape = view!(element(&document, name, attributes), SvgGeometryElement);
        assert_eq!(shape.get_total_length().unwrap(), 0.0, "<{name}>");
        assert_eq!(shape.get_point_at_length(1.0).err().map(|error| error.name).as_deref(), Some("InvalidStateError"), "<{name}>");
    }
}

fn segment(command: &str, values: &[f64]) -> SvgPathSegment {
    SvgPathSegment { type_: command.into(), values: Some(values.to_vec()) }
}

/// `M 0 0 L 10 10`, as the text of the segments.
fn text(segments: &[SvgPathSegment]) -> String {
    let words = segments.iter().flat_map(|s| core::iter::once(s.type_.clone()).chain(s.values.iter().flatten().map(|value| value.to_string())));
    words.collect::<Vec<_>>().join(" ")
}

#[test]
fn path_data_is_a_list_of_commands() {
    let document = document();
    let node = element(&document, "path", &[("d", "m10 20h30A5 5 0 0 1 50 30z")]);
    let path = view!(node, SvgPathElement);
    assert_eq!(text(&path.get_path_data(None).unwrap()), "m 10 20 h 30 A 5 5 0 0 1 50 30 Z");

    let normalize = SvgPathDataSettings { normalize: true };
    node.set_attribute("d", "m10 20h30Q50 20 50 50").unwrap();
    let commands: Vec<String> = path.get_path_data(Some(&normalize)).unwrap().into_iter().map(|s| s.type_).collect();
    assert_eq!(commands, ["M", "L", "C"]);
    // Data with a mistake counts up to it.
    node.set_attribute("d", "M1 2L").unwrap();
    assert_eq!(text(&path.get_path_data(None).unwrap()), "M 1 2");

    path.set_path_data(&[segment("M", &[0.0, 0.0]), segment("l", &[10.0, 0.5]), segment("Z", &[])]).unwrap();
    assert_eq!(attribute(&node, "d").as_deref(), Some("M 0 0 l 10 0.5 Z"));
    let bad = [segment("X", &[]), segment("L", &[1.0]), segment("L", &[f64::NAN, 1.0]), segment("L", &[1e300, 1.0]), segment("LL", &[1.0, 1.0]),
        segment("é", &[]), segment("A", &[5.0, 5.0, 0.0, 0.5, 0.0, 9.0, 9.0])];
    for bad in bad {
        path.set_path_data(&[segment("M", &[3.0, 4.0]), bad, segment("L", &[5.0, 6.0])]).unwrap();
        assert_eq!(attribute(&node, "d").as_deref(), Some("M 3 4"));
    }
    path.set_path_data(&[segment("L", &[5.0, 6.0])]).unwrap();
    assert_eq!(attribute(&node, "d"), None, "a path starts with a moveto");
}

#[test]
fn a_path_says_which_command_is_at_a_distance() {
    let document = document();
    let path = view!(element(&document, "path", &[("d", "M0 0H100Zm200 0q50 50 100 0")]), SvgPathElement);
    for (distance, command) in [(-1.0, "M"), (0.0, "M"), (50.0, "H"), (100.0, "H"), (150.0, "Z"), (250.0, "q"), (9000.0, "q")] {
        assert_eq!(path.get_path_segment_at_length(distance).unwrap().unwrap().type_, command, "at {distance}");
    }
    assert!(path.get_path_segment_at_length(f32::NAN).is_err());
    let empty = view!(element(&document, "path", &[]), SvgPathElement);
    assert!(empty.get_path_segment_at_length(1.0).unwrap().is_none());
}

/// The filter primitives are complete as data: what a painter builds an effect from is parsed, has its default, follows every
/// change of the markup, and can be changed as an object. The effects themselves are painting (docs/plans/svgdom-complete.md).
#[test]
fn filter_primitives_hold_what_an_effect_is_built_from() {
    let document = document();

    let node = element(&document, "feBlend", &[("in", "SourceGraphic"), ("in2", "flood"), ("mode", "multiply"), ("result", "mixed")]);
    let blend = view!(node, SvgFeBlendElement);
    assert_eq!([blend.in1().base_val(), blend.in2().base_val(), blend.result().base_val()], ["SourceGraphic", "flood", "mixed"]);
    assert_eq!(blend.mode().base_val(), SvgFeBlendElement::SVG_FEBLEND_MODE_MULTIPLY);
    node.set_attribute("mode", "luminosity").unwrap();
    assert_eq!(blend.mode().base_val(), SvgFeBlendElement::SVG_FEBLEND_MODE_LUMINOSITY);
    blend.mode().set_base_val(SvgFeBlendElement::SVG_FEBLEND_MODE_SCREEN).unwrap();
    assert_eq!(attribute(&node, "mode").as_deref(), Some("screen"));
    node.remove_attribute("mode").unwrap();
    assert_eq!(blend.mode().base_val(), SvgFeBlendElement::SVG_FEBLEND_MODE_NORMAL);
    // The part of the picture it works on: all of it, until the markup says less.
    assert_eq!([blend.x(), blend.y(), blend.width(), blend.height()].map(|side| side.base_val().value_as_string()), ["0%", "0%", "100%", "100%"]);

    let node = element(&document, "feGaussianBlur", &[("stdDeviation", "2 3")]);
    let blur = view!(node, SvgFeGaussianBlurElement);
    assert_eq!([blur.std_deviation_x().base_val(), blur.std_deviation_y().base_val()], [2.0, 3.0]);
    blur.set_std_deviation(4.0, 5.0).unwrap();
    assert_eq!([blur.std_deviation_x().base_val(), blur.std_deviation_y().base_val()], [4.0, 5.0]);

    let node = element(&document, "feColorMatrix", &[("type", "saturate"), ("values", "0.5")]);
    let colors = view!(node, SvgFeColorMatrixElement);
    assert_eq!(colors.type_().base_val(), SvgFeColorMatrixElement::SVG_FECOLORMATRIX_TYPE_SATURATE);
    colors.values().base_val().get_item(0).unwrap().set_value(0.25).unwrap();
    assert_eq!(attribute(&node, "values").as_deref(), Some("0.25"));

    // A primitive with children: the functions of the four channels.
    let transfer = element(&document, "feComponentTransfer", &[]);
    let red = element(&document, "feFuncR", &[("type", "table"), ("tableValues", "0 1 0.5")]);
    transfer.append_child(&red).unwrap();
    let red = view!(red, SvgComponentTransferFunctionElement);
    assert_eq!(red.type_().base_val(), SvgComponentTransferFunctionElement::SVG_FECOMPONENTTRANSFER_TYPE_TABLE);
    assert_eq!(red.table_values().base_val().number_of_items(), 3);
    assert_eq!([red.slope().base_val(), red.intercept().base_val()], [1.0, 0.0]);

    let node = element(&document, "feTurbulence", &[("baseFrequency", "0.1 0.2"), ("numOctaves", "3"), ("type", "fractalNoise")]);
    let noise = view!(node, SvgFeTurbulenceElement);
    assert_eq!([noise.base_frequency_x().base_val(), noise.base_frequency_y().base_val()], [0.1, 0.2]);
    assert_eq!(noise.num_octaves().base_val(), 3);
    assert_eq!(noise.type_().base_val(), SvgFeTurbulenceElement::SVG_TURBULENCE_TYPE_FRACTALNOISE);
}

/// "A wrong value means the initial value" (SVG 2, "Types"): the object goes back to it, and the markup keeps what was written.
#[test]
fn a_wrong_or_missing_value_means_the_initial_value() {
    let document = document();

    let node = element(&document, "feDropShadow", &[("dx", " 7 "), ("stdDeviation", "3, 4")]);
    let shadow = view!(node, SvgFeDropShadowElement);
    assert_eq!([shadow.dx().base_val(), shadow.std_deviation_x().base_val(), shadow.std_deviation_y().base_val()], [7.0, 3.0, 4.0]);
    for wrong in ["", "5px", "5.", "--3", "none"] {
        node.set_attribute("dx", "7").unwrap();
        node.set_attribute("dx", wrong).unwrap();
        assert_eq!(shadow.dx().base_val(), 2.0, "{wrong:?}");
        assert_eq!(attribute(&node, "dx").as_deref(), Some(wrong));
    }
    // A pair is wrong as a whole.
    node.set_attribute("stdDeviation", "3 none").unwrap();
    assert_eq!([shadow.std_deviation_x().base_val(), shadow.std_deviation_y().base_val()], [2.0, 2.0]);

    let node = element(&document, "filter", &[("filterUnits", "userSpaceOnUse")]);
    let filter = view!(node, SvgFilterElement);
    assert_eq!(filter.filter_units().base_val(), SvgUnitTypes::SVG_UNIT_TYPE_USERSPACEONUSE);
    node.set_attribute("filterUnits", "userspaceonuse").unwrap();
    assert_eq!(filter.filter_units().base_val(), SvgUnitTypes::SVG_UNIT_TYPE_OBJECTBOUNDINGBOX);

    let node = element(&document, "marker", &[("orient", "auto")]);
    let marker = view!(node, SvgMarkerElement);
    assert_eq!(marker.orient_type().base_val(), SvgMarkerElement::SVG_MARKER_ORIENT_AUTO);
    node.remove_attribute("orient").unwrap();
    assert_eq!(marker.orient_type().base_val(), SvgMarkerElement::SVG_MARKER_ORIENT_ANGLE);

    // `plus-lighter` is a blend mode of CSS and none of <feBlend>.
    let node = element(&document, "feBlend", &[("mode", "screen")]);
    node.set_attribute("mode", "plus-lighter").unwrap();
    assert_eq!(view!(node, SvgFeBlendElement).mode().base_val(), SvgFeBlendElement::SVG_FEBLEND_MODE_NORMAL);
}
