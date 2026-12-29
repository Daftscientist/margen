//! SVG lengths in a Window: what they come to in pixels depends on styles, and a Window has those without any layout. The SVG DOM
//! without styles is tested in `crates/svgdom/tests/web_api.rs`.

use margen::dom::Element;
use margen::svg::{SvgLength, SvgLineElement, SvgRectElement};
use margen::{Engine, Window, WindowInit};

fn window(engines: Vec<Engine>) -> Window {
    let html = "<!doctype html><svg style='font-size: 10px'><rect width='2em' height='2rem' /><line x2='5em' /><circle r='1em' /></svg>";
    Window::new(WindowInit { html: Some(html.into()), engines, ..Default::default() }).unwrap()
}

fn element(window: &Window, selector: &str) -> Element {
    window.document().query_selector(selector).unwrap().unwrap()
}

/// 40 pixels in em, as the length says it now.
fn forty_pixels_in_em(length: &SvgLength) -> f32 {
    length.set_value_as_string("40px").unwrap();
    length.convert_to_specified_units(SvgLength::SVG_LENGTHTYPE_EMS).unwrap();
    length.value_in_specified_units()
}

#[test]
fn a_length_follows_every_change_of_the_style() {
    for engines in [vec![], vec![Engine::Style]] {
        let window = window(engines);
        let (svg, root) = (element(&window, "svg"), element(&window, "html"));
        let rect = SvgRectElement::downcast(&element(&window, "rect")).unwrap();
        let line = SvgLineElement::downcast(&element(&window, "line")).unwrap();
        let (width, height) = (rect.width().base_val(), rect.height().base_val());

        // In em, from the font size of the parent, of the element itself, and from a style sheet.
        assert_eq!((width.value(), line.get_total_length().unwrap()), (20.0, 50.0));
        svg.set_attribute("style", "font-size: 20px").unwrap();
        assert_eq!((width.value(), line.get_total_length().unwrap()), (40.0, 100.0));
        rect.set_attribute("style", "font-size: 5px").unwrap();
        assert_eq!((width.value(), line.get_total_length().unwrap()), (10.0, 100.0));
        rect.remove_attribute("style").unwrap();
        let sheet = window.document().create_element("style", None).unwrap();
        sheet.set_text_content(Some("svg { font-size: 30px !important }")).unwrap();
        root.append_child(&sheet).unwrap();
        assert_eq!((width.value(), line.get_total_length().unwrap()), (60.0, 150.0));
        sheet.remove().unwrap();
        assert_eq!(width.value(), 40.0);

        // In rem, from the font size of the root.
        assert_eq!(height.value(), 32.0);
        root.set_attribute("style", "font-size: 8px").unwrap();
        assert_eq!(height.value(), 16.0);

        // Into em. The number stays what it was when the font size changes, and the next conversion takes the new size.
        assert_eq!(forty_pixels_in_em(&width), 2.0);
        svg.set_attribute("style", "font-size: 10px").unwrap();
        assert_eq!((width.value_in_specified_units(), width.value()), (2.0, 20.0));
        assert_eq!(forty_pixels_in_em(&width), 4.0);
    }
}
