// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! The Load engine of a window in the published crate: a Rust hook behind the C interface of libmargen (margen/loader.h and
//! margen/window.h), and the wait for a page, which gives such hooks their turns.

use alloc::{boxed::Box, string::String, sync::Arc, sync::Weak, vec::Vec};
use core::ffi::{c_char, c_void};
use core::time::Duration;
use std::any::Any;
use std::cell::RefCell;
use std::panic::{catch_unwind, resume_unwind, AssertUnwindSafe};

use crate::loader::hook::{self, Hook, Pending, Signal};
use crate::loader::{ErrorKind, Kind, Limits, LoadError, LoadResult, Mode, Request};
use crate::platform::{time::monotonic_nanos, Mutex};
use crate::sys;
use margen_abi::Str;

/// The number of limits a [`Limits`] holds, in the order of `margen_load_limit` (margen/loader.h).
const LIMIT_COUNT: usize = 7;
const NO_LIMIT: u64 = u64::MAX;
/// The longest a wait for a page goes without asking libmargen, which has time limits of its own to check.
const LONGEST_WAIT: u64 = 20_000_000;

type Status = i32;
const OK: Status = 0;

#[repr(C)]
struct CRequest([u8; 0]);
#[repr(C)]
struct CReply([u8; 0]);
#[repr(C)]
struct CResponse([u8; 0]);

extern "C" {
    fn margen_load_hook_new(
        load: unsafe extern "C" fn(*mut c_void, *const CRequest, *mut CReply),
        user_data: *mut c_void,
        free_user_data: Option<unsafe extern "C" fn(*mut c_void)>,
    ) -> *mut sys::margen_load_hook;
    fn margen_load_hook_release(hook: *mut sys::margen_load_hook);
    fn margen_load_request_url(request: *const CRequest, destination: *mut c_char, capacity: usize) -> usize;
    fn margen_load_request_method(request: *const CRequest, destination: *mut c_char, capacity: usize) -> usize;
    fn margen_load_request_kind(request: *const CRequest) -> u32;
    fn margen_load_request_mode(request: *const CRequest) -> u32;
    fn margen_load_request_origin(request: *const CRequest, destination: *mut c_char, capacity: usize) -> usize;
    fn margen_load_request_redirects(request: *const CRequest) -> u32;
    fn margen_load_request_header_count(request: *const CRequest) -> usize;
    fn margen_load_request_header_name(request: *const CRequest, index: usize, destination: *mut c_char, capacity: usize) -> usize;
    fn margen_load_request_header_value(request: *const CRequest, index: usize, destination: *mut c_char, capacity: usize) -> usize;
    fn margen_load_response_new(status: u16) -> *mut CResponse;
    fn margen_load_response_set_header(response: *mut CResponse, name: Str<'_>, value: Str<'_>);
    fn margen_load_response_set_body(response: *mut CResponse, body: *const u8, length: usize);
    fn margen_load_response_set_url(response: *mut CResponse, url: Str<'_>);
    fn margen_load_response_set_status_text(response: *mut CResponse, text: Str<'_>);
    fn margen_load_reply_send(reply: *mut CReply, response: *mut CResponse);
    fn margen_load_reply_fail(reply: *mut CReply, kind: u32, message: Str<'_>);
}

/// The request being answered in libmargen: any thread may answer it.
struct Reply(*mut CReply);
// SAFETY: margen/loader.h lets any thread answer a reply.
unsafe impl Send for Reply {}

/// A hook that a window of libmargen has, with its unanswered requests.
struct Shared {
    hook: Arc<dyn Hook>,
    open: Mutex<Vec<(Pending, Reply)>>,
}

/// Every hook a window still has: the thread that waits for a page gives each its turn.
static HOOKS: Mutex<Vec<Weak<Shared>>> = Mutex::new(Vec::new());

/// What every answer of a hook wakes.
fn answers() -> &'static Arc<Signal> {
    static SIGNAL: std::sync::OnceLock<Arc<Signal>> = std::sync::OnceLock::new();
    SIGNAL.get_or_init(Signal::new)
}

std::thread_local! {
    /// The panic of a hook that ran on this thread, until the call that ran it returns.
    static PANIC: RefCell<Option<Box<dyn Any + Send>>> = const { RefCell::new(None) };
}

impl Shared {
    /// Hands the answers that have come to libmargen.
    fn hand_over(&self) -> bool {
        let mut ready = Vec::new();
        {
            let mut open = self.open.lock();
            let mut index = 0;
            while index < open.len() {
                match open[index].0.take() {
                    Some(result) => ready.push((open.swap_remove(index).1, result)),
                    None => index += 1,
                }
            }
        }
        let any = !ready.is_empty();
        for (reply, result) in ready {
            answer(reply, result);
        }
        any
    }
}

fn answer(reply: Reply, result: LoadResult) {
    // SAFETY: the reply is answered once, with a response made here; the strings are copied by each call.
    unsafe {
        match result {
            Ok(response) => {
                let raw = margen_load_response_new(response.status);
                margen_load_response_set_status_text(raw, Str::new(&response.status_text));
                for (name, value) in &response.headers {
                    margen_load_response_set_header(raw, Str::new(name), Str::new(value));
                }
                margen_load_response_set_body(raw, response.body.as_ptr(), response.body.len());
                if !response.url.is_empty() {
                    margen_load_response_set_url(raw, Str::new(&response.url));
                }
                margen_load_reply_send(reply.0, raw);
            }
            Err(error) => margen_load_reply_fail(reply.0, error.kind as u32, Str::new(&error.message)),
        }
    }
}

/// A text of a request. `read` copies it to a place of a size and returns its length, or `usize::MAX` when there is none.
fn text(read: impl Fn(*mut c_char, usize) -> usize) -> Option<String> {
    let length = read(core::ptr::null_mut(), 0);
    if length == usize::MAX {
        return None;
    }
    let mut bytes = alloc::vec![0u8; length];
    read(bytes.as_mut_ptr().cast(), length);
    Some(String::from_utf8_lossy(&bytes).into_owned())
}

/// # Safety
/// `request` is lent by libmargen for the call.
unsafe fn request_of(request: *const CRequest) -> Request {
    // SAFETY: as this function's contract; each call copies at most the capacity it is given.
    unsafe {
        let url = text(|d, c| margen_load_request_url(request, d, c)).unwrap_or_default();
        let mut result = Request::get(url, Kind::from_raw(margen_load_request_kind(request)).unwrap_or(Kind::Other));
        result.method = text(|d, c| margen_load_request_method(request, d, c)).unwrap_or_default();
        result.mode = Mode::from_raw(margen_load_request_mode(request)).unwrap_or(Mode::NoCors);
        // An opaque origin is "null" in C and None here.
        result.origin = text(|d, c| margen_load_request_origin(request, d, c)).filter(|origin| origin != "null");
        result.redirects = margen_load_request_redirects(request);
        result.headers = (0..margen_load_request_header_count(request))
            .map(|i| {
                let name = text(|d, c| margen_load_request_header_name(request, i, d, c)).unwrap_or_default();
                (name, text(|d, c| margen_load_request_header_value(request, i, d, c)).unwrap_or_default())
            })
            .collect();
        result
    }
}

unsafe extern "C" fn load(user_data: *mut c_void, request: *const CRequest, reply: *mut CReply) {
    // SAFETY: the pointer made in `hook_handle`, alive while libmargen has the hook; the request is lent for this call.
    let (shared, request) = unsafe { (&*user_data.cast::<Shared>(), request_of(request)) };
    match catch_unwind(AssertUnwindSafe(|| hook::start(&shared.hook, request, Some(answers().clone())))) {
        Ok(pending) => {
            shared.open.lock().push((pending, Reply(reply)));
            shared.hand_over();
        }
        Err(payload) => {
            PANIC.with(|slot| *slot.borrow_mut() = Some(payload));
            answer(Reply(reply), Err(LoadError::new(ErrorKind::Network, "the load hook panicked")));
        }
    }
}

unsafe extern "C" fn free(user_data: *mut c_void) {
    // SAFETY: the reference given in `hook_handle`, released once.
    drop(unsafe { Arc::from_raw(user_data.cast::<Shared>().cast_const()) });
}

/// A hook of libmargen that asks `hook`, for one call of `margen_window_new`.
pub(crate) struct OwnedHook(pub(crate) *mut sys::margen_load_hook);

impl OwnedHook {
    pub(crate) fn new(hook: Arc<dyn Hook>) -> OwnedHook {
        let shared = Arc::new(Shared { hook, open: Mutex::new(Vec::new()) });
        {
            let mut hooks = HOOKS.lock();
            hooks.retain(|known| known.strong_count() > 0);
            hooks.push(Arc::downgrade(&shared));
        }
        // SAFETY: `free` takes the reference back when libmargen is done with the hook.
        OwnedHook(unsafe { margen_load_hook_new(load, Arc::into_raw(shared).cast_mut().cast(), Some(free)) })
    }
}

impl Drop for OwnedHook {
    fn drop(&mut self) {
        // SAFETY: the reference margen_load_hook_new gave, released once.
        unsafe { margen_load_hook_release(self.0) }
    }
}

/// Gives every hook its turn. Returns whether an answer came, and the earliest time a hook wants its next turn.
fn turn() -> (bool, Option<u64>) {
    let hooks: Vec<Arc<Shared>> = HOOKS.lock().iter().filter_map(Weak::upgrade).collect();
    let mut any = false;
    let mut next: Option<u64> = None;
    for shared in hooks {
        any |= shared.hook.poll();
        any |= shared.hand_over();
        if let Some(deadline) = shared.hook.next_deadline() {
            next = Some(next.map_or(deadline, |next| next.min(deadline)));
        }
    }
    (any, next)
}

/// Waits until the page of `window` has everything it asked for.
///
/// # Safety
/// The caller holds a reference to the window.
pub(crate) unsafe fn loaded(window: *mut sys::margen_window) -> Status {
    loop {
        let seen = answers().generation();
        // SAFETY: as this function's contract.
        match unsafe { poll(window) } {
            Ok(true) => return OK,
            Ok(false) => {
                let until = turn().1.map_or(LONGEST_WAIT, |next| next.saturating_sub(monotonic_nanos()));
                answers().wait(seen, until.min(LONGEST_WAIT));
            }
            Err(status) => return status,
        }
    }
}

/// One round of [`loaded`] that does not wait.
///
/// # Safety
/// The caller holds a reference to the window.
pub(crate) unsafe fn poll(window: *mut sys::margen_window) -> Result<bool, Status> {
    loop {
        let mut done = false;
        // SAFETY: as this function's contract.
        let status = unsafe { sys::margen_window_poll_loaded(window, &mut done) };
        if let Some(payload) = PANIC.with(|slot| slot.borrow_mut().take()) {
            resume_unwind(payload);
        }
        if status != OK {
            return Err(status);
        }
        if done || !turn().0 {
            return Ok(done);
        }
    }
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
