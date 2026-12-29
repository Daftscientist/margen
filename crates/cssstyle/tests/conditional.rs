//! The conditional and cascade at-rules (`@media`, `@supports`, `@container`, `@layer`, `@property`) in the cascade, the
//! `CSS` namespace (`supports`, `escape`, `registerProperty`), and `matchMedia()` with its change events.

use cssstyle::cssom::{css, match_media, MediaQueryListChange, PropertyDefinition};
use cssstyle::{computed_value, set_environment, ColorScheme, Environment, MediaType};
use domtree::{Document, DomError, Node};
use std::sync::{Arc, Mutex};

const RED: &str = "rgb(255, 0, 0)";
const GREEN: &str = "rgb(0, 128, 0)";
const BLUE: &str = "rgb(0, 0, 255)";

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

fn value(doc: &Document, selector: &str, property: &str) -> String {
    computed_value(&element(doc, selector), property).unwrap()
}

#[test]
fn supports_rules_apply_when_the_engine_parses_their_condition() {
    let doc = document(
        "<!DOCTYPE html><style>\
           @supports (display: grid) { #a { color: green } }\
           @supports (display: no-such-value) { #a { color: red } }\
           @supports not (color: nonsense) { #b { color: green } }\
           @supports selector(:has(p)) and (margin: 1px) { #c { color: green } }\
           @supports (no-such-property: 1) or (display: flex) { #d { color: green } }\
         </style><p id=a>a</p><p id=b>b</p><p id=c>c</p><p id=d>d</p>",
    );
    for id in ["#a", "#b", "#c", "#d"] {
        assert_eq!(value(&doc, id, "color"), GREEN, "{id}");
    }
}

#[test]
fn the_css_namespace_answers_as_the_web_does() {
    let doc = document("<!DOCTYPE html><p>text</p>");
    assert!(css::supports(&doc, "display", "grid"));
    assert!(css::supports(&doc, "--anything", "at all"));
    assert!(!css::supports(&doc, "display", "nonsense"));
    assert!(!css::supports(&doc, "no-such-property", "1"));
    assert!(css::supports_condition(&doc, "(display: flex) and (not (color: nonsense))"));
    assert!(css::supports_condition(&doc, "selector(div > p)"));
    assert!(!css::supports_condition(&doc, "(display: nonsense)"));
    assert_eq!(css::escape("a b"), "a\\ b");
    assert_eq!(css::escape("1st"), "\\31 st");
}

#[test]
fn cascade_layers_order_the_cascade() {
    let doc = document(
        "<!DOCTYPE html><style>\
           @layer base, theme;\
           @layer theme { p { color: green; margin-left: 2px } }\
           @layer base { p { color: red; margin-left: 1px; padding-left: 1px } #b { color: red } }\
           #b { color: blue }\
           @layer theme { #c { color: red !important } }\
           @layer base { #c { color: green !important } }\
         </style><p id=a>a</p><p id=b>b</p><p id=c>c</p>",
    );
    // The later layer in the statement wins, whatever the order of the blocks.
    assert_eq!(value(&doc, "#a", "color"), GREEN);
    assert_eq!(value(&doc, "#a", "margin-left"), "2px");
    assert_eq!(value(&doc, "#a", "padding-left"), "1px");
    // Unlayered styles beat every layer.
    assert_eq!(value(&doc, "#b", "color"), BLUE);
    // For important declarations the order is reversed: the earlier layer wins.
    assert_eq!(value(&doc, "#c", "color"), GREEN);
}

#[test]
fn a_layer_added_through_the_cssom_takes_its_place() {
    let doc = document("<!DOCTYPE html><style>@layer one { p { color: red } }</style><p id=p>text</p>");
    let sheet = cssstyle::cssom::StyleSheet::of(&element(&doc, "style")).unwrap();
    assert_eq!(value(&doc, "#p", "color"), RED);
    sheet.insert_rule("@layer two { p { color: green } }", 1).unwrap();
    assert_eq!(value(&doc, "#p", "color"), GREEN);
    // Declaring the order first puts `two` before `one`.
    sheet.insert_rule("@layer two, one;", 0).unwrap();
    assert_eq!(value(&doc, "#p", "color"), RED);
}

#[test]
fn registered_properties_have_a_syntax_an_initial_value_and_their_own_inheritance() {
    let doc = document(
        "<!DOCTYPE html><style>\
           @property --size { syntax: '<length>'; inherits: false; initial-value: 4px }\
           @property --tint { syntax: '<color>'; inherits: true; initial-value: red }\
           #outer { --size: 2em; --tint: blue; font-size: 10px }\
           #inner { --tint: not-a-colour; margin-left: var(--size); color: var(--tint) }\
         </style><div id=outer><p id=inner>text</p></div>",
    );
    // A registered length is computed (2em is 20px); it does not inherit, so the child has the initial value.
    assert_eq!(value(&doc, "#outer", "--size"), "20px");
    assert_eq!(value(&doc, "#inner", "--size"), "4px");
    assert_eq!(value(&doc, "#inner", "margin-left"), "4px");
    // A value that does not match the syntax is invalid at computed-value time: an inherited property inherits.
    assert_eq!(value(&doc, "#inner", "--tint"), BLUE);
    assert_eq!(value(&doc, "#inner", "color"), BLUE);
}

#[test]
fn css_register_property_registers_for_the_document() {
    let doc = document("<!DOCTYPE html><style>#p { --gap: 1em; padding-left: var(--gap) } #d { --gap: 3px }</style><div id=d><p id=p>text</p><span id=s>s</span></div>");
    // Unregistered, the value is kept as written and inherits.
    assert_eq!(value(&doc, "#p", "--gap"), "1em");
    assert_eq!(value(&doc, "#s", "--gap"), "3px");
    let definition = PropertyDefinition { name: "--gap".into(), syntax: "<length>".into(), inherits: false, initial_value: Some("5px".into()) };
    css::register_property(&doc, &definition).unwrap();
    assert_eq!(value(&doc, "#p", "--gap"), "16px");
    assert_eq!(value(&doc, "#p", "padding-left"), "16px");
    // It no longer inherits: the span has the initial value.
    assert_eq!(value(&doc, "#s", "--gap"), "5px");
    // The errors of the web: a name registered twice, an invalid name, a syntax without an initial value.
    assert_eq!(css::register_property(&doc, &definition), Err(DomError(13)));
    let bad_name = PropertyDefinition { name: "gap".into(), ..definition.clone() };
    assert_eq!(css::register_property(&doc, &bad_name), Err(DomError(12)));
    let no_initial = PropertyDefinition { name: "--other".into(), initial_value: None, ..definition.clone() };
    assert_eq!(css::register_property(&doc, &no_initial), Err(DomError(12)));
    let universal = PropertyDefinition { name: "--any".into(), syntax: "*".into(), inherits: true, initial_value: None };
    css::register_property(&doc, &universal).unwrap();
}

#[test]
fn container_queries_need_a_container() {
    let doc = document(
        "<!DOCTYPE html><style>\
           #card { container: card / inline-size; --theme: dark }\
           @container (min-width: 0px) { #inside, #outside { color: red } }\
           @container card (min-width: 0px) { #inside { margin-left: 1px } }\
           @container style(--theme: dark) { #inside { color: green } }\
         </style><div id=card><p id=inside>in</p></div><p id=outside>out</p>",
    );
    // A style query asks only the computed style of the container, which there is without layout.
    assert_eq!(value(&doc, "#inside", "color"), GREEN);
    // A size query needs a laid-out container. Outside any container it does not match, as on the web; inside one,
    // without layout here, the container has no size yet, so it does not match either (docs/STUBS.md).
    assert_eq!(value(&doc, "#outside", "color"), "rgb(0, 0, 0)");
    assert_eq!(value(&doc, "#inside", "margin-left"), "0px");
}

#[test]
fn style_queries_compare_colors_and_not_how_they_are_written() {
    let matches = |value: &str, query: &str| {
        let doc = document(&format!(
            "<!DOCTYPE html><style>@property --c {{ syntax: '<color>'; inherits: true; initial-value: transparent }}
             @container style(--c: {query}) {{ p {{ color: green }} }}</style><div style='--c: {value}'><p>text</p></div>"
        ));
        self::value(&doc, "p", "color") == "rgb(0, 128, 0)"
    };
    for black in ["#000", "hsl(0 0 0)", "color(srgb 0 0 0)", "color(display-p3 0 0 0)", "lab(0 0 0)", "oklch(0 0 0)", "oklab(from black l a b)"] {
        assert!(matches(black, "black"), "{black}");
    }
    assert!(!matches("#010000", "black"));
    assert!(!matches("rgb(0 0 0 / 0.5)", "black"));
    // A missing component is not the same as 0.
    for missing in ["hsl(none 0 0)", "color(srgb none 0 0)", "oklab(0 none none)"] {
        assert!(!matches(missing, "black"), "{missing}");
    }
    assert!(matches("color(srgb none 0 0)", "color(srgb none 0 0)"));
    // The hue of a gray does not count, that of any other color does.
    assert!(matches("oklch(50% 0 40)", "oklch(50% 0 200)"));
    assert!(matches("lch(50% 0.001 30)", "lch(50% 0.001 200)"));
    assert!(!matches("oklch(50% 0.2 40)", "oklch(50% 0.2 200)"));
}

#[test]
fn media_rules_and_sheets_follow_the_environment() {
    let doc = document(
        "<!DOCTYPE html><style>\
           @media (prefers-color-scheme: dark) { #a { color: green } }\
           @media print { #b { color: green } }\
           @media (min-resolution: 2dppx) { #c { color: green } }\
           @media (orientation: portrait) { #d { color: green } }\
         </style><style media='(max-width: 500px)'>#e { color: green }</style>\
         <p id=a>a</p><p id=b>b</p><p id=c>c</p><p id=d>d</p><p id=e>e</p>",
    );
    for id in ["#a", "#b", "#c", "#d", "#e"] {
        assert_ne!(value(&doc, id, "color"), GREEN, "{id} before");
    }
    let environment = Environment {
        color_scheme: ColorScheme::Dark,
        media_type: MediaType::Print,
        device_pixel_ratio: 2.0,
        ..Environment::new(400, 900)
    };
    set_environment(&doc, &environment).unwrap();
    for id in ["#a", "#b", "#c", "#d", "#e"] {
        assert_eq!(value(&doc, id, "color"), GREEN, "{id} after");
    }
}

#[test]
fn match_media_answers_for_the_environment_now() {
    let doc = document("<!DOCTYPE html><p>text</p>");
    let wide = match_media(&doc, "(min-width: 700px)").unwrap();
    let dark = match_media(&doc, "(prefers-color-scheme: dark)").unwrap();
    let print = match_media(&doc, "print").unwrap();
    assert_eq!(wide.media(), "(min-width: 700px)");
    assert!(wide.matches());
    assert!(!dark.matches());
    assert!(!print.matches());
    set_environment(&doc, &Environment { color_scheme: ColorScheme::Dark, media_type: MediaType::Print, ..Environment::new(600, 600) }).unwrap();
    assert!(!wide.matches());
    assert!(dark.matches());
    assert!(print.matches());
    // A feature the engine does not know never matches, and is kept as written (Media Queries 4's general-enclosed).
    let unknown = match_media(&doc, "(no-such-feature: 1)").unwrap();
    assert!(!unknown.matches());
    assert_eq!(unknown.media(), "(no-such-feature: 1)");
    // Lists of queries match when any does.
    assert!(match_media(&doc, "(min-width: 9999px), print").unwrap().matches());
    // Only documents answer.
    assert!(match_media(&Document::new("http://example.test/"), "all").unwrap().matches());
}

#[test]
fn match_media_tells_its_listeners_when_the_answer_changes() {
    let doc = document("<!DOCTYPE html><p>text</p>");
    let wide = match_media(&doc, "(min-width: 700px)").unwrap();
    let seen: Arc<Mutex<Vec<MediaQueryListChange>>> = Arc::default();
    let record = seen.clone();
    let listener = wide.add_change_listener(move |change| record.lock().unwrap().push(change.clone()));

    // No change, no event; a change of size that crosses 700px, one event each way.
    cssstyle::set_viewport(&doc, 900, 600);
    assert!(seen.lock().unwrap().is_empty());
    cssstyle::set_viewport(&doc, 600, 600);
    cssstyle::set_viewport(&doc, 650, 600);
    cssstyle::set_viewport(&doc, 800, 600);
    let changes = seen.lock().unwrap().clone();
    assert_eq!(
        changes,
        [
            MediaQueryListChange { media: "(min-width: 700px)".into(), matches: false },
            MediaQueryListChange { media: "(min-width: 700px)".into(), matches: true },
        ]
    );
    // Page zoom changes what the page sees: 800 pixels at 200% are 400 CSS pixels.
    set_environment(&doc, &Environment { page_zoom: 2.0, ..Environment::new(800, 600) }).unwrap();
    assert_eq!(seen.lock().unwrap().len(), 3);
    assert!(!seen.lock().unwrap()[2].matches);

    // A removed listener hears nothing more.
    wide.remove_change_listener(&listener);
    set_environment(&doc, &Environment::new(800, 600)).unwrap();
    assert_eq!(seen.lock().unwrap().len(), 3);
    assert!(wide.matches());
}

#[test]
fn colour_scheme_listeners_can_read_the_new_style() {
    let doc = document("<!DOCTYPE html><style>:root { color-scheme: light dark } p { color: light-dark(red, green) }</style><p id=p>text</p>");
    let dark = match_media(&doc, "(prefers-color-scheme: dark)").unwrap();
    let p = element(&doc, "#p");
    let seen: Arc<Mutex<Vec<(bool, String)>>> = Arc::default();
    let record = seen.clone();
    // A listener runs on the engine thread and may read style there: it sees the new environment.
    let listener = dark.add_change_listener(move |change| {
        record.lock().unwrap().push((change.matches, computed_value(&p, "color").unwrap()));
    });
    assert_eq!(value(&doc, "#p", "color"), RED);
    set_environment(&doc, &Environment { color_scheme: ColorScheme::Dark, ..Environment::new(800, 600) }).unwrap();
    assert_eq!(*seen.lock().unwrap(), [(true, GREEN.to_string())]);
    // Several lists, each told once.
    let light = match_media(&doc, "(prefers-color-scheme: light)").unwrap();
    let count = Arc::new(Mutex::new(0));
    let counter = count.clone();
    let _second = light.add_change_listener(move |_| *counter.lock().unwrap() += 1);
    set_environment(&doc, &Environment::new(800, 600)).unwrap();
    assert_eq!(*count.lock().unwrap(), 1);
    assert_eq!(seen.lock().unwrap()[1], (false, RED.to_string()));
    // The first listener holds an element, and so the document that holds the listener.
    dark.remove_change_listener(&listener);
}

#[test]
fn a_listener_hears_changes_after_the_list_was_dropped() {
    let doc = document("<!DOCTYPE html><p>text</p>");
    let count = Arc::new(Mutex::new(0));
    let counter = count.clone();
    // As `matchMedia(query).addEventListener("change", ...)` on the web, where nobody keeps the list.
    drop(match_media(&doc, "(min-width: 700px)").unwrap().add_change_listener(move |_| *counter.lock().unwrap() += 1));
    cssstyle::set_viewport(&doc, 600, 600);
    assert_eq!(*count.lock().unwrap(), 1);
    cssstyle::set_viewport(&doc, 800, 600);
    assert_eq!(*count.lock().unwrap(), 2);
    // The document frees its listeners, so the closure's counter has one owner again.
    drop(doc);
    assert_eq!(Arc::strong_count(&count), 1);
}

#[test]
fn a_removed_listener_is_freed() {
    let doc = document("<!DOCTYPE html><p>text</p>");
    let held = Arc::new(());
    let kept = held.clone();
    let list = match_media(&doc, "(min-width: 700px)").unwrap();
    let listener = list.add_change_listener(move |_| drop(kept.clone()));
    assert_eq!(Arc::strong_count(&held), 2);
    list.remove_change_listener(&listener);
    drop(listener);
    assert_eq!(Arc::strong_count(&held), 1);
}
