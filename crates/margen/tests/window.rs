//! The Window: a document from content and settings, the engines it runs, and what is not loaded or run.
//!
//! One test, which makes its windows on its own thread (tests/threads.rs makes them on others).

use margen::html::HtmlSelectElement;
use margen::{Engine, Window, WindowInit};

fn window(html: &str, engines: Vec<Engine>) -> Window {
    Window::new(WindowInit { html: Some(html.into()), base_url: Some("https://example.com/users/".into()), engines, ..Default::default() }).unwrap()
}

#[test]
fn a_window_holds_a_document_made_from_its_content_and_settings() {
    // Without content the document is empty; with it, the content is parsed as a browser parses a page, and relative URLs resolve against the base URL.
    let empty = Window::new(WindowInit::default()).unwrap();
    assert!(empty.document().first_child().is_none(), "nothing to parse, nothing in the document");
    assert_eq!(empty.document().url(), "about:blank");
    let w = window("<!doctype html><article class=card><h1>Hello</h1><a href=leo>Profile</a></article>", vec![]);
    let document = w.document();
    assert_eq!(document.url(), "https://example.com/users/");
    let card = document.query_selector(".card").unwrap().expect("the article is in the document");
    assert_eq!(card.tag_name(), "ARTICLE");
    let link = card.query_selector("a").unwrap().unwrap();
    assert_eq!(link.get_attribute("href").unwrap().as_deref(), Some("leo"));
    card.class_list().add(&["active"]).unwrap();
    assert_eq!(card.get_attribute("class").unwrap().as_deref(), Some("card active"));

    // The settings.
    assert_eq!((w.inner_width(), w.inner_height(), w.device_pixel_ratio()), (1280, 720, 1.0));
    let small = Window::new(WindowInit { width: 320, height: 200, device_pixel_ratio: 2.0, ..Default::default() }).unwrap();
    assert_eq!((small.inner_width(), small.inner_height(), small.device_pixel_ratio()), (320, 200, 2.0));
    assert!(Window::new(WindowInit { width: 0, ..Default::default() }).is_err(), "a viewport needs a size");
    let bad = Window::new(WindowInit { color_scheme: Some("sepia".into()), ..Default::default() }).err().unwrap();
    assert_eq!(bad.name, "TypeError");

    // Without the Style engine there are no computed styles, and the error says what to add.
    let error = w.get_computed_style(&card, None).err().expect("no Style engine");
    assert_eq!(error.name, "NotSupportedError");
    assert!(error.message.contains("MARGEN_ENGINE_STYLE"), "{}", error.message);
    assert!(!w.has_engine(Engine::Style));

    // With it, computed styles follow the cascade and the window's settings.
    let styled = Window::new(WindowInit {
        html: Some("<style>p { color: rebeccapurple; width: 50vw } @media (prefers-color-scheme: dark) { p { color: white } }</style>\
               <p style='margin-left: 2em'>text</p>"
            .into()),
        width: 800,
        color_scheme: Some("dark".into()),
        engines: vec![Engine::Style],
        ..Default::default()
    })
    .unwrap();
    assert!(styled.has_engine(Engine::Style));
    let p = styled.document().query_selector("p").unwrap().unwrap();
    let style = styled.get_computed_style(&p, None).unwrap();
    assert_eq!(style.get_property_value("color").unwrap(), "rgb(255, 255, 255)", "the dark colour scheme applies");
    assert_eq!(style.get_property_value("width").unwrap(), "400px", "50vw of an 800 pixel viewport");
    assert_eq!(style.get_property_value("margin-left").unwrap(), "32px");
    p.set_attribute("style", "margin-left: 1em").unwrap();
    assert_eq!(style.get_property_value("margin-left").unwrap(), "16px", "the declaration is live");

    // A window reads the CSS that an engine page and every crate read: they have the same settings (SettingsProfile.cpp of the
    // cssparse crate). One property of each switch.
    p.set_attribute(
        "style",
        "block-step-size: 10px; overflow-clip-margin: 5px; max-lines: 3; font-synthesis-style: oblique-only; \
         text-spacing-trim: trim-all; text-group-align: center; scrollbar-color: red blue; text-justify: inter-word; display: ruby; \
         corner-top-left-shape: scoop; word-break: auto-phrase; object-view-box: inset(1px); baseline-source: last",
    )
    .unwrap();
    for (name, value) in [
        ("block-step-size", "10px"),
        ("overflow-clip-margin", "5px"),
        ("max-lines", "3"),
        ("font-synthesis-style", "oblique-only"),
        ("text-spacing-trim", "trim-all"),
        ("text-group-align", "center"),
        ("scrollbar-color", "rgb(255, 0, 0) rgb(0, 0, 255)"),
        ("text-justify", "inter-word"),
        ("display", "ruby"),
        ("corner-top-left-shape", "superellipse(-1)"),
        ("word-break", "auto-phrase"),
        ("object-view-box", "inset(1px)"),
        ("baseline-source", "last"),
    ] {
        assert_eq!(style.get_property_value(name).unwrap(), value, "{name}");
    }

    // Layout runs on Style, in any order (tests/geometry.rs tests what it answers); without Style the error says what to
    // add.
    assert!(!styled.has_engine(Engine::Layout));
    let laid_out = Window::new(WindowInit { engines: vec![Engine::Layout, Engine::Style], ..Default::default() }).unwrap();
    assert!(laid_out.has_engine(Engine::Layout) && laid_out.has_engine(Engine::Style));
    let error = Window::new(WindowInit { engines: vec![Engine::Layout], ..Default::default() }).err().unwrap();
    assert_eq!(error.name, "NotSupportedError");
    assert!(error.message.contains("Layout needs Style: add MARGEN_ENGINE_STYLE"), "{}", error.message);

    // Nothing is fetched and no script runs: a linked style sheet does not apply, a script stays in the tree as text and
    // an event handler attribute stays an attribute.
    let page = window(
        "<link rel=stylesheet href='https://example.com/site.css'><style>b { color: green }</style>\
         <script>document.body.textContent = 'changed'</script><b onclick='alert(1)'>kept</b>",
        vec![Engine::Style],
    );
    let doc = page.document();
    let b = doc.query_selector("b").unwrap().unwrap();
    assert_eq!(b.text_content().as_deref(), Some("kept"), "the script did not run");
    assert_eq!(b.get_attribute("onclick").unwrap().as_deref(), Some("alert(1)"));
    let script = doc.query_selector("script").unwrap().unwrap();
    assert_eq!(script.text_content().as_deref(), Some("document.body.textContent = 'changed'"));
    assert_eq!(page.get_computed_style(&b, None).unwrap().get_property_value("color").unwrap(), "rgb(0, 128, 0)", "inline style applies");

    // What a page in a WebKit browser has: date inputs, and shadow trees written in the HTML.
    let page = window(
        "<input type=date min=2026-02-01 value=2026-01-01><div><template shadowrootmode=open><p>in the shadow tree</p></template></div>",
        vec![],
    );
    assert!(page.document().query_selector("input:out-of-range").unwrap().is_some(), "the date is before the first one allowed");
    assert!(page.document().query_selector("template").unwrap().is_none(), "the template became the shadow tree of the <div>");

    // Enabling an option selects it when the drop-down had only disabled ones; a selection that was cleared stays cleared.
    let page = window("<select><option>a</option><option disabled>b</option></select><select><option disabled>a</option></select><select></select>", vec![]);
    let selects = page.document().query_selector_all("select").unwrap();
    let select = |i| HtmlSelectElement::downcast(&selects.item(i).unwrap().unwrap()).unwrap();
    let option = |select: &HtmlSelectElement| select.query_selector("option[disabled]").unwrap().unwrap();
    let (cleared, all_disabled) = (select(0), select(1));
    cleared.set_selected_index(-1).unwrap();
    option(&cleared).remove_attribute("disabled").unwrap();
    cleared.query_selector("option").unwrap().unwrap().set_attribute("disabled", "").unwrap();
    assert_eq!(cleared.selected_index(), -1);
    assert_eq!(all_disabled.selected_index(), -1, "a disabled option is not selected by default");
    option(&all_disabled).remove_attribute("disabled").unwrap();
    assert_eq!(all_disabled.selected_index(), 0);
    let (filled, group) = (select(2), page.document().create_element("optgroup", None).unwrap());
    group.append_child(&page.document().create_element("option", None).unwrap()).unwrap();
    filled.append_child(&group).unwrap();
    group.set_attribute("disabled", "").unwrap();
    assert_eq!(filled.selected_index(), 0, "an option that is disabled after it was selected stays selected");

    // The other content types.
    let xhtml = Window::new(WindowInit { html: Some("<html xmlns='http://www.w3.org/1999/xhtml'><body><p>x</p></body></html>".into()), content_type: Some("application/xhtml+xml".into()), ..Default::default() }).unwrap();
    assert_eq!(xhtml.document().query_selector("p").unwrap().unwrap().tag_name(), "p", "XHTML keeps the case it was written in");
    assert!(Window::new(WindowInit { content_type: Some("text/plain".into()), ..Default::default() }).is_err());

    // A window made on another thread works, and so does using one from a thread other than the one that made it: the
    // engine runs on a thread of its own, and every call is handed to it (tests/threads.rs tests that in depth).
    let other = std::thread::spawn(|| Window::new(WindowInit { html: Some("<p>elsewhere</p>".into()), ..Default::default() }).unwrap()).join().unwrap();
    assert_eq!(other.document().query_selector("p").unwrap().unwrap().text_content().as_deref(), Some("elsewhere"));
}
