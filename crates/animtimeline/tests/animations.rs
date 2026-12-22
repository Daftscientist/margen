//! CSS animations, CSS transitions and their Web Animations API objects on parsed HTML documents, with the time given
//! by the test: each `update` is one rendering update at a fixed time.

use animtimeline::{animations, element_animations, needs_update, timeline_current_time, update, AnimationKind, EventRecorder, PlayState};
use cssstyle::{computed_value, set_viewport};
use domtree::{Document, Node};

/// A document parsed from `markup`, with an 800x600 viewport and the animation layer registered before the parser
/// inserts the style sheets.
fn document(markup: &str) -> Document {
    animtimeline::ANIMATION_LAYER.ensure();
    let doc = Document::new("http://example.test/");
    set_viewport(&doc, 800, 600);
    markdom::parse_html_document(&doc, markup).unwrap();
    doc
}

fn element(doc: &Document, selector: &str) -> Node {
    doc.node().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

fn value(doc: &Document, selector: &str, property: &str) -> String {
    computed_value(&element(doc, selector), property).unwrap()
}

/// The events recorded since the last call, as (type, target id, name, elapsed time in seconds).
fn events(recorder: &EventRecorder) -> Vec<(String, String, String, f64)> {
    recorder
        .take()
        .into_iter()
        .map(|event| {
            let id = event.target.as_ref().and_then(|target| target.attribute("id")).unwrap_or_default();
            (event.kind, id, event.name, event.elapsed_time)
        })
        .collect()
}

fn event(kind: &str, id: &str, name: &str, elapsed_time: f64) -> (String, String, String, f64) {
    (kind.to_string(), id.to_string(), name.to_string(), elapsed_time)
}

const ANIMATED: &str = "<!DOCTYPE html><style>\
    @keyframes grow { from { opacity: 0; margin-left: 0px; color: rgb(0, 0, 0) } \
                      to { opacity: 1; margin-left: 100px; color: rgb(200, 100, 0) } } \
    #a { animation: grow 1s linear }</style><div id=a></div><div id=still></div>";

#[test]
fn a_css_animation_interpolates_computed_values_at_fixed_times() {
    let doc = document(ANIMATED);
    let recorder = EventRecorder::new(&doc);
    assert_eq!(timeline_current_time(&doc), None);

    // The first update gives the timeline its time; the style change event that follows creates the animation, which
    // starts at that time.
    update(&doc, 0.0);
    assert_eq!(timeline_current_time(&doc), Some(0.0));
    assert!(needs_update(&doc));

    update(&doc, 250.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.25");
    assert_eq!(value(&doc, "#a", "margin-left"), "25px");
    assert_eq!(value(&doc, "#a", "color"), "rgb(50, 25, 0)");
    assert_eq!(value(&doc, "#still", "opacity"), "1");
    assert_eq!(events(&recorder), vec![event("animationstart", "a", "grow", 0.0)]);

    update(&doc, 500.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");
    assert_eq!(value(&doc, "#a", "margin-left"), "50px");
    assert_eq!(value(&doc, "#a", "color"), "rgb(100, 50, 0)");
    assert_eq!(events(&recorder), vec![]);

    // Past the end the animation has no effect (no fill mode): the values are the element's own again.
    update(&doc, 1000.0);
    assert_eq!(value(&doc, "#a", "opacity"), "1");
    assert_eq!(value(&doc, "#a", "margin-left"), "0px");
    assert_eq!(value(&doc, "#a", "color"), "rgb(0, 0, 0)");
    assert_eq!(events(&recorder), vec![event("animationend", "a", "grow", 1.0)]);
    assert!(animations(&doc).is_empty());
}

#[test]
fn an_animated_font_style_keeps_the_written_form_at_its_ends() {
    // `oblique` and `oblique 14deg` are the same slope but different computed values. Between the ends the value is an angle.
    let doc = document(
        "<!DOCTYPE html><style>\
        @keyframes lean { from { font-style: oblique } to { font-style: oblique 24deg } } \
        @keyframes still { from { font-style: oblique } to { font-style: oblique } } \
        #a { animation: lean 1s linear both } #b { animation: lean 1s linear reverse both } #c { animation: still 1s linear both }\
        </style><div id=a></div><div id=b></div><div id=c></div>",
    );
    update(&doc, 0.0);
    for (time, a, b) in [(0.0, "oblique", "oblique 24deg"), (500.0, "oblique 19deg", "oblique 19deg"), (1000.0, "oblique 24deg", "oblique")] {
        update(&doc, time);
        assert_eq!(value(&doc, "#a", "font-style"), a, "at {time} ms");
        assert_eq!(value(&doc, "#b", "font-style"), b, "reversed, at {time} ms");
        assert_eq!(value(&doc, "#c", "font-style"), "oblique", "between equal values, at {time} ms");
    }
}

#[test]
fn css_animation_objects_report_their_state_and_pause() {
    let doc = document(ANIMATED);
    update(&doc, 0.0);

    let list = animations(&doc);
    assert_eq!(list.len(), 1);
    let animation = &list[0];
    assert_eq!(animation.kind(), AnimationKind::Css("grow".to_string()));
    assert_eq!(animation.target().and_then(|target| target.attribute("id")), Some("a".to_string()));
    assert_eq!(animation.play_state(), PlayState::Running);
    // Created by the last style change event, it starts at the next update, at that event's time.
    assert!(animation.pending());
    assert_eq!(animation.playback_rate(), 1.0);

    update(&doc, 200.0);
    assert!(!animation.pending());
    assert_eq!(animation.start_time(), Some(0.0));
    assert_eq!(animation.current_time(), Some(200.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0.2");

    // Pausing between updates takes effect at the next one, the time at which the pause is ready: the current time is
    // held at that time from then on.
    animation.pause().unwrap();
    assert_eq!(animation.play_state(), PlayState::Paused);
    assert!(animation.pending());
    update(&doc, 400.0);
    assert!(!animation.pending());
    assert_eq!(animation.start_time(), None);
    assert_eq!(animation.current_time(), Some(400.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0.4");
    update(&doc, 600.0);
    assert_eq!(animation.current_time(), Some(400.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0.4");

    // Seeking while paused moves the values at once.
    animation.set_current_time(700.0).unwrap();
    assert_eq!(animation.current_time(), Some(700.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0.7");

    // Playing again resumes from the held time: the new start time makes the current time 700ms at the next update.
    animation.play().unwrap();
    assert_eq!(animation.play_state(), PlayState::Running);
    update(&doc, 800.0);
    assert_eq!(animation.start_time(), Some(100.0));
    assert_eq!(animation.current_time(), Some(700.0));
    update(&doc, 900.0);
    assert_eq!(animation.current_time(), Some(800.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0.8");

    update(&doc, 1100.0);
    assert_eq!(animation.play_state(), PlayState::Finished);
    assert_eq!(value(&doc, "#a", "opacity"), "1");
}

#[test]
fn a_css_transition_runs_when_a_style_change_event_sees_a_new_value() {
    let doc = document(
        "<!DOCTYPE html><style>\
         #t { opacity: 1; margin-left: 0px; color: rgb(0, 0, 0); transition: opacity 1s linear, margin-left 1s linear, color 1s linear } \
         #t.moved { opacity: 0; margin-left: 200px; color: rgb(0, 0, 255) }</style><div id=t></div>",
    );
    let recorder = EventRecorder::new(&doc);
    update(&doc, 0.0);
    assert!(animations(&doc).is_empty());

    // The change is seen by the style change event of the next update, at 100ms: the transitions start then.
    element(&doc, "#t").set_attribute("class", "moved").unwrap();
    update(&doc, 100.0);
    let list = element_animations(&element(&doc, "#t"));
    let mut properties: Vec<_> = list.iter().map(|animation| animation.kind()).collect();
    properties.sort_by_key(|kind| format!("{kind:?}"));
    assert_eq!(
        properties,
        vec![
            AnimationKind::Transition("color".to_string()),
            AnimationKind::Transition("margin-left".to_string()),
            AnimationKind::Transition("opacity".to_string()),
        ]
    );
    assert!(list.iter().all(|animation| animation.play_state() == PlayState::Running));
    // Before the next update the values are still the before-change ones.
    assert_eq!(value(&doc, "#t", "opacity"), "1");

    update(&doc, 600.0);
    assert_eq!(value(&doc, "#t", "opacity"), "0.5");
    assert_eq!(value(&doc, "#t", "margin-left"), "100px");
    assert_eq!(value(&doc, "#t", "color"), "rgb(0, 0, 128)");
    let mut started = events(&recorder);
    started.sort_by(|a, b| (a.0.clone(), a.2.clone()).cmp(&(b.0.clone(), b.2.clone())));
    assert_eq!(
        started,
        vec![
            event("transitionrun", "t", "color", 0.0),
            event("transitionrun", "t", "margin-left", 0.0),
            event("transitionrun", "t", "opacity", 0.0),
            event("transitionstart", "t", "color", 0.0),
            event("transitionstart", "t", "margin-left", 0.0),
            event("transitionstart", "t", "opacity", 0.0),
        ]
    );

    update(&doc, 1100.0);
    assert_eq!(value(&doc, "#t", "opacity"), "0");
    assert_eq!(value(&doc, "#t", "margin-left"), "200px");
    assert_eq!(value(&doc, "#t", "color"), "rgb(0, 0, 255)");
    let mut ended = events(&recorder);
    ended.sort_by(|a, b| a.2.cmp(&b.2));
    assert_eq!(
        ended,
        vec![
            event("transitionend", "t", "color", 1.0),
            event("transitionend", "t", "margin-left", 1.0),
            event("transitionend", "t", "opacity", 1.0),
        ]
    );
    assert!(animations(&doc).is_empty());
    assert!(!needs_update(&doc));
}
