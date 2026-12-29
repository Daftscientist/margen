// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Timelines: what gives an animation its time. A document timeline counts milliseconds; a scroll or view timeline counts percent
//! of how far something is scrolled.
//!
//! This file also has the two things a program tells the crate when it lays out or scrolls a document itself: where an element's
//! box is, and how far a scroll container is scrolled.

use crate::sys::*;
use crate::{result, run, take, Animation, AnimationError};
use alloc::string::String;
use core::ffi::{c_char, c_int};
use domtree::{Document, Node};
use margen_wtf::engine::NativePtr;

/// A time of a timeline, or of an animation on one.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum TimelineTime {
    /// On a document timeline.
    Millis(f64),
    /// On a scroll or view timeline: percent, so 50.0 is half way.
    Percent(f64),
}

impl TimelineTime {
    fn from_raw(raw: margen_animtimeline_time) -> Option<TimelineTime> {
        match raw.unit {
            1 => Some(TimelineTime::Millis(raw.value)),
            2 => Some(TimelineTime::Percent(raw.value)),
            _ => None,
        }
    }

    fn raw(time: Option<TimelineTime>) -> margen_animtimeline_time {
        match time {
            None => margen_animtimeline_time { unit: 0, value: 0.0 },
            Some(TimelineTime::Millis(value)) => margen_animtimeline_time { unit: 1, value },
            Some(TimelineTime::Percent(value)) => margen_animtimeline_time { unit: 2, value },
        }
    }
}

/// `ScrollAxis`: the direction a scroll or view timeline follows.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum ScrollAxis {
    /// The direction in which blocks follow each other: down, in a page that is written horizontally.
    #[default]
    Block,
    /// The direction of a line of text.
    Inline,
    X,
    Y,
}

impl ScrollAxis {
    fn raw(self) -> c_int {
        match self {
            ScrollAxis::Block => 0,
            ScrollAxis::Inline => 1,
            ScrollAxis::X => 2,
            ScrollAxis::Y => 3,
        }
    }

    fn from_raw(raw: c_int) -> Option<ScrollAxis> {
        match raw {
            0 => Some(ScrollAxis::Block),
            1 => Some(ScrollAxis::Inline),
            2 => Some(ScrollAxis::X),
            3 => Some(ScrollAxis::Y),
            _ => None,
        }
    }
}

/// What a [`Timeline`] follows.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum TimelineKind {
    /// The time the host gives with [`update`](crate::update) (`DocumentTimeline`).
    Document,
    /// How far a scroll container is scrolled (`ScrollTimeline`).
    Scroll,
    /// How far an element has moved through its scroll container (`ViewTimeline`).
    View,
}

/// `AnimationTimeline`: an owning handle to a timeline. Two handles are equal when they stand for the same timeline.
///
/// ```
/// use animtimeline::{animate, AnimateOptions, Keyframe, OnTimeline, ScrollAxis, ScrollContainer, Timeline, TimelineTime};
/// use domtree::Document;
///
/// let doc = Document::new("http://example.test/");
/// cssstyle::set_viewport(&doc, 800, 600);
/// markdom::parse_html_document(&doc, "<div id=box style='overflow: scroll'><p>hi</p></div>").unwrap();
/// let container = doc.node().query_selector("#box").unwrap().unwrap();
/// let p = doc.node().query_selector("p").unwrap().unwrap();
///
/// let keyframes = [Keyframe::new().property("opacity", "0"), Keyframe::new().property("opacity", "1")];
/// let timeline = Timeline::scroll(&container, ScrollAxis::Block);
/// let options = AnimateOptions { timeline: OnTimeline::Of(timeline.clone()), ..AnimateOptions::default() };
/// animate(&p, &keyframes, &options).unwrap();
///
/// // 300 pixels of content in a box of 100, scrolled down by 50 of the 200 it can move.
/// let mut position = ScrollContainer { client_height: 100.0, scroll_height: 300.0, ..ScrollContainer::default() };
/// animtimeline::set_scroll_container(&container, Some(position));
/// animtimeline::update(&doc, 0.0); // the animation starts
/// position.scroll_top = 50.0;
/// animtimeline::set_scroll_container(&container, Some(position));
/// animtimeline::update(&doc, 16.0);
/// assert_eq!(timeline.current_time(), Some(TimelineTime::Percent(25.0)));
/// assert_eq!(cssstyle::computed_value(&p, "opacity").unwrap(), "0.25");
/// ```
pub struct Timeline {
    raw: *mut margen_animtimeline_timeline,
}

// SAFETY: the native timeline is only touched on the engine thread; the handle itself is a plain pointer.
unsafe impl Send for Timeline {}
unsafe impl Sync for Timeline {}

impl Timeline {
    fn make(job: impl FnOnce(*mut *mut margen_animtimeline_timeline) -> c_int + Send) -> Result<Timeline, AnimationError> {
        let (code, raw) = run(move || {
            let mut out: *mut margen_animtimeline_timeline = core::ptr::null_mut();
            let code = job(&mut out);
            (code, NativePtr::new(out))
        });
        result(code)?;
        Ok(Timeline { raw: raw.get() })
    }

    fn call<T: Send>(&self, job: impl FnOnce(*mut margen_animtimeline_timeline) -> T + Send) -> T {
        let timeline = NativePtr::new(self.raw);
        run(move || job(timeline.get()))
    }

    /// The handle for a C call. It is borrowed: keep `self` alive as long as it is used.
    pub(crate) fn as_native(&self) -> NativePtr {
        NativePtr::new(self.raw)
    }

    /// `document.timeline`: the timeline of CSS animations, of transitions, and of animations that are given no other.
    pub fn document(document: &Document) -> Timeline {
        let node = document.node();
        let target = NativePtr::new(node.as_ptr());
        Timeline::make(move |out| unsafe { margen_animtimeline_document_timeline(target.get(), core::ptr::null(), out) }).expect("a document has a timeline")
    }

    /// `new DocumentTimeline({ originTime })`: a timeline of the document that is at 0 when the document's own is at `origin_ms`.
    /// Fails with a `TypeError` if `origin_ms` is NaN or infinite.
    pub fn with_origin(document: &Document, origin_ms: f64) -> Result<Timeline, AnimationError> {
        let node = document.node();
        let target = NativePtr::new(node.as_ptr());
        Timeline::make(move |out| unsafe { margen_animtimeline_document_timeline(target.get(), &origin_ms, out) })
    }

    /// `new ScrollTimeline({ source, axis })`: 0% where `source` is not scrolled and 100% where it cannot be scrolled further.
    /// `source` is an element that is a scroll container, or [`Document::node`] for the one that scrolls the page.
    ///
    /// # Panics
    ///
    /// If `source` is neither an element nor a document.
    pub fn scroll(source: &Node, axis: ScrollAxis) -> Timeline {
        let target = NativePtr::new(source.as_ptr());
        Timeline::make(move |out| unsafe { margen_animtimeline_scroll_timeline(target.get(), axis.raw(), out) }).expect("the source of a scroll timeline is an element or a document")
    }

    /// `new ViewTimeline({ subject, axis, inset })`: 0% where the element `subject` is about to come into view in its scroll
    /// container and 100% where it has just left it. `inset` moves these two places, as CSS text for `view-timeline-inset`:
    /// `"auto"`, `"10px"`, `"20% 0px"`. Fails with a `TypeError` for other text, or if `subject` is not an element.
    pub fn view(subject: &Node, axis: ScrollAxis, inset: &str) -> Result<Timeline, AnimationError> {
        let target = NativePtr::new(subject.as_ptr());
        Timeline::make(move |out| unsafe { margen_animtimeline_view_timeline(target.get(), axis.raw(), inset.as_ptr() as *const c_char, inset.len(), out) })
    }

    pub fn kind(&self) -> TimelineKind {
        match self.call(|timeline| unsafe { margen_animtimeline_timeline_kind(timeline) }) {
            1 => TimelineKind::Scroll,
            2 => TimelineKind::View,
            _ => TimelineKind::Document,
        }
    }

    /// `timeline.currentTime`, as of the last [`update`](crate::update). `None` for a document timeline before the first update,
    /// and for a scroll or view timeline that is inactive: its scroll container cannot be scrolled, or nothing knows how far it is.
    pub fn current_time(&self) -> Option<TimelineTime> {
        TimelineTime::from_raw(self.call(|timeline| {
            let mut time = margen_animtimeline_time { unit: 0, value: 0.0 };
            unsafe { margen_animtimeline_timeline_time(timeline, &mut time) };
            time
        }))
    }

    /// The axis of a scroll or view timeline.
    pub fn axis(&self) -> Option<ScrollAxis> {
        ScrollAxis::from_raw(self.call(|timeline| unsafe { margen_animtimeline_timeline_axis(timeline) }))
    }

    /// The scroll container of a scroll or view timeline.
    pub fn source(&self) -> Option<Node> {
        let raw = self.call(|timeline| NativePtr::new(unsafe { margen_animtimeline_timeline_source(timeline) }));
        // SAFETY: the native side returns an owning node handle, or null.
        (!raw.is_null()).then(|| unsafe { Node::from_raw(raw.get()) })
    }

    /// The element a view timeline follows.
    pub fn subject(&self) -> Option<Node> {
        let raw = self.call(|timeline| NativePtr::new(unsafe { margen_animtimeline_timeline_subject(timeline) }));
        // SAFETY: the native side returns an owning node handle, or null.
        (!raw.is_null()).then(|| unsafe { Node::from_raw(raw.get()) })
    }

    /// `startOffset` and `endOffset` of an active view timeline: the scroll positions, in pixels, at 0% and at 100%.
    pub fn offsets(&self) -> Option<(f64, f64)> {
        self.call(|timeline| {
            let (mut start, mut end) = (0.0, 0.0);
            (unsafe { margen_animtimeline_timeline_offsets(timeline, &mut start, &mut end) } != 0).then_some((start, end))
        })
    }
}

impl Clone for Timeline {
    fn clone(&self) -> Timeline {
        self.call(|timeline| unsafe { margen_animtimeline_timeline_retain(timeline) });
        Timeline { raw: self.raw }
    }
}

impl Drop for Timeline {
    fn drop(&mut self) {
        self.call(|timeline| unsafe { margen_animtimeline_timeline_release(timeline) });
    }
}

impl PartialEq for Timeline {
    fn eq(&self, other: &Timeline) -> bool {
        self.raw == other.raw
    }
}

impl Eq for Timeline {}

impl core::fmt::Debug for Timeline {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        write!(f, "Timeline({:?} {:?})", self.kind(), self.current_time())
    }
}

/// The timeline of a new animation: the `timeline` member of `KeyframeAnimationOptions`.
#[derive(Clone, Debug, Default, PartialEq)]
pub enum OnTimeline {
    /// The document's timeline, as when the web's member is left out.
    #[default]
    Document,
    /// No timeline: the animation has no time of its own, and shows what you seek it to.
    Nothing,
    Of(Timeline),
}

impl Animation {
    /// `animation.timeline`.
    pub fn timeline(&self) -> Option<Timeline> {
        let raw = self.call(|animation| NativePtr::new(unsafe { margen_animtimeline_timeline_of(animation) }));
        (!raw.is_null()).then(|| Timeline { raw: raw.get() })
    }

    /// Sets `animation.timeline`; `None` takes the animation off its timeline. A CSS animation then no longer follows
    /// `animation-timeline`, as in a browser.
    pub fn set_timeline(&self, timeline: Option<&Timeline>) {
        let timeline = timeline.map_or(NativePtr::new(core::ptr::null_mut::<margen_animtimeline_timeline>()), Timeline::as_native);
        self.call(move |animation| unsafe { margen_animtimeline_set_timeline(animation, timeline.get()) });
    }

    fn range(&self, is_end: c_int) -> String {
        self.call(|animation| {
            let (mut text, mut len) = (core::ptr::null_mut(), 0usize);
            unsafe { margen_animtimeline_range(animation, is_end, &mut text, &mut len) };
            take(text, len)
        })
    }

    fn set_range(&self, is_end: c_int, range: &str) -> Result<(), AnimationError> {
        result(self.call(|animation| unsafe { margen_animtimeline_set_range(animation, is_end, range.as_ptr() as *const c_char, range.len()) }))
    }

    /// `animation.rangeStart`: where on a scroll or view timeline the animation starts, as CSS text: `"normal"`, `"25%"`,
    /// `"entry 10px"`.
    pub fn range_start(&self) -> String {
        self.range(0)
    }

    /// Sets `animation.rangeStart`, the CSS text of `animation-range-start`. Fails with a `TypeError` for other text, and for a
    /// length that depends on an element, such as `1em`.
    pub fn set_range_start(&self, range: &str) -> Result<(), AnimationError> {
        self.set_range(0, range)
    }

    /// `animation.rangeEnd`: where on a scroll or view timeline the animation ends.
    pub fn range_end(&self) -> String {
        self.range(1)
    }

    /// Sets `animation.rangeEnd`, as [`set_range_start`](Animation::set_range_start) sets the start.
    pub fn set_range_end(&self, range: &str) -> Result<(), AnimationError> {
        self.set_range(1, range)
    }

    fn time_of(&self, is_start: c_int) -> Option<TimelineTime> {
        TimelineTime::from_raw(self.call(|animation| {
            let mut time = margen_animtimeline_time { unit: 0, value: 0.0 };
            unsafe { margen_animtimeline_time_of(animation, is_start, &mut time) };
            time
        }))
    }

    fn set_time_of(&self, is_start: c_int, time: Option<TimelineTime>) -> Result<(), AnimationError> {
        let raw = TimelineTime::raw(time);
        result(self.call(move |animation| unsafe { margen_animtimeline_set_time_of(animation, is_start, raw) }))
    }

    /// `animation.currentTime` in the unit of its timeline. [`current_time`](Animation::current_time) is the same for an animation
    /// that counts milliseconds, and `None` for one that counts percent.
    pub fn position(&self) -> Option<TimelineTime> {
        self.time_of(0)
    }

    /// Sets `animation.currentTime`. Fails with a `TypeError` for a time that is not in the unit of the animation's timeline, that is
    /// NaN or infinite, and for `None` while the animation has a time.
    pub fn set_position(&self, time: Option<TimelineTime>) -> Result<(), AnimationError> {
        self.set_time_of(0, time)
    }

    /// `animation.startTime` in the unit of its timeline.
    pub fn start_position(&self) -> Option<TimelineTime> {
        self.time_of(1)
    }

    /// Sets `animation.startTime`; `None` sets it to null. Fails as [`set_position`](Animation::set_position) does.
    pub fn set_start_position(&self, time: Option<TimelineTime>) -> Result<(), AnimationError> {
        self.set_time_of(1, time)
    }

    /// `animation.overallProgress`: how far the animation is through all its iterations, 0 to 1. `None` while it has no time.
    pub fn overall_progress(&self) -> Option<f64> {
        self.call(|animation| {
            let mut progress = 0.0;
            (unsafe { margen_animtimeline_overall_progress(animation, &mut progress) } != 0).then_some(progress)
        })
    }
}

/// How far a scroll container is scrolled and what it scrolls, in CSS pixels. The members mean what the web's of the same names do.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct ScrollContainer {
    /// `scrollLeft`: 0 or less in a container whose text runs from right to left.
    pub scroll_left: f64,
    /// `scrollTop`.
    pub scroll_top: f64,
    /// `clientWidth`: the visible width, without borders.
    pub client_width: f64,
    /// `clientHeight`.
    pub client_height: f64,
    /// `scrollWidth`: the width of the content.
    pub scroll_width: f64,
    /// `scrollHeight`.
    pub scroll_height: f64,
}

/// The border box of an element, in CSS pixels. `x` and `y` count from the padding box of the element's scroll container, as if
/// nothing were scrolled and nothing had a `transform`.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct ElementBox {
    pub x: f64,
    pub y: f64,
    pub width: f64,
    pub height: f64,
}

/// Says that an element is a scroll container and how far it is scrolled, for a program that scrolls a document itself. Scroll and
/// view timelines follow it from the next [`update`](crate::update) on. Give [`Document::node`] for the scroll position of the page.
/// `None` takes it back.
///
/// What you give comes before what a layout of the document says. A call with a number that is infinite, not a number or outside the range
/// of an `f32` does nothing: what you gave before stays.
pub fn set_scroll_container(node: &Node, container: Option<ScrollContainer>) {
    let target = NativePtr::new(node.as_ptr());
    run(move || {
        let raw = container.map(|container| margen_animtimeline_scroll_container {
            scroll_left: container.scroll_left,
            scroll_top: container.scroll_top,
            client_width: container.client_width,
            client_height: container.client_height,
            scroll_width: container.scroll_width,
            scroll_height: container.scroll_height,
        });
        unsafe { margen_animtimeline_set_scroll_container(target.get(), raw.as_ref().map_or(core::ptr::null(), |raw| raw)) }
    });
}

/// Says where the box of an element is, for a program that lays out a document itself. View timelines measure their subject with it,
/// and percentages in an animated `transform` count of its size where the animation has to work with numbers. `None` takes it back.
///
/// What you give comes before what a layout of the document says. A call with a number that is infinite, not a number or outside the range
/// of an `f32` does nothing: what you gave before stays.
pub fn set_box(element: &Node, element_box: Option<ElementBox>) {
    let target = NativePtr::new(element.as_ptr());
    run(move || {
        let raw = element_box.map(|b| margen_animtimeline_box { x: b.x, y: b.y, width: b.width, height: b.height });
        unsafe { margen_animtimeline_set_box(target.get(), raw.as_ref().map_or(core::ptr::null(), |raw| raw)) }
    });
}
