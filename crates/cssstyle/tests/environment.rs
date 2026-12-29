//! The screen a page is shown on: colour scheme, media type, page zoom and device pixel ratio are the host's to set, and
//! changing them re-evaluates media queries and recomputes values that were already read.

use cssstyle::{computed_value, environment, set_environment, set_viewport, ColorScheme, Contrast, Environment, MediaType, PointingDevice};
use domtree::{Document, Node};

const RED: &str = "rgb(255, 0, 0)";
const GREEN: &str = "rgb(0, 128, 0)";
const BLUE: &str = "rgb(0, 0, 255)";
const BLACK: &str = "rgb(0, 0, 0)";
const WHITE: &str = "rgb(255, 255, 255)";

/// A document parsed from `markup`, shown on `environment`.
fn document(markup: &str, environment: Environment) -> Document {
    let doc = Document::new("http://example.test/");
    // Giving the environment first also registers the style layer before the parser inserts the style sheets.
    set_environment(&doc, &environment).unwrap();
    markdom::parse_html_document(&doc, markup).unwrap();
    doc
}

fn element(doc: &Document, selector: &str) -> Node {
    doc.node().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

fn value(doc: &Document, selector: &str, property: &str) -> String {
    computed_value(&element(doc, selector), property).unwrap()
}

fn screen() -> Environment {
    Environment::new(800, 600)
}

fn dark() -> Environment {
    Environment { color_scheme: ColorScheme::Dark, ..screen() }
}

#[test]
fn the_environment_reads_back_what_was_set() {
    let doc = Document::new("http://example.test/");
    assert_eq!(environment(&doc), None);
    let wanted = Environment { width: 1280, height: 720, page_zoom: 1.5, device_pixel_ratio: 2.0, color_scheme: ColorScheme::Dark, media_type: MediaType::Print, contrast: Contrast::More, reduced_motion: true, forced_colors: true, pointer: Some(PointingDevice::TOUCH), second_pointer: Some(PointingDevice::MOUSE) };
    set_environment(&doc, &wanted).unwrap();
    assert_eq!(environment(&doc), Some(wanted));
    // set_viewport changes the size and keeps the rest.
    set_viewport(&doc, 640, 480);
    assert_eq!(environment(&doc), Some(Environment { width: 640, height: 480, ..wanted }));
    // A factor that is not above zero is refused, and nothing changes.
    assert!(set_environment(&doc, &Environment { page_zoom: 0.0, ..wanted }).is_err());
    assert!(set_environment(&doc, &Environment { device_pixel_ratio: -1.0, ..wanted }).is_err());
    assert_eq!(environment(&doc), Some(Environment { width: 640, height: 480, ..wanted }));
}

#[test]
fn prefers_color_scheme_follows_the_host() {
    let doc = document(
        "<!DOCTYPE html><style>p { color: black } @media (prefers-color-scheme: dark) { p { color: white } } \
         @media (prefers-color-scheme: light) { p { background-color: red } }</style><p id=p>text</p>",
        screen(),
    );
    assert_eq!((value(&doc, "#p", "color"), value(&doc, "#p", "background-color")), (BLACK.to_string(), RED.to_string()));
    set_environment(&doc, &dark()).unwrap();
    assert_eq!((value(&doc, "#p", "color"), value(&doc, "#p", "background-color")), (WHITE.to_string(), "rgba(0, 0, 0, 0)".to_string()));
    set_environment(&doc, &screen()).unwrap();
    assert_eq!(value(&doc, "#p", "color"), BLACK);
}

#[test]
fn color_scheme_picks_the_dark_half_of_light_dark_and_the_system_colours() {
    let markup = "<!DOCTYPE html><style>html { color-scheme: light dark } \
        #p { color: light-dark(red, blue); background-color: Canvas } #q { color: CanvasText } \
        #only-dark { color-scheme: dark; color: light-dark(red, blue); background-color: Canvas } \
        #only-light { color-scheme: light; color: light-dark(red, blue); background-color: Canvas }</style>\
        <p id=p>p</p><p id=q>q</p><p id=only-dark>d</p><p id=only-light>l</p>";
    let doc = document(markup, screen());
    assert_eq!((value(&doc, "#p", "color"), value(&doc, "#p", "background-color")), (RED.to_string(), WHITE.to_string()));
    assert_eq!(value(&doc, "#q", "color"), BLACK);

    set_environment(&doc, &dark()).unwrap();
    // `light dark` follows the host.
    assert_eq!((value(&doc, "#p", "color"), value(&doc, "#p", "background-color")), (BLUE.to_string(), "rgb(30, 30, 30)".to_string()));
    assert_eq!(value(&doc, "#q", "color"), WHITE);
    // A single scheme is fixed whatever the host prefers.
    assert_eq!((value(&doc, "#only-dark", "color"), value(&doc, "#only-light", "color")), (BLUE.to_string(), RED.to_string()));
    assert_eq!(value(&doc, "#only-light", "background-color"), WHITE);

    set_environment(&doc, &screen()).unwrap();
    assert_eq!(value(&doc, "#p", "color"), RED);
    assert_eq!(value(&doc, "#only-dark", "color"), BLUE);
    assert_eq!(value(&doc, "#only-dark", "background-color"), "rgb(30, 30, 30)");
}

#[test]
fn a_page_that_does_not_ask_for_a_dark_scheme_stays_light() {
    let doc = document("<!DOCTYPE html><style>p { color: light-dark(red, blue); background-color: Canvas }</style><p id=p>text</p>", dark());
    // Without `color-scheme`, the page only supports light: a dark host does not change it.
    assert_eq!((value(&doc, "#p", "color"), value(&doc, "#p", "background-color")), (RED.to_string(), WHITE.to_string()));
}

#[test]
fn links_take_the_colour_of_the_scheme() {
    let doc = document("<!DOCTYPE html><style>html { color-scheme: light dark }</style><a id=a href=\"/x\">link</a>", screen());
    assert_eq!(value(&doc, "#a", "color"), "rgb(0, 0, 238)");
    set_environment(&doc, &dark()).unwrap();
    assert_eq!(value(&doc, "#a", "color"), "rgb(158, 158, 255)");
}

#[test]
fn the_print_media_type_switches_the_rules_that_apply() {
    let doc = document(
        "<!DOCTYPE html><style>@media screen { p { color: blue } } @media print { p { color: red } .noprint { display: none } } \
         @media (min-width: 700px) { p { margin-left: 5px } }</style><p id=p class=noprint>text</p>",
        screen(),
    );
    assert_eq!((value(&doc, "#p", "color"), value(&doc, "#p", "display")), (BLUE.to_string(), "block".to_string()));
    set_environment(&doc, &Environment { media_type: MediaType::Print, ..screen() }).unwrap();
    assert_eq!((value(&doc, "#p", "color"), value(&doc, "#p", "display")), (RED.to_string(), "none".to_string()));
    // The viewport media features still measure the page.
    assert_eq!(value(&doc, "#p", "margin-left"), "5px");
    set_environment(&doc, &screen()).unwrap();
    assert_eq!((value(&doc, "#p", "color"), value(&doc, "#p", "display")), (BLUE.to_string(), "block".to_string()));
}

#[test]
fn the_device_pixel_ratio_drives_resolution_queries_and_border_snapping() {
    let doc = document(
        "<!DOCTYPE html><style>p { color: black; border-left: 0.3px solid; border-right: 1.3px solid } \
         @media (min-resolution: 2dppx) { p { color: green } } @media (-webkit-min-device-pixel-ratio: 3) { p { color: blue } } \
         @media (max-resolution: 1dppx) { p { margin-left: 1px } }</style><p id=p>text</p>",
        screen(),
    );
    // A border is at least one device pixel wide and never a fraction of one.
    let borders = |doc: &Document| (value(doc, "#p", "border-left-width"), value(doc, "#p", "border-right-width"));
    assert_eq!(value(&doc, "#p", "color"), BLACK);
    assert_eq!(value(&doc, "#p", "margin-left"), "1px");
    assert_eq!(borders(&doc), ("1px".to_string(), "1px".to_string()));

    set_environment(&doc, &Environment { device_pixel_ratio: 2.0, ..screen() }).unwrap();
    assert_eq!(value(&doc, "#p", "color"), GREEN);
    assert_eq!(value(&doc, "#p", "margin-left"), "0px");
    assert_eq!(borders(&doc), ("0.5px".to_string(), "1px".to_string()));

    set_environment(&doc, &Environment { device_pixel_ratio: 4.0, ..screen() }).unwrap();
    assert_eq!(value(&doc, "#p", "color"), BLUE);
    assert_eq!(borders(&doc), ("0.25px".to_string(), "1.25px".to_string()));

    set_environment(&doc, &screen()).unwrap();
    assert_eq!(value(&doc, "#p", "color"), BLACK);
    assert_eq!(borders(&doc), ("1px".to_string(), "1px".to_string()));
}

#[test]
fn page_zoom_leaves_the_page_less_room_and_keeps_computed_values_in_css_pixels() {
    let doc = document(
        "<!DOCTYPE html><style>html { font-size: 20px } #p { width: 10vw; height: 100px; margin-left: 2em; border-top: medium solid } \
         @media (min-width: 500px) { #p { color: green } } @media (max-width: 400px) { #p { color: blue } } \
         @media (min-height: 500px) { #p { padding-left: 1px } }</style><p id=p>text</p>",
        screen(),
    );
    let read = |doc: &Document| ["width", "height", "margin-left", "border-top-width", "color", "padding-left", "font-size"].map(|property| value(doc, "#p", property));
    assert_eq!(read(&doc), ["80px", "100px", "40px", "3px", GREEN, "1px", "20px"].map(String::from));

    // At 200% an 800 x 600 window shows 400 x 300 CSS pixels.
    set_environment(&doc, &Environment { page_zoom: 2.0, ..screen() }).unwrap();
    assert_eq!(read(&doc), ["40px", "100px", "40px", "3px", BLUE, "0px", "20px"].map(String::from));

    // At 50% it shows 1600 x 1200.
    set_environment(&doc, &Environment { page_zoom: 0.5, ..screen() }).unwrap();
    assert_eq!(read(&doc), ["160px", "100px", "40px", "3px", GREEN, "1px", "20px"].map(String::from));

    set_environment(&doc, &screen()).unwrap();
    assert_eq!(read(&doc)[0], "80px");
}

#[test]
fn the_default_font_size_does_not_depend_on_zoom_or_scale() {
    let doc = document("<!DOCTYPE html><p id=p>text</p><pre id=pre>x</pre>", Environment { page_zoom: 2.0, device_pixel_ratio: 2.0, ..screen() });
    assert_eq!((value(&doc, "#p", "font-size"), value(&doc, "#pre", "font-size")), ("16px".to_string(), "13px".to_string()));
}

#[test]
fn printing_ends_page_zoom() {
    let doc = document("<!DOCTYPE html><style>@media (min-width: 700px) { p { color: green } }</style><p id=p>text</p>", Environment { page_zoom: 2.0, ..screen() });
    assert_eq!(value(&doc, "#p", "color"), BLACK);
    set_environment(&doc, &Environment { page_zoom: 2.0, media_type: MediaType::Print, ..screen() }).unwrap();
    assert_eq!(value(&doc, "#p", "color"), GREEN);
}

/// Which of `queries` match on `environment`.
fn matching<'a>(environment: Environment, queries: &[&'a str]) -> Vec<&'a str> {
    let doc = document("<!DOCTYPE html>", environment);
    queries.iter().copied().filter(|query| cssstyle::cssom::match_media(&doc, query).unwrap().matches()).collect()
}

#[test]
fn an_ordinary_screen_has_no_preferences_and_no_pointer() {
    let queries = [
        "(prefers-contrast: no-preference)",
        "(prefers-contrast)",
        "(prefers-reduced-motion: no-preference)",
        "(prefers-reduced-motion)",
        "(forced-colors: none)",
        "(forced-colors)",
        "(pointer: none)",
        "(pointer)",
        "(hover: none)",
        "(any-pointer: none)",
        "(any-hover)",
    ];
    assert_eq!(
        matching(screen(), &queries),
        [
            "(prefers-contrast: no-preference)",
            "(prefers-reduced-motion: no-preference)",
            "(forced-colors: none)",
            "(pointer: none)",
            "(hover: none)",
            "(any-pointer: none)",
        ]
    );
}

#[test]
fn contrast_motion_and_forced_colours_follow_the_user() {
    let contrast = ["(prefers-contrast)", "(prefers-contrast: more)", "(prefers-contrast: less)", "(prefers-contrast: custom)"];
    assert_eq!(matching(Environment { contrast: Contrast::More, ..screen() }, &contrast), ["(prefers-contrast)", "(prefers-contrast: more)"]);
    assert_eq!(matching(Environment { contrast: Contrast::Less, ..screen() }, &contrast), ["(prefers-contrast)", "(prefers-contrast: less)"]);
    // A forced palette is a contrast of its own, unless the user also asks for more or less.
    assert_eq!(matching(Environment { forced_colors: true, ..screen() }, &contrast), ["(prefers-contrast)", "(prefers-contrast: custom)"]);
    assert_eq!(
        matching(Environment { forced_colors: true, contrast: Contrast::More, ..screen() }, &contrast),
        ["(prefers-contrast)", "(prefers-contrast: more)"]
    );
    let forced = ["(forced-colors)", "(forced-colors: active)", "(forced-colors: none)"];
    assert_eq!(matching(Environment { forced_colors: true, ..screen() }, &forced), ["(forced-colors)", "(forced-colors: active)"]);
    let motion = ["(prefers-reduced-motion)", "(prefers-reduced-motion: reduce)", "(prefers-reduced-motion: no-preference)"];
    assert_eq!(matching(Environment { reduced_motion: true, ..screen() }, &motion), ["(prefers-reduced-motion)", "(prefers-reduced-motion: reduce)"]);
}

#[test]
fn pointer_queries_ask_the_first_device_and_any_queries_both() {
    let queries = [
        "(pointer: fine)",
        "(pointer: coarse)",
        "(hover: hover)",
        "(hover: none)",
        "(any-pointer: fine)",
        "(any-pointer: coarse)",
        "(any-hover: hover)",
    ];
    assert_eq!(
        matching(Environment { pointer: Some(PointingDevice::MOUSE), ..screen() }, &queries),
        ["(pointer: fine)", "(hover: hover)", "(any-pointer: fine)", "(any-hover: hover)"]
    );
    assert_eq!(
        matching(Environment { pointer: Some(PointingDevice::TOUCH), ..screen() }, &queries),
        ["(pointer: coarse)", "(hover: none)", "(any-pointer: coarse)"]
    );
    // A tablet with a mouse next to it.
    assert_eq!(
        matching(Environment { pointer: Some(PointingDevice::TOUCH), second_pointer: Some(PointingDevice::MOUSE), ..screen() }, &queries),
        ["(pointer: coarse)", "(hover: none)", "(any-pointer: fine)", "(any-pointer: coarse)", "(any-hover: hover)"]
    );
}

#[test]
fn a_new_preference_restyles_what_was_already_read() {
    let doc = document(
        "<!DOCTYPE html><style>p { color: black } @media (prefers-reduced-motion) { p { color: red } } \
         @media (hover) and (pointer: fine) { p { color: green } }</style><p id=p>text</p>",
        screen(),
    );
    assert_eq!(value(&doc, "#p", "color"), BLACK);
    set_environment(&doc, &Environment { reduced_motion: true, ..screen() }).unwrap();
    assert_eq!(value(&doc, "#p", "color"), RED);
    set_environment(&doc, &Environment { pointer: Some(PointingDevice::MOUSE), ..screen() }).unwrap();
    assert_eq!(value(&doc, "#p", "color"), GREEN);
    set_environment(&doc, &screen()).unwrap();
    assert_eq!(value(&doc, "#p", "color"), BLACK);
}
