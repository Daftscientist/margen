//! The host-driven run loop: the application runs WebKit's pending work when it chooses and is told when
//! to run it next.
//!
//! WebKit code schedules work on a run loop: timers (WebCore's timers, `RunLoop::Timer`) and functions
//! dispatched from any thread (`callOnMainThread`, `RunLoop::dispatch`). In a browser that run loop owns
//! the thread and blocks in the operating system's event loop. Margen leaves the event loop to the
//! application (the *host*: a native window, a game engine, a remote surface, a test), so this run loop
//! never blocks and never runs on its own:
//!
//! 1. The host calls [`HostLoop::run_pending`] with the current time. Every timer due by then fires, then
//!    the functions dispatched before the call run. Nothing else runs, and nothing runs between calls.
//! 2. `run_pending` returns when to call it next: the earliest timer deadline, the time passed in when work
//!    is already waiting, or `None` when nothing is scheduled.
//! 3. The host waits in its own event loop until that deadline, or until the waker it set with
//!    [`HostLoop::set_waker`] is called: another thread dispatched work, or a timer was started that fires
//!    before every other one.
//!
//! ```no_run
//! use std::sync::mpsc;
//! use std::time::Instant;
//! use margen_wtf::HostLoop;
//!
//! let host = HostLoop::attach().expect("the first thread to use WebKit");
//! let (wake, woken) = mpsc::channel::<()>();
//! host.set_waker(move || { let _ = wake.send(()); });
//! loop {
//!     match host.run_pending(Instant::now()) {
//!         Some(deadline) => { let _ = woken.recv_timeout(deadline.saturating_duration_since(Instant::now())); }
//!         None => { let _ = woken.recv(); }
//!     }
//! }
//! ```
//!
//! Times are any [`LoopTime`]: `std::time::Instant` with the default feature `std-host` (as above), or
//! [`margen_platform::Instant`] (the platform host's monotonic clock), which needs no `std`.
//!
//! The loop is WebKit's main run loop, so everything WebKit schedules on the main thread goes through it.
//! It is bound to the thread that attached it: [`HostLoop`] and [`Timer`] cannot leave that thread, while a
//! [`Dispatcher`] can be sent anywhere.

use alloc::boxed::Box;
use core::ffi::c_void;
use core::fmt;
use core::marker::PhantomData;
use core::ptr::{self, NonNull};
use core::time::Duration;

// The C functions of the run loop, declared in margen/wtf.h (src/host_loop.cpp defines them).
use crate::sys as ffi;

/// Marker making a type neither `Send` nor `Sync`: it stays on the thread that attached the loop.
type ThreadBound = PhantomData<*const ()>;

/// The run loop of WebKit's main thread, driven by the host. See the [module documentation](self).
///
/// A `HostLoop` is a handle: it can be attached any number of times on the same thread, and every handle
/// drives the same loop.
pub struct HostLoop {
    _thread_bound: ThreadBound,
}

/// Why [`HostLoop::attach`] failed.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum AttachError {
    /// Another thread already initialized WebKit as its main thread. WebKit has one main thread per
    /// process; attach the loop on that thread.
    NotMainThread,
}

impl fmt::Display for AttachError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            AttachError::NotMainThread => f.write_str("another thread is already WebKit's main thread"),
        }
    }
}

impl core::error::Error for AttachError {}

impl HostLoop {
    /// Attaches the run loop to the calling thread. The first thread in the process to call this (or to
    /// initialize WebKit in any other way) becomes WebKit's main thread; calling it there again returns
    /// another handle to the same loop, and calling it on any other thread fails.
    pub fn attach() -> Result<HostLoop, AttachError> {
        // Fix the anchor of std instants now, while the clocks are read close together.
        #[cfg(feature = "std-host")]
        host_instant::anchor();
        // SAFETY: no preconditions; WTF initializes itself once per process.
        if unsafe { ffi::margen_host_loop_attach() } {
            Ok(HostLoop { _thread_bound: PhantomData })
        } else {
            Err(AttachError::NotMainThread)
        }
    }

    /// Runs the work that is due: every timer whose deadline is at or before `now`, then the functions
    /// dispatched before this call. It never waits and runs one pass only.
    ///
    /// Returns when to call it next: `Some(now)` when work is already waiting (a function was dispatched
    /// or a timer became due while it ran), `Some(deadline)` for the earliest timer, or `None` when nothing
    /// is scheduled (the waker will be called when something is).
    ///
    /// `now` must come from the loop's clock: the real monotonic clock (`Instant::now()`) unless the host
    /// installed its own with [`HostLoop::set_clock`]. The deadline comes back in the same type.
    pub fn run_pending<T: LoopTime>(&self, now: T) -> Option<T> {
        let now_seconds = now.to_loop_seconds();
        let mut next = 0.0;
        // SAFETY: the loop is attached and this is its thread (HostLoop is not Send); `next` is writable.
        let scheduled = unsafe { ffi::margen_run_pending_work(now_seconds, &mut next) };
        // "Run again now" comes back as the very time passed in; give back the caller's own time.
        scheduled.then(|| if next == now_seconds { now } else { T::from_loop_seconds(next) })
    }

    /// Sets the function called when the loop has new work: a function was dispatched to it, or a timer
    /// was started that fires before every other one. It may be called on any thread, so it should only
    /// tell the host's thread to call [`HostLoop::run_pending`] (post an event, signal a condition, write
    /// to a pipe). It is not called for work scheduled by the loop's own thread while `run_pending` runs,
    /// since the deadline `run_pending` returns already accounts for it. Replaces any previous waker.
    pub fn set_waker(&self, waker: impl Fn() + Send + Sync + 'static) {
        let context = Box::into_raw(Box::new(Box::new(waker) as Box<dyn Fn() + Send + Sync>));
        // SAFETY: on the loop's thread; `context` is a leaked Box<Box<dyn Fn() + Send + Sync>> that
        // `call_shared_fn` borrows (from any thread; the closure is Sync) and `drop_shared_fn` frees once.
        unsafe { ffi::margen_host_loop_set_waker(Some(call_shared_fn), Some(drop_shared_fn), context.cast()) }
    }

    /// Removes the waker set with [`HostLoop::set_waker`].
    pub fn clear_waker(&self) {
        // SAFETY: on the loop's thread; no context to release.
        unsafe { ffi::margen_host_loop_set_waker(None, None, ptr::null_mut()) }
    }

    /// Sets the clock the loop's timers are scheduled against: a timer started with delay `d` fires at
    /// `clock() + d`. By default it is the real monotonic clock (`Instant::now()`). A fake clock makes
    /// time deterministic, for tests or for replaying a recording; the host then passes times from that
    /// same clock to [`HostLoop::run_pending`]. The clock may be called from any thread that starts a
    /// timer and must not use the loop itself. Set it before starting timers: deadlines already scheduled
    /// are not recomputed.
    pub fn set_clock<T: LoopTime>(&self, clock: impl Fn() -> T + Send + Sync + 'static) {
        let seconds = move || clock().to_loop_seconds();
        let context = Box::into_raw(Box::new(Box::new(seconds) as Box<dyn Fn() -> f64 + Send + Sync>));
        // SAFETY: as in set_waker, for a Box<Box<dyn Fn() -> f64 + Send + Sync>>.
        unsafe { ffi::margen_host_loop_set_clock(Some(call_clock), Some(drop_clock), context.cast()) }
    }

    /// Restores the real monotonic clock after [`HostLoop::set_clock`].
    pub fn clear_clock(&self) {
        // SAFETY: on the loop's thread; no context to release.
        unsafe { ffi::margen_host_loop_set_clock(None, None, ptr::null_mut()) }
    }

    /// The current time on the loop's clock.
    pub fn now<T: LoopTime>(&self) -> T {
        // SAFETY: the loop is attached.
        T::from_loop_seconds(unsafe { ffi::margen_host_loop_now() })
    }

    /// A handle for dispatching functions to this loop from any thread.
    pub fn dispatcher(&self) -> Dispatcher {
        Dispatcher { _private: () }
    }
}

impl fmt::Debug for HostLoop {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_struct("HostLoop").finish_non_exhaustive()
    }
}

/// Queues functions on the [`HostLoop`] from any thread. Get one with [`HostLoop::dispatcher`].
#[derive(Clone, Debug)]
pub struct Dispatcher {
    _private: (),
}

impl Dispatcher {
    /// Queues `function` to run on the loop's thread during a later [`HostLoop::run_pending`] call, after
    /// the functions queued before it, and calls the waker. If the loop is torn down before it runs, the
    /// function is dropped without running.
    pub fn dispatch(&self, function: impl FnOnce() + Send + 'static) {
        let context = Box::into_raw(Box::new(Box::new(function) as Box<dyn FnOnce() + Send>));
        // SAFETY: a Dispatcher exists only once the loop is attached. `context` is a leaked
        // Box<Box<dyn FnOnce() + Send>>, consumed exactly once by either `call_once_fn` or `drop_once_fn`.
        unsafe { ffi::margen_host_loop_dispatch(Some(call_once_fn), Some(drop_once_fn), context.cast()) }
    }
}

/// A timer on the [`HostLoop`]: WebKit's `RunLoop::Timer`, firing during [`HostLoop::run_pending`] calls.
///
/// It belongs to the loop's thread. Dropping it stops it.
pub struct Timer {
    raw: NonNull<ffi::margen_host_timer>,
    _thread_bound: ThreadBound,
}

impl Timer {
    /// A stopped timer that calls `fired` each time it fires.
    pub fn new(_host: &HostLoop, fired: impl Fn() + 'static) -> Timer {
        let context = Box::into_raw(Box::new(Box::new(fired) as Box<dyn Fn()>));
        // SAFETY: on the loop's thread (HostLoop is not Send). `context` is a leaked Box<Box<dyn Fn()>>
        // that `call_local_fn` borrows on this thread and `drop_local_fn` frees when the timer is destroyed.
        let raw = unsafe { ffi::margen_host_timer_create(Some(call_local_fn), Some(drop_local_fn), context.cast()) };
        Timer { raw: NonNull::new(raw).expect("margen_host_timer_create returned null"), _thread_bound: PhantomData }
    }

    /// Starts the timer, or restarts it if it is running, to fire once `delay` from now on the loop's clock.
    pub fn start_one_shot(&self, delay: Duration) {
        // SAFETY: `raw` is a live timer used on its thread.
        unsafe { ffi::margen_host_timer_start(self.raw.as_ptr(), delay.as_secs_f64(), false) }
    }

    /// Starts the timer, or restarts it if it is running, to fire every `interval`, the first time
    /// `interval` from now on the loop's clock.
    pub fn start_repeating(&self, interval: Duration) {
        // SAFETY: as in start_one_shot.
        unsafe { ffi::margen_host_timer_start(self.raw.as_ptr(), interval.as_secs_f64(), true) }
    }

    /// Stops the timer. It does nothing if the timer is not running.
    pub fn stop(&self) {
        // SAFETY: as in start_one_shot.
        unsafe { ffi::margen_host_timer_stop(self.raw.as_ptr()) }
    }

    /// Whether the timer is scheduled to fire.
    pub fn is_active(&self) -> bool {
        // SAFETY: as in start_one_shot.
        unsafe { ffi::margen_host_timer_is_active(self.raw.as_ptr()) }
    }

    /// Sets the timer's priority, as GLib orders sources: among the timers due in one
    /// [`HostLoop::run_pending`] call, lower values fire first. Timers of equal priority fire earliest
    /// deadline first. The default is 0.
    pub fn set_priority(&self, priority: i32) {
        // SAFETY: as in start_one_shot.
        unsafe { ffi::margen_host_timer_set_priority(self.raw.as_ptr(), priority) }
    }
}

impl Drop for Timer {
    fn drop(&mut self) {
        // SAFETY: `raw` is live and is not used again. If this runs inside the timer's own callback, the
        // native side keeps the timer and the callback alive until the callback returns.
        unsafe { ffi::margen_host_timer_destroy(self.raw.as_ptr()) }
    }
}

impl fmt::Debug for Timer {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_struct("Timer").field("active", &self.is_active()).finish()
    }
}

/// A point in a [`HostLoop::run_pending`] call that an [`Observer`] can ask to be told about. The names are
/// those of WebKit's `RunLoop::Activity`, which describes a loop that sleeps between passes; here a pass is
/// the host's call to `run_pending`, and the host sleeps between calls.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Activity {
    /// The pass is about to run its work. Comes first, together with [`Activity::AfterWaiting`].
    Entry,
    /// The host has stopped waiting and called `run_pending`. Comes first, together with [`Activity::Entry`].
    AfterWaiting,
    /// The pass has run all its timers and functions and the host is about to wait again. Comes last,
    /// together with [`Activity::Exit`].
    BeforeWaiting,
    /// The pass is over. Comes last, together with [`Activity::BeforeWaiting`].
    Exit,
}

impl Activity {
    /// The bit of this activity in the native side's set (`RunLoop::Activity`).
    fn bit(self) -> u8 {
        match self {
            Activity::BeforeWaiting => 1 << 0,
            Activity::Entry => 1 << 1,
            Activity::Exit => 1 << 2,
            Activity::AfterWaiting => 1 << 3,
        }
    }
}

/// An observer of the [`HostLoop`]: a function called at chosen points of each [`HostLoop::run_pending`]
/// call. It is WebKit's `RunLoop` activity observer, the hook `WebCore::RunLoopObserver` uses to run
/// work "just before the loop sleeps", such as committing a rendering update once the pass's timers and
/// functions are done.
///
/// An observer that watches several activities is called once per point at which any of them happens, not
/// once per activity: one watching [`Activity::BeforeWaiting`] and [`Activity::Exit`] runs once at the end of
/// a pass. Registering an observer calls the host's waker, so that a pass runs and the observer is not left
/// waiting for other work. Observers with a lower `order` are called first.
///
/// It belongs to the loop's thread. Dropping it unregisters it.
pub struct Observer {
    raw: NonNull<ffi::margen_host_observer>,
    _thread_bound: ThreadBound,
}

impl Observer {
    /// Registers `observed` to be called each time the loop does any of `activities` (or only the first time,
    /// when `repeating` is false).
    pub fn new(_host: &HostLoop, activities: &[Activity], order: u8, repeating: bool, observed: impl Fn() + 'static) -> Observer {
        let mask = activities.iter().fold(0, |mask, activity| mask | activity.bit());
        let context = Box::into_raw(Box::new(Box::new(observed) as Box<dyn Fn()>));
        // SAFETY: on the loop's thread (HostLoop is not Send). `context` is a leaked Box<Box<dyn Fn()>>
        // that `call_local_fn` borrows on this thread and `drop_local_fn` frees once the observer is gone.
        let raw = unsafe { ffi::margen_host_observer_create(mask, order, repeating, Some(call_local_fn), Some(drop_local_fn), context.cast()) };
        Observer { raw: NonNull::new(raw).expect("margen_host_observer_create returned null"), _thread_bound: PhantomData }
    }
}

impl Drop for Observer {
    fn drop(&mut self) {
        // SAFETY: `raw` is live and is not used again; the native side stops the observer first.
        unsafe { ffi::margen_host_observer_destroy(self.raw.as_ptr()) }
    }
}

impl fmt::Debug for Observer {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_struct("Observer").finish_non_exhaustive()
    }
}

// Trampolines from the native side to Rust closures. Each `context` is a leaked `Box<Box<dyn ...>>`.
// A panic cannot unwind through the native frames: it aborts the process (extern "C" functions abort
// on unwind).

unsafe extern "C" fn call_shared_fn(context: *mut c_void) {
    let function = unsafe { &*(context as *const Box<dyn Fn() + Send + Sync>) };
    function();
}

unsafe extern "C" fn drop_shared_fn(context: *mut c_void) {
    drop(unsafe { Box::from_raw(context as *mut Box<dyn Fn() + Send + Sync>) });
}

unsafe extern "C" fn call_clock(context: *mut c_void) -> f64 {
    let clock = unsafe { &*(context as *const Box<dyn Fn() -> f64 + Send + Sync>) };
    clock()
}

unsafe extern "C" fn drop_clock(context: *mut c_void) {
    drop(unsafe { Box::from_raw(context as *mut Box<dyn Fn() -> f64 + Send + Sync>) });
}

unsafe extern "C" fn call_once_fn(context: *mut c_void) {
    let function = unsafe { Box::from_raw(context as *mut Box<dyn FnOnce() + Send>) };
    function();
}

unsafe extern "C" fn drop_once_fn(context: *mut c_void) {
    drop(unsafe { Box::from_raw(context as *mut Box<dyn FnOnce() + Send>) });
}

unsafe extern "C" fn call_local_fn(context: *mut c_void) {
    let function = unsafe { &*(context as *const Box<dyn Fn()>) };
    function();
}

unsafe extern "C" fn drop_local_fn(context: *mut c_void) {
    drop(unsafe { Box::from_raw(context as *mut Box<dyn Fn()>) });
}

/// A time the run loop takes and gives back: a point on the loop's clock, which WTF counts in seconds of its
/// monotonic clock (`MonotonicTime`, the platform host's [`margen_platform::time::monotonic_nanos`]).
///
/// Implemented for [`margen_platform::Instant`], which is that clock itself, and, with the feature `std-host`, for
/// `std::time::Instant` (through margen-host-std), so a program on `std` passes `Instant::now()`.
pub trait LoopTime: Copy + Send + 'static {
    /// This time as seconds on WTF's monotonic clock.
    fn to_loop_seconds(self) -> f64;

    /// The earliest time whose [`to_loop_seconds`](Self::to_loop_seconds) is at or after `seconds`, so that a
    /// deadline handed back to the native side is never seen as slightly before itself.
    fn from_loop_seconds(seconds: f64) -> Self;
}

impl LoopTime for margen_platform::Instant {
    fn to_loop_seconds(self) -> f64 {
        // As WTF reads the clock (CurrentTime.cpp): nanoseconds over 1e9.
        self.as_nanos() as f64 / 1.0e9
    }

    fn from_loop_seconds(seconds: f64) -> Self {
        let mut time = margen_platform::Instant::from_nanos(if seconds > 0.0 { (seconds * 1.0e9) as u64 } else { 0 });
        // f64 seconds lose precision as the clock grows; step forward until the round trip is not early.
        while time.to_loop_seconds() < seconds {
            time += Duration::from_nanos(1);
        }
        time
    }
}

/// `std::time::Instant`, which margen-host-std names for this crate (it has no `std` of its own). `Instant` has no
/// public epoch, so both clocks are read once and later times are converted through their difference from that
/// anchor.
#[cfg(feature = "std-host")]
mod host_instant {
    use core::time::Duration;

    use margen_host_std::Instant;
    use margen_platform::OnceLock;

    use super::LoopTime;
    use crate::sys as ffi;

    pub(super) fn anchor() -> (Instant, f64) {
        static ANCHOR: OnceLock<(Instant, f64)> = OnceLock::new();
        // SAFETY: margen_monotonic_now has no preconditions.
        *ANCHOR.get_or_init(|| (Instant::now(), unsafe { ffi::margen_monotonic_now() }))
    }

    impl LoopTime for Instant {
        fn to_loop_seconds(self) -> f64 {
            let (instant, seconds) = anchor();
            match self.checked_duration_since(instant) {
                Some(after) => seconds + after.as_secs_f64(),
                None => seconds - instant.duration_since(self).as_secs_f64(),
            }
        }

        fn from_loop_seconds(seconds: f64) -> Self {
            let (instant, anchor_seconds) = anchor();
            let offset = seconds - anchor_seconds;
            let mut time = if offset >= 0.0 {
                instant + Duration::from_secs_f64(offset)
            } else {
                instant.checked_sub(Duration::from_secs_f64(-offset)).unwrap_or(instant)
            };
            // Duration has nanosecond resolution and f64 seconds lose precision as uptime grows; step forward by
            // nanoseconds until the round trip is not early (a few steps at most).
            while time.to_loop_seconds() < seconds {
                time += Duration::from_nanos(1);
            }
            time
        }
    }

    #[cfg(test)]
    mod tests {
        use super::*;

        #[test]
        fn deadlines_survive_the_round_trip() {
            let base = Instant::now();
            for nanos in [0u64, 1, 999, 1_000_000, 1_234_567_891, 86_400_000_000_007] {
                let time = base + Duration::from_nanos(nanos);
                let seconds = time.to_loop_seconds();
                let back = Instant::from_loop_seconds(seconds);
                assert!(back.to_loop_seconds() >= seconds);
                assert!(back.saturating_duration_since(time) < Duration::from_micros(1), "{nanos} ns");
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use core::time::Duration;

    use super::LoopTime;
    use margen_platform::Instant;

    #[test]
    fn platform_instants_survive_the_round_trip() {
        for nanos in [0u64, 1, 999, 1_000_000, 1_234_567_891, 86_400_000_000_007] {
            let time = Instant::from_nanos(nanos);
            let seconds = time.to_loop_seconds();
            let back = Instant::from_loop_seconds(seconds);
            assert!(back.to_loop_seconds() >= seconds);
            assert!(back.saturating_duration_since(time) < Duration::from_micros(1), "{nanos} ns");
        }
    }
}
