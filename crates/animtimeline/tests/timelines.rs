// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Timelines, animation ranges, the geometry a host gives, and when the next update is needed.

mod common;

use animtimeline::{
    animate, new_animation, next_update, set_box, set_scroll_container, update, AnimateOptions, Duration, ElementBox, Fill, Keyframe,
    NextUpdate, OnTimeline, PlayState, ScrollAxis, ScrollContainer, Timeline, TimelineKind, TimelineTime, Timing,
};
use common::{begin, document, element, value};
use domtree::Document;

const PAGE: &str = "<!DOCTYPE html><style>#scroller { overflow: auto } #a { opacity: 1 }</style>\
    <div id=scroller><div id=before></div><div id=a></div></div><div id=b></div>";

fn fade() -> Vec<Keyframe> {
    vec![Keyframe::new().property("opacity", "0"), Keyframe::new().property("opacity", "1")]
}

fn on(timeline: &Timeline) -> AnimateOptions {
    AnimateOptions { timeline: OnTimeline::Of(timeline.clone()), ..AnimateOptions::default() }
}

fn lasting(millis: f64) -> AnimateOptions {
    AnimateOptions { timing: Timing::duration(millis), ..AnimateOptions::default() }
}

/// A box of 100 by 100 over a content of 300 (wide) by 500 (high): it scrolls by 200 and by 400.
fn scrolled(left: f64, top: f64) -> Option<ScrollContainer> {
    Some(ScrollContainer { scroll_left: left, scroll_top: top, client_width: 100.0, client_height: 100.0, scroll_width: 300.0, scroll_height: 500.0 })
}

fn percent(timeline: &Timeline) -> f64 {
    match timeline.current_time() {
        Some(TimelineTime::Percent(percent)) => percent,
        other => panic!("not a percentage: {other:?}"),
    }
}

#[test]
fn a_document_timeline_counts_milliseconds_from_its_origin() {
    let _test = begin("a_document_timeline_counts_milliseconds_from_its_origin");
    let doc = document(PAGE);
    let timeline = Timeline::document(&doc);
    assert_eq!(timeline.kind(), TimelineKind::Document);
    assert_eq!((timeline.axis(), timeline.offsets()), (None, None));
    assert!(timeline.source().is_none() && timeline.subject().is_none());
    assert_eq!(timeline.current_time(), None);
    let later = Timeline::with_origin(&doc, 40.0).unwrap();
    update(&doc, 100.0);
    assert_eq!(timeline.current_time(), Some(TimelineTime::Millis(100.0)));
    assert_eq!(later.current_time(), Some(TimelineTime::Millis(60.0)));
    assert_eq!(timeline, Timeline::document(&doc));
    assert_ne!(timeline, later);
    for bad in [f64::NAN, f64::INFINITY, f64::NEG_INFINITY] {
        assert_eq!(Timeline::with_origin(&doc, bad).unwrap_err().name(), "TypeError");
    }
}

#[test]
fn an_animation_has_the_timeline_it_was_given() {
    let _test = begin("an_animation_has_the_timeline_it_was_given");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    let animation = animate(&a, &fade(), &lasting(1000.0)).unwrap();
    assert_eq!(animation.timeline(), Some(Timeline::document(&doc)));

    let without = animate(&a, &fade(), &AnimateOptions { timeline: OnTimeline::Nothing, ..lasting(1000.0) }).unwrap();
    assert_eq!(without.timeline(), None);

    // Without a timeline the animation stays where it is sought to.
    update(&doc, 100.0);
    animation.set_timeline(None);
    assert_eq!(animation.timeline(), None);
    animation.set_current_time(250.0).unwrap();
    assert_eq!(animation.position(), Some(TimelineTime::Millis(250.0)));
    let other = Timeline::with_origin(&doc, 50.0).unwrap();
    animation.set_timeline(Some(&other));
    assert_eq!(animation.timeline(), Some(other));
}

#[test]
fn a_scroll_timeline_follows_the_scroll_position_the_host_gives() {
    let _test = begin("a_scroll_timeline_follows_the_scroll_position_the_host_gives");
    let doc = document(PAGE);
    let (scroller, a) = (element(&doc, "#scroller"), element(&doc, "#a"));
    let vertical = Timeline::scroll(&scroller, ScrollAxis::Block);
    let horizontal = Timeline::scroll(&scroller, ScrollAxis::X);
    assert_eq!((vertical.kind(), vertical.axis()), (TimelineKind::Scroll, Some(ScrollAxis::Block)));
    assert_eq!(vertical.source().and_then(|source| source.attribute("id")).as_deref(), Some("scroller"));
    let animation = animate(&a, &fade(), &on(&vertical)).unwrap();
    update(&doc, 0.0);
    // Nothing says that the element can be scrolled: the timeline is inactive and the animation has no effect.
    assert_eq!(vertical.current_time(), None);
    assert_eq!(value(&doc, "#a", "opacity"), "1");
    assert_eq!(next_update(&doc), NextUpdate::Never);

    set_scroll_container(&scroller, scrolled(50.0, 100.0));
    assert_eq!(next_update(&doc), NextUpdate::NextFrame);
    update(&doc, 16.0);
    assert_eq!((percent(&vertical), percent(&horizontal)), (25.0, 25.0));
    update(&doc, 32.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.25");
    assert_eq!(animation.position(), Some(TimelineTime::Percent(25.0)));
    assert_eq!(animation.start_position(), Some(TimelineTime::Percent(0.0)));
    assert_eq!((animation.current_time(), animation.start_time()), (None, None));
    assert_eq!(animation.overall_progress(), Some(0.25));
    let timing = animation.computed_timing().unwrap();
    assert!(timing.in_percent);
    assert_eq!((timing.timing.duration, timing.end_time, timing.local_time), (Duration::Percent(100.0), 100.0, Some(25.0)));

    // Time alone changes nothing; scrolling does.
    assert_eq!(next_update(&doc), NextUpdate::Never);
    update(&doc, 5000.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.25");
    set_scroll_container(&scroller, scrolled(200.0, 300.0));
    update(&doc, 5016.0);
    assert_eq!((percent(&vertical), percent(&horizontal)), (75.0, 100.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0.75");

    set_scroll_container(&scroller, None);
    update(&doc, 5032.0);
    assert_eq!(vertical.current_time(), None);
    assert_eq!(value(&doc, "#a", "opacity"), "1");
}

#[test]
fn the_document_is_a_scroll_container_too() {
    let _test = begin("the_document_is_a_scroll_container_too");
    let doc = document("<!DOCTYPE html><style>@keyframes fade { from { opacity: 0 } to { opacity: 1 } } #a { animation: fade linear; animation-timeline: scroll(root) }</style><div id=a></div>");
    let timeline = Timeline::scroll(&doc.node(), ScrollAxis::Y);
    set_scroll_container(&doc.node(), Some(ScrollContainer { scroll_top: 150.0, client_width: 800.0, client_height: 600.0, scroll_width: 800.0, scroll_height: 900.0, ..ScrollContainer::default() }));
    update(&doc, 0.0);
    update(&doc, 16.0);
    assert_eq!(percent(&timeline), 50.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");
}

#[test]
fn a_scroll_timeline_runs_from_the_side_where_the_text_starts() {
    let _test = begin("a_scroll_timeline_runs_from_the_side_where_the_text_starts");
    let doc = document("<!DOCTYPE html><div id=scroller style='overflow: auto; direction: rtl'></div>");
    let scroller = element(&doc, "#scroller");
    let timeline = Timeline::scroll(&scroller, ScrollAxis::Inline);
    // The web counts scrollLeft down from 0 there.
    set_scroll_container(&scroller, scrolled(-50.0, 0.0));
    update(&doc, 0.0);
    assert_eq!(percent(&timeline), 25.0);
}

/// The document of the view timeline tests: `#a` is 50 high and lies 200 below the start of the content, so it comes into view at
/// a scroll position of 100 and is gone at 250.
fn viewed(style: &str) -> (Document, Timeline) {
    let doc = document(&PAGE.replace("</style>", &format!("{style}</style>")));
    let a = element(&doc, "#a");
    set_box(&a, Some(ElementBox { x: 0.0, y: 200.0, width: 100.0, height: 50.0 }));
    let timeline = Timeline::view(&a, ScrollAxis::Block, "auto").unwrap();
    (doc, timeline)
}

#[test]
fn a_view_timeline_follows_its_subject_through_the_scroll_container() {
    let _test = begin("a_view_timeline_follows_its_subject_through_the_scroll_container");
    let (doc, timeline) = viewed("");
    let (scroller, a) = (element(&doc, "#scroller"), element(&doc, "#a"));
    assert_eq!(timeline.kind(), TimelineKind::View);
    assert_eq!(timeline.subject().and_then(|subject| subject.attribute("id")).as_deref(), Some("a"));
    animate(&a, &fade(), &on(&timeline)).unwrap();
    set_scroll_container(&scroller, scrolled(0.0, 175.0));
    update(&doc, 0.0);
    update(&doc, 16.0);
    assert_eq!(timeline.source().and_then(|source| source.attribute("id")).as_deref(), Some("scroller"));
    assert_eq!(timeline.offsets(), Some((100.0, 250.0)));
    assert_eq!(percent(&timeline), 50.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");

    // The subject moves: the same scroll position is another place on the timeline.
    set_box(&a, Some(ElementBox { x: 0.0, y: 175.0, width: 100.0, height: 100.0 }));
    update(&doc, 32.0);
    assert_eq!(timeline.offsets(), Some((75.0, 275.0)));
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");

    let inset = Timeline::view(&a, ScrollAxis::Block, "10px 20px").unwrap();
    assert_eq!(inset.offsets(), Some((95.0, 265.0)));
    for bad in ["", "nonsense", "10px 10px 10px", "1s"] {
        assert_eq!(Timeline::view(&a, ScrollAxis::Block, bad).unwrap_err().name(), "TypeError", "{bad:?}");
    }
    assert_eq!(Timeline::view(&doc.node(), ScrollAxis::Block, "auto").unwrap_err().name(), "TypeError");
}

#[test]
fn the_source_scrolls_in_one_axis_at_least_and_has_a_box() {
    let _test = begin("the_source_scrolls_in_one_axis_at_least_and_has_a_box");
    let (doc, timeline) = viewed("#scroller { overflow-x: clip; overflow-y: scroll }");
    let source = |timeline: &Timeline| timeline.source().map(|source| source.attribute("id").unwrap_or_default());
    update(&doc, 0.0);
    assert_eq!(source(&timeline).as_deref(), Some("scroller"));
    element(&doc, "#a").set_attribute("style", "display: none").unwrap();
    assert_eq!(source(&timeline), None);
    element(&doc, "#a").set_attribute("style", "").unwrap();
    element(&doc, "#scroller").set_attribute("style", "overflow: clip").unwrap();
    // The document element.
    assert_eq!(source(&timeline).as_deref(), Some(""));

    // A scroll container that is not displayed has no scroll position.
    let scroller = element(&doc, "#scroller");
    let scrolling = Timeline::scroll(&scroller, ScrollAxis::Y);
    set_scroll_container(&scroller, scrolled(0.0, 100.0));
    update(&doc, 16.0);
    assert_eq!(percent(&scrolling), 25.0);
    scroller.set_attribute("style", "display: none").unwrap();
    update(&doc, 32.0);
    update(&doc, 48.0);
    assert_eq!(scrolling.current_time(), None);
}

#[test]
fn css_scroll_driven_animations_follow_the_geometry() {
    let _test = begin("css_scroll_driven_animations_follow_the_geometry");
    let (doc, _) = viewed(
        "@keyframes fade { from { opacity: 0 } to { opacity: 1 } } @keyframes slide { from { margin-left: 0px } to { margin-left: 100px } } \
         #a { animation: fade linear, slide linear both; animation-timeline: view(), scroll(nearest); animation-range: entry, normal }",
    );
    let scroller = element(&doc, "#scroller");
    set_scroll_container(&scroller, scrolled(0.0, 125.0));
    update(&doc, 0.0);
    update(&doc, 16.0);
    // It enters from 100 to 150.
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");
    assert_eq!(value(&doc, "#a", "margin-left"), "31.25px");
    set_scroll_container(&scroller, scrolled(0.0, 400.0));
    update(&doc, 32.0);
    assert_eq!(value(&doc, "#a", "opacity"), "1");
    assert_eq!(value(&doc, "#a", "margin-left"), "100px");
}

#[test]
fn a_range_takes_a_part_of_the_timeline() {
    let _test = begin("a_range_takes_a_part_of_the_timeline");
    let (doc, timeline) = viewed("");
    let (scroller, a) = (element(&doc, "#scroller"), element(&doc, "#a"));
    set_scroll_container(&scroller, scrolled(0.0, 125.0));
    let options = AnimateOptions { range_start: Some("entry".to_string()), range_end: Some("entry".to_string()), ..on(&timeline) };
    let animation = animate(&a, &fade(), &options).unwrap();
    // A name alone is all of that part, and reads back with its offset, as the web's object has one.
    assert_eq!((animation.range_start().as_str(), animation.range_end().as_str()), ("entry 0%", "entry 100%"));
    update(&doc, 0.0);
    update(&doc, 16.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");

    animation.set_range_start("normal").unwrap();
    animation.set_range_end("50%").unwrap();
    assert_eq!((animation.range_start().as_str(), animation.range_end().as_str()), ("normal", "50%"));
    update(&doc, 32.0);
    // From 100 to 175, which is half way of the 150.
    assert_eq!(value(&doc, "#a", "opacity").parse::<f64>().map(|opacity| (opacity * 1000.0).round()), Ok(333.0));

    animation.set_range_start("cover 10px").unwrap();
    assert_eq!(animation.range_start(), "cover 10px");
}

/// A keyframe can stand in a range of the timeline, as `entry 25%` in a `@keyframes` rule does.
#[test]
fn a_keyframe_stands_in_a_range_of_the_timeline() {
    let _test = begin("a_keyframe_stands_in_a_range_of_the_timeline");
    let (doc, timeline) = viewed("");
    let (scroller, a) = (element(&doc, "#scroller"), element(&doc, "#a"));
    set_scroll_container(&scroller, scrolled(0.0, 125.0));
    let place = |range: &str, offset: f64| Keyframe { range: Some(range.to_string()), ..Keyframe::at(offset) };
    // The box comes into view from 100 to 150 and leaves from 200 to 250. The order of the list means nothing for ranges.
    let keyframes = [place("exit", 1.0).property("opacity", "0"), place("entry", 0.0).property("opacity", "0"), place("entry", 1.0).property("opacity", "1")];
    let animation = animate(&a, &keyframes, &on(&timeline)).unwrap();
    update(&doc, 0.0);
    update(&doc, 16.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");
    set_scroll_container(&scroller, scrolled(0.0, 200.0));
    update(&doc, 32.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.5");
    let read: Vec<_> = animation.keyframes().into_iter().map(|k| (k.range.unwrap_or_default(), k.offset, (k.computed_offset * 300.0).round())).collect();
    let named = |range: &str, offset: f64, computed: f64| (range.to_string(), Some(offset), computed);
    assert_eq!(read, [named("exit", 1.0, 300.0), named("entry", 0.0, 0.0), named("entry", 1.0, 100.0)]);

    for (range, offset) in [("nonsense", 0.5), ("normal", 0.5), ("entry", f64::NAN), ("entry 5%, exit", 0.5)] {
        assert_eq!(animation.set_keyframes(&[place(range, offset)]).unwrap_err().name(), "TypeError", "{range:?} {offset}");
    }
    // A range without an offset is no place, and the keyframe is spread as any other.
    animation.set_keyframes(&[Keyframe { range: Some("entry".to_string()), ..Keyframe::new() }.property("opacity", "0.25")]).unwrap();
    assert_eq!((animation.keyframes()[0].range.as_deref(), animation.keyframes()[0].offset), (None, None));
}

#[test]
fn text_that_is_no_range_is_refused() {
    let _test = begin("text_that_is_no_range_is_refused");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    let animation = new_animation(&a, &fade(), &lasting(1000.0)).unwrap();
    assert_eq!((animation.range_start().as_str(), animation.range_end().as_str()), ("normal", "normal"));
    animation.set_range_start("contain 25%").unwrap();
    for bad in ["", "nonsense", "none 10px", "entry entry", "10s", "contain 10em", "contain calc(sign(100em - 1px) * 20px)"] {
        assert_eq!(animation.set_range_start(bad).unwrap_err().name(), "TypeError", "start {bad:?}");
        assert_eq!(animation.set_range_end(bad).unwrap_err().name(), "TypeError", "end {bad:?}");
        let options = AnimateOptions { range_start: Some(bad.to_string()), ..lasting(1000.0) };
        assert_eq!(animate(&a, &fade(), &options).unwrap_err().name(), "TypeError", "animate {bad:?}");
    }
    // A refused range changes nothing.
    assert_eq!((animation.range_start().as_str(), animation.range_end().as_str()), ("contain 25%", "normal"));
}

#[test]
fn a_time_has_to_be_in_the_unit_of_the_timeline() {
    let _test = begin("a_time_has_to_be_in_the_unit_of_the_timeline");
    let doc = document(PAGE);
    let (scroller, a) = (element(&doc, "#scroller"), element(&doc, "#a"));
    set_scroll_container(&scroller, scrolled(0.0, 100.0));
    update(&doc, 0.0);
    let timed = animate(&a, &fade(), &lasting(1000.0)).unwrap();
    let scroll_driven = animate(&a, &fade(), &on(&Timeline::scroll(&scroller, ScrollAxis::Block))).unwrap();
    update(&doc, 16.0);
    let (millis, percent) = (Some(TimelineTime::Millis(10.0)), Some(TimelineTime::Percent(10.0)));
    assert_eq!(timed.set_position(percent).unwrap_err().name(), "TypeError");
    assert_eq!(timed.set_start_position(percent).unwrap_err().name(), "TypeError");
    assert_eq!(scroll_driven.set_position(millis).unwrap_err().name(), "TypeError");
    assert_eq!(scroll_driven.set_start_position(millis).unwrap_err().name(), "TypeError");
    assert_eq!(scroll_driven.set_current_time(10.0).unwrap_err().name(), "TypeError");
    timed.set_position(millis).unwrap();
    assert_eq!(timed.position(), millis);
    scroll_driven.set_position(percent).unwrap();
    assert_eq!(scroll_driven.position(), percent);
    scroll_driven.set_start_position(percent).unwrap();
    assert_eq!(scroll_driven.start_position(), percent);
}

#[test]
fn numbers_that_are_not_finite_are_refused() {
    let _test = begin("numbers_that_are_not_finite_are_refused");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    let animation = animate(&a, &fade(), &lasting(1000.0)).unwrap();
    update(&doc, 100.0);
    for bad in [f64::NAN, f64::INFINITY, f64::NEG_INFINITY] {
        assert_eq!(animation.set_playback_rate(bad).unwrap_err().name(), "TypeError");
        assert_eq!(animation.update_playback_rate(bad).unwrap_err().name(), "TypeError");
        assert_eq!(animation.set_current_time(bad).unwrap_err().name(), "TypeError");
        assert_eq!(animation.set_start_time(Some(bad)).unwrap_err().name(), "TypeError");
        assert_eq!(animation.set_position(Some(TimelineTime::Millis(bad))).unwrap_err().name(), "TypeError");
        for timing in [
            Timing { delay: Some(bad), ..Timing::default() },
            Timing { end_delay: Some(bad), ..Timing::default() },
            Timing { iteration_start: Some(bad), ..Timing::default() },
        ] {
            assert_eq!(animation.update_timing(&timing).unwrap_err().name(), "TypeError", "{timing:?}");
        }
    }
    let percent = Timing { duration: Some(Duration::Percent(50.0)), ..Timing::default() };
    assert_eq!(animation.update_timing(&percent).unwrap_err().name(), "TypeError");
    assert_eq!((animation.playback_rate(), animation.current_time(), animation.play_state()), (1.0, Some(0.0), PlayState::Running));
}

#[test]
fn the_crate_says_when_the_next_update_is_needed() {
    let _test = begin("the_crate_says_when_the_next_update_is_needed");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    assert_eq!(next_update(&doc), NextUpdate::Never);
    update(&doc, 0.0);
    assert_eq!(next_update(&doc), NextUpdate::Never);

    // An animation that waits for its delay, then runs, then ends.
    let options = AnimateOptions { timing: Timing { delay: Some(300.0), fill: Some(Fill::Forwards), ..Timing::duration(1000.0) }, ..AnimateOptions::default() };
    let fading = animate(&a, &fade(), &options).unwrap();
    assert_eq!(next_update(&doc), NextUpdate::NextFrame);
    update(&doc, 100.0);
    assert_eq!(next_update(&doc), NextUpdate::At(400.0));
    update(&doc, 250.0);
    assert_eq!(next_update(&doc), NextUpdate::At(400.0));
    update(&doc, 400.0);
    assert_eq!(next_update(&doc), NextUpdate::NextFrame);
    fading.pause().unwrap();
    update(&doc, 500.0);
    assert_eq!(next_update(&doc), NextUpdate::Never);
    fading.play().unwrap();
    update(&doc, 600.0);
    update(&doc, 2000.0);
    assert_eq!(fading.play_state(), PlayState::Finished);
    assert_eq!(next_update(&doc), NextUpdate::Never);
}

#[test]
fn between_two_steps_nothing_has_to_be_updated() {
    let _test = begin("between_two_steps_nothing_has_to_be_updated");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    let keyframes = [Keyframe::new().property("opacity", "0").easing("steps(4, end)"), Keyframe::new().property("opacity", "1").easing("steps(4, end)")];
    animate(&a, &keyframes, &lasting(1000.0)).unwrap();
    update(&doc, 0.0);
    update(&doc, 100.0);
    assert_eq!(next_update(&doc), NextUpdate::At(250.0));
    assert_eq!(value(&doc, "#a", "opacity"), "0");
    update(&doc, 250.0);
    assert_eq!(value(&doc, "#a", "opacity"), "0.25");
}

#[test]
fn an_undisplayed_target_needs_no_frames() {
    let _test = begin("an_undisplayed_target_needs_no_frames");
    let doc = document("<!DOCTYPE html><div style='display: none'><div id=a></div></div>");
    update(&doc, 0.0);
    animate(&element(&doc, "#a"), &fade(), &lasting(1000.0)).unwrap();
    update(&doc, 0.0);
    update(&doc, 100.0);
    assert_eq!(next_update(&doc), NextUpdate::At(1000.0));
}

#[test]
fn percentages_in_a_blended_transform_count_of_the_box() {
    let _test = begin("percentages_in_a_blended_transform_count_of_the_box");
    let doc = document(PAGE);
    let a = element(&doc, "#a");
    update(&doc, 0.0);
    // Lists of different functions are blended as matrices, which need the size of the box.
    let keyframes = [Keyframe::new().property("transform", "translateX(50%)"), Keyframe::new().property("transform", "scale(1) translateX(100%)")];
    set_box(&a, Some(ElementBox { x: 0.0, y: 0.0, width: 200.0, height: 100.0 }));
    animate(&a, &keyframes, &lasting(1000.0)).unwrap();
    update(&doc, 0.0);
    update(&doc, 500.0);
    assert_eq!(value(&doc, "#a", "transform"), "matrix(1, 0, 0, 1, 150, 0)");
    set_box(&a, Some(ElementBox { x: 0.0, y: 0.0, width: 400.0, height: 100.0 }));
    assert_eq!(value(&doc, "#a", "transform"), "matrix(1, 0, 0, 1, 300, 0)");
}
