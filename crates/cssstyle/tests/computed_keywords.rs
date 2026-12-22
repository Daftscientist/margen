//! Computed values read through `getComputedStyle()` for the cases of three conformance-gap groups: `overflow: clip` next to a
//! scrolling axis, the logical keywords of `background-position-x` and `-y`, and lengths copied with `inherit`. The
//! expectations come from web-platform-tests (`css/css-overflow/parsing/overflow-computed.html`,
//! `css/css-backgrounds/parsing/background-position-{x,y}-computed.html` and the `margin-padding-clear/*-inherit-001`
//! reftests). There is no render tree here, so a margin keeps its percentage instead of resolving to pixels.

use cssstyle::cssom::get_computed_style;
use domtree::Document;

/// The computed value of `property` on a `div` whose inline style sets `property` to `value`. The element has a 40px font, the
/// same as the web-platform-tests helper, so `1em` is 40px.
fn computed(property: &str, value: &str) -> String {
    let doc = Document::new("http://example.test/");
    cssstyle::set_viewport(&doc, 800, 600);
    markdom::parse_html_document(&doc, "<!DOCTYPE html><div id=target style='font-size: 40px'></div>").unwrap();
    let target = doc.node().query_selector("#target").unwrap().unwrap();
    let style = get_computed_style(&target, "").unwrap();
    cssstyle::cssom::inline_style(&target)
        .set_property(property, value)
        .unwrap();
    style.property(property).unwrap()
}

/// Checks `property: value` computes to `expected`, collecting every mismatch so one run names all of them.
fn check(cases: &[(&str, &str, &str)]) {
    let wrong: Vec<String> = cases
        .iter()
        .filter_map(|&(property, value, expected)| {
            let actual = computed(property, value);
            (actual != expected).then(|| format!("{property}: {value} computes to {actual:?}, expected {expected:?}"))
        })
        .collect();
    assert!(wrong.is_empty(), "{}", wrong.join("\n"));
}

#[test]
fn background_position_resolves_logical_keywords_in_a_list() {
    // x-start and x-end are physical offsets at computed-value time (the writing mode is known by then). The same
    // web-platform-tests file also lists a lone "x-start" as keeping its keyword, which contradicts the list case; the list
    // case is the one kept (see docs/plans/gaps/css-computed-value-keywords.md).
    check(&[
        ("background-position-x", "left", "0%"),
        ("background-position-x", "right", "100%"),
        ("background-position-x", "center", "50%"),
        ("background-position-x", "0.5em", "20px"),
        ("background-position-x", "right -10px", "calc(100% + 10px)"),
        ("background-position-x", "0.5em, x-start, x-end", "20px, 0%, 100%"),
        ("background-position-y", "0.5em, y-start, y-end", "20px, 0%, 100%"),
    ]);
}

/// The computed value of `property` on `#child` when `#parent` sets `parent_style` and `#child` sets `child_style`.
fn computed_in_child(parent_style: &str, child_style: &str, property: &str) -> String {
    let doc = Document::new("http://example.test/");
    cssstyle::set_viewport(&doc, 800, 600);
    markdom::parse_html_document(
        &doc,
        &format!("<!DOCTYPE html><div id=parent style='{parent_style}'><div id=child style='{child_style}'></div></div>"),
    )
    .unwrap();
    let child = doc.node().query_selector("#child").unwrap().unwrap();
    get_computed_style(&child, "").unwrap().property(property).unwrap()
}

#[test]
fn inherit_copies_the_parents_computed_length_not_the_em_value() {
    // CSS 2.1 6.2.1: "inherit" takes the parent's computed value, a length in pixels, so the child's own font size does not
    // change it. margin-em-inherit-001, padding-em-inherit-001 and margin-percentage-inherit-001 of web-platform-tests.
    let margin = computed_in_child("font-size: 28px; margin: 2em 3em 1em 4em", "font-size: 40px; margin: inherit", "margin");
    assert_eq!(margin, "56px 84px 28px 112px");
    let padding = computed_in_child("font-size: 24px; padding: 2em 3em 1em 4em", "font-size: 32px; padding: inherit", "padding-left");
    assert_eq!(padding, "96px");
    // A percentage stays a percentage when inherited; layout then resolves it against the child's own containing block.
    let percent = computed_in_child("width: 400px; margin: 15%", "margin: inherit", "margin-left");
    assert_eq!(percent, "15%");
}

#[test]
fn overflow_clip_stays_clip_next_to_a_scrolling_axis() {
    check(&[
        ("overflow", "auto clip", "auto clip"),
        ("overflow", "clip auto", "clip auto"),
        ("overflow", "clip hidden", "clip hidden"),
        ("overflow", "clip scroll", "clip scroll"),
        ("overflow", "hidden clip", "hidden clip"),
        ("overflow", "scroll clip", "scroll clip"),
        ("overflow", "clip clip", "clip"),
        ("overflow", "clip visible", "clip visible"),
        ("overflow", "visible clip", "visible clip"),
        // visible still becomes auto next to a scrolling axis.
        ("overflow", "visible hidden", "auto hidden"),
        ("overflow", "scroll visible", "scroll auto"),
        ("overflow", "hidden visible", "hidden auto"),
    ]);
}

#[test]
fn anchor_center_is_a_value_of_the_self_properties_only() {
    // css/css-align/parsing/align-items-invalid.html and justify-items-invalid.html. The cssparse crate parses without the
    // anchor positioning setting, which turns the keyword off everywhere, so this is checked on a document.
    check(&[
        ("align-self", "anchor-center", "anchor-center"),
        ("align-self", "safe anchor-center", "safe anchor-center"),
        ("justify-self", "anchor-center", "anchor-center"),
        ("justify-self", "unsafe anchor-center", "unsafe anchor-center"),
        ("align-items", "safe center", "safe center"),
        ("justify-items", "safe center", "safe center"),
    ]);
    for property in ["align-items", "justify-items"] {
        let initial = computed(property, "");
        for value in ["anchor-center", "safe anchor-center", "unsafe anchor-center"] {
            assert_eq!(computed(property, value), initial, "{property}: {value}");
        }
    }
}
