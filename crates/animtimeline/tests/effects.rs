// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Effects that move between animations, and copies of effects. The effect objects are those of the web API the crate exports.

mod common;

use animtimeline::update;
use animtimeline::web::dom::Document as WebDocument;
use animtimeline::web::web_animations::{
    Animation, ComputedKeyframe, DocumentWebAnimations, F64orKeyframeEffectOptions, Keyframe, KeyframeEffect, KeyframeProperty,
};
use common::{begin, document, element, value};
use domtree::Document;

/// The document as the web API sees it.
fn web_document(doc: &Document) -> WebDocument {
    // SAFETY: both handles stand for the same engine object, which `from_borrowed` takes a reference to.
    unsafe { WebDocument::from_borrowed(doc.node().as_ptr().cast()) }.expect("a document")
}

fn keyframe(property: &str, value: &str) -> Keyframe {
    Keyframe { properties: Some(vec![KeyframeProperty { name: property.to_string(), value: value.to_string() }]), ..Keyframe::default() }
}

/// (offset, easing, value of the only property) of each keyframe.
fn summary(keyframes: &[ComputedKeyframe]) -> Vec<(f64, String, String)> {
    keyframes.iter().map(|k| (k.computed_offset, k.easing.clone(), k.properties.as_ref().unwrap()[0].value.clone())).collect()
}

const FADE: &str = "<!DOCTYPE html><style>@keyframes redden { to { color: rgb(200, 0, 0) } }\
    #a { color: rgb(0, 0, 200) } #a.on { animation: redden 1s ease-in }</style><div id=a class=on></div>";

/// The page, its CSS animation and the effect of that.
fn css_animation(doc: &Document) -> (WebDocument, Animation, KeyframeEffect) {
    update(doc, 0.0);
    let web = web_document(doc);
    let animation = web.get_animations().unwrap().remove(0);
    let effect = KeyframeEffect::downcast(&animation.get_effect().unwrap()).unwrap();
    (web, animation, effect)
}

#[test]
fn an_effect_takes_its_keyframes_from_a_css_animation() {
    let _test = begin("an_effect_takes_its_keyframes_from_a_css_animation");
    let doc = document(FADE);
    let (web, css, effect) = css_animation(&doc);
    // The element's style completes the keyframes of a CSS animation.
    let completed = [(0.0, "ease-in", "rgb(0, 0, 200)"), (1.0, "ease-in", "rgb(200, 0, 0)")].map(|(o, e, v)| (o, e.to_string(), v.to_string()));
    assert_eq!(summary(&effect.get_keyframes().unwrap()), completed);

    // On another animation the effect has the keyframes of the rule, and still animates.
    let moved = Animation::new(&web, Some(&*effect)).unwrap();
    assert!(css.get_effect().is_none());
    assert_eq!(summary(&effect.get_keyframes().unwrap()), completed[1..]);
    moved.play().unwrap();
    update(&doc, 0.0);
    update(&doc, 999.9);
    assert_eq!(value(&doc, "#a", "color"), "rgb(200, 0, 0)");

    // Back on the CSS animation it keeps them.
    css.set_effect(Some(&*effect)).unwrap();
    assert_eq!(summary(&effect.get_keyframes().unwrap()), completed[1..]);
}

#[test]
fn the_keyframes_of_a_cancelled_css_animation_are_not_completed() {
    let _test = begin("the_keyframes_of_a_cancelled_css_animation_are_not_completed");
    let doc = document(FADE);
    let (_web, _css, effect) = css_animation(&doc);
    element(&doc, "#a").set_attribute("style", "display: none").unwrap();
    let keyframes = effect.get_keyframes().unwrap();
    assert_eq!(summary(&keyframes), [(1.0, "ease-in".to_string(), "rgb(200, 0, 0)".to_string())]);
}

#[test]
fn a_copied_effect_follows_the_style_of_its_target() {
    let _test = begin("a_copied_effect_follows_the_style_of_its_target");
    let doc = document("<!DOCTYPE html><div id=a style='width: 100px'></div>");
    update(&doc, 0.0);
    let web = web_document(&doc);
    let target = web.query_selector("#a").unwrap().unwrap();
    let keyframes = [keyframe("width", "revert-layer"), keyframe("width", "200px")];
    let source = KeyframeEffect::new(&web, Some(&target), &keyframes, Some(&F64orKeyframeEffectOptions::F64(1000.0))).unwrap();
    let paused = |effect: &KeyframeEffect| {
        let animation = Animation::new(&web, Some(&**effect)).unwrap();
        animation.pause().unwrap();
        animation.set_current_time(Some(&500.0.into())).unwrap();
        animation
    };
    let original = paused(&source);
    assert_eq!(value(&doc, "#a", "width"), "150px");
    let copy = KeyframeEffect::new_source(&source).unwrap();
    original.cancel().unwrap();
    let _copied = paused(&copy);
    assert_eq!(value(&doc, "#a", "width"), "150px");
    element(&doc, "#a").set_attribute("style", "width: 120px").unwrap();
    assert_eq!(value(&doc, "#a", "width"), "160px");
}
