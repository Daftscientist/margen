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

#[test]
fn an_oblique_angle_equal_to_the_default_is_kept() {
    check(&[
        ("font-style", "oblique", "oblique"),
        ("font-style", "oblique 14deg", "oblique 14deg"),
        ("font-style", "oblique calc(7deg * 2)", "oblique 14deg"),
        ("font-style", "oblique 10deg", "oblique 10deg"),
        ("font-style", "oblique 0deg", "normal"),
        ("font-style", "italic", "italic"),
    ]);
    assert_eq!(computed_in_child("font-style: oblique 14deg", "", "font-style"), "oblique 14deg");
    assert_eq!(computed_in_child("font-style: oblique 14deg", "font-style: oblique", "font-style"), "oblique");
    assert_eq!(computed_in_child("font-style: oblique", "font-style: oblique 14deg", "font-style"), "oblique 14deg");
}

#[test]
fn the_font_shorthand_has_no_value_for_an_oblique_angle() {
    // The computed shorthand is empty when a longhand has a value it cannot express, and 14deg is such an angle like any other.
    for angle in ["oblique 10deg", "oblique 14deg"] {
        assert_eq!(computed_in_child(&format!("font-style: {angle}"), "", "font"), "", "font-style: {angle}");
    }
    let keyword = computed_in_child("font-style: oblique", "", "font");
    assert!(keyword.starts_with("oblique "), "{keyword:?}");
}

#[test]
fn text_align_last_keeps_match_parent() {
    check(&[("text-align-last", "match-parent", "match-parent"), ("text-align-last", "justify", "justify")]);
    for parent in ["auto", "start", "end", "right", "match-parent"] {
        let parent_style = format!("text-align-last: {parent}");
        assert_eq!(computed_in_child(&parent_style, "text-align-last: match-parent", "text-align-last"), "match-parent");
        assert_eq!(computed_in_child(&parent_style, "", "text-align-last"), parent);
        assert_eq!(computed_in_child(&parent_style, "text-align-last: initial", "text-align-last"), "auto");
    }
}

#[test]
fn place_content_with_one_baseline_computes_to_baseline_start() {
    check(&[("place-content", "baseline", "baseline start"), ("place-content", "last baseline", "last baseline start")]);
}

#[test]
fn palette_mix_computes_its_percentages() {
    // css/css-fonts/parsing/palette-mix-computed.html
    check(&[
        ("font-palette", "palette-mix(in oklab, 30% --foo, normal)", "palette-mix(--foo 30%, normal 70%)"),
        ("font-palette", "palette-mix(in lch longer hue, light 10%, dark)", "palette-mix(in lch longer hue, light 10%, dark 90%)"),
        ("font-palette", "palette-mix(in srgb, dark calc(50%), light)", "palette-mix(in srgb, dark, light)"),
        ("font-palette", "palette-mix(in srgb, dark calc(10%), light calc(80%))", "palette-mix(in srgb, dark 10%, light 80%)"),
        ("font-palette", "palette-mix(light calc(sign(1rem - 1px) * 10%), dark 40%)", "palette-mix(light 10%, dark 40%)"),
        ("font-palette", "palette-mix(in srgb, dark, light, --foo)", "palette-mix(in srgb, dark, light, --foo)"),
        ("font-palette", "palette-mix(palette-mix(in srgb, light 30%, normal) 20%, dark)", "palette-mix(palette-mix(in srgb, light 30%, normal 70%) 20%, dark 80%)"),
    ]);
    assert_eq!(computed_in_child("font-palette: palette-mix(light 30%, dark)", "", "font-palette"), "palette-mix(light 30%, dark 70%)");
}

#[test]
fn box_decoration_break_is_one_property_under_two_names() {
    check(&[("box-decoration-break", "clone", "clone"), ("-webkit-box-decoration-break", "clone", "clone")]);
}

#[test]
fn initial_letter_is_one_property_under_two_names() {
    check(&[("initial-letter", "1 2", "1 2"), ("initial-letter", "3", "3"), ("-webkit-initial-letter", "3 4", "3 4")]);
    // The second number is whole, and a calc() below 1 is clamped to 1 (it is not `normal`).
    check(&[("initial-letter", "1.23 calc(45.6)", "1.23 46"), ("initial-letter", "calc(0)", "1"), ("initial-letter", "2 calc(0)", "2 1")]);
}

#[test]
fn margin_trim_computes_both_block_edges_to_block() {
    check(&[
        ("margin-trim", "block", "block"),
        ("margin-trim", "block-end block-start", "block"),
        ("margin-trim", "block-end", "block-end"),
        ("margin-trim", "inline", "none"),
    ]);
}

#[test]
fn background_clip_keeps_border_area_with_text() {
    // css/css-backgrounds/parsing/background-clip-computed.html
    check(&[
        ("background-clip", "border-area", "border-area"),
        ("background-clip", "text border-area", "border-area text"),
        ("background-clip", "border-area text, content-box", "border-area text, content-box"),
    ]);
}

#[test]
fn caret_color_drops_a_second_auto() {
    // css/css-ui/parsing/caret-color-computed.html
    check(&[
        ("caret-color", "red", "rgb(255, 0, 0)"),
        ("caret-color", "red auto", "rgb(255, 0, 0)"),
        ("caret-color", "red rgb(0, 255, 0)", "rgb(255, 0, 0) rgb(0, 255, 0)"),
        ("caret-color", "currentcolor currentcolor", "rgb(0, 0, 0) rgb(0, 0, 0)"),
        ("caret-color", "red transparent", "rgb(255, 0, 0) rgba(0, 0, 0, 0)"),
    ]);
    assert_eq!(computed_in_child("caret-color: red blue", "", "caret-color"), "rgb(255, 0, 0) rgb(0, 0, 255)");
}

#[test]
fn ime_mode_is_computed_as_written() {
    check(&[("ime-mode", "disabled", "disabled"), ("ime-mode", "normal", "normal")]);
}

#[test]
fn path_length_computes_to_pixels() {
    check(&[("path-length", "none", "none"), ("path-length", "10px", "10px"), ("path-length", "2em", "80px")]);
}

#[test]
fn text_overflow_keeps_its_string() {
    // css/css-overflow/parsing/text-overflow-computed.html
    check(&[("text-overflow", "ellipsis", "ellipsis"), ("text-overflow", "\"\"", "\"\""), ("text-overflow", "\"marker string\"", "\"marker string\"")]);
}

#[test]
fn size_sets_width_and_height() {
    check(&[("size", "10px 20px", "10px 20px"), ("size", "1em", "40px"), ("size", "auto", "auto")]);
}

#[test]
fn gap_rule_lists_are_computed_value_by_value() {
    check(&[
        ("column-rule-width", "medium", "3px"),
        // The style does not change the computed width any more.
        ("column-rule-width", "1em, thin, repeat(2, 5.7px)", "40px, 1px, repeat(2, 5px)"),
        ("row-rule-width", "repeat(calc(5 + 3), 1px)", "repeat(8, 1px)"),
        ("row-rule-width", "repeat(1, 1px, thick), 2px", "repeat(1, 1px, 5px), 2px"),
        ("row-rule-width", "repeat(auto, 1px, thick), 2px", "repeat(auto, 1px, 5px), 2px"),
        ("column-rule-style", "solid, repeat(3, none, double)", "solid, repeat(3, none, double)"),
        ("row-rule-color", "red, repeat(auto, currentcolor)", "rgb(255, 0, 0), repeat(auto, rgb(0, 0, 0))"),
        ("rule-break", "intersection", "intersection"),
        ("rule-overlap", "column-over-row", "column-over-row"),
        ("column-rule-visibility-items", "between", "between"),
    ]);
}

#[test]
fn gap_rule_shorthands_have_a_computed_value() {
    check(&[
        ("column-rule", "medium none", "3px rgb(0, 0, 0)"),
        ("column-rule", "10px solid red", "10px solid rgb(255, 0, 0)"),
        ("row-rule", "red, repeat(2, solid)", "3px rgb(255, 0, 0), repeat(2, 3px solid rgb(0, 0, 0))"),
        ("rule", "1px solid red", "1px solid rgb(255, 0, 0)"),
        ("rule", "repeat(1, 1px solid red)", "repeat(1, 1px solid rgb(255, 0, 0))"),
        // One axis on its own leaves nothing to say about both.
        ("rule-width", "4px", "4px"),
        ("rule-inset", "1em", "40px"),
        ("rule-inset", "1em 10%", "40px 10% / 40px 10%"),
        ("column-rule-inset-cap", "1px overlap-join", "1px overlap-join"),
        ("column-rule-inset-cap", "calc(1px + 50%) calc(1px + 50%)", "calc(50% + 1px)"),
        ("row-rule-inset-start", "-5px", "-5px"),
    ]);
}

#[test]
fn a_huge_repeat_count_is_only_a_number() {
    check(&[
        ("column-rule-width", "repeat(2147483647, 1px, 2px)", "repeat(2147483647, 1px, 2px)"),
        ("column-rule-color", "repeat(99999999, red), blue", "repeat(99999999, rgb(255, 0, 0)), rgb(0, 0, 255)"),
    ]);
}
