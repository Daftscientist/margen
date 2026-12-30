//! The Web Animations API for a host that has no script engine: `Element.animate()`, `new KeyframeEffect()` and
//! `new Animation()` with their arguments given as Rust values, and the timing and keyframes of an effect.
//!
//! The values follow the web's dictionaries (`EffectTiming`, `ComputedEffectTiming`, `Keyframe`) and keep their names in
//! snake case. Times are milliseconds, or percent on a scroll or view timeline ([`Timeline`](crate::Timeline)). Properties are named as in CSS (`margin-left`, `--my-property`); the web's
//! attribute names (`marginLeft`, `cssFloat`) are accepted too when you give keyframes. The engine's own errors are the
//! web's: [`AnimationError::name`] is `"TypeError"` for a bad offset or easing.

use alloc::{string::{String, ToString}, vec::Vec};
use crate::sys::*;
use crate::{result, run, take, time, Animation, AnimationError, OnTimeline};
use domtree::Node;
use margen_wtf::engine::NativePtr;
use core::ffi::{c_char, c_int};

/// `FillMode`: which values an effect applies outside its active interval.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Fill {
    /// The effect's default: `none`, except that a CSS animation's `animation-fill-mode` decides for it.
    Auto,
    None,
    Forwards,
    Backwards,
    Both,
}

impl Fill {
    fn raw(self) -> c_int {
        match self {
            Fill::Auto => 0,
            Fill::None => 1,
            Fill::Forwards => 2,
            Fill::Backwards => 3,
            Fill::Both => 4,
        }
    }

    fn from_raw(raw: c_int) -> Fill {
        match raw {
            1 => Fill::None,
            2 => Fill::Forwards,
            3 => Fill::Backwards,
            4 => Fill::Both,
            _ => Fill::Auto,
        }
    }
}

/// `PlaybackDirection`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Direction {
    Normal,
    Reverse,
    Alternate,
    AlternateReverse,
}

impl Direction {
    fn raw(self) -> c_int {
        match self {
            Direction::Normal => 0,
            Direction::Reverse => 1,
            Direction::Alternate => 2,
            Direction::AlternateReverse => 3,
        }
    }

    fn from_raw(raw: c_int) -> Direction {
        match raw {
            1 => Direction::Reverse,
            2 => Direction::Alternate,
            3 => Direction::AlternateReverse,
            _ => Direction::Normal,
        }
    }
}

/// `CompositeOperation`: how an effect's values combine with the values below it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Composite {
    Replace,
    Add,
    Accumulate,
}

impl Composite {
    /// The ABI's value for an optional composite operation (0 is `auto`, which `None` stands for).
    fn raw(composite: Option<Composite>) -> c_int {
        match composite {
            None => 0,
            Some(Composite::Replace) => 1,
            Some(Composite::Add) => 2,
            Some(Composite::Accumulate) => 3,
        }
    }

    fn from_raw(raw: c_int) -> Option<Composite> {
        match raw {
            1 => Some(Composite::Replace),
            2 => Some(Composite::Add),
            3 => Some(Composite::Accumulate),
            _ => None,
        }
    }
}

/// The duration of one iteration.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Duration {
    /// `"auto"`: 0 for an effect on the document timeline.
    Auto,
    Millis(f64),
    /// The computed duration of an effect on a scroll or view timeline, in percent of the timeline. As a member of a [`Timing`]
    /// it is refused with a `TypeError`: the web takes milliseconds or `auto` there.
    Percent(f64),
}

/// `OptionalEffectTiming`: the timing members to set. A member left `None` keeps the effect's value (the web's default for a
/// new effect: no delay, `fill: auto`, one iteration, `duration: auto`, `direction: normal`, `easing: linear`).
///
/// Giving a member a value the web refuses fails the call with a `TypeError`: a `delay`, `end_delay` or `iteration_start` that
/// is NaN or infinite, a negative `iteration_start`, `iterations` or `duration`, a NaN `iterations` or `duration`, or an
/// `easing` that is not a CSS `<easing-function>` (no CSS-wide keyword, no `var()`, no list, a `cubic-bezier()` with an x
/// outside 0 to 1, a `steps()` count that is not a whole number of at least 1). `iterations` and `duration` may be infinite.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Timing {
    pub delay: Option<f64>,
    pub end_delay: Option<f64>,
    pub fill: Option<Fill>,
    pub iteration_start: Option<f64>,
    /// `f64::INFINITY` repeats forever.
    pub iterations: Option<f64>,
    pub duration: Option<Duration>,
    pub direction: Option<Direction>,
    /// A CSS `<easing-function>`: `linear`, `ease-in`, `cubic-bezier(...)`, `steps(...)`.
    pub easing: Option<String>,
}

impl Timing {
    /// A timing that sets only the duration of one iteration, in milliseconds (`element.animate(keyframes, 1000)`).
    pub fn duration(millis: f64) -> Timing {
        Timing { duration: Some(Duration::Millis(millis)), ..Timing::default() }
    }

    fn raw(&self) -> margen_animtimeline_timing {
        let mut present = 0;
        let mut timing = margen_animtimeline_timing {
            present: 0,
            delay: 0.0,
            end_delay: 0.0,
            iteration_start: 0.0,
            iterations: 0.0,
            duration: 0.0,
            fill: 0,
            direction: 0,
            easing: core::ptr::null(),
            easing_len: 0,
        };
        if let Some(delay) = self.delay {
            present |= 1;
            timing.delay = delay;
        }
        if let Some(end_delay) = self.end_delay {
            present |= 2;
            timing.end_delay = end_delay;
        }
        if let Some(fill) = self.fill {
            present |= 4;
            timing.fill = fill.raw();
        }
        if let Some(iteration_start) = self.iteration_start {
            present |= 8;
            timing.iteration_start = iteration_start;
        }
        if let Some(iterations) = self.iterations {
            present |= 16;
            timing.iterations = iterations;
        }
        match self.duration {
            Some(Duration::Millis(millis)) => {
                present |= 32;
                timing.duration = millis;
            }
            Some(Duration::Auto) => present |= 64,
            // The engine refuses NaN with the TypeError that the web has for a percentage.
            Some(Duration::Percent(_)) => {
                present |= 32;
                timing.duration = f64::NAN;
            }
            None => {}
        }
        if let Some(direction) = self.direction {
            present |= 128;
            timing.direction = direction.raw();
        }
        if let Some(easing) = &self.easing {
            present |= 256;
            timing.easing = easing.as_ptr() as *const c_char;
            timing.easing_len = easing.len();
        }
        timing.present = present;
        timing
    }
}

/// `EffectTiming` as an effect reports it: every member has a value.
#[derive(Clone, Debug, PartialEq)]
pub struct EffectTiming {
    pub delay: f64,
    pub end_delay: f64,
    pub fill: Fill,
    pub iteration_start: f64,
    pub iterations: f64,
    /// `Auto` or `Millis` for the timing an effect was given (`getTiming()`); a number for `getComputedTiming()`: `Percent` on a
    /// scroll or view timeline, `Millis` on another.
    pub duration: Duration,
    pub direction: Direction,
    pub easing: String,
}

/// `ComputedEffectTiming`: the effect's timing as it applies at the animation's current time. The times are in milliseconds, or in
/// percent when [`in_percent`](ComputedTiming::in_percent) is set.
#[derive(Clone, Debug, PartialEq)]
pub struct ComputedTiming {
    /// The timing, with `fill: auto` as `none` and the duration as a number.
    pub timing: EffectTiming,
    /// The animation is on a scroll or view timeline: the times below are percent of it.
    pub in_percent: bool,
    /// `startTime`: where the effect's own timeline begins, always 0 (the delay is not an offset of it).
    pub start_time: f64,
    /// `endTime`: delay plus active duration plus end delay.
    pub end_time: f64,
    pub active_duration: f64,
    /// The animation's current time, `None` while it is idle.
    pub local_time: Option<f64>,
    /// The eased progress of the current iteration, `None` outside the active interval without a fill.
    pub progress: Option<f64>,
    pub current_iteration: Option<f64>,
}

/// A keyframe, the web's `Keyframe` dictionary: an optional offset, an easing, a composite operation and the properties it
/// sets, in the order you give them.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Keyframe {
    /// `0.0..=1.0`, in order along the list; `None` spreads the keyframe evenly between its neighbours.
    pub offset: Option<f64>,
    /// The range of a scroll-driven timeline that `offset` is a part of, as `entry 25%` in a `@keyframes` rule is; `None` is the
    /// whole animation. Any `offset` goes with a range, in any order; without one the range is not looked at.
    pub range: Option<String>,
    /// The easing towards the next keyframe, as CSS text; `None` is `linear`.
    pub easing: Option<String>,
    /// `None` is `auto`: the effect's composite operation.
    pub composite: Option<Composite>,
    /// (property, value) as CSS text: `("opacity", "0.5")`.
    pub properties: Vec<(String, String)>,
}

impl Keyframe {
    /// A keyframe at `offset` that sets nothing yet.
    pub fn at(offset: f64) -> Keyframe {
        Keyframe { offset: Some(offset), ..Keyframe::default() }
    }

    /// A keyframe without an offset.
    pub fn new() -> Keyframe {
        Keyframe::default()
    }

    /// Adds a property.
    pub fn property(mut self, name: &str, value: &str) -> Keyframe {
        self.properties.push((name.to_string(), value.to_string()));
        self
    }

    /// Sets the easing towards the next keyframe.
    pub fn easing(mut self, easing: &str) -> Keyframe {
        self.easing = Some(easing.to_string());
        self
    }
}

/// A keyframe as `getKeyframes()` returns it: the offset as given, the computed offset, and every property with its value as
/// CSS text, sorted by name.
#[derive(Clone, Debug, PartialEq)]
pub struct ComputedKeyframe {
    pub offset: Option<f64>,
    /// The range of a scroll-driven timeline that `offset` is a part of.
    pub range: Option<String>,
    pub computed_offset: f64,
    pub easing: String,
    pub composite: Option<Composite>,
    pub properties: Vec<(String, String)>,
}

/// The arguments of `Element.animate()` besides the keyframes: the web's `KeyframeAnimationOptions`.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct AnimateOptions {
    pub timing: Timing,
    /// `Animation.id`.
    pub id: Option<String>,
    /// The effect's composite operation; `None` is `replace`.
    pub composite: Option<Composite>,
    /// A pseudo-element selector (`::before`) to animate that pseudo-element of the element.
    pub pseudo_element: Option<String>,
    /// The timeline: the document's, unless you say otherwise.
    pub timeline: OnTimeline,
    /// Where on a scroll or view timeline the animation starts, as CSS text (`"entry 25%"`); `None` is `normal`, the start of the
    /// timeline. See [`Animation::set_range_start`].
    pub range_start: Option<String>,
    /// Where on a scroll or view timeline the animation ends.
    pub range_end: Option<String>,
}

/// `Animation.replaceState`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ReplaceState {
    Active,
    /// The animation was replaced by a later one that animates the same properties, and no longer has an effect.
    Removed,
    Persisted,
}

impl AnimationError {
    /// The web's name of the exception: `"TypeError"`, `"InvalidStateError"`, `"SyntaxError"`...
    pub fn name(&self) -> &'static str {
        // SAFETY: the shim answers with a static string.
        run(|| unsafe { core::ffi::CStr::from_ptr(margen_animtimeline_exception_name(self.0)) }).to_str().unwrap_or("Error")
    }
}

impl core::fmt::Display for AnimationError {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        write!(f, "{}", self.name())
    }
}

impl core::error::Error for AnimationError {}

/// The keyframes of a call, as the ABI holds them. `properties` owns the arrays that the raw keyframes point into, so it
/// must live as long as they are used.
struct KeyframeArrays {
    #[allow(dead_code)] // only owned: the raw keyframes point into it
    properties: Vec<Vec<margen_animtimeline_keyframe_property>>,
    keyframes: Vec<margen_animtimeline_keyframe>,
}

impl KeyframeArrays {
    /// Borrows the text of `keyframes`: keep them alive as long as the result is used.
    fn new(keyframes: &[Keyframe]) -> KeyframeArrays {
        let properties: Vec<Vec<margen_animtimeline_keyframe_property>> = keyframes
            .iter()
            .map(|keyframe| {
                keyframe
                    .properties
                    .iter()
                    .map(|(name, value)| margen_animtimeline_keyframe_property {
                        name: name.as_ptr() as *const c_char,
                        name_len: name.len(),
                        value: value.as_ptr() as *const c_char,
                        value_len: value.len(),
                    })
                    .collect()
            })
            .collect();
        let raw = keyframes
            .iter()
            .zip(&properties)
            .map(|(keyframe, properties)| margen_animtimeline_keyframe {
                has_offset: keyframe.offset.is_some() as c_int,
                offset: keyframe.offset.unwrap_or(0.0),
                range: keyframe.range.as_deref().unwrap_or("").as_ptr() as *const c_char,
                range_len: keyframe.range.as_deref().unwrap_or("").len(),
                easing: keyframe.easing.as_deref().unwrap_or("").as_ptr() as *const c_char,
                easing_len: keyframe.easing.as_deref().unwrap_or("").len(),
                composite: Composite::raw(keyframe.composite),
                properties: properties.as_ptr(),
                property_count: properties.len(),
            })
            .collect();
        KeyframeArrays { properties, keyframes: raw }
    }
}

fn create(element: &Node, keyframes: &[Keyframe], options: &AnimateOptions, play: bool) -> Result<Animation, AnimationError> {
    let target = NativePtr::new(element.as_ptr());
    let timeline = match &options.timeline {
        OnTimeline::Of(timeline) => timeline.as_native(),
        OnTimeline::Document | OnTimeline::Nothing => NativePtr::new(core::ptr::null_mut::<margen_animtimeline_timeline>()),
    };
    let outcome = run(move || {
        let text = |text: &Option<String>| text.as_deref().map_or((core::ptr::null(), 0), |text| (text.as_ptr() as *const c_char, text.len()));
        let (range_start, range_start_len) = text(&options.range_start);
        let (range_end, range_end_len) = text(&options.range_end);
        let raw_keyframes = KeyframeArrays::new(keyframes);
        let id = options.id.as_deref().unwrap_or("");
        let pseudo_element = options.pseudo_element.as_deref().unwrap_or("");
        let request = margen_animtimeline_animate_request {
            keyframes: raw_keyframes.keyframes.as_ptr(),
            keyframe_count: raw_keyframes.keyframes.len(),
            timing: options.timing.raw(),
            // The ABI's composite of the effect is 0 replace, 1 add, 2 accumulate.
            composite: match options.composite {
                None | Some(Composite::Replace) => 0,
                Some(Composite::Add) => 1,
                Some(Composite::Accumulate) => 2,
            },
            id: id.as_ptr() as *const c_char,
            id_len: id.len(),
            pseudo_element: pseudo_element.as_ptr() as *const c_char,
            pseudo_element_len: pseudo_element.len(),
            play: play as c_int,
            has_timeline: (options.timeline != OnTimeline::Document) as c_int,
            timeline: timeline.get(),
            range_start,
            range_start_len,
            range_end,
            range_end_len,
        };
        let mut out: *mut margen_animtimeline_animation = core::ptr::null_mut();
        let code = unsafe { margen_animtimeline_animate(target.get(), &request, &mut out) };
        (code, NativePtr::new(out))
    });
    result(outcome.0)?;
    Ok(Animation { raw: outcome.1.get() })
}

/// `element.animate(keyframes, options)`: an animation of `keyframes` on `element`, on the document's timeline unless
/// [`AnimateOptions::timeline`] says otherwise, playing from the next [`update`](crate::update). Fails as the web does: a `TypeError` for an offset outside 0 to 1 or out of order, for
/// an easing that does not parse, for a timing member the web refuses (see [`Timing`]), for text that is no animation range; a `SyntaxError` for a pseudo-element
/// selector that does not parse. A property the engine does not know, or a value that does not parse for it, is left out.
///
/// A relevant animation lives on after you drop the handle, as one made by a style sheet does; drop it, or call
/// [`Animation::cancel`], to stop caring.
pub fn animate(element: &Node, keyframes: &[Keyframe], options: &AnimateOptions) -> Result<Animation, AnimationError> {
    create(element, keyframes, options, true)
}

/// `new Animation(new KeyframeEffect(element, keyframes, options))`: the same animation as [`animate`], but idle until you call
/// [`Animation::play`].
pub fn new_animation(element: &Node, keyframes: &[Keyframe], options: &AnimateOptions) -> Result<Animation, AnimationError> {
    create(element, keyframes, options, false)
}

fn effect_timing(raw: &margen_animtimeline_timing_values) -> EffectTiming {
    EffectTiming {
        delay: raw.delay,
        end_delay: raw.end_delay,
        fill: Fill::from_raw(raw.fill),
        iteration_start: raw.iteration_start,
        iterations: raw.iterations,
        duration: match raw {
            raw if raw.duration_auto != 0 => Duration::Auto,
            raw if raw.duration_percent != 0 => Duration::Percent(raw.duration),
            raw => Duration::Millis(raw.duration),
        },
        direction: Direction::from_raw(raw.direction),
        easing: take(raw.easing, raw.easing_len),
    }
}

impl Animation {
    /// `Animation.id`: empty unless set. For an animation made by [`animate`] it is the id you gave.
    pub fn id(&self) -> String {
        self.call(|animation| {
            let (mut id, mut len) = (core::ptr::null_mut(), 0usize);
            unsafe { margen_animtimeline_id(animation, &mut id, &mut len) };
            take(id, len)
        })
    }

    pub fn set_id(&self, id: &str) {
        self.call(|animation| unsafe { margen_animtimeline_set_id(animation, id.as_ptr() as *const c_char, id.len()) });
    }

    /// `effect.getTiming()`: the timing as it was given, with `duration: auto` where none was. `None` for an animation
    /// without an effect.
    pub fn effect_timing(&self) -> Option<EffectTiming> {
        self.call(|animation| {
            let mut raw = unsafe { core::mem::zeroed::<margen_animtimeline_timing_values>() };
            (unsafe { margen_animtimeline_effect_timing(animation, 0, &mut raw) } == 0).then(|| effect_timing(&raw))
        })
    }

    /// `effect.getComputedTiming()`: the timing resolved at the animation's current time: its progress and iteration, and the
    /// times that follow from it.
    pub fn computed_timing(&self) -> Option<ComputedTiming> {
        self.call(|animation| {
            let mut raw = unsafe { core::mem::zeroed::<margen_animtimeline_timing_values>() };
            if unsafe { margen_animtimeline_effect_timing(animation, 1, &mut raw) } != 0 {
                return None;
            }
            Some(ComputedTiming {
                timing: effect_timing(&raw),
                in_percent: raw.in_percent != 0,
                start_time: raw.start_time,
                end_time: raw.end_time,
                active_duration: raw.active_duration,
                local_time: time(raw.local_time_resolved, raw.local_time),
                progress: time(raw.progress_resolved, raw.progress),
                current_iteration: time(raw.current_iteration_resolved, raw.current_iteration),
            })
        })
    }

    /// `effect.updateTiming(timing)`: sets the members of `timing` that are given. Fails with a `TypeError` for a member the web
    /// refuses (see [`Timing`]); nothing is changed then.
    pub fn update_timing(&self, timing: &Timing) -> Result<(), AnimationError> {
        result(self.call(|animation| {
            let raw = timing.raw();
            unsafe { margen_animtimeline_update_timing(animation, &raw) }
        }))
    }

    /// `effect.getKeyframes()`: the keyframes of the animation's effect, for a CSS animation or transition too (their
    /// implicit keyframes filled in from the element's style).
    pub fn keyframes(&self) -> Vec<ComputedKeyframe> {
        self.call(|animation| {
            let mut out: *mut margen_animtimeline_computed_keyframe = core::ptr::null_mut();
            let count = unsafe { margen_animtimeline_keyframes(animation, &mut out) };
            if out.is_null() {
                return Vec::new();
            }
            let keyframes = unsafe { core::slice::from_raw_parts(out, count) }
                .iter()
                .map(|raw| {
                    let mut properties: Vec<(String, String)> = unsafe { core::slice::from_raw_parts(raw.properties, raw.property_count) }
                        .iter()
                        .map(|property| (take(property.name as *mut c_char, property.name_len), take(property.value as *mut c_char, property.value_len)))
                        .collect();
                    properties.sort();
                    ComputedKeyframe {
                        offset: (raw.has_offset != 0).then_some(raw.offset),
                        range: Some(take(raw.range, raw.range_len)).filter(|name| !name.is_empty()),
                        computed_offset: raw.computed_offset,
                        easing: take(raw.easing, raw.easing_len),
                        composite: Composite::from_raw(raw.composite),
                        properties,
                    }
                })
                .collect();
            unsafe { margen_animtimeline_keyframes_free(out, count) };
            keyframes
        })
    }

    /// `effect.setKeyframes(keyframes)`. Fails as [`animate`] does for bad keyframes.
    pub fn set_keyframes(&self, keyframes: &[Keyframe]) -> Result<(), AnimationError> {
        result(self.call(|animation| {
            let raw = KeyframeArrays::new(keyframes);
            unsafe { margen_animtimeline_set_keyframes(animation, raw.keyframes.as_ptr(), raw.keyframes.len()) }
        }))
    }

    /// Sets `Animation.playbackRate`. The animation keeps its current time; a negative rate plays backwards. Fails with
    /// a `TypeError` for a rate that is NaN or infinite.
    pub fn set_playback_rate(&self, rate: f64) -> Result<(), AnimationError> {
        result(self.call(|animation| unsafe { margen_animtimeline_set_playback_rate(animation, rate) }))
    }

    /// `Animation.updatePlaybackRate(rate)`: changes the rate without a jump in the visible values, when the animation is ready.
    /// Fails as [`set_playback_rate`](Animation::set_playback_rate) does.
    pub fn update_playback_rate(&self, rate: f64) -> Result<(), AnimationError> {
        result(self.call(|animation| unsafe { margen_animtimeline_update_playback_rate(animation, rate) }))
    }

    /// `Animation.reverse()`: plays the animation backwards from where it is.
    pub fn reverse(&self) -> Result<(), AnimationError> {
        result(self.call(|animation| unsafe { margen_animtimeline_reverse(animation) }))
    }

    /// Sets `Animation.startTime` in milliseconds; `None` sets it to null. For an animation on a scroll or view timeline use
    /// [`set_start_position`](Animation::set_start_position).
    pub fn set_start_time(&self, time_ms: Option<f64>) -> Result<(), AnimationError> {
        result(self.call(|animation| unsafe { margen_animtimeline_set_start_time(animation, time_ms.unwrap_or(0.0), time_ms.is_some() as c_int) }))
    }

    pub fn replace_state(&self) -> ReplaceState {
        match self.call(|animation| unsafe { margen_animtimeline_replace_state(animation) }) {
            1 => ReplaceState::Removed,
            2 => ReplaceState::Persisted,
            _ => ReplaceState::Active,
        }
    }

    /// `Animation.persist()`: keeps the animation from being removed when a later animation replaces it.
    pub fn persist(&self) {
        self.call(|animation| unsafe { margen_animtimeline_persist(animation) });
    }

    /// `Animation.commitStyles()`: writes the animation's current values into the target's inline style. Fails with an
    /// `InvalidStateError` if the target is not rendered or the animation's effect has no target.
    pub fn commit_styles(&self) -> Result<(), AnimationError> {
        result(self.call(|animation| unsafe { margen_animtimeline_commit_styles(animation) }))
    }
}
