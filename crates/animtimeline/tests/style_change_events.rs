// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! One style change event for the whole document: reading any style after a change starts the transitions of every element
//! and pseudo-element, as in a browser. And what a starting style inherits.
//!
//! https://drafts.csswg.org/css-transitions/#style-change-event

mod common;

use animtimeline::{animate, animations, element_animations, update, AnimateOptions, AnimationKind, EventRecorder, Keyframe, Timing};
use common::{begin, document, element, event, events, value};
use cssstyle::cssom::get_computed_style;
use domtree::Document;

/// The value of a property of a pseudo-element (`getComputedStyle(element, "::before")`).
fn pseudo_value(doc: &Document, selector: &str, pseudo_element: &str, property: &str) -> String {
    get_computed_style(&element(doc, selector), pseudo_element).unwrap().property(property).unwrap()
}

fn set_class(doc: &Document, selector: &str, class: &str) {
    element(doc, selector).set_attribute("class", class).unwrap();
}

#[test]
fn reading_one_style_counts_as_a_change_of_the_whole_document() {
    let _test = begin("reading_one_style_counts_as_a_change_of_the_whole_document");
    let doc = document(
        "<!DOCTYPE html><style>#a { margin-left: 0px } #a.ready { margin-left: 100px } #a.go { margin-left: 200px; transition: margin-left 1s linear }</style>\
         <div id=a></div><div id=b></div>",
    );
    update(&doc, 0.0);
    // The usual way to jump to a start value and move from there. Any style read between the two will do.
    set_class(&doc, "#a", "ready");
    value(&doc, "#b", "color");
    set_class(&doc, "#a", "go");
    update(&doc, 100.0);
    update(&doc, 600.0);
    assert_eq!(value(&doc, "#a", "margin-left"), "150px");
}

#[test]
fn pseudo_elements_take_part_in_the_event_of_the_document() {
    let _test = begin("pseudo_elements_take_part_in_the_event_of_the_document");
    let doc = document(
        "<!DOCTYPE html><style>\
         #a::before, #a::after { content: 'x'; opacity: 0 } li::marker { color: rgb(0, 0, 0) }\
         .ready #a::before, .ready #a::after { opacity: 1 }\
         .go #a::before, .go #a::after { opacity: 0.5; transition: opacity 1s linear }\
         .go li::marker { color: rgb(200, 0, 0); transition: color 1s linear }</style>\
         <body><div id=a>text</div><ul><li id=l>item</li></ul><p id=other></p>",
    );
    update(&doc, 0.0);
    set_class(&doc, "body", "ready");
    value(&doc, "#other", "color");
    set_class(&doc, "body", "go");
    value(&doc, "#other", "color");
    let mut targets: Vec<String> = animations(&doc).iter().map(|animation| format!("{:?}", animation.kind())).collect();
    targets.sort();
    assert_eq!(targets, ["Transition(\"color\")", "Transition(\"opacity\")", "Transition(\"opacity\")"]);
    update(&doc, 0.0);
    update(&doc, 500.0);
    // Both pseudo-elements start from the 1 of the middle state.
    assert_eq!(pseudo_value(&doc, "#a", "::before", "opacity"), "0.75");
    assert_eq!(pseudo_value(&doc, "#a", "::after", "opacity"), "0.75");
    assert_eq!(pseudo_value(&doc, "#l", "::marker", "color"), "rgb(100, 0, 0)");
}

#[test]
fn a_highlight_has_no_transitions_but_can_be_animated() {
    let _test = begin("a_highlight_has_no_transitions_but_can_be_animated");
    // https://drafts.csswg.org/css-pseudo-4/#highlight-styling: `transition` and `animation` do not apply to a highlight.
    let doc = document(
        "<!DOCTYPE html><style>#a::selection { color: rgb(0, 0, 0); transition: color 1s linear } #a.on::selection { color: rgb(100, 0, 0) }</style>\
         <div id=a>text</div>",
    );
    update(&doc, 0.0);
    assert_eq!(pseudo_value(&doc, "#a", "::selection", "color"), "rgb(0, 0, 0)");
    set_class(&doc, "#a", "on");
    update(&doc, 100.0);
    assert_eq!(pseudo_value(&doc, "#a", "::selection", "color"), "rgb(100, 0, 0)");

    // A program can animate it. Nobody but the animation keeps its style up to date.
    let keyframes = [Keyframe::new().property("color", "rgb(0, 0, 0)"), Keyframe::new().property("color", "rgb(200, 0, 0)")];
    let options = AnimateOptions { timing: Timing::duration(1000.0), pseudo_element: Some("::selection".to_string()), ..AnimateOptions::default() };
    animate(&element(&doc, "#a"), &keyframes, &options).unwrap();
    update(&doc, 100.0);
    update(&doc, 350.0);
    assert_eq!(pseudo_value(&doc, "#a", "::selection", "color"), "rgb(50, 0, 0)");
}

#[test]
fn css_animations_run_on_the_other_pseudo_elements() {
    let _test = begin("css_animations_run_on_the_other_pseudo_elements");
    // https://drafts.csswg.org/css-pseudo-4/#first-line-styling: `animation` applies to ::first-line and ::first-letter,
    // `transition` does not (css/css-pseudo/first-letter-allowed-properties.html in web-platform-tests).
    let doc = document(
        "<!DOCTYPE html><style>@keyframes fade { from { color: rgb(0, 0, 0) } to { color: rgb(200, 0, 0) } }\
         #p::first-letter { color: rgb(1, 1, 1); transition: color 1s linear } #p.on::first-letter { color: rgb(101, 1, 1) }\
         #q::first-line { animation: fade 1s linear } #r::first-letter { animation: fade 1s linear }</style>\
         <p id=p>some text</p><p id=q>some text</p><p id=r>some text</p>",
    );
    update(&doc, 0.0);
    set_class(&doc, "#p", "on");
    update(&doc, 0.0);
    update(&doc, 500.0);
    assert_eq!(pseudo_value(&doc, "#p", "::first-letter", "color"), "rgb(101, 1, 1)");
    assert_eq!(pseudo_value(&doc, "#q", "::first-line", "color"), "rgb(100, 0, 0)");
    assert_eq!(pseudo_value(&doc, "#r", "::first-letter", "color"), "rgb(100, 0, 0)");
}

#[test]
fn an_element_that_goes_takes_the_animations_of_its_pseudo_elements_with_it() {
    let _test = begin("an_element_that_goes_takes_the_animations_of_its_pseudo_elements_with_it");
    let doc = document(
        "<!DOCTYPE html><style>@keyframes fade { from { opacity: 0 } to { opacity: 1 } }\
         #a::before { content: 'x'; animation: fade 1s linear }</style><body><div id=a></div>",
    );
    let recorder = EventRecorder::new(&doc);
    update(&doc, 0.0);
    update(&doc, 100.0);
    assert_eq!(animations(&doc).len(), 1);
    assert_eq!(events(&recorder), vec![event("animationstart", "a", "fade", 0.0)]);
    let a = element(&doc, "#a");
    element(&doc, "body").remove_child(&a).unwrap();
    assert!(animations(&doc).is_empty());
    // Put back, it starts again.
    element(&doc, "body").append_child(&a).unwrap();
    update(&doc, 200.0);
    update(&doc, 450.0);
    assert_eq!(pseudo_value(&doc, "#a", "::before", "opacity"), "0.25");
}

#[test]
fn a_starting_style_inherits_where_the_transitions_of_its_ancestors_lead() {
    let _test = begin("a_starting_style_inherits_where_the_transitions_of_its_ancestors_lead");
    // https://drafts.csswg.org/css-transitions-2/#after-change-style: the starting style inherits from the parent's
    // after-change style, which has the end of the parent's transition and not the value it has now. The parent in between
    // has no transition of its own.
    let doc = document(
        "<!DOCTYPE html><style>\
         #outer { color: rgb(0, 0, 0); transition: color 1s linear } #outer.on { color: rgb(200, 0, 0) }\
         #inner { display: none } #outer.on #inner { display: block; background-color: rgb(0, 0, 0); transition: background-color 1s linear }\
         @starting-style { #outer.on #inner { background-color: currentcolor } }</style>\
         <div id=outer><div id=middle><div id=inner></div></div></div>",
    );
    update(&doc, 0.0);
    set_class(&doc, "#outer", "on");
    update(&doc, 0.0);
    update(&doc, 0.0);
    // At its start the transition shows the starting style: the colour that #outer is going to, which it does not have yet.
    assert_eq!(value(&doc, "#outer", "color"), "rgb(0, 0, 0)");
    let inner = element_animations(&element(&doc, "#inner"));
    assert_eq!(inner.len(), 1, "the starting style differs from the style");
    assert_eq!(inner[0].kind(), AnimationKind::Transition("background-color".to_string()));
    assert_eq!(value(&doc, "#inner", "background-color"), "rgb(200, 0, 0)");
    update(&doc, 500.0);
    assert_eq!(value(&doc, "#inner", "background-color"), "rgb(100, 0, 0)");
}

#[test]
fn svg_elements_animate_outside_an_svg_root() {
    let _test = begin("svg_elements_animate_outside_an_svg_root");
    let doc = document(
        "<!DOCTYPE html><style>@keyframes fade { from { opacity: 0; stroke-width: 0px } to { opacity: 1; stroke-width: 10px } }\
         rect { animation: fade 1s linear } #in { transition: fill-opacity 1s linear }</style><body><svg><rect id=in /><rect id=out /></svg>",
    );
    // The HTML parser cannot make a rect anywhere else; a program can put one there.
    element(&doc, "body").append_child(&element(&doc, "#out")).unwrap();
    update(&doc, 0.0);
    update(&doc, 500.0);
    for id in ["#in", "#out"] {
        assert_eq!(value(&doc, id, "opacity"), "0.5", "{id}");
        assert_eq!(value(&doc, id, "stroke-width"), "5px", "{id}");
    }
}

#[test]
fn a_transition_that_is_named_later_makes_the_events() {
    let _test = begin("a_transition_that_is_named_later_makes_the_events");
    let doc = document("<!DOCTYPE html><div id=a style='margin-left: 0px'></div><div id=b></div>");
    update(&doc, 0.0);
    // No style names a transition yet.
    let a = element(&doc, "#a");
    a.set_attribute("style", "margin-left: 50px").unwrap();
    assert_eq!(value(&doc, "#b", "margin-left"), "0px");
    a.set_attribute("style", "margin-left: 100px; transition: margin-left 1s linear").unwrap();
    value(&doc, "#b", "margin-left");
    a.set_attribute("style", "margin-left: 200px; transition: margin-left 1s linear").unwrap();
    value(&doc, "#b", "margin-left");
    assert_eq!(animations(&doc).len(), 1);
    // A nested rule counts too.
    let doc = document("<!DOCTYPE html><style>#a { opacity: 1; &.go { opacity: 0; transition: opacity 1s linear } }</style><div id=a></div><div id=b></div>");
    update(&doc, 0.0);
    set_class(&doc, "#a", "go");
    value(&doc, "#b", "opacity");
    assert_eq!(animations(&doc).len(), 1);
}

#[test]
fn a_transition_of_a_registered_property_survives_a_change_of_the_style_sheets() {
    let _test = begin("a_transition_of_a_registered_property_survives_a_change_of_the_style_sheets");
    let doc = document(
        "<!DOCTYPE html><style>@property --turn { syntax: '<angle>'; initial-value: 0deg; inherits: false }\
         #a { --turn: 100deg } #a.go { --turn: 180deg; transition: --turn 1s linear }</style>\
         <style id=other>#b { color: red }</style><div id=a></div><div id=b></div>",
    );
    update(&doc, 0.0);
    set_class(&doc, "#a", "go");
    value(&doc, "#b", "color");
    // Every style sheet is read again, and with them the registration of the property.
    element(&doc, "#other").set_text_content("#b { color: green } #b::before { content: 'x' }").unwrap();
    update(&doc, 0.0);
    update(&doc, 500.0);
    assert_eq!(value(&doc, "#a", "--turn"), "140deg");
}

#[test]
fn nothing_in_a_hidden_element_has_transitions() {
    let _test = begin("nothing_in_a_hidden_element_has_transitions");
    let doc = document(
        "<!DOCTYPE html><style>#a::before, #inner { content: 'x'; background-color: white; transition: background-color 1s linear }\
         #a.red::before, .red #inner { background-color: red }\
         @starting-style { #a::before, #inner { background-color: black } }</style><div id=a><div id=inner></div></div>",
    );
    update(&doc, 0.0);
    update(&doc, 1000.0);
    let a = element(&doc, "#a");
    a.set_attribute("style", "display: none").unwrap();
    for (class, color) in [("red", "rgb(255, 0, 0)"), ("", "rgb(255, 255, 255)"), ("red", "rgb(255, 0, 0)")] {
        a.set_attribute("class", class).unwrap();
        assert_eq!(pseudo_value(&doc, "#a", "::before", "background-color"), color);
        assert_eq!(value(&doc, "#inner", "background-color"), color);
    }
    // Shown again, both begin with their starting style.
    a.set_attribute("style", "").unwrap();
    a.set_attribute("class", "").unwrap();
    update(&doc, 2000.0);
    update(&doc, 2000.0);
    update(&doc, 2500.0);
    assert_eq!(pseudo_value(&doc, "#a", "::before", "background-color"), "rgb(128, 128, 128)");
    assert_eq!(value(&doc, "#inner", "background-color"), "rgb(128, 128, 128)");
}
