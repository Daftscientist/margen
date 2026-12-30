//! The Load engine of a window: its page's requests on their way to the program's hook, and the answers back.
//!
//! The engine runs on a thread of its own, and a call made on any other thread waits for it. If the engine called the
//! hook itself, a hook that uses the window, or waits for a thread that does, would wait for an engine that is waiting
//! for the hook. So the engine never calls it. A page's requests wait in a [`Session`], and the thread that calls
//! [`loaded`] (or [`poll`]) takes them out and gives them to the hook while the engine is free. In between it asks the
//! engine to go on with what has arrived ([`step`], shim/window_loading.cpp). A batch runs on the engine's thread, so it
//! cannot wait for a page ([`check_thread`]).

use alloc::{boxed::Box, sync::Arc};
use core::time::Duration;

use loader::ffi::{HookHandle, LoaderHandle};
use loader::{Asked, Limits, Load, Session};
use margen_abi::ErrorCode;
use margen_platform::time::Instant;
use margen_platform::Mutex;

use crate::sys;

/// How long a page may go on after its time limit has passed. From the limit on every request fails at once, so a page
/// that still is not done by then asks for more each time it hears of a failure, and would do so for ever.
const AFTER_THE_LIMIT: Duration = Duration::from_secs(1);

/// The number of limits a [`Limits`] holds, in the order of `margen_load_limit` (margen/loader.h).
pub(crate) const LIMIT_COUNT: usize = 7;
const NO_LIMIT: u64 = u64::MAX;

/// What a window that loads keeps on this side. The window holds one reference; a call that waits holds another.
pub(crate) struct Loading {
    session: Session,
    page_limit: Option<Duration>,
    /// When the page began to load what it is loading now; `None` while it has everything it asked for.
    started: Mutex<Option<Instant>>,
}

/// Where a page is after the engine went on with it.
#[derive(Clone, Copy, PartialEq, Eq)]
enum Progress {
    Loaded,
    /// There is more to do at once.
    Working,
    /// Nothing happens until the hook answers.
    Waiting,
}

/// One call of [`loaded`] or [`poll`] failed; the message is the last error of this thread.
type Status = i32;
const OK: Status = 0;

fn fail(code: ErrorCode, message: &str) -> Status {
    margen_abi::set_last_error(code, message)
}

/// Lets the engine apply the answers that have arrived, ask for what the page needs next and fire the events that are
/// due.
fn step(window: *mut sys::margen_window) -> Result<Progress, Status> {
    let mut progress = 0;
    // SAFETY: the caller holds a reference to the window.
    match unsafe { sys::margen_window_load_step(window, &mut progress) } {
        OK => Ok(match progress {
            0 => Progress::Loaded,
            1 => Progress::Working,
            _ => Progress::Waiting,
        }),
        status => Err(status),
    }
}

impl Loading {
    /// Gives the hook what the page asked for and lets the engine go on, until the page is loaded or waits for the hook.
    fn advance(&self, window: *mut sys::margen_window) -> Result<Progress, Status> {
        loop {
            let Ok(asked) = self.session.ask() else {
                return Err(fail(ErrorCode::InvalidState, "a load hook waited for the page it is loading: answer the request first"));
            };
            let progress = step(window)?;
            if progress == Progress::Loaded {
                *self.started.lock() = None;
                self.session.page_loaded();
                return Ok(progress);
            }
            let now = Instant::now();
            let started = *self.started.lock().get_or_insert(now);
            if self.page_limit.is_some_and(|limit| now.saturating_duration_since(started) >= limit.saturating_add(AFTER_THE_LIMIT)) {
                *self.started.lock() = None;
                self.session.page_loaded();
                return Err(fail(ErrorCode::Timeout, "the page did not finish loading within its time limit"));
            }
            // The requests that are left are this thread's to give to the hook, unless another thread is doing so.
            if progress == Progress::Waiting && (asked == Asked::ByAnotherThread || !self.session.has_requests()) {
                return Ok(progress);
            }
        }
    }

    fn wait(&self, window: *mut sys::margen_window) -> Status {
        loop {
            // Read before the hook is asked: an answer that comes meanwhile ends the wait below at once.
            let seen = self.session.signal().generation();
            match self.advance(window) {
                Ok(Progress::Loaded) => return OK,
                Ok(_) => self.session.signal().wait(seen, self.session.wait_nanos()),
                Err(status) => return status,
            }
        }
    }

    fn poll(&self, window: *mut sys::margen_window) -> Result<bool, Status> {
        loop {
            let seen = self.session.signal().generation();
            let progress = self.advance(window)?;
            if progress == Progress::Loaded || self.session.signal().generation() == seen {
                return Ok(progress == Progress::Loaded);
            }
        }
    }
}

/// The loading of `window`, or `None` for a window without the Load engine.
///
/// # Safety
/// The caller holds a reference to the window.
unsafe fn of(window: *mut sys::margen_window) -> Option<Arc<Loading>> {
    let loading = unsafe { sys::margen_window_get_loading(window) }.cast::<Loading>().cast_const();
    if loading.is_null() {
        return None;
    }
    // SAFETY: made by Arc::into_raw in `create`, and released after the window's last reference.
    unsafe {
        Arc::increment_strong_count(loading);
        Some(Arc::from_raw(loading))
    }
}

/// Waits until the page of `window` has everything it asked for. See `margen_window_loaded` (margen/window.h).
///
/// # Safety
/// The caller holds a reference to the window.
pub(crate) unsafe fn loaded(window: *mut sys::margen_window) -> Status {
    let Some(loading) = (unsafe { of(window) }) else {
        // Nothing to load: C++ runs the window's waiting tasks.
        return unsafe { sys::margen_window_loaded(window) };
    };
    match check_thread() {
        Ok(()) => loading.wait(window),
        Err(status) => status,
    }
}

/// One round of [`loaded`] that does not wait. See `margen_window_poll_loaded` (margen/window.h).
///
/// # Safety
/// The caller holds a reference to the window.
pub(crate) unsafe fn poll(window: *mut sys::margen_window) -> Result<bool, Status> {
    let Some(loading) = (unsafe { of(window) }) else {
        let mut done = false;
        let status = unsafe { sys::margen_window_poll_loaded(window, &mut done) };
        return if status == OK { Ok(done) } else { Err(status) };
    };
    check_thread()?;
    loading.poll(window)
}

/// Refuses to wait on the engine's own thread, which is where a batch runs. The engine could then do nothing for the threads
/// the hook may be waiting for. In a program that runs the engine on a thread of its own no other thread can call it, so
/// waiting there keeps nobody.
fn check_thread() -> Result<(), Status> {
    if margen_abi::is_document_thread() && margen_wtf::engine::has_its_own_thread() {
        return Err(fail(ErrorCode::InvalidState, "the page cannot be waited for inside a batch, which keeps the engine busy: call loaded() after it"));
    }
    Ok(())
}

/// The limits in the order of `margen_load_limit`, for `margen_window_init`.
pub(crate) fn limits_to_c(limits: &Limits) -> [u64; LIMIT_COUNT] {
    let millis = |time: Option<Duration>| time.map_or(NO_LIMIT, |time| u64::try_from(time.as_millis()).unwrap_or(NO_LIMIT));
    [
        limits.response_bytes.unwrap_or(NO_LIMIT),
        limits.total_bytes.unwrap_or(NO_LIMIT),
        limits.requests.unwrap_or(NO_LIMIT),
        limits.redirects.map_or(NO_LIMIT, u64::from),
        limits.concurrent.map_or(NO_LIMIT, u64::from),
        millis(limits.request_timeout),
        millis(limits.page_timeout),
    ]
}

fn limits_from_c(values: &[u64; LIMIT_COUNT]) -> Limits {
    let limit = |index: usize| Some(values[index]).filter(|value| *value != NO_LIMIT);
    let count = |index: usize| limit(index).map(|value| u32::try_from(value).unwrap_or(u32::MAX));
    Limits {
        response_bytes: limit(0),
        total_bytes: limit(1),
        requests: limit(2),
        redirects: count(3),
        concurrent: count(4).map(|value| value.max(1)),
        request_timeout: limit(5).map(Duration::from_millis),
        page_timeout: limit(6).map(Duration::from_millis),
    }
}

/// Gives the window's C++ the functions below. Called once, on the engine thread.
pub(crate) fn register() {
    static REGISTERED: margen_wtf::engine::Initializer = margen_wtf::engine::Initializer::new("margen: loading", || {
        let functions = sys::margen_window_loading_functions { create: Some(create), close: Some(close), release: Some(release), wait: Some(wait), poll: Some(poll_for_c) };
        // SAFETY: the table is copied.
        unsafe { sys::margen_window_register_loading(&functions) }
    });
    REGISTERED.ensure();
}

/// The loading of a new window: `hook` answers its requests. `*loader` is the document's side, for its
/// HostResourceRequester to own.
unsafe extern "C" fn create(hook: *mut sys::margen_load_hook, limits: *const u64, loader: *mut *mut sys::margen_loader) -> *mut sys::margen_window_loading {
    // SAFETY: shim/window.cpp gives a live hook, LIMIT_COUNT limits and a place for the loader.
    let (hook, limits) = unsafe { (loader::ffi::hook_of(hook.cast::<HookHandle>()), limits_from_c(&*limits.cast::<[u64; LIMIT_COUNT]>())) };
    let session = Session::new(&Load::shared(hook).limits(limits));
    unsafe { *loader = Box::into_raw(Box::new(LoaderHandle(session.loader()))).cast() };
    Arc::into_raw(Arc::new(Loading { page_limit: limits.page_timeout, session, started: Mutex::new(None) })).cast_mut().cast()
}

/// The window is going: requests the hook has not been given are dropped, and none is taken any more.
unsafe extern "C" fn close(loading: *mut sys::margen_window_loading) {
    // SAFETY: from `create`, not released yet.
    unsafe { &*loading.cast::<Loading>() }.session.close();
}

/// Lets go of the loading, and of the hook with it unless something else holds it.
unsafe extern "C" fn release(loading: *mut sys::margen_window_loading) {
    // SAFETY: from `create`, and released once.
    drop(unsafe { Arc::from_raw(loading.cast::<Loading>().cast_const()) });
}

/// `margen_window_loaded` (margen/window.h).
unsafe extern "C" fn wait(window: *mut sys::margen_window) -> Status {
    unsafe { loaded(window) }
}

/// `margen_window_poll_loaded` (margen/window.h).
unsafe extern "C" fn poll_for_c(window: *mut sys::margen_window, result: *mut bool) -> Status {
    match unsafe { poll(window) } {
        Ok(done) => {
            // SAFETY: shim/window.cpp checked it.
            unsafe { *result = done };
            OK
        }
        Err(status) => status,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_window_made_from_c_has_the_same_default_limits() {
        // SAFETY: the function fills the struct.
        let init = unsafe {
            let mut init = core::mem::MaybeUninit::<sys::margen_window_init>::zeroed();
            sys::margen_window_init_default(init.as_mut_ptr());
            init.assume_init()
        };
        assert_eq!(init.load_limits, limits_to_c(&Limits::safe_defaults()));
        assert_eq!(limits_from_c(&init.load_limits), Limits::safe_defaults());
    }
}
