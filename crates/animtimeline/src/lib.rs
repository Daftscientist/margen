//! WebKit's animation runtime on a [`domtree`] document styled by [`cssstyle`]: CSS animations (`@keyframes` and the
//! `animation` properties), CSS transitions, and the Web Animations API objects behind them (animations, keyframe
//! effects, the document timeline), with keyframe interpolation and blending of computed style values.
//!
//! Time is the host's. Nothing here reads a clock or runs a timer: the document timeline stands still until the host
//! calls [`update`] with a new time, which is one rendering update's "update animations and send events" step followed
//! by a style change event. Computed values read with [`cssstyle::computed_value`] are the animated values at the time
//! of the last update.
//!
//! ```
//! use domtree::Document;
//! let doc = Document::new("http://example.test/");
//! cssstyle::set_viewport(&doc, 800, 600);
//! animtimeline::ANIMATION_LAYER.ensure();
//! markdom::parse_html_document(&doc, "<style>@keyframes fade { from { opacity: 0 } to { opacity: 1 } } \
//!     p { animation: fade 1s linear }</style><p>hi</p>").unwrap();
//! let p = doc.node().query_selector("p").unwrap().unwrap();
//! animtimeline::update(&doc, 0.0); // the animation is created and starts at 0ms
//! animtimeline::update(&doc, 250.0);
//! assert_eq!(cssstyle::computed_value(&p, "opacity").unwrap(), "0.25");
//! ```
//!
//! # Without a render tree
//!
//! There is no render tree, layout or compositor here. Animations run on style alone: no animation runs on a
//! compositing layer, scroll and view timelines stay inactive (nothing is a scroll container), and an element is
//! "being rendered" when its style gives it a box. Style is resolved by the style crate's renderer-free driver; every
//! resolution of an element's style is a style change event for its animations. See `docs/STUBS.md` for what is left
//! out.
//!
//! Every function runs on the [engine thread](margen_wtf::engine), after [`ANIMATION_LAYER`].

#![no_std]

extern crate alloc;

use alloc::{string::String, vec::Vec};

mod web_animations;

pub use web_animations::{
    animate, new_animation, AnimateOptions, ComputedKeyframe, ComputedTiming, Composite, Direction, Duration, EffectTiming, Fill,
    Keyframe, ReplaceState, Timing,
};

use domtree::{Document, Node};
use margen_wtf::engine::{Initializer, NativePtr};
use core::ffi::{c_char, c_int};

// The native code calls the DOM, the style layer, the SVG classes, the CSS model, resources and the font backend; name
// the crates so their static libraries are part of the link.
extern crate cssparse;
extern crate resload;
extern crate svgdom;
extern crate textshape;

/// The crate's C functions, generated from `include/margen/animtimeline.h` (see `margen_build::Ffi`). The safe API is
/// built on them; they are public for the crates above, whose generated declarations name the types they share.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}
use sys::*;

/// This crate's animation layer, registered with the DOM's layer registry on the [engine thread](margen_wtf::engine)
/// before the crate's first call, after the style layer ([`cssstyle::STYLE_LAYER`]). With it, documents have a timeline,
/// elements keep their animations, and every style resolved without a render tree starts, updates and applies the
/// element's animations. Ensure it before the first style of a document is read, so that no style change event is
/// missed. The integrated engine registers the same layer.
pub static ANIMATION_LAYER: Initializer = Initializer::new("animtimeline: the animation layer", register_animation_layer);

fn register_animation_layer() {
    cssstyle::STYLE_LAYER.ensure();
    // SAFETY: runs once, on the engine thread, with the DOM and the style layer ready.
    unsafe { margen_animation_register_layer() }
}

/// Runs `job` on the engine thread, after the animation layer is registered.
fn run<T: Send>(job: impl FnOnce() -> T + Send) -> T {
    ANIMATION_LAYER.run(job)
}

/// Copies a string the native side allocated and frees it. Runs on the engine thread, inside the job that got it.
fn take(ptr: *mut c_char, len: usize) -> String {
    if ptr.is_null() {
        return String::new();
    }
    let s = unsafe { String::from_utf8_lossy(core::slice::from_raw_parts(ptr as *const u8, len)).into_owned() };
    unsafe { margen_animation_string_free(ptr) };
    s
}

fn time(resolved: c_int, value: f64) -> Option<f64> {
    (resolved != 0).then_some(value)
}

/// The host's rendering update for `document` at `time_ms` milliseconds since the document's time origin.
///
/// First the "update animations and send events" step: the document timeline moves to `time_ms`, every animation is
/// updated, and the pending CSS animation and transition events are dispatched. Then a style change event: the
/// document's style is resolved, which creates, updates and cancels CSS animations and transitions for the style
/// changes made since.
///
/// An animation that becomes pending (created, played or paused) is ready at an update. One made pending by the style
/// change event of an update is ready at the next update, with the time of the update that made it as its ready time.
/// One the host makes pending between updates ([`Animation::play`], [`Animation::pause`]...) is ready at the next
/// update, with that update's time. A pause holds the current time of its ready time.
///
/// Time should not go back. Until the first update the timeline has no current time and no animation runs.
pub fn update(document: &Document, time_ms: f64) {
    let node = document.node();
    let target = NativePtr::new(node.as_ptr());
    let status = run(move || unsafe { margen_animation_update(target.get(), time_ms) });
    // Documents of the domtree crate have no window, so the host's time always applies.
    debug_assert_eq!(status, 0);
}

/// Moves the document's time forward by `delta_ms` milliseconds and runs the rendering update there, like [`update`]. Returns the
/// new time. This is the step `Window.advance(ms)` takes: the host holds the clock, so the same calls give the same values.
///
/// Before the first update the document's time is 0: the first call runs an update at 0 (which creates the animations the
/// document's style sheets ask for, started at 0) and then one at `delta_ms`. A negative `delta_ms` counts as 0.
///
/// One call is one rendering update, however long the step: an animation shorter than the step finishes in it, and a
/// repeating animation sends one `animationiteration` for the step, as a browser does when frames are dropped. To see every
/// frame, call it with the frame's length repeatedly.
pub fn advance(document: &Document, delta_ms: f64) -> f64 {
    let now = timeline_current_time(document).unwrap_or_else(|| {
        update(document, 0.0);
        0.0
    });
    let next = now + delta_ms.max(0.0);
    update(document, next);
    next
}

/// Whether `document` has animations that need another [`update`]: running ones, or events waiting to be sent.
pub fn needs_update(document: &Document) -> bool {
    let node = document.node();
    let target = NativePtr::new(node.as_ptr());
    run(move || unsafe { margen_animation_needs_update(target.get()) } != 0)
}

/// `document.timeline.currentTime`, in milliseconds: the time of the last [`update`], or `None` before the first.
pub fn timeline_current_time(document: &Document) -> Option<f64> {
    let node = document.node();
    let target = NativePtr::new(node.as_ptr());
    run(move || {
        let mut resolved = 0;
        let value = unsafe { margen_animation_timeline_current_time(target.get(), &mut resolved) };
        time(resolved, value)
    })
}

fn list(node: &Node) -> Vec<Animation> {
    let target = NativePtr::new(node.as_ptr());
    run(move || {
        let mut out: *mut *mut margen_animation = core::ptr::null_mut();
        let count = unsafe { margen_animation_list(target.get(), &mut out) };
        if out.is_null() {
            return Vec::new();
        }
        let animations = unsafe { core::slice::from_raw_parts(out, count) }.iter().map(|&raw| Animation { raw }).collect();
        unsafe { margen_animation_list_free(out) };
        animations
    })
}

/// `document.getAnimations()`: the relevant animations (running, paused, or about to run) of the document's elements,
/// in composite order, after the document's style is resolved.
pub fn animations(document: &Document) -> Vec<Animation> {
    list(&document.node())
}

/// `element.getAnimations()`: the relevant animations whose target is `element`, in composite order.
pub fn element_animations(element: &Node) -> Vec<Animation> {
    list(element)
}

/// What made an [`Animation`].
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum AnimationKind {
    /// A CSS animation (`CSSAnimation`), with its `animation-name`.
    Css(String),
    /// A CSS transition (`CSSTransition`), with the transitioned property.
    Transition(String),
    /// An animation made through the Web Animations API, with its `id`.
    Script(String),
}

/// `Animation.playState`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum PlayState {
    Idle,
    Running,
    Paused,
    Finished,
}

/// A failed Web Animations API call: the WebKit exception code it threw. [`AnimationError::name`] is the web's name for it
/// (`"InvalidStateError"`, `"TypeError"`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct AnimationError(pub i32);

fn result(code: c_int) -> Result<(), AnimationError> {
    if code == 0 {
        Ok(())
    } else {
        Err(AnimationError(code - 1))
    }
}

/// An owning handle to a Web Animations API `Animation` object (a CSS animation, a CSS transition, or one made by
/// script). The getters and controls are the API's; times are in milliseconds.
pub struct Animation {
    raw: *mut margen_animation,
}

// SAFETY: the native animation is only touched on the engine thread; the handle itself is a plain pointer.
unsafe impl Send for Animation {}
unsafe impl Sync for Animation {}

impl Animation {
    fn ptr(&self) -> NativePtr {
        NativePtr::new(self.raw)
    }

    fn call<T: Send>(&self, job: impl FnOnce(*mut margen_animation) -> T + Send) -> T {
        let animation = self.ptr();
        run(move || job(animation.get()))
    }

    pub fn kind(&self) -> AnimationKind {
        self.call(|animation| {
            let (mut name, mut len) = (core::ptr::null_mut(), 0usize);
            let kind = unsafe { margen_animation_kind(animation, &mut name, &mut len) };
            let name = take(name, len);
            match kind {
                1 => AnimationKind::Css(name),
                2 => AnimationKind::Transition(name),
                _ => AnimationKind::Script(name),
            }
        })
    }

    /// The element the animation's keyframe effect targets.
    pub fn target(&self) -> Option<Node> {
        let raw = self.call(|animation| NativePtr::new(unsafe { margen_animation_target(animation) }));
        // SAFETY: the native side returns an owning node handle, or null.
        (!raw.is_null()).then(|| unsafe { Node::from_raw(raw.get()) })
    }

    pub fn play_state(&self) -> PlayState {
        match self.call(|animation| unsafe { margen_animation_play_state(animation) }) {
            1 => PlayState::Running,
            2 => PlayState::Paused,
            3 => PlayState::Finished,
            _ => PlayState::Idle,
        }
    }

    /// `Animation.pending`: a play or pause is waiting for the next update to take effect.
    pub fn pending(&self) -> bool {
        self.call(|animation| unsafe { margen_animation_pending(animation) } != 0)
    }

    pub fn current_time(&self) -> Option<f64> {
        self.call(|animation| {
            let mut resolved = 0;
            let value = unsafe { margen_animation_current_time(animation, &mut resolved) };
            time(resolved, value)
        })
    }

    pub fn start_time(&self) -> Option<f64> {
        self.call(|animation| {
            let mut resolved = 0;
            let value = unsafe { margen_animation_start_time(animation, &mut resolved) };
            time(resolved, value)
        })
    }

    pub fn playback_rate(&self) -> f64 {
        self.call(|animation| unsafe { margen_animation_playback_rate(animation) })
    }

    pub fn play(&self) -> Result<(), AnimationError> {
        result(self.call(|animation| unsafe { margen_animation_play(animation) }))
    }

    /// `Animation.pause()`. For a CSS animation this overrides `animation-play-state` from then on, as in a browser.
    pub fn pause(&self) -> Result<(), AnimationError> {
        result(self.call(|animation| unsafe { margen_animation_pause(animation) }))
    }

    pub fn cancel(&self) {
        self.call(|animation| unsafe { margen_animation_cancel(animation) });
    }

    pub fn finish(&self) -> Result<(), AnimationError> {
        result(self.call(|animation| unsafe { margen_animation_finish(animation) }))
    }

    /// Sets `Animation.currentTime` (seeks).
    pub fn set_current_time(&self, time_ms: f64) -> Result<(), AnimationError> {
        result(self.call(move |animation| unsafe { margen_animation_set_current_time(animation, time_ms) }))
    }
}

impl Drop for Animation {
    fn drop(&mut self) {
        self.call(|animation| unsafe { margen_animation_release(animation) });
    }
}

impl core::fmt::Debug for Animation {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        write!(f, "Animation({:?} {:?})", self.kind(), self.play_state())
    }
}

/// A CSS animation or transition event dispatched to a document.
#[derive(Debug)]
pub struct AnimationEvent {
    /// The event type: `animationstart`, `animationiteration`, `animationend`, `animationcancel`, `transitionrun`,
    /// `transitionstart`, `transitionend` or `transitioncancel`.
    pub kind: String,
    /// The element the event was dispatched to.
    pub target: Option<Node>,
    /// `animationName`, or `propertyName` for a transition event.
    pub name: String,
    /// `elapsedTime`, in seconds.
    pub elapsed_time: f64,
    /// `pseudoElement` (`::before`...), empty for an element.
    pub pseudo_element: String,
}

/// Records the CSS animation and transition events dispatched to a document, from its creation until it is dropped.
pub struct EventRecorder {
    raw: *mut margen_animation_recorder,
}

// SAFETY: the native recorder is only touched on the engine thread; the handle itself is a plain pointer.
unsafe impl Send for EventRecorder {}
unsafe impl Sync for EventRecorder {}

impl EventRecorder {
    pub fn new(document: &Document) -> EventRecorder {
        let node = document.node();
        let target = NativePtr::new(node.as_ptr());
        let raw = run(move || NativePtr::new(unsafe { margen_animation_recorder_new(target.get()) }));
        EventRecorder { raw: raw.get() }
    }

    /// The events recorded since the last call, in dispatch order.
    pub fn take(&self) -> Vec<AnimationEvent> {
        let recorder = NativePtr::new(self.raw);
        run(move || {
            let mut out: *mut margen_animation_event = core::ptr::null_mut();
            let count = unsafe { margen_animation_recorder_take(recorder.get(), &mut out) };
            if out.is_null() {
                return Vec::new();
            }
            let events = unsafe { core::slice::from_raw_parts(out, count) }
                .iter()
                .map(|raw| AnimationEvent {
                    kind: take(raw.event_type, raw.event_type_len),
                    // SAFETY: the native side hands over an owning node handle, or null.
                    target: (!raw.target.is_null()).then(|| unsafe { Node::from_raw(raw.target) }),
                    name: take(raw.name, raw.name_len),
                    elapsed_time: raw.elapsed_time,
                    pseudo_element: take(raw.pseudo_element, raw.pseudo_element_len),
                })
                .collect();
            unsafe { margen_animation_events_free(out) };
            events
        })
    }
}

impl Drop for EventRecorder {
    fn drop(&mut self) {
        let recorder = NativePtr::new(self.raw);
        run(move || unsafe { margen_animation_recorder_free(recorder.get()) });
    }
}
