//! The Web Animations API over the C functions of margen/web_animations.h, through their Rust wrappers. The first test runs
//! the shared animation cases (bindings/conformance/animations.json), which C, C++, Python and Bun run too.

use std::sync::{Arc, Mutex};

use margen::cssom_view::{ElementCssomView, HtmlElementCssomView};
use margen::dom::{Element, EventListener, F64orString};
use margen::html::HtmlElement;
use margen::web_animations::*;
use margen::{DomException, Engine, Window, WindowInit};
use serde_json::Value as Json;

const RUNNING: &[Engine] = &[Engine::Style, Engine::Animations];
const BOX: &str = "<style>div { width: 10px; opacity: 1 }</style><div id=a></div>";

fn window(html: &str, engines: &[Engine]) -> Window {
    Window::new(WindowInit { html: Some(html.into()), width: 800, height: 600, engines: engines.to_vec(), ..Default::default() }).unwrap()
}

fn element(window: &Window, selector: &str) -> Element {
    window.document().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

fn value(window: &Window, selector: &str, property: &str) -> String {
    window.get_computed_style(&element(window, selector), None).unwrap().get_property_value(property).unwrap()
}

fn keyframe(offset: Option<f64>, properties: &[(&str, &str)]) -> Keyframe {
    let properties = properties.iter().map(|(name, value)| KeyframeProperty { name: name.to_string(), value: value.to_string() });
    Keyframe { offset: offset.map(F64orString::F64), properties: Some(properties.collect()), ..Default::default() }
}

fn fade() -> Vec<Keyframe> {
    vec![keyframe(None, &[("opacity", "0")]), keyframe(None, &[("opacity", "1")])]
}

/// `element.animate()` with what a step of a shared case describes.
fn animate(element: &Element, step: &Json) -> Result<Animation, DomException> {
    let keyframes: Vec<Keyframe> = step["keyframes"]
        .as_array()
        .into_iter()
        .flatten()
        .map(|k| {
            let mut made = Keyframe { offset: (!k["offset"].is_null()).then(|| time(&k["offset"])), properties: Some(Vec::new()), ..Default::default() };
            if let Some(easing) = k["easing"].as_str() {
                made.easing = easing.into();
            }
            for (name, value) in k["properties"].as_object().unwrap() {
                made.properties.as_mut().unwrap().push(KeyframeProperty { name: name.clone(), value: value.as_str().unwrap().into() });
            }
            made
        })
        .collect();
    let given = &step["options"];
    let options = if let Some(duration) = step["duration"].as_f64() {
        Some(F64orKeyframeAnimationOptions::F64(duration))
    } else if given.is_object() {
        Some(F64orKeyframeAnimationOptions::KeyframeAnimationOptions(KeyframeAnimationOptions {
            id: given["id"].as_str().unwrap().into(),
            duration: milliseconds(given["duration"].as_f64().unwrap()),
            delay: given["delay"].as_f64().unwrap(),
            iterations: given["iterations"].as_f64().unwrap(),
            direction: match given["direction"].as_str().unwrap() {
                "alternate" => PlaybackDirection::Alternate,
                other => panic!("no direction {other} in this program"),
            },
            fill: match given["fill"].as_str().unwrap() {
                "both" => FillMode::Both,
                other => panic!("no fill mode {other} in this program"),
            },
            easing: given["easing"].as_str().unwrap().into(),
            ..Default::default()
        }))
    } else {
        None
    };
    element.animate(&keyframes, options.as_ref())
}

/// A progress is a quotient of times that the engine keeps in seconds: the last digits are rounding.
fn assert_progress(got: Option<f64>, want: f64) {
    assert!(got.is_some_and(|got| (got - want).abs() < 1e-9), "{got:?}, not {want}");
}

fn near(got: Option<f64>, want: &Json, what: &str) {
    match (got, want.as_f64()) {
        (Some(got), Some(want)) => assert!((got - want).abs() < 1e-9, "{what} is {got}, not {want}"),
        (got, want) => assert_eq!(got, want, "{what}"),
    }
}

/// A time: a number of milliseconds, the text of a percentage, or none.
fn near_time(got: Option<F64orString>, want: &Json, what: &str) {
    match got {
        Some(F64orString::String(text)) => assert_eq!(Some(text.as_str()), want.as_str(), "{what}"),
        Some(F64orString::F64(milliseconds)) => near(Some(milliseconds), want, what),
        None => near(None, want, what),
    }
}

/// The time that a step of a case gives.
fn time(step: &Json) -> F64orString {
    step.as_str().map_or_else(|| step.as_f64().unwrap().into(), F64orString::from)
}

fn run_shared_case(case: &Json) {
    let engine = |name: &Json| match name.as_str().unwrap() {
        "Style" => Engine::Style,
        "Layout" => Engine::Layout,
        "Animations" => Engine::Animations,
        other => panic!("no engine {other}"),
    };
    let engines = case["engines"].as_array().map_or(RUNNING.to_vec(), |names| names.iter().map(engine).collect());
    let w = window(case["html"].as_str().unwrap(), &engines);
    let events = Arc::new(Mutex::new(Vec::new()));
    for name in ["animationstart", "animationiteration", "animationend", "animationcancel", "transitionrun", "transitionstart", "transitionend", "transitioncancel"] {
        let list = events.clone();
        let listener = EventListener::new(move |event| {
            let target = event.get_target().and_then(|t| Element::downcast(&t)).expect("an element");
            list.lock().unwrap().push(format!("{} {}", event.type_(), target.id()));
        });
        w.document().add_event_listener(name, Some(&listener), None).unwrap();
    }
    let text = |step: &Json, key: &str| step[key].as_str().unwrap_or_else(|| panic!("no {key} in {step}")).to_string();
    let find = |step: &Json| element(&w, &text(step, "selector"));
    let mut animation: Option<Animation> = None;
    for step in case["steps"].as_array().unwrap() {
        let (name, step) = step.as_object().unwrap().iter().next().unwrap();
        let effect = || KeyframeEffect::downcast(&animation.as_ref().unwrap().get_effect().unwrap()).unwrap();
        match name.as_str() {
            "advance" => w.advance(step.as_f64().unwrap()).unwrap(),
            "attribute" => find(step).set_attribute(&text(step, "name"), &text(step, "value")).unwrap(),
            "scroll" => find(step).set_scroll_top(step["top"].as_i64().unwrap() as i32).unwrap(),
            "style" => {
                let style = w.get_computed_style(&find(step), step["pseudo"].as_str()).unwrap();
                assert_eq!(style.get_property_value(&text(step, "property")).unwrap(), text(step, "is"), "{step}");
            }
            "width" => near(Some(find(step).get_bounding_client_rect().unwrap().width()), &step["is"], "width"),
            "animate" => animation = Some(animate(&find(step), step).unwrap()),
            "animationOf" => animation = Some(element(&w, step.as_str().unwrap()).get_animations(None).unwrap().remove(0)),
            "animation" => {
                let a = animation.as_ref().unwrap();
                assert_eq!(format!("{:?}", a.get_play_state()).to_lowercase(), text(step, "playState"));
                assert_eq!(Some(a.pending()), step["pending"].as_bool(), "pending");
                near_time(a.start_time(), &step["startTime"], "startTime");
                near_time(a.current_time(), &step["currentTime"], "currentTime");
            }
            "timing" => {
                let timing = effect().get_computed_timing().unwrap();
                for (member, want) in step.as_object().unwrap() {
                    match member.as_str() {
                        "delay" => near(Some(timing.delay), want, member),
                        "iterations" => near(Some(timing.iterations), want, member),
                        "duration" => near_time(timing.duration.clone(), want, member),
                        "direction" => assert_eq!(format!("{:?}", timing.direction).to_lowercase(), want.as_str().unwrap()),
                        "fill" => assert_eq!(format!("{:?}", timing.fill).to_lowercase(), want.as_str().unwrap()),
                        "easing" => assert_eq!(timing.easing, want.as_str().unwrap()),
                        "endTime" => near_time(timing.end_time.clone(), want, member),
                        "activeDuration" => near_time(timing.active_duration.clone(), want, member),
                        "localTime" => near_time(timing.local_time.clone(), want, member),
                        "progress" => near(timing.progress, want, member),
                        "currentIteration" => near(timing.current_iteration, want, member),
                        other => panic!("no timing member {other}"),
                    }
                }
            }
            "keyframes" => {
                let (got, want) = (effect().get_keyframes().unwrap(), step.as_array().unwrap());
                assert_eq!(got.len(), want.len());
                for (got, want) in got.iter().zip(want) {
                    near_time(got.offset.clone(), &want[0], "offset");
                    near(Some(got.computed_offset), &want[1], "computedOffset");
                    assert_eq!(got.easing, want[2].as_str().unwrap());
                    near(Some(got.properties.as_ref().map_or(0, Vec::len) as f64), &want[3], "the number of properties");
                }
            }
            "events" => {
                let want: Vec<String> = step.as_array().unwrap().iter().map(|e| e.as_str().unwrap().into()).collect();
                assert_eq!(std::mem::take(&mut *events.lock().unwrap()), want);
            }
            "count" => near(Some(w.document().get_animations().unwrap().len() as f64), step, "the number of animations"),
            "currentTime" => animation.as_ref().unwrap().set_current_time(Some(&time(step))).unwrap(),
            "updateTiming" => {
                let timing = OptionalEffectTiming { duration: step.get("duration").map(time), delay: step["delay"].as_f64(), ..Default::default() };
                effect().update_timing(Some(&timing)).unwrap();
            }
            "call" => match step.as_str().unwrap() {
                "pause" => animation.as_ref().unwrap().pause().unwrap(),
                "reverse" => animation.as_ref().unwrap().reverse().unwrap(),
                "cancel" => animation.as_ref().unwrap().cancel().unwrap(),
                other => panic!("no call {other}"),
            },
            "fails" => {
                let error = match step["what"].as_str().unwrap() {
                    "advance" => w.advance(0.0).err(),
                    "animate" => animate(&find(step), step).err(),
                    "getAnimations" => find(step).get_animations(None).err(),
                    other => panic!("no member {other}"),
                }
                .unwrap_or_else(|| panic!("worked instead of failing: {step}"));
                assert_eq!(error.name, text(step, "name"));
                for part in step["says"].as_array().unwrap() {
                    assert!(error.message.contains(part.as_str().unwrap()), "{error}");
                }
            }
            other => panic!("unknown step {other}"),
        }
    }
}

#[test]
fn the_shared_animation_cases() {
    let path = concat!(env!("CARGO_MANIFEST_DIR"), "/../../bindings/conformance/animations.json");
    let spec: Json = serde_json::from_str(&std::fs::read_to_string(path).unwrap()).unwrap();
    let cases = spec["cases"].as_array().unwrap();
    assert!(!cases.is_empty());
    for case in cases {
        eprintln!("{}", case["id"]); // shown when a case fails
        run_shared_case(case);
    }
}

fn milliseconds(duration: f64) -> Option<F64orString> {
    Some(F64orString::F64(duration))
}

#[test]
fn element_animate_runs_from_the_time_of_the_call() {
    let w = window(BOX, RUNNING);
    w.advance(1000.0).unwrap();
    let animation = element(&w, "#a").animate(&fade(), Some(&F64orKeyframeAnimationOptions::F64(200.0))).unwrap();
    assert_eq!(animation.get_play_state(), AnimationPlayState::Running);
    assert!(animation.pending());
    assert_eq!(value(&w, "#a", "opacity"), "0");
    w.advance(50.0).unwrap();
    assert!(!animation.pending());
    assert_eq!(animation.start_time(), Some(1000.0.into()));
    assert_eq!(animation.current_time(), Some(50.0.into()));
    assert_progress(animation.overall_progress().unwrap(), 0.25);
    assert_eq!(value(&w, "#a", "opacity"), "0.25");
    w.advance(150.0).unwrap();
    assert_eq!(animation.get_play_state(), AnimationPlayState::Finished);
    assert_eq!(value(&w, "#a", "opacity"), "1");
}

#[test]
fn the_options_are_the_effects_and_the_animations() {
    let w = window(BOX, RUNNING);
    let options = KeyframeAnimationOptions {
        id: "slide".into(),
        duration: milliseconds(100.0),
        delay: 20.0,
        iterations: 2.0,
        direction: PlaybackDirection::Alternate,
        fill: FillMode::Both,
        easing: "ease-in".into(),
        ..Default::default()
    };
    let animation = element(&w, "#a").animate(&fade(), Some(&F64orKeyframeAnimationOptions::KeyframeAnimationOptions(options))).unwrap();
    assert_eq!(animation.id(), "slide");
    let effect = KeyframeEffect::downcast(&animation.get_effect().unwrap()).expect("a keyframe effect");
    assert!(effect.target() == Some(element(&w, "#a")));
    let timing = effect.get_timing().unwrap();
    assert_eq!((timing.delay, timing.iterations, timing.easing.as_str()), (20.0, 2.0, "ease-in"));
    assert!(matches!(timing.duration, Some(F64orString::F64(d)) if d == 100.0));
    assert_eq!((timing.fill, timing.direction), (FillMode::Both, PlaybackDirection::Alternate));

    w.advance(170.0).unwrap();
    let computed = effect.get_computed_timing().unwrap();
    assert_eq!((computed.end_time, computed.active_duration, computed.local_time), (Some(220.0.into()), Some(200.0.into()), Some(170.0.into())));
    assert_eq!(computed.current_iteration, Some(1.0));
    assert!(computed.progress.is_some_and(|p| p > 0.0 && p < 0.5), "{:?}", computed.progress);

    let easing = OptionalEffectTiming { easing: Some("linear".into()), ..Default::default() };
    effect.update_timing(Some(&easing)).unwrap();
    assert_progress(effect.get_computed_timing().unwrap().progress, 0.5);
    assert_eq!(effect.get_timing().unwrap().delay, 20.0);
}

#[test]
fn keyframes_are_read_back_and_replaced() {
    let w = window(BOX, RUNNING);
    let given = [
        Keyframe { easing: "ease-out".into(), ..keyframe(None, &[("margin-left", "0px"), ("--size", " 4px")]) },
        Keyframe { composite: CompositeOperationOrAuto::Add, ..keyframe(None, &[("opacity", "0.5")]) },
        keyframe(Some(0.75), &[]),
        keyframe(None, &[("margin-left", "10px")]),
    ];
    let effect = KeyframeEffect::new(&w.document(), Some(&element(&w, "#a")), &given, None).unwrap();
    let read = effect.get_keyframes().unwrap();
    let offsets: Vec<_> = read.iter().map(|k| (k.offset.clone(), k.computed_offset)).collect();
    assert_eq!(offsets, [(None, 0.0), (None, 0.375), (Some(0.75.into()), 0.75), (None, 1.0)]);
    let first: Vec<_> = read[0].properties.iter().flatten().map(|p| (p.name.as_str(), p.value.as_str())).collect();
    assert!(matches!(first.as_slice(), [("--size", _), ("margin-left", "0px")]), "{first:?}");
    assert!(read[2].properties.as_ref().is_some_and(Vec::is_empty), "a keyframe without properties has an empty list");
    assert_eq!(read[0].easing, "ease-out");
    assert_eq!((read[0].composite, read[1].composite), (CompositeOperationOrAuto::Auto, CompositeOperationOrAuto::Add));

    let copy = KeyframeEffect::new_source(&effect).unwrap();
    effect.set_keyframes(&[]).unwrap();
    assert_eq!((effect.get_keyframes().unwrap().len(), copy.get_keyframes().unwrap().len()), (0, 4));

    // A shorthand stays one, a longhand wins over it whatever the order, and what no animation changes is left out.
    effect.set_keyframes(&[keyframe(None, &[("margin-top", "3px"), ("margin", "1px 2px"), ("direction", "rtl"), ("color", "no color")])]).unwrap();
    let read = effect.get_keyframes().unwrap();
    assert_eq!((read.len(), read[0].offset.clone(), read[0].computed_offset), (1, None, 1.0));
    let properties: Vec<_> = read[0].properties.iter().flatten().map(|p| (p.name.as_str(), p.value.as_str())).collect();
    assert_eq!(properties, [("margin", "1px 2px"), ("margin-top", "3px")]);

    // Without an element there is still a document to parse with.
    let loose = KeyframeEffect::new(&w.document(), None, &fade(), Some(&F64orKeyframeEffectOptions::F64(10.0))).unwrap();
    assert!(loose.target().is_none());
    assert_eq!(loose.get_keyframes().unwrap().len(), 2);
}

#[test]
fn new_keyframes_do_not_win_over_important_declarations() {
    for engines in [RUNNING, &[Engine::Style, Engine::Layout, Engine::Animations]] {
        let w = window("<style>div { width: 10px !important }</style><div id=a></div>", engines);
        let fading = element(&w, "#a").animate(&fade(), Some(&F64orKeyframeAnimationOptions::F64(100.0))).unwrap();
        assert_eq!((value(&w, "#a", "opacity"), value(&w, "#a", "width")), ("0".into(), "10px".into()));
        let effect = KeyframeEffect::downcast(&fading.get_effect().unwrap()).unwrap();
        effect.set_keyframes(&[keyframe(None, &[("width", "50px")]), keyframe(None, &[("width", "50px")])]).unwrap();
        assert_eq!((value(&w, "#a", "opacity"), value(&w, "#a", "width")), ("1".into(), "10px".into()));
    }
}

#[test]
fn what_the_web_refuses_is_a_type_error() {
    let w = window(BOX, RUNNING);
    let a = element(&w, "#a");
    let refused = |keyframes: &[Keyframe], options: KeyframeAnimationOptions| {
        let error = a.animate(keyframes, Some(&F64orKeyframeAnimationOptions::KeyframeAnimationOptions(options))).err().expect("refused");
        assert_eq!(error.name, "TypeError", "{error}");
    };
    refused(&[keyframe(Some(2.0), &[])], Default::default());
    refused(&[keyframe(Some(0.5), &[]), keyframe(Some(0.2), &[])], Default::default());
    refused(&[keyframe(Some(f64::NAN), &[])], Default::default());
    refused(&[Keyframe { easing: "nope".into(), ..Default::default() }], Default::default());
    refused(&[], KeyframeAnimationOptions { duration: milliseconds(-1.0), ..Default::default() });
    refused(&[], KeyframeAnimationOptions { iterations: -1.0, ..Default::default() });
    refused(&[], KeyframeAnimationOptions { easing: "".into(), ..Default::default() });
    assert_eq!(a.get_animations(None).unwrap().len(), 0);
    let error = a
        .animate(&fade(), Some(&F64orKeyframeAnimationOptions::KeyframeAnimationOptions(KeyframeAnimationOptions { pseudo_element: Some("before".into()), ..Default::default() })))
        .err()
        .expect("refused");
    assert_eq!(error.name, "SyntaxError");
}

#[test]
fn an_animation_can_be_made_from_an_effect() {
    let w = window(BOX, RUNNING);
    w.advance(100.0).unwrap();
    let document = w.document();
    let effect = KeyframeEffect::new(&document, Some(&element(&w, "#a")), &fade(), Some(&F64orKeyframeEffectOptions::F64(100.0))).unwrap();
    let animation = Animation::new(&document, Some(&effect)).unwrap();
    assert_eq!(animation.get_play_state(), AnimationPlayState::Idle);
    assert!(animation.get_timeline().is_some());
    assert_eq!(animation.current_time(), None);
    animation.play().unwrap();
    w.advance(30.0).unwrap();
    assert_eq!(value(&w, "#a", "opacity"), "0.3");
    animation.pause().unwrap();
    w.advance(30.0).unwrap();
    assert_eq!(animation.get_play_state(), AnimationPlayState::Paused);
    let held = animation.current_time();
    w.advance(30.0).unwrap();
    assert_eq!(animation.current_time(), held);
    animation.set_current_time(Some(&80.0.into())).unwrap();
    assert_eq!(value(&w, "#a", "opacity"), "0.8");
    animation.cancel().unwrap();
    assert_eq!(value(&w, "#a", "opacity"), "1");

    // No timeline is not the same as the document's.
    let still = Animation::new_effect_timeline(&document, None, None).unwrap();
    assert!(still.get_timeline().is_none());
    let options = KeyframeAnimationOptions { timeline: Some(None), ..Default::default() };
    let animated = element(&w, "#a").animate(&fade(), Some(&F64orKeyframeAnimationOptions::KeyframeAnimationOptions(options))).unwrap();
    assert!(animated.get_timeline().is_none());
}

#[test]
fn css_animations_and_transitions_are_animations() {
    let w = window(
        "<style>@keyframes grow { to { width: 20px } } #a { width: 10px; animation: grow 1s linear } #b { transition: left 1s; left: 0px } #b.on { left: 5px }</style>\
         <div id=a></div><div id=b></div>",
        RUNNING,
    );
    element(&w, "#b").set_class_name("on").unwrap();
    w.advance(0.0).unwrap();
    let all = w.document().get_animations().unwrap();
    let transitions: Vec<_> = all.iter().filter_map(|a| CssTransition::downcast(a)).map(|t| t.transition_property()).collect();
    let animations: Vec<_> = all.iter().filter_map(|a| CssAnimation::downcast(a)).map(|a| a.animation_name()).collect();
    assert_eq!((transitions, animations), (vec!["left".to_string()], vec!["grow".to_string()]));
    let grow = &element(&w, "#a").get_animations(None).unwrap()[0];
    grow.set_playback_rate(2.0).unwrap();
    w.advance(250.0).unwrap();
    assert_eq!(value(&w, "#a", "width"), "15px");
}

#[test]
fn a_css_animation_answers_for_the_style_as_it_is_now() {
    let w = window(
        "<style>@keyframes grow { to { width: 20px } } .run { animation: grow 1s linear } .held { animation-play-state: paused }\
         .short { animation-duration: 100ms }</style><div id=a><div id=b class=run></div></div>",
        RUNNING,
    );
    let (a, b) = (element(&w, "#a"), element(&w, "#b"));
    let grow = b.get_animations(None).unwrap().remove(0);
    let duration = || match grow.get_effect().unwrap().get_timing().unwrap().duration {
        Some(F64orString::F64(milliseconds)) => milliseconds,
        _ => panic!("the duration is a number of milliseconds"),
    };
    assert_eq!((grow.get_play_state(), duration()), (AnimationPlayState::Running, 1000.0));
    b.set_class_name("run held short").unwrap();
    assert_eq!((grow.get_play_state(), duration()), (AnimationPlayState::Paused, 100.0));
    b.set_class_name("run").unwrap();
    assert_eq!(grow.get_play_state(), AnimationPlayState::Running);
    // The animations of an element that is no longer displayed end, whoever hid it.
    a.set_attribute("style", "display: none").unwrap();
    assert_eq!(grow.get_play_state(), AnimationPlayState::Idle);
}

/// "The style before" of a transition is the one the element was last displayed with, in the place it still has.
#[test]
fn an_element_that_was_moved_or_hidden_starts_afresh() {
    let w = window(
        "<style>div { margin-left: 0px; transition: margin-left 100ms linear } .far { margin-left: 40px }\
         @starting-style { .enters { margin-left: 20px } }</style><section id=p></section><section><div id=a></div></section>",
        RUNNING,
    );
    let (p, a) = (element(&w, "#p"), element(&w, "#a"));
    w.advance(0.0).unwrap();
    a.set_class_name("far").unwrap();
    w.advance(50.0).unwrap();
    assert_eq!(value(&w, "#a", "margin-left"), "20px");
    p.append_child(&a).unwrap();
    assert_eq!(value(&w, "#a", "margin-left"), "40px");
    assert_eq!(a.get_animations(None).unwrap().len(), 0);

    // Hidden itself, or below a hidden element: when it is displayed again there is no style before, unless
    // @starting-style gives one.
    for hidden in [&a, &p] {
        for (class, displayed) in [("", "0px"), ("enters", "10px")] {
            hidden.set_attribute("style", "display: none").unwrap();
            assert_eq!(value(&w, "#a", "margin-left"), if a.class_name() == "far" { "40px" } else { "0px" });
            w.advance(0.0).unwrap();
            a.set_class_name(class).unwrap();
            hidden.remove_attribute("style").unwrap();
            w.advance(0.0).unwrap();
            w.advance(50.0).unwrap();
            assert_eq!(value(&w, "#a", "margin-left"), displayed, "class {class:?}");
            w.advance(100.0).unwrap();
        }
        a.set_class_name("far").unwrap();
        w.advance(200.0).unwrap();
    }
}

#[test]
fn hiding_an_element_ends_the_animations_inside_with_layout_too() {
    let html = "<style>@keyframes move { to { margin-left: 200px } } #child { animation: move 1s forwards }</style>\
                <div id=box><div><div id=child></div></div></div>";
    let window = window(html, &[Engine::Style, Engine::Layout, Engine::Animations]);
    let running = || window.document().get_animations().unwrap().len();
    assert_eq!(running(), 1);
    // A layout is kept, so the end of an animation discards the styles of the whole document while they are resolved.
    let parent = element(&window, "#box");
    assert_eq!(HtmlElement::downcast(&parent).unwrap().offset_width().unwrap(), 784);
    parent.set_attribute("style", "display: none").unwrap();
    assert_eq!(running(), 0);
    parent.set_attribute("style", "display: none; margin-left: 50px").unwrap();
    window.advance(16.0).unwrap();
    assert_eq!(running(), 0);
    parent.remove_attribute("style").unwrap();
    assert_eq!(running(), 1);
}

#[test]
fn keyframes_of_a_later_shadow_tree_leave_the_styles_being_resolved_alone() {
    // The second tree's rules are read while the style of its host is resolved. Their @keyframes have the name of the
    // animation that runs in the first tree.
    let tree = |id: &str, color: &str| {
        format!(
            "<div id={id}><template shadowrootmode=open><style>@keyframes glow {{ from, to {{ color: {color} }} }}\
             p {{ animation: glow 10s paused }}</style><p>text</p></template></div>"
        )
    };
    let html = format!("<section>{}{}{}</section>", tree("a", "red"), tree("b", "green"), tree("c", "blue"));
    let window = window(&html, &[Engine::Style, Engine::Layout, Engine::Animations]);
    window.advance(16.0).unwrap();
    for (host, want) in [("#a", "rgb(255, 0, 0)"), ("#b", "rgb(0, 128, 0)"), ("#c", "rgb(0, 0, 255)")] {
        let paragraph = element(&window, host).shadow_root().unwrap().query_selector("p").unwrap().unwrap();
        let style = window.get_computed_style(&paragraph, None).unwrap();
        assert_eq!(style.get_property_value("color").unwrap(), want, "{host}");
    }
}

#[test]
fn a_replaced_animation_is_found_through_flow_relative_properties() {
    let w = window(BOX, RUNNING);
    let a = element(&w, "#a");
    let forwards = |property: &str| {
        let options = KeyframeAnimationOptions { duration: milliseconds(1.0), fill: FillMode::Forwards, ..Default::default() };
        a.animate(&[keyframe(None, &[(property, "20px")])], Some(&F64orKeyframeAnimationOptions::KeyframeAnimationOptions(options))).unwrap()
    };
    let (left, top, start) = (forwards("margin-left"), forwards("margin-top"), forwards("margin-inline-start"));
    w.advance(5.0).unwrap();
    let states = || [left.get_replace_state(), top.get_replace_state(), start.get_replace_state()];
    use AnimationReplaceState::{Active, Removed};
    assert_eq!(states(), [Removed, Active, Active]);
    a.set_attribute("style", "writing-mode: vertical-rl").unwrap();
    w.advance(5.0).unwrap();
    assert_eq!(states(), [Removed, Removed, Active]);
}

#[test]
fn an_animation_of_an_unknown_timeline_stays_at_its_start() {
    let w = window(
        "<style>@keyframes grow { from { width: 10px } to { width: 20px } } #a { width: 1px; animation: grow 1s linear; animation-timeline: --nowhere }</style>\
         <div id=a></div>",
        RUNNING,
    );
    let a = element(&w, "#a");
    w.advance(100.0).unwrap();
    let grow = a.get_animations(None).unwrap();
    assert!(grow.iter().all(|animation| animation.get_timeline().is_none()));
    w.advance(100.0).unwrap();
    assert_eq!(w.get_computed_style(&a, None).unwrap().get_property_value("width").unwrap(), "10px");
}

#[test]
fn events_say_what_ended_and_when() {
    let w = window(
        "<style>@keyframes blink { to { opacity: 0 } } #a { animation: blink 100ms 2 } #b { transition: left 100ms; left: 0px } #b.on { left: 5px }</style>\
         <div id=a></div><div id=b></div>",
        RUNNING,
    );
    let heard = Arc::new(Mutex::new(Vec::new()));
    for name in ["animationstart", "animationiteration", "animationend", "transitionend"] {
        let list = heard.clone();
        let listener = EventListener::new(move |event| {
            let line = if let Some(e) = AnimationEvent::downcast(event) {
                format!("{} {} {}", event.type_(), e.animation_name(), e.elapsed_time())
            } else {
                let e = TransitionEvent::downcast(event).expect("a transition event");
                format!("{} {} {}", event.type_(), e.property_name(), e.elapsed_time())
            };
            list.lock().unwrap().push(line);
        });
        w.document().add_event_listener(name, Some(&listener), None).unwrap();
    }
    element(&w, "#b").set_class_name("on").unwrap();
    for _ in 0..5 {
        w.advance(50.0).unwrap();
    }
    assert_eq!(*heard.lock().unwrap(), ["animationstart blink 0", "transitionend left 0.1", "animationiteration blink 0.1", "animationend blink 0.2"]);
}

#[test]
fn a_finished_animation_dispatches_a_playback_event() {
    let w = window(BOX, RUNNING);
    let animation = element(&w, "#a").animate(&fade(), Some(&F64orKeyframeAnimationOptions::F64(100.0))).unwrap();
    let heard = Arc::new(Mutex::new(Vec::new()));
    let list = heard.clone();
    let listener = EventListener::new(move |event| {
        let e = AnimationPlaybackEvent::downcast(event).expect("a playback event");
        list.lock().unwrap().push((event.type_(), e.current_time(), e.timeline_time()));
    });
    animation.add_event_listener("finish", Some(&listener), None).unwrap();
    animation.add_event_listener("cancel", Some(&listener), None).unwrap();
    w.advance(120.0).unwrap();
    assert_eq!(*heard.lock().unwrap(), [("finish".to_string(), Some(100.0.into()), Some(120.0.into()))]);
    animation.cancel().unwrap();
    w.advance(0.0).unwrap();
    assert_eq!(heard.lock().unwrap().last(), Some(&("cancel".to_string(), None, Some(120.0.into()))));
}

#[test]
fn the_document_timeline_is_the_windows_clock() {
    let w = window("", RUNNING);
    let timeline = w.document().get_timeline().unwrap();
    assert_eq!(timeline.current_time(), Some(0.0.into()));
    w.advance(40.0).unwrap();
    assert_eq!(timeline.current_time(), Some(40.0.into()));
    assert_eq!(timeline.duration(), None);
    let later = DocumentTimeline::new(&w.document(), Some(&DocumentTimelineOptions { origin_time: 30.0 })).unwrap();
    assert_eq!(later.current_time(), Some(10.0.into()));
}

#[test]
fn animated_sizes_change_the_geometry() {
    let w = window(BOX, &[Engine::Style, Engine::Layout, Engine::Animations]);
    let a = element(&w, "#a");
    let frames = [keyframe(None, &[("width", "100px")]), keyframe(None, &[("width", "200px")])];
    a.animate(&frames, Some(&F64orKeyframeAnimationOptions::F64(100.0))).unwrap();
    assert_eq!(a.get_bounding_client_rect().unwrap().width(), 100.0);
    w.advance(50.0).unwrap();
    assert_eq!(a.get_bounding_client_rect().unwrap().width(), 150.0);
    w.advance(50.0).unwrap();
    assert_eq!(a.get_bounding_client_rect().unwrap().width(), 10.0);
}

#[test]
fn without_the_engine_an_error_says_what_to_add() {
    let w = window(BOX, &[Engine::Style]);
    let (document, a) = (w.document(), element(&w, "#a"));
    let errors = [
        ("Element.animate", a.animate(&fade(), None).err()),
        ("Element.getAnimations", a.get_animations(None).err()),
        ("Document.getAnimations", document.get_animations().err()),
        ("Document.timeline", document.get_timeline().err()),
        ("new Animation()", Animation::new(&document, None).err()),
        ("new KeyframeEffect()", KeyframeEffect::new(&document, None, &fade(), None).err()),
        ("new DocumentTimeline()", DocumentTimeline::new(&document, None).err()),
    ];
    for (member, error) in errors {
        let error = error.unwrap_or_else(|| panic!("{member} worked"));
        assert_eq!(error.name, "NotSupportedError");
        assert_eq!(
            error.message,
            format!("{member} needs the Animations engine (the animtimeline crate): add MARGEN_ENGINE_STYLE and MARGEN_ENGINE_ANIMATIONS to the window's engines")
        );
    }
    // An event can be made anywhere.
    let init = AnimationEventInit { animation_name: "fade".into(), ..Default::default() };
    assert_eq!(AnimationEvent::new("animationend", Some(&init)).unwrap().animation_name(), "fade");
}

#[test]
fn the_range_of_a_scroll_driven_animation_is_css_text() {
    let w = window(BOX, RUNNING);
    let animation = element(&w, "#a").animate(&fade(), Some(&F64orKeyframeAnimationOptions::F64(100.0))).unwrap();
    assert_eq!((animation.range_start(), animation.range_end()), ("normal".to_string(), "normal".to_string()));
    let timeline = ScrollTimeline::new(&w.document(), Some(&ScrollTimelineOptions { source: Some(Some(element(&w, "#a"))), ..Default::default() })).unwrap();
    assert_eq!(timeline.axis(), ScrollAxis::Block);
    assert!(timeline.source() == Some(element(&w, "#a")));
}

#[test]
fn a_new_time_of_an_animation_moves_the_layout_at_once() {
    let html = "<!doctype html><style>html { font-size: 10px } body { margin: 0 } #a { width: 1rem; height: 1rem }</style><div id=a></div>";
    let w = window(html, &[Engine::Style, Engine::Layout, Engine::Animations]);
    let a = element(&w, "#a");
    let width = || a.get_bounding_client_rect().unwrap().width();
    // The root's animation changes the size of the box only through the unit that counts from it.
    for (target, property, from, to, at_half) in [("#a", "width", "100px", "200px", 150.0), ("html", "font-size", "10px", "30px", 20.0)] {
        assert_eq!(width(), 10.0);
        let keyframes = [keyframe(None, &[(property, from)]), keyframe(None, &[(property, to)])];
        let animation = element(&w, target).animate(&keyframes, Some(&F64orKeyframeAnimationOptions::F64(1000.0))).unwrap();
        animation.pause().unwrap();
        animation.set_current_time(Some(&500.0.into())).unwrap();
        assert_eq!(width(), at_half, "{property}");
        animation.cancel().unwrap();
        assert_eq!(width(), 10.0, "{property}");
    }
}

/// On a scroll-driven timeline times are percentages of it, which are text; what a time cannot be is a TypeError.
#[test]
fn times_on_a_scroll_driven_timeline_are_percentages() {
    let page = "<!doctype html><style>body { margin: 0 } @keyframes grow { from { width: 0px } to { width: 200px } }\
        #box { overflow: hidden; height: 80px } #before { height: 40px } #a { height: 20px; animation: grow linear both; animation-timeline: view() }\
        #after { height: 400px }</style><div id=box><div id=before></div><div id=a></div><div id=after></div></div>";
    let w = window(page, &[Engine::Style, Engine::Layout, Engine::Animations]);
    w.advance(0.0).unwrap();
    w.advance(16.0).unwrap();
    let percent = |text: &str| Some(F64orString::from(text));
    let animation = element(&w, "#a").get_animations(None).unwrap().remove(0);
    // The box is in view from a scroll position of -40px (its top at the bottom of #box) to 60px (its bottom at the top).
    let timeline = ViewTimeline::downcast(&animation.get_timeline().unwrap()).unwrap();
    assert_eq!((timeline.start_offset().unwrap(), timeline.end_offset().unwrap()), (Some(-40.0), Some(60.0)));
    assert_eq!((timeline.current_time(), timeline.duration()), (percent("40%"), percent("100%")));
    assert_eq!((animation.start_time(), animation.current_time()), (percent("0%"), percent("40%")));
    let timing = animation.get_effect().unwrap().get_computed_timing().unwrap();
    assert_eq!((timing.duration, timing.end_time, timing.active_duration, timing.local_time), (percent("100%"), percent("100%"), percent("100%"), percent("40%")));

    // Written, the text is the same; a time in milliseconds is not one of this timeline.
    animation.set_current_time(percent("75%").as_ref()).unwrap();
    assert_eq!((animation.current_time(), animation.start_time()), (percent("75%"), percent("-35%")));
    assert_eq!(value(&w, "#a", "width"), "150px");
    animation.set_start_time(percent("-10%").as_ref()).unwrap();
    assert_eq!(animation.current_time(), percent("50%"));
    for refused in [F64orString::F64(100.0), "1s".into(), "nonsense".into(), "".into(), "1% 2%".into(), "10px".into(), f64::NAN.into()] {
        assert_eq!(animation.set_current_time(Some(&refused)).unwrap_err().name, "TypeError", "{refused:?}");
    }

    // On the document's timeline it is the other way round, and a time may have its unit.
    let running = element(&w, "#before").animate(&fade(), Some(&F64orKeyframeAnimationOptions::F64(1000.0))).unwrap();
    assert_eq!(running.set_current_time(percent("50%").as_ref()).unwrap_err().name, "TypeError");
    running.set_current_time(percent("0.25s").as_ref()).unwrap();
    assert_eq!((running.current_time(), value(&w, "#before", "opacity")), (Some(250.0.into()), "0.25".into()));

    // A timeline whose subject has no box is inactive.
    element(&w, "#box").set_attribute("style", "display: none").unwrap();
    w.advance(16.0).unwrap();
    assert_eq!((timeline.current_time(), timeline.start_offset().unwrap()), (None, None));
}

/// A keyframe can stand in a range of a scroll-driven timeline.
#[test]
fn keyframes_stand_in_ranges_of_the_timeline() {
    let page = "<!doctype html><style>body { margin: 0 } #box { overflow: hidden; height: 80px } #before { height: 70px } #a { height: 20px } #after { height: 400px }</style>\
        <div id=box><div id=before></div><div id=a></div><div id=after></div></div>";
    let w = window(page, &[Engine::Style, Engine::Layout, Engine::Animations]);
    let a = element(&w, "#a");
    let timeline = ViewTimeline::new(&w.document(), Some(&ViewTimelineOptions { subject: Some(a.clone()), ..Default::default() })).unwrap();
    let options = KeyframeAnimationOptions { timeline: Some(Some(AnimationTimeline::clone(&timeline))), ..Default::default() };
    let place = |offset: &str, opacity: &str| Keyframe { offset: Some(offset.into()), ..keyframe(None, &[("opacity", opacity)]) };
    let animation = a.animate(&[place("entry 0%", "0"), place("entry 100%", "1")], Some(&F64orKeyframeAnimationOptions::KeyframeAnimationOptions(options))).unwrap();
    w.advance(0.0).unwrap();
    w.advance(16.0).unwrap();
    // 10 of the 20 pixels of the box are in view, and the timeline is 100 pixels long.
    assert_eq!(value(&w, "#a", "opacity"), "0.5");
    let effect = KeyframeEffect::downcast(&animation.get_effect().unwrap()).unwrap();
    let read: Vec<_> = effect.get_keyframes().unwrap().iter().map(|k| (k.offset.clone(), k.computed_offset)).collect();
    assert_eq!(read, [(Some("entry 0%".into()), 0.0), (Some("entry 100%".into()), 0.2)]);
    for refused in ["entry", "nonsense 5%", "150%", ""] {
        assert_eq!(effect.set_keyframes(&[place(refused, "1")]).unwrap_err().name, "TypeError", "{refused:?}");
    }
    effect.set_keyframes(&[place("25%", "1"), place("calc(0.5)", "0"), place("to", "1")]).unwrap();
    let read: Vec<_> = effect.get_keyframes().unwrap().into_iter().map(|k| k.offset).collect();
    assert_eq!(read, [0.25, 0.5, 1.0].map(|offset| Some(offset.into())));
}
