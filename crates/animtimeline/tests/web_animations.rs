//! The Web Animations API a host drives without a script engine: animations made with `animate()`, their timing and
//! keyframes, playback control, and the host's clock (`advance`). Each `update` or `advance` is one rendering update at a
//! fixed time.

mod common;

use animtimeline::{
    advance, animate, animations, element_animations, needs_update, new_animation, timeline_current_time, update, AnimateOptions,
    AnimationKind, Direction, Duration, Fill, Keyframe, PlayState, ReplaceState, Timing,
};
use common::{begin, document, element, value};
use cssstyle::cssom::{inline_style, StyleSheet};

const PAGE: &str = "<!DOCTYPE html><style>#a { opacity: 1; margin-left: 0px }</style><div id=a></div><div id=b></div>";

fn fade() -> Vec<Keyframe> {
    vec![Keyframe::new().property("opacity", "0"), Keyframe::new().property("opacity", "1")]
}

fn lasting(millis: f64) -> AnimateOptions {
    AnimateOptions { timing: Timing::duration(millis), ..AnimateOptions::default() }
}

#[test]
fn an_animation_made_by_the_host_runs_on_the_documents_time() {
    let _test = begin("an_animation_made_by_the_host_runs_on_the_documents_time");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    update(&doc, 0.0);

    let options = AnimateOptions { id: Some("fade".to_string()), ..lasting(1000.0) };
    let animation = animate(&a, &fade(), &options).unwrap();
    assert_eq!(animation.kind(), AnimationKind::Script("fade".to_string()));
    assert_eq!(animation.id(), "fade");
    assert_eq!(animation.target().and_then(|target| target.attribute("id")), Some("a".to_string()));
    assert_eq!(animation.play_state(), PlayState::Running);
    assert!(animation.pending());
    // The current time is held at 0 until the animation is ready.
    assert_eq!(animation.current_time(), Some(0.0));
    // Playing made it pending: it is ready at the next update, with that update's time as its start time.
    assert_eq!(element_animations(&a).len(), 1);

    update(&doc, 100.0);
    assert!(!animation.pending());
    assert_eq!(animation.start_time(), Some(100.0));
    assert_eq!(animation.current_time(), Some(0.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0");

    update(&doc, 600.0);
    assert_eq!(animation.current_time(), Some(500.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");
    assert_eq!(value(&doc, "#b", "opacity"), "1");
    assert!(needs_update(&doc));

    // Past its end, with no fill mode, the animation has no effect.
    update(&doc, 1100.0);
    assert_eq!(animation.play_state(), PlayState::Finished);
    assert_eq!(value(&doc, "#a", "opacity"), "1");
}

#[test]
fn advance_is_the_hosts_clock_in_steps() {
    let _test = begin("advance_is_the_hosts_clock_in_steps");
    let doc = document(PAGE);
    assert_eq!(timeline_current_time(&doc), None);
    // The first call starts the document's time at 0: animations the style sheets ask for start there.
    assert_eq!(advance(&doc, 250.0), 250.0);
    assert_eq!(timeline_current_time(&doc), Some(250.0));
    assert_eq!(advance(&doc, 0.0), 250.0);
    // Time does not go back.
    assert_eq!(advance(&doc, -100.0), 250.0);

    let a = element(&doc, "#a");
    let animation = animate(&a, &fade(), &lasting(1000.0)).unwrap();
    // Each step is one rendering update: the animation is ready at the first one, which starts it at that time.
    advance(&doc, 100.0);
    assert_eq!(animation.start_time(), Some(350.0));
    advance(&doc, 500.0);
    assert_eq!(timeline_current_time(&doc), Some(850.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");
    advance(&doc, 250.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.75");
}

#[test]
fn keyframes_have_offsets_easings_and_the_webs_property_names() {
    let _test = begin("keyframes_have_offsets_easings_and_the_webs_property_names");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    // CSS names, the web's attribute names and a custom property all name properties.
    let keyframes = vec![
        Keyframe::at(0.0).property("margin-left", "0px"),
        Keyframe::at(0.25).property("marginLeft", "100px"),
        Keyframe::at(1.0).property("margin-left", "200px"),
    ];
    let animation = animate(&a, &keyframes, &lasting(1000.0)).unwrap();
    update(&doc, 0.0);
    assert_eq!(animation.start_time(), Some(0.0));

    update(&doc, 125.0);
    assert_eq!(value(&doc, "#a", "margin-left"), "50px");
    update(&doc, 250.0);
    assert_eq!(value(&doc, "#a", "margin-left"), "100px");
    update(&doc, 625.0);
    assert_eq!(value(&doc, "#a", "margin-left"), "150px");

    // The easing of a keyframe shapes the way to the next one: steps(2) jumps to the middle at once.
    let stepped = vec![Keyframe::at(0.0).property("opacity", "0").easing("steps(2, jump-start)"), Keyframe::at(1.0).property("opacity", "1")];
    let b = element(&doc, "#b");
    animate(&b, &stepped, &lasting(1000.0)).unwrap();
    update(&doc, 700.0);
    update(&doc, 800.0);
    assert_eq!(value(&doc, "#b", "opacity"), "0.5");
    update(&doc, 1300.0);
    assert_eq!(value(&doc, "#b", "opacity"), "1");
}

#[test]
fn bad_arguments_fail_as_they_do_on_the_web() {
    let _test = begin("bad_arguments_fail_as_they_do_on_the_web");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    let name = |result: Result<animtimeline::Animation, animtimeline::AnimationError>| result.err().map(|error| error.name());

    // Offsets are between 0 and 1, and do not go back.
    assert_eq!(name(animate(&a, &[Keyframe::at(2.0).property("opacity", "0")], &lasting(100.0))), Some("TypeError"));
    assert_eq!(name(animate(&a, &[Keyframe::at(0.5).property("opacity", "0"), Keyframe::at(0.25).property("opacity", "1")], &lasting(100.0))), Some("TypeError"));
    // An easing is a timing function.
    assert_eq!(name(animate(&a, &[Keyframe::new().easing("bogus").property("opacity", "0")], &lasting(100.0))), Some("TypeError"));
    // Timing members are in range.
    assert_eq!(name(animate(&a, &fade(), &lasting(-1.0))), Some("TypeError"));
    let negative_start = AnimateOptions { timing: Timing { iteration_start: Some(-1.0), ..Timing::default() }, ..AnimateOptions::default() };
    assert_eq!(name(animate(&a, &fade(), &negative_start)), Some("TypeError"));
    let bad_easing = AnimateOptions { timing: Timing { easing: Some("steps(".to_string()), ..Timing::default() }, ..AnimateOptions::default() };
    assert_eq!(name(animate(&a, &fade(), &bad_easing)), Some("TypeError"));
    // A pseudo-element is a selector the engine knows.
    let bad_pseudo = AnimateOptions { pseudo_element: Some("::no-such-pseudo".to_string()), ..lasting(100.0) };
    assert_eq!(name(animate(&a, &fade(), &bad_pseudo)), Some("SyntaxError"));
    // Nothing was made by the failed calls.
    assert!(element_animations(&a).is_empty());

    // A property the engine does not know, and a value that does not parse for a known one, are left out.
    let lenient = vec![
        Keyframe::at(0.0).property("opacity", "0").property("not-a-property", "1").property("margin-left", "banana"),
        Keyframe::at(1.0).property("opacity", "1"),
    ];
    let animation = animate(&a, &lenient, &lasting(100.0)).unwrap();
    let properties: Vec<_> = animation.keyframes().iter().map(|keyframe| keyframe.properties.iter().map(|(name, _)| name.clone()).collect::<Vec<_>>()).collect();
    assert_eq!(properties, vec![vec!["opacity".to_string()], vec!["opacity".to_string()]]);
}

#[test]
fn an_effects_timing_is_read_and_updated() {
    let _test = begin("an_effects_timing_is_read_and_updated");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    update(&doc, 0.0);

    let options = AnimateOptions {
        timing: Timing {
            duration: Some(Duration::Millis(1000.0)),
            delay: Some(500.0),
            iterations: Some(2.0),
            direction: Some(Direction::Alternate),
            fill: Some(Fill::Both),
            easing: Some("linear".to_string()),
            ..Timing::default()
        },
        ..AnimateOptions::default()
    };
    let animation = animate(&a, &fade(), &options).unwrap();
    let timing = animation.effect_timing().unwrap();
    assert_eq!(timing.delay, 500.0);
    assert_eq!(timing.end_delay, 0.0);
    assert_eq!(timing.iterations, 2.0);
    assert_eq!(timing.duration, Duration::Millis(1000.0));
    assert_eq!(timing.direction, Direction::Alternate);
    assert_eq!(timing.fill, Fill::Both);
    assert_eq!(timing.easing, "linear");

    update(&doc, 100.0); // ready: starts at 100
    // In the delay, the backwards fill shows the first keyframe.
    update(&doc, 300.0);
    let computed = animation.computed_timing().unwrap();
    assert_eq!(computed.local_time, Some(200.0));
    assert_eq!(computed.end_time, 2500.0);
    assert_eq!(computed.active_duration, 2000.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0");

    // 100 + 500 + 250 into the first iteration.
    update(&doc, 850.0);
    let computed = animation.computed_timing().unwrap();
    assert_eq!(computed.local_time, Some(750.0));
    assert_eq!(computed.current_iteration, Some(0.0));
    assert_eq!(computed.progress, Some(0.25));
    assert_eq!(value(&doc, "#a", "opacity"), "0.25");

    // The second iteration of an alternating animation runs backwards.
    update(&doc, 1850.0);
    let computed = animation.computed_timing().unwrap();
    assert_eq!(computed.current_iteration, Some(1.0));
    assert_eq!(computed.progress, Some(0.75));
    assert_eq!(value(&doc, "#a", "opacity"), "0.75");

    // Updating the timing takes effect on the next resolution; invalid timing is refused and changes nothing.
    animation.update_timing(&Timing { iterations: Some(1.0), ..Timing::default() }).unwrap();
    assert_eq!(animation.effect_timing().unwrap().iterations, 1.0);
    let refused = animation.update_timing(&Timing { iterations: Some(-1.0), ..Timing::default() });
    assert_eq!(refused.err().map(|error| error.name()), Some("TypeError"));
    assert_eq!(animation.effect_timing().unwrap().iterations, 1.0);
    // Past the end with a forwards fill, the last keyframe stays.
    update(&doc, 2100.0);
    assert_eq!(animation.play_state(), PlayState::Finished);
    assert_eq!(value(&doc, "#a", "opacity"), "1");
}

#[test]
fn keyframes_are_read_and_replaced() {
    let _test = begin("keyframes_are_read_and_replaced");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    let keyframes = vec![
        Keyframe::new().property("opacity", "0"),
        Keyframe::new().property("opacity", "0.5").property("margin-left", "10px"),
        Keyframe::new().property("opacity", "1"),
    ];
    let animation = animate(&a, &keyframes, &lasting(1000.0)).unwrap();
    let read = animation.keyframes();
    // Offsets that were not given are spread evenly.
    assert_eq!(read.iter().map(|keyframe| keyframe.offset).collect::<Vec<_>>(), vec![None, None, None]);
    assert_eq!(read.iter().map(|keyframe| keyframe.computed_offset).collect::<Vec<_>>(), vec![0.0, 0.5, 1.0]);
    assert_eq!(read[0].easing, "linear");
    assert_eq!(read[1].properties, vec![("margin-left".to_string(), "10px".to_string()), ("opacity".to_string(), "0.5".to_string())]);
    assert_eq!(read[2].properties, vec![("opacity".to_string(), "1".to_string())]);

    update(&doc, 0.0);
    update(&doc, 250.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.25");

    // New keyframes take over at the next resolution of style.
    animation.set_keyframes(&[Keyframe::new().property("opacity", "0.5"), Keyframe::new().property("opacity", "1")]).unwrap();
    assert_eq!(animation.keyframes().len(), 2);
    update(&doc, 500.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.75");
    assert_eq!(value(&doc, "#a", "margin-left"), "0px");
    let refused = animation.set_keyframes(&[Keyframe::at(3.0)]);
    assert_eq!(refused.err().map(|error| error.name()), Some("TypeError"));
    assert_eq!(animation.keyframes().len(), 2);
}

#[test]
fn playback_is_controlled_through_the_animation() {
    let _test = begin("playback_is_controlled_through_the_animation");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    let animation = animate(&a, &fade(), &lasting(1000.0)).unwrap();
    update(&doc, 100.0);
    update(&doc, 600.0);
    assert_eq!(animation.current_time(), Some(500.0));

    // A faster animation keeps its current time and moves on from there at the new rate.
    animation.set_playback_rate(2.0);
    assert_eq!(animation.playback_rate(), 2.0);
    assert_eq!(animation.current_time(), Some(500.0));
    update(&doc, 800.0);
    assert_eq!(animation.current_time(), Some(900.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0.9");

    // reverse() plays it backwards from where it is when it is ready, at the next update.
    animation.set_playback_rate(1.0);
    animation.reverse().unwrap();
    // The new rate is pending, like the play: it applies when the animation is ready, at the next update.
    assert_eq!(animation.playback_rate(), 1.0);
    update(&doc, 900.0);
    assert_eq!(animation.playback_rate(), -1.0);
    update(&doc, 1000.0);
    assert_eq!(animation.play_state(), PlayState::Running);
    // Until it was ready the animation kept running forwards, so it turned at 1000 (its end) and is 100ms back from there.
    assert_eq!(animation.current_time(), Some(900.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0.9");

    // Seeking by start time: the animation began at -500, so it is half way at 0.
    animation.set_playback_rate(1.0);
    animation.set_start_time(Some(500.0)).unwrap();
    assert_eq!(animation.current_time(), Some(500.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");

    // Finishing jumps to the end; cancelling makes the animation idle and removes its effect.
    animation.finish().unwrap();
    assert_eq!(animation.play_state(), PlayState::Finished);
    animation.cancel();
    assert_eq!(animation.play_state(), PlayState::Idle);
    assert_eq!(animation.current_time(), None);
    assert_eq!(value(&doc, "#a", "opacity"), "1");
    assert!(animations(&doc).is_empty());

    // An idle animation made with new_animation plays when asked, and not before.
    let idle = new_animation(&a, &fade(), &lasting(1000.0)).unwrap();
    assert_eq!(idle.play_state(), PlayState::Idle);
    update(&doc, 1100.0);
    assert_eq!(value(&doc, "#a", "opacity"), "1");
    idle.play().unwrap();
    update(&doc, 1200.0);
    update(&doc, 1700.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");
}

#[test]
fn a_finished_animation_is_replaced_by_a_later_one_unless_it_persists() {
    let _test = begin("a_finished_animation_is_replaced_by_a_later_one_unless_it_persists");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    let hold = AnimateOptions { timing: Timing { duration: Some(Duration::Millis(100.0)), fill: Some(Fill::Forwards), ..Timing::default() }, ..AnimateOptions::default() };
    let first = animate(&a, &[Keyframe::new().property("opacity", "0.25")], &hold).unwrap();
    let kept = animate(&a, &[Keyframe::new().property("opacity", "0.5")], &hold).unwrap();
    kept.persist();
    let last = animate(&a, &[Keyframe::new().property("opacity", "0.75")], &hold).unwrap();
    update(&doc, 10.0);
    update(&doc, 500.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.75");
    assert_eq!(last.replace_state(), ReplaceState::Active);
    // The finished animations that the last one covers are removed, except the one that persists.
    assert_eq!(first.replace_state(), ReplaceState::Removed);
    assert_eq!(kept.replace_state(), ReplaceState::Persisted);
    let remaining = element_animations(&a);
    assert_eq!(remaining.len(), 2);
}

#[test]
fn commit_styles_writes_the_current_values_into_the_inline_style() {
    let _test = begin("commit_styles_writes_the_current_values_into_the_inline_style");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    let hold = AnimateOptions { timing: Timing { duration: Some(Duration::Millis(1000.0)), fill: Some(Fill::Forwards), ..Timing::default() }, ..AnimateOptions::default() };
    let animation = animate(&a, &fade(), &hold).unwrap();
    update(&doc, 10.0);
    update(&doc, 260.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.25");
    assert_eq!(inline_style(&a).property("opacity").unwrap(), "");
    animation.commit_styles().unwrap();
    assert_eq!(inline_style(&a).property("opacity").unwrap(), "0.25");
    // The committed value outlives the animation.
    animation.cancel();
    assert_eq!(value(&doc, "#a", "opacity"), "0.25");
}

#[test]
fn an_animation_with_the_implicit_keyframe_of_css_starts_from_the_elements_value() {
    let _test = begin("an_animation_with_the_implicit_keyframe_of_css_starts_from_the_elements_value");
    // A @keyframes rule with only a `to` keyframe takes its start from the element's style, and the animation's timing
    // function shapes that interval like any other.
    let doc = document(
        "<!DOCTYPE html><style>@keyframes up { to { opacity: 1 } } \
         #a { opacity: 0.5; animation: up 1s linear } \
         #b { opacity: 0.5; animation: up 1s steps(2, jump-end) }</style><div id=a></div><div id=b></div>",
    );
    update(&doc, 0.0);
    update(&doc, 300.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.65");
    assert_eq!(value(&doc, "#b", "opacity"), "0.5");
    update(&doc, 600.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.8");
    assert_eq!(value(&doc, "#b", "opacity"), "0.75");

    // The implicit keyframe is part of what getKeyframes() reports for the CSS animation.
    let list = element_animations(&element(&doc, "#a"));
    let keyframes = list[0].keyframes();
    assert_eq!(keyframes.iter().map(|keyframe| keyframe.computed_offset).collect::<Vec<_>>(), vec![0.0, 1.0]);
    assert_eq!(keyframes[0].properties, vec![("opacity".to_string(), "0.5".to_string())]);
    assert_eq!(keyframes[1].properties, vec![("opacity".to_string(), "1".to_string())]);
}

#[test]
fn registering_a_custom_property_while_it_animates_recomputes_the_keyframes() {
    let _test = begin("registering_a_custom_property_while_it_animates_recomputes_the_keyframes");
    let doc = document("<!DOCTYPE html><style>#a { --x: 0 }</style><div id=a></div>");
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    let animation = animate(&a, &[Keyframe::at(0.0).property("--x", "0"), Keyframe::at(1.0).property("--x", "10")], &lasting(1000.0)).unwrap();
    update(&doc, 0.0);
    // Not registered, the property is a token stream, and a token stream does not interpolate: it flips half way.
    update(&doc, 250.0);
    assert_eq!(value(&doc, "#a", "--x"), "0");
    update(&doc, 750.0);
    assert_eq!(value(&doc, "#a", "--x"), "10");

    // Registered as a number, it interpolates; the animation that was running picks that up.
    let style = element(&doc, "style");
    let sheet = StyleSheet::of(&style).unwrap();
    sheet.insert_rule("@property --x { syntax: '<number>'; inherits: false; initial-value: 0 }", 1).unwrap();
    update(&doc, 750.0);
    assert_eq!(value(&doc, "#a", "--x"), "7.5");
    update(&doc, 250.0 + 1000.0);
    assert_eq!(animation.play_state(), PlayState::Finished);
}

#[test]
fn a_transition_is_started_by_an_edit_the_host_makes() {
    let _test = begin("a_transition_is_started_by_an_edit_the_host_makes");
    let doc = document("<!DOCTYPE html><style>#a { opacity: 1; transition: opacity 1s linear }</style><div id=a></div>");
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    inline_style(&a).set_property("opacity", "0").unwrap();
    update(&doc, 100.0);
    let list = element_animations(&a);
    assert_eq!(list.len(), 1);
    assert_eq!(list[0].kind(), AnimationKind::Transition("opacity".to_string()));
    update(&doc, 600.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");
    // The transition's effect is an ordinary one: its keyframes run from the before-change value to the after-change one.
    let keyframes = list[0].keyframes();
    assert_eq!(keyframes.iter().map(|keyframe| keyframe.properties.clone()).collect::<Vec<_>>(), vec![
        vec![("opacity".to_string(), "1".to_string())],
        vec![("opacity".to_string(), "0".to_string())],
    ]);
    advance(&doc, 1000.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0");
    assert!(!needs_update(&doc));
}

#[test]
fn an_animation_targets_a_pseudo_element() {
    let _test = begin("an_animation_targets_a_pseudo_element");
    let doc = document("<!DOCTYPE html><style>#a::before { content: 'x'; opacity: 1 }</style><div id=a></div>");
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    let options = AnimateOptions { pseudo_element: Some("::before".to_string()), ..lasting(1000.0) };
    let animation = animate(&a, &fade(), &options).unwrap();
    // It is the element's animation, and it is listed once its pseudo-element exists.
    assert_eq!(animation.target().and_then(|target| target.attribute("id")), Some("a".to_string()));
    update(&doc, 100.0);
    assert_eq!(animation.play_state(), PlayState::Running);
    assert_eq!(value(&doc, "#a", "opacity"), "1");
}

#[test]
fn a_starting_style_is_the_before_change_style_of_a_new_element() {
    let _test = begin("a_starting_style_is_the_before_change_style_of_a_new_element");
    // https://drafts.csswg.org/css-transitions-2/#starting-style: an element with no earlier style transitions from the
    // @starting-style declarations to its own.
    let doc = document(
        "<!DOCTYPE html><style>#a { opacity: 1; transition: opacity 1s linear } \
         @starting-style { #a { opacity: 0 } } \
         #plain { opacity: 1; transition: opacity 1s linear }</style><div id=a></div><div id=plain></div>",
    );
    update(&doc, 0.0);
    update(&doc, 250.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.25");
    assert_eq!(element_animations(&element(&doc, "#a")).len(), 1);
    // Without @starting-style rules the element has no before-change style and nothing transitions.
    assert_eq!(value(&doc, "#plain", "opacity"), "1");
    assert!(element_animations(&element(&doc, "#plain")).is_empty());
    update(&doc, 1000.0);
    assert_eq!(value(&doc, "#a", "opacity"), "1");
}

#[test]
fn an_important_declaration_wins_over_an_animation() {
    let _test = begin("an_important_declaration_wins_over_an_animation");
    // https://drafts.csswg.org/css-cascade-5/#cascade-sort: !important declarations are above animations; the ones that are
    // not stay animated. This is the cascade applied again after the animations.
    let doc = document(
        "<!DOCTYPE html><style>@keyframes fade { from { opacity: 0; margin-left: 0px } to { opacity: 1; margin-left: 100px } } \
         #a { animation: fade 1s linear; opacity: 0.5 !important }</style><div id=a></div>",
    );
    update(&doc, 0.0);
    update(&doc, 500.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");
    assert_eq!(value(&doc, "#a", "margin-left"), "50px");
}

#[test]
fn a_value_that_depends_on_an_animated_one_follows_it() {
    let _test = begin("a_value_that_depends_on_an_animated_one_follows_it");
    // `em` lengths are computed from the font size the animation gives, which the cascade applied after the animations
    // takes into account.
    let doc = document(
        "<!DOCTYPE html><style>@keyframes grow { from { font-size: 10px } to { font-size: 20px } } \
         #a { animation: grow 1s linear; width: 2em }</style><div id=a></div>",
    );
    update(&doc, 0.0);
    update(&doc, 500.0);
    assert_eq!(value(&doc, "#a", "font-size"), "15px");
    assert_eq!(value(&doc, "#a", "width"), "30px");
}
