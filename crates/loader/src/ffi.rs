// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! The C functions of `include/margen/loader.h`, defined in Rust (as margen-platform defines `margen/platform.h`). The
//! header documents the contract of each and is the one declaration C and C++ see. The few C types the definitions
//! need are written out in [`c`] below; the C and C++ tests in `tests/` call every function through the header, and
//! check that the header's constants mean what these definitions take them to mean.

use alloc::boxed::Box;
use alloc::collections::BTreeMap;
use alloc::string::String;
use alloc::sync::Arc;
use alloc::vec::Vec;
use core::ffi::{c_char, c_void};
use core::ptr;
use core::time::Duration;

use margen_abi::Str;
use margen_platform::Mutex;

use crate::cache::Cache;
use crate::controls::{Controls, Limits};
use crate::hook::{self, Hook, Reply};
use crate::loader::Loader;
use crate::log::{LogEntry, Outcome as LogOutcome};
use crate::record::Recording;
use crate::request::{ErrorKind, Kind, LoadError, LoadResult, Mode, Request, Response};
use crate::rules::Rule;

/// The C types of `margen/loader.h` that the definitions use. The enums are C enums whose values fit in 0..=6, which C
/// compilers pass as `unsigned int`; the handle types are this module's Rust types behind the header's opaque structs.
#[allow(non_camel_case_types)]
mod c {
    use core::ffi::c_void;

    pub type margen_load_kind = u32;
    pub type margen_load_mode = u32;
    pub type margen_load_error_kind = u32;
    pub type margen_load_limit = u32;

    pub const MARGEN_LOAD_KIND_OTHER: margen_load_kind = 5;
    pub const MARGEN_LOAD_LIMIT_RESPONSE_BYTES: margen_load_limit = 0;
    pub const MARGEN_LOAD_LIMIT_TOTAL_BYTES: margen_load_limit = 1;
    pub const MARGEN_LOAD_LIMIT_REQUESTS: margen_load_limit = 2;
    pub const MARGEN_LOAD_LIMIT_REDIRECTS: margen_load_limit = 3;
    pub const MARGEN_LOAD_LIMIT_CONCURRENT: margen_load_limit = 4;
    pub const MARGEN_LOAD_LIMIT_REQUEST_TIMEOUT: margen_load_limit = 5;
    pub const MARGEN_LOAD_LIMIT_PAGE_TIMEOUT: margen_load_limit = 6;

    pub type margen_load_fn = Option<unsafe extern "C" fn(*mut c_void, *const super::RequestHandle, *mut super::ReplyHandle)>;
    pub type margen_free_fn = Option<unsafe extern "C" fn(*mut c_void)>;
    pub type margen_loader_done_fn = Option<unsafe extern "C" fn(*mut c_void, *const super::OutcomeHandle)>;
    pub type margen_loader_wake_fn = Option<unsafe extern "C" fn(*mut c_void)>;
}
use c as sys;

const ABSENT: usize = usize::MAX;

/// `margen_load_request`: a [`Request`].
pub struct RequestHandle(pub Request);
/// `margen_load_response`: a [`Response`].
pub struct ResponseHandle(pub Response);
/// `margen_load_reply`: not a real address but the number of a [`Reply`] in [`REPLIES`], so that a program that
/// answers twice is told apart from one that answers once: the second answer finds nothing.
pub struct ReplyHandle {
    _opaque: [u8; 0],
}

/// The replies C functions hold and have not answered yet.
static REPLIES: Mutex<Replies> = Mutex::new(Replies { waiting: BTreeMap::new(), last: 0 });

struct Replies {
    waiting: BTreeMap<usize, Reply>,
    last: usize,
}

fn hand_out(reply: Reply) -> *mut ReplyHandle {
    let mut replies = REPLIES.lock();
    // Numbers are not used again before they run out, which takes 2^64 requests (2^32 on a 32-bit machine).
    loop {
        replies.last = replies.last.wrapping_add(1);
        if replies.last != 0 && !replies.waiting.contains_key(&replies.last) {
            break;
        }
    }
    let number = replies.last;
    replies.waiting.insert(number, reply);
    ptr::without_provenance_mut(number)
}

/// Takes the reply back to answer it; `None` when it was answered already (or is null).
fn take_back(reply: *mut ReplyHandle) -> Option<Reply> {
    REPLIES.lock().waiting.remove(&reply.addr())
}
/// `margen_load_outcome`: what a load ended with. The response is kept as a handle so that
/// `margen_load_outcome_response` can lend it.
pub struct OutcomeHandle(Result<ResponseHandle, LoadError>);
/// `margen_load_hook`, behind an `Arc` whose count is the handle's reference count.
pub struct HookHandle(pub Arc<dyn Hook>);
/// `margen_load_controls`: the settings until the hook is taken, then the controls themselves.
pub struct ControlsHandle {
    building: Mutex<Option<Controls>>,
    built: Mutex<Option<Arc<Controls>>>,
    log: Mutex<Vec<LogEntry>>,
}
/// `margen_load_cache`, behind an `Arc`.
pub struct CacheHandle(Cache);
/// `margen_load_recording`, behind an `Arc`.
pub struct RecordingHandle(Recording);
/// `margen_loader`.
pub struct LoaderHandle(pub Loader);

fn text(value: Str<'_>) -> Option<String> {
    value.as_bytes().map(|bytes| String::from_utf8_lossy(bytes).into_owned())
}

/// Copies `bytes` to `destination` (at most `capacity`) and returns the full length.
///
/// # Safety
/// `destination` is null or points to `capacity` writable bytes.
unsafe fn copy_out(bytes: &[u8], destination: *mut u8, capacity: usize) -> usize {
    if !destination.is_null() && capacity > 0 {
        let n = bytes.len().min(capacity);
        // SAFETY: the caller gives `capacity` writable bytes at `destination`.
        unsafe { ptr::copy_nonoverlapping(bytes.as_ptr(), destination, n) };
    }
    bytes.len()
}

unsafe fn copy_text(text: &str, destination: *mut c_char, capacity: usize) -> usize {
    // SAFETY: as copy_out.
    unsafe { copy_out(text.as_bytes(), destination.cast(), capacity) }
}

fn kind_from(raw: sys::margen_load_kind) -> Kind {
    Kind::from_raw(raw as u32).unwrap_or(Kind::Other)
}

fn invalid_state(message: &str) -> i32 {
    margen_abi::set_last_error(margen_abi::ErrorCode::InvalidState, message)
}

// ---- Requests --------------------------------------------------------------------------------------------------

#[no_mangle]
pub extern "C" fn margen_load_request_new(url: Str<'_>, kind: sys::margen_load_kind) -> *mut RequestHandle {
    Box::into_raw(Box::new(RequestHandle(Request::get(text(url).unwrap_or_default(), kind_from(kind)))))
}

/// # Safety
/// `request` is null or came from `margen_load_request_new` and is not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_free(request: *mut RequestHandle) {
    if !request.is_null() {
        // SAFETY: a request made by margen_load_request_new, freed once.
        drop(unsafe { Box::from_raw(request) });
    }
}

/// # Safety
/// `request` is a live request.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_set_mode(request: *mut RequestHandle, mode: sys::margen_load_mode) {
    // SAFETY: a live request.
    unsafe { (*request).0.mode = Mode::from_raw(mode as u32).unwrap_or(Mode::NoCors) };
}

/// # Safety
/// `request` is a live request.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_set_header(request: *mut RequestHandle, name: Str<'_>, value: Str<'_>) {
    // SAFETY: a live request.
    let request = unsafe { &mut (*request).0 };
    request.set_header(&text(name).unwrap_or_default(), &text(value).unwrap_or_default());
}

/// # Safety
/// `request` is a live request.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_set_origin(request: *mut RequestHandle, origin: Str<'_>) {
    // SAFETY: a live request.
    unsafe { (*request).0.origin = text(origin) };
}

/// # Safety
/// `request` is a live request.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_set_redirects(request: *mut RequestHandle, redirects: u32) {
    // SAFETY: a live request.
    unsafe { (*request).0.redirects = redirects };
}

/// # Safety
/// `request` is a live request; `destination` is null or holds `capacity` bytes.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_url(request: *const RequestHandle, destination: *mut c_char, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    unsafe { copy_text(&(*request).0.url, destination, capacity) }
}

/// # Safety
/// As `margen_load_request_url`.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_method(request: *const RequestHandle, destination: *mut c_char, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    unsafe { copy_text(&(*request).0.method, destination, capacity) }
}

/// # Safety
/// `request` is a live request.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_kind(request: *const RequestHandle) -> sys::margen_load_kind {
    // SAFETY: a live request.
    unsafe { (*request).0.kind as u32 as sys::margen_load_kind }
}

/// # Safety
/// `request` is a live request.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_mode(request: *const RequestHandle) -> sys::margen_load_mode {
    // SAFETY: a live request.
    unsafe { (*request).0.mode as u32 as sys::margen_load_mode }
}

/// # Safety
/// As `margen_load_request_url`.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_origin(request: *const RequestHandle, destination: *mut c_char, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    match unsafe { &(*request).0.origin } {
        Some(origin) => unsafe { copy_text(origin, destination, capacity) },
        None => ABSENT,
    }
}

/// # Safety
/// `request` is a live request.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_redirects(request: *const RequestHandle) -> u32 {
    // SAFETY: a live request.
    unsafe { (*request).0.redirects }
}

/// # Safety
/// `request` is a live request.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_header_count(request: *const RequestHandle) -> usize {
    // SAFETY: a live request.
    unsafe { (*request).0.headers.len() }
}

/// # Safety
/// As `margen_load_request_url`.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_header_name(request: *const RequestHandle, index: usize, destination: *mut c_char, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    match unsafe { (&(*request).0).headers.get(index) } {
        Some((name, _)) => unsafe { copy_text(name, destination, capacity) },
        None => ABSENT,
    }
}

/// # Safety
/// As `margen_load_request_url`.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_header_value(request: *const RequestHandle, index: usize, destination: *mut c_char, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    match unsafe { (&(*request).0).headers.get(index) } {
        Some((_, value)) => unsafe { copy_text(value, destination, capacity) },
        None => ABSENT,
    }
}

/// # Safety
/// As `margen_load_request_url`.
#[no_mangle]
pub unsafe extern "C" fn margen_load_request_header(request: *const RequestHandle, name: Str<'_>, destination: *mut c_char, capacity: usize) -> usize {
    let name = text(name).unwrap_or_default();
    // SAFETY: as the function's contract.
    match unsafe { (*request).0.header(&name) } {
        Some(value) => unsafe { copy_text(value, destination, capacity) },
        None => ABSENT,
    }
}

// ---- Responses -------------------------------------------------------------------------------------------------

#[no_mangle]
pub extern "C" fn margen_load_response_new(status: u16) -> *mut ResponseHandle {
    Box::into_raw(Box::new(ResponseHandle(Response::with_status(status, Vec::new()))))
}

/// # Safety
/// `response` is null or an unowned response that is not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn margen_load_response_free(response: *mut ResponseHandle) {
    if !response.is_null() {
        // SAFETY: a response made by margen_load_response_new, freed once.
        drop(unsafe { Box::from_raw(response) });
    }
}

/// # Safety
/// `response` is a live response.
#[no_mangle]
pub unsafe extern "C" fn margen_load_response_set_header(response: *mut ResponseHandle, name: Str<'_>, value: Str<'_>) {
    // SAFETY: a live response.
    unsafe { (*response).0.set_header(&text(name).unwrap_or_default(), &text(value).unwrap_or_default()) };
}

/// # Safety
/// `response` is a live response; `body` points to `length` bytes (or `length` is 0).
#[no_mangle]
pub unsafe extern "C" fn margen_load_response_set_body(response: *mut ResponseHandle, body: *const u8, length: usize) {
    let bytes = if length == 0 || body.is_null() { &[][..] } else { unsafe { core::slice::from_raw_parts(body, length) } };
    // SAFETY: a live response.
    unsafe { (*response).0.body = bytes.to_vec() };
}

/// # Safety
/// `response` is a live response.
#[no_mangle]
pub unsafe extern "C" fn margen_load_response_set_url(response: *mut ResponseHandle, url: Str<'_>) {
    // SAFETY: a live response.
    unsafe { (*response).0.url = text(url).unwrap_or_default() };
}

/// # Safety
/// `response` is a live response.
#[no_mangle]
pub unsafe extern "C" fn margen_load_response_status(response: *const ResponseHandle) -> u16 {
    // SAFETY: a live response.
    unsafe { (*response).0.status }
}

/// # Safety
/// `response` is a live response; `destination` is null or holds `capacity` bytes.
#[no_mangle]
pub unsafe extern "C" fn margen_load_response_body(response: *const ResponseHandle, destination: *mut u8, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    unsafe { copy_out(&(*response).0.body, destination, capacity) }
}

/// # Safety
/// As `margen_load_response_body`.
#[no_mangle]
pub unsafe extern "C" fn margen_load_response_header(response: *const ResponseHandle, name: Str<'_>, destination: *mut c_char, capacity: usize) -> usize {
    let name = text(name).unwrap_or_default();
    // SAFETY: as the function's contract.
    match unsafe { (*response).0.header(&name) } {
        Some(value) => unsafe { copy_text(value, destination, capacity) },
        None => ABSENT,
    }
}

/// # Safety
/// As `margen_load_response_body`.
#[no_mangle]
pub unsafe extern "C" fn margen_load_response_url(response: *const ResponseHandle, destination: *mut c_char, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    unsafe { copy_text(&(*response).0.url, destination, capacity) }
}

/// # Safety
/// As `margen_load_response_body`.
#[no_mangle]
pub unsafe extern "C" fn margen_load_response_status_text(response: *const ResponseHandle, destination: *mut c_char, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    unsafe { copy_text(&(*response).0.status_text, destination, capacity) }
}

/// # Safety
/// `response` is a live response.
#[no_mangle]
pub unsafe extern "C" fn margen_load_response_set_status_text(response: *mut ResponseHandle, status_text: Str<'_>) {
    // SAFETY: a live response.
    unsafe { (*response).0.status_text = text(status_text).unwrap_or_default() };
}

/// # Safety
/// `response` is a live response.
#[no_mangle]
pub unsafe extern "C" fn margen_load_response_header_count(response: *const ResponseHandle) -> usize {
    // SAFETY: a live response.
    unsafe { (*response).0.headers.len() }
}

/// # Safety
/// As `margen_load_response_body`.
#[no_mangle]
pub unsafe extern "C" fn margen_load_response_header_name(response: *const ResponseHandle, index: usize, destination: *mut c_char, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    match unsafe { (&(*response).0).headers.get(index) } {
        Some((name, _)) => unsafe { copy_text(name, destination, capacity) },
        None => ABSENT,
    }
}

/// # Safety
/// As `margen_load_response_body`.
#[no_mangle]
pub unsafe extern "C" fn margen_load_response_header_value(response: *const ResponseHandle, index: usize, destination: *mut c_char, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    match unsafe { (&(*response).0).headers.get(index) } {
        Some((_, value)) => unsafe { copy_text(value, destination, capacity) },
        None => ABSENT,
    }
}

// ---- Hooks and replies -----------------------------------------------------------------------------------------

/// A hook made of a C function.
struct CHook {
    load: sys::margen_load_fn,
    user_data: *mut c_void,
    free_user_data: sys::margen_free_fn,
}

// SAFETY: margen_load_hook_new documents that load is called, and user_data freed, on whichever thread loads through the
// hook or releases it last, so a C program gives it only what may be used that way.
unsafe impl Send for CHook {}
// SAFETY: as above; a program that loads through one hook on several threads at once must expect calls from each.
unsafe impl Sync for CHook {}

impl Hook for CHook {
    fn load(&self, request: Request, reply: Reply) {
        let Some(load) = self.load else {
            return reply.send(Err(LoadError::new(ErrorKind::Refused, "the hook has no function")));
        };
        let request = RequestHandle(request);
        let reply = hand_out(reply);
        // SAFETY: the function and its user data come from margen_load_hook_new; the request lives for the call and
        // the reply is the callee's to answer.
        unsafe { load(self.user_data, &request, reply) };
    }
}

impl Drop for CHook {
    fn drop(&mut self) {
        if let Some(free) = self.free_user_data {
            // SAFETY: called once, as margen_load_hook_new promises.
            unsafe { free(self.user_data) };
        }
    }
}

pub fn hook_handle(hook: Arc<dyn Hook>) -> *mut HookHandle {
    Arc::into_raw(Arc::new(HookHandle(hook))).cast_mut()
}

/// # Safety
/// `hook` is a live hook handle.
pub unsafe fn hook_of(hook: *const HookHandle) -> Arc<dyn Hook> {
    // SAFETY: a live handle.
    unsafe { (*hook).0.clone() }
}

#[no_mangle]
pub extern "C" fn margen_load_hook_new(load: sys::margen_load_fn, user_data: *mut c_void, free_user_data: sys::margen_free_fn) -> *mut HookHandle {
    hook_handle(Arc::new(CHook { load, user_data, free_user_data }))
}

/// # Safety
/// `hook` is null or a live hook handle.
#[no_mangle]
pub unsafe extern "C" fn margen_load_hook_retain(hook: *mut HookHandle) -> *mut HookHandle {
    if !hook.is_null() {
        // SAFETY: a live handle made by Arc::into_raw.
        unsafe { Arc::increment_strong_count(hook.cast_const()) };
    }
    hook
}

/// # Safety
/// `hook` is null or a live hook handle whose reference the caller gives up.
#[no_mangle]
pub unsafe extern "C" fn margen_load_hook_release(hook: *mut HookHandle) {
    if !hook.is_null() {
        // SAFETY: one reference made by Arc::into_raw or retain.
        unsafe { Arc::decrement_strong_count(hook.cast_const()) };
    }
}

/// # Safety
/// `response` is null or an unowned response, which is taken.
#[no_mangle]
pub unsafe extern "C" fn margen_load_reply_send(reply: *mut ReplyHandle, response: *mut ResponseHandle) {
    let response = if response.is_null() {
        Err(LoadError::new(ErrorKind::Network, "the hook answered with no response"))
    } else {
        // SAFETY: the response is the caller's to give up, once.
        Ok(unsafe { Box::from_raw(response) }.0)
    };
    if let Some(reply) = take_back(reply) {
        reply.send(response);
    }
}

#[no_mangle]
pub extern "C" fn margen_load_reply_fail(reply: *mut ReplyHandle, kind: sys::margen_load_error_kind, message: Str<'_>) {
    if let Some(reply) = take_back(reply) {
        reply.send(Err(LoadError::new(ErrorKind::from_raw(kind as u32).unwrap_or(ErrorKind::Network), text(message).unwrap_or_default())));
    }
}

#[no_mangle]
pub extern "C" fn margen_load_reply_drop(reply: *mut ReplyHandle) {
    // Dropping it unanswered ends the load as cancelled.
    drop(take_back(reply));
}

// ---- Outcomes --------------------------------------------------------------------------------------------------

pub(crate) fn outcome(result: LoadResult) -> OutcomeHandle {
    OutcomeHandle(result.map(ResponseHandle))
}

/// # Safety
/// `hook` is a live hook handle and `request` a live request.
#[no_mangle]
pub unsafe extern "C" fn margen_load_fetch(hook: *mut HookHandle, request: *const RequestHandle) -> *mut OutcomeHandle {
    // SAFETY: live handles, as the contract says.
    let (hook, request) = unsafe { (hook_of(hook), (*request).0.clone()) };
    Box::into_raw(Box::new(outcome(hook::load_blocking(&*hook, request))))
}

/// # Safety
/// `outcome` is null or an outcome from `margen_load_fetch`, not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn margen_load_outcome_free(outcome: *mut OutcomeHandle) {
    if !outcome.is_null() {
        // SAFETY: freed once.
        drop(unsafe { Box::from_raw(outcome) });
    }
}

/// # Safety
/// `outcome` is a live outcome.
#[no_mangle]
pub unsafe extern "C" fn margen_load_outcome_ok(outcome: *const OutcomeHandle) -> bool {
    // SAFETY: a live outcome.
    unsafe { (*outcome).0.is_ok() }
}

/// # Safety
/// `outcome` is a live outcome.
#[no_mangle]
pub unsafe extern "C" fn margen_load_outcome_response(outcome: *const OutcomeHandle) -> *const ResponseHandle {
    // SAFETY: a live outcome; the response is lent for as long as it lives.
    match unsafe { &(*outcome).0 } {
        Ok(response) => response,
        Err(_) => ptr::null(),
    }
}

/// # Safety
/// `outcome` is a live outcome.
#[no_mangle]
pub unsafe extern "C" fn margen_load_outcome_error_kind(outcome: *const OutcomeHandle) -> sys::margen_load_error_kind {
    // SAFETY: a live outcome.
    match unsafe { &(*outcome).0 } {
        Ok(_) => 0,
        Err(error) => error.kind as u32 as sys::margen_load_error_kind,
    }
}

/// # Safety
/// `outcome` is a live outcome; `destination` is null or holds `capacity` bytes.
#[no_mangle]
pub unsafe extern "C" fn margen_load_outcome_error_message(outcome: *const OutcomeHandle, destination: *mut c_char, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    match unsafe { &(*outcome).0 } {
        Ok(_) => unsafe { copy_text("", destination, capacity) },
        Err(error) => unsafe { copy_text(&error.message, destination, capacity) },
    }
}

// ---- Controls --------------------------------------------------------------------------------------------------

/// # Safety
/// `inner` is a live hook handle.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_new(inner: *mut HookHandle) -> *mut ControlsHandle {
    // SAFETY: a live handle.
    let inner = unsafe { hook_of(inner) };
    Box::into_raw(Box::new(ControlsHandle { building: Mutex::new(Some(Controls::new(inner))), built: Mutex::new(None), log: Mutex::new(Vec::new()) }))
}

/// # Safety
/// `controls` is null or live, and not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_release(controls: *mut ControlsHandle) {
    if !controls.is_null() {
        // SAFETY: released once.
        drop(unsafe { Box::from_raw(controls) });
    }
}

/// Changes the settings, or fails once the hook has been taken.
///
/// # Safety
/// `controls` is live.
unsafe fn configure(controls: *mut ControlsHandle, change: impl FnOnce(Controls) -> Controls) -> i32 {
    // SAFETY: live.
    let controls = unsafe { &*controls };
    let mut building = controls.building.lock();
    match building.take() {
        Some(settings) => {
            *building = Some(change(settings));
            0
        }
        None => invalid_state("the controls' hook has been taken, so its settings are fixed: set them before margen_load_controls_hook"),
    }
}

fn rule(scheme: Str<'_>, host: Str<'_>, url: Str<'_>, kind: i32) -> Rule {
    Rule { scheme: text(scheme), host: text(host), url: text(url), kind: u32::try_from(kind).ok().and_then(Kind::from_raw) }
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_allow(controls: *mut ControlsHandle, scheme: Str<'_>, host: Str<'_>, url: Str<'_>, kind: i32) -> i32 {
    let rule = rule(scheme, host, url, kind);
    // SAFETY: live.
    unsafe { configure(controls, |c| c.allow(rule)) }
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_deny(controls: *mut ControlsHandle, scheme: Str<'_>, host: Str<'_>, url: Str<'_>, kind: i32) -> i32 {
    let rule = rule(scheme, host, url, kind);
    // SAFETY: live.
    unsafe { configure(controls, |c| c.deny(rule)) }
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_allow_private_addresses(controls: *mut ControlsHandle, allow: bool) -> i32 {
    // SAFETY: live.
    unsafe { configure(controls, |c| c.allow_private_addresses(allow)) }
}

/// The controls' limits so far are kept with the settings; this sets one more.
///
/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_limit(controls: *mut ControlsHandle, limit: sys::margen_load_limit, value: u64) -> i32 {
    let set = move |mut limits: Limits| -> Option<Limits> {
        match limit {
            sys::MARGEN_LOAD_LIMIT_RESPONSE_BYTES => limits.response_bytes = Some(value),
            sys::MARGEN_LOAD_LIMIT_TOTAL_BYTES => limits.total_bytes = Some(value),
            sys::MARGEN_LOAD_LIMIT_REQUESTS => limits.requests = Some(value),
            sys::MARGEN_LOAD_LIMIT_REDIRECTS => limits.redirects = Some(u32::try_from(value).unwrap_or(u32::MAX)),
            sys::MARGEN_LOAD_LIMIT_CONCURRENT => limits.concurrent = Some(u32::try_from(value).unwrap_or(u32::MAX).max(1)),
            sys::MARGEN_LOAD_LIMIT_REQUEST_TIMEOUT => limits.request_timeout = Some(Duration::from_millis(value)),
            sys::MARGEN_LOAD_LIMIT_PAGE_TIMEOUT => limits.page_timeout = Some(Duration::from_millis(value)),
            _ => return None,
        }
        Some(limits)
    };
    if set(Limits::default()).is_none() {
        return margen_abi::set_last_error(margen_abi::ErrorCode::Type, "limit is not a margen_load_limit");
    }
    // SAFETY: live.
    unsafe { configure(controls, |c| { let limits = set(c.current_limits()).unwrap_or_default(); c.limits(limits) }) }
}

/// # Safety
/// `controls` and `cache` are live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_cache(controls: *mut ControlsHandle, cache: *mut CacheHandle) -> i32 {
    // SAFETY: live.
    let cache = unsafe { (*cache).0.clone() };
    unsafe { configure(controls, |c| c.cache(&cache)) }
}

/// # Safety
/// `controls` and `recording` are live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_record(controls: *mut ControlsHandle, recording: *mut RecordingHandle) -> i32 {
    // SAFETY: live.
    let recording = unsafe { (*recording).0.clone() };
    unsafe { configure(controls, |c| c.record(&recording)) }
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_header(controls: *mut ControlsHandle, name: Str<'_>, value: Str<'_>) -> i32 {
    let (name, value) = (text(name).unwrap_or_default(), text(value).unwrap_or_default());
    // SAFETY: live.
    unsafe { configure(controls, |c| c.header(&name, &value)) }
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_hook(controls: *mut ControlsHandle) -> *mut HookHandle {
    // SAFETY: live.
    let controls = unsafe { &*controls };
    let mut built = controls.built.lock();
    if built.is_none() {
        let settings = controls.building.lock().take().expect("controls are being built until their hook is taken");
        *built = Some(Arc::new(settings));
    }
    let hook: Arc<dyn Hook> = built.as_ref().expect("built above").clone();
    hook_handle(hook)
}

/// # Safety
/// `controls` is live.
unsafe fn with_controls<R>(controls: *const ControlsHandle, read: impl FnOnce(&Controls) -> R) -> R {
    // SAFETY: live.
    let controls = unsafe { &*controls };
    if let Some(built) = controls.built.lock().as_ref() {
        return read(built);
    }
    read(controls.building.lock().as_ref().expect("controls are built or being built"))
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_request_count(controls: *const ControlsHandle) -> u64 {
    // SAFETY: live.
    unsafe { with_controls(controls, Controls::request_count) }
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_byte_count(controls: *const ControlsHandle) -> u64 {
    // SAFETY: live.
    unsafe { with_controls(controls, Controls::byte_count) }
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_log_count(controls: *mut ControlsHandle) -> usize {
    // SAFETY: live.
    let log = unsafe { with_controls(controls, Controls::log) };
    let count = log.len();
    unsafe { *(*controls).log.lock() = log };
    count
}

/// # Safety
/// `controls` is live.
unsafe fn log_entry<R>(controls: *const ControlsHandle, index: usize, read: impl FnOnce(&LogEntry) -> R, absent: R) -> R {
    // SAFETY: live.
    let log = unsafe { (*controls).log.lock() };
    log.get(index).map_or(absent, read)
}

/// # Safety
/// `controls` is live; `destination` is null or holds `capacity` bytes.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_log_url(controls: *const ControlsHandle, index: usize, destination: *mut c_char, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    unsafe { log_entry(controls, index, |entry| copy_text(&entry.url, destination, capacity), ABSENT) }
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_log_kind(controls: *const ControlsHandle, index: usize) -> sys::margen_load_kind {
    // SAFETY: live.
    unsafe { log_entry(controls, index, |entry| entry.kind as u32 as sys::margen_load_kind, sys::MARGEN_LOAD_KIND_OTHER) }
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_log_loaded(controls: *const ControlsHandle, index: usize) -> bool {
    // SAFETY: live.
    unsafe { log_entry(controls, index, |entry| entry.outcome.is_loaded(), false) }
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_log_status(controls: *const ControlsHandle, index: usize) -> u16 {
    // SAFETY: live.
    unsafe { log_entry(controls, index, |entry| if let LogOutcome::Loaded { status, .. } = entry.outcome { status } else { 0 }, 0) }
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_log_bytes(controls: *const ControlsHandle, index: usize) -> u64 {
    // SAFETY: live.
    unsafe { log_entry(controls, index, |entry| if let LogOutcome::Loaded { bytes, .. } = entry.outcome { bytes } else { 0 }, 0) }
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_log_from_cache(controls: *const ControlsHandle, index: usize) -> bool {
    // SAFETY: live.
    unsafe { log_entry(controls, index, |entry| matches!(entry.outcome, LogOutcome::Loaded { from_cache: true, .. }), false) }
}

/// # Safety
/// `controls` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_log_error_kind(controls: *const ControlsHandle, index: usize) -> sys::margen_load_error_kind {
    // SAFETY: live.
    unsafe { log_entry(controls, index, |entry| if let LogOutcome::Failed(error) = &entry.outcome { error.kind as u32 as sys::margen_load_error_kind } else { 0 }, 0) }
}

/// # Safety
/// `controls` is live; `destination` is null or holds `capacity` bytes.
#[no_mangle]
pub unsafe extern "C" fn margen_load_controls_log_message(controls: *const ControlsHandle, index: usize, destination: *mut c_char, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    unsafe {
        log_entry(
            controls,
            index,
            |entry| match &entry.outcome {
                LogOutcome::Failed(error) => copy_text(&error.message, destination, capacity),
                LogOutcome::Loaded { .. } => copy_text("", destination, capacity),
            },
            ABSENT,
        )
    }
}

// ---- Caches and recordings -------------------------------------------------------------------------------------

#[no_mangle]
pub extern "C" fn margen_load_cache_new(max_bytes: u64) -> *mut CacheHandle {
    let cache = if max_bytes == 0 { Cache::new() } else { Cache::with_limit(max_bytes) };
    Arc::into_raw(Arc::new(CacheHandle(cache))).cast_mut()
}

/// # Safety
/// `cache` is null or live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_cache_retain(cache: *mut CacheHandle) -> *mut CacheHandle {
    if !cache.is_null() {
        // SAFETY: made by Arc::into_raw.
        unsafe { Arc::increment_strong_count(cache.cast_const()) };
    }
    cache
}

/// # Safety
/// `cache` is null or live; the caller gives up one reference.
#[no_mangle]
pub unsafe extern "C" fn margen_load_cache_release(cache: *mut CacheHandle) {
    if !cache.is_null() {
        // SAFETY: one reference.
        unsafe { Arc::decrement_strong_count(cache.cast_const()) };
    }
}

/// # Safety
/// `cache` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_cache_count(cache: *const CacheHandle) -> usize {
    // SAFETY: live.
    unsafe { (*cache).0.len() }
}

/// # Safety
/// `cache` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_cache_clear(cache: *mut CacheHandle) {
    // SAFETY: live.
    unsafe { (*cache).0.clear() }
}

#[no_mangle]
pub extern "C" fn margen_load_recording_new() -> *mut RecordingHandle {
    Arc::into_raw(Arc::new(RecordingHandle(Recording::new()))).cast_mut()
}

/// # Safety
/// `recording` is null or live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_recording_retain(recording: *mut RecordingHandle) -> *mut RecordingHandle {
    if !recording.is_null() {
        // SAFETY: made by Arc::into_raw.
        unsafe { Arc::increment_strong_count(recording.cast_const()) };
    }
    recording
}

/// # Safety
/// `recording` is null or live; the caller gives up one reference.
#[no_mangle]
pub unsafe extern "C" fn margen_load_recording_release(recording: *mut RecordingHandle) {
    if !recording.is_null() {
        // SAFETY: one reference.
        unsafe { Arc::decrement_strong_count(recording.cast_const()) };
    }
}

/// # Safety
/// `recording` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_recording_count(recording: *const RecordingHandle) -> usize {
    // SAFETY: live.
    unsafe { (*recording).0.len() }
}

/// # Safety
/// `recording` is live; `destination` is null or holds `capacity` bytes.
#[no_mangle]
pub unsafe extern "C" fn margen_load_recording_save(recording: *const RecordingHandle, destination: *mut u8, capacity: usize) -> usize {
    // SAFETY: as the function's contract.
    unsafe { copy_out(&(*recording).0.to_bytes(), destination, capacity) }
}

/// # Safety
/// `bytes` points to `length` bytes (or `length` is 0); `result` is writable.
#[no_mangle]
pub unsafe extern "C" fn margen_load_recording_load(bytes: *const u8, length: usize, result: *mut *mut RecordingHandle) -> i32 {
    if result.is_null() {
        return margen_abi::set_last_error(margen_abi::ErrorCode::Type, "result is NULL");
    }
    // SAFETY: writable.
    unsafe { *result = ptr::null_mut() };
    let bytes = if length == 0 || bytes.is_null() { &[][..] } else { unsafe { core::slice::from_raw_parts(bytes, length) } };
    match Recording::from_bytes(bytes) {
        Ok(recording) => {
            // SAFETY: writable.
            unsafe { *result = Arc::into_raw(Arc::new(RecordingHandle(recording))).cast_mut() };
            0
        }
        Err(error) => margen_abi::set_last_error(margen_abi::ErrorCode::Data, &error.message),
    }
}

/// # Safety
/// `recording` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_load_recording_replay(recording: *mut RecordingHandle) -> *mut HookHandle {
    // SAFETY: live.
    let replay = unsafe { (*recording).0.replay() };
    hook_handle(Arc::new(replay))
}

// ---- The requests of a document --------------------------------------------------------------------------------

/// The C function a request's answer goes to; called exactly once, with a cancelled outcome when the request never
/// got an answer.
struct CDone {
    done: sys::margen_loader_done_fn,
    context: *mut c_void,
}

impl CDone {
    fn call(mut self, result: LoadResult) {
        if let Some(done) = self.done.take() {
            let outcome = outcome(result);
            // SAFETY: the function and context come from margen_loader_start; the outcome lives for the call.
            unsafe { done(self.context, &outcome) };
        }
    }
}

impl Drop for CDone {
    fn drop(&mut self) {
        if let Some(done) = self.done.take() {
            let outcome = outcome(Err(LoadError::new(ErrorKind::Cancelled, "the request was cancelled before it was answered")));
            // SAFETY: as in call().
            unsafe { done(self.context, &outcome) };
        }
    }
}

/// # Safety
/// `hook` is null or a live hook handle.
#[no_mangle]
pub unsafe extern "C" fn margen_loader_new(hook: *mut HookHandle) -> *mut LoaderHandle {
    let loader = if hook.is_null() { Loader::without_hook() } else { Loader::new(unsafe { hook_of(hook) }) };
    Box::into_raw(Box::new(LoaderHandle(loader)))
}

/// # Safety
/// `loader` is null or live, and not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn margen_loader_release(loader: *mut LoaderHandle) {
    if !loader.is_null() {
        // SAFETY: released once; the waiting requests' functions run as their closures drop.
        drop(unsafe { Box::from_raw(loader) });
    }
}

/// # Safety
/// `loader` and `request` are live; `done` and `context` stay valid until `done` is called.
#[no_mangle]
pub unsafe extern "C" fn margen_loader_start(loader: *mut LoaderHandle, request: *const RequestHandle, done: sys::margen_loader_done_fn, context: *mut c_void) -> u64 {
    // SAFETY: live.
    let (loader, request) = unsafe { (&(*loader).0, (*request).0.clone()) };
    let done = CDone { done, context };
    loader.start(request, move |result| done.call(result))
}

/// # Safety
/// `loader` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_loader_cancel(loader: *mut LoaderHandle, id: u64) -> bool {
    // SAFETY: live.
    unsafe { (*loader).0.cancel(id) }
}

/// # Safety
/// `loader` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_loader_poll(loader: *mut LoaderHandle) -> usize {
    // SAFETY: live.
    unsafe { (*loader).0.poll() }
}

/// # Safety
/// `loader` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_loader_pending(loader: *const LoaderHandle) -> usize {
    // SAFETY: live.
    unsafe { (*loader).0.pending() }
}

/// # Safety
/// `loader` is live.
#[no_mangle]
pub unsafe extern "C" fn margen_loader_wait(loader: *mut LoaderHandle, timeout_ms: u64) -> bool {
    // SAFETY: live.
    let loader = unsafe { &(*loader).0 };
    if timeout_ms == u64::MAX {
        loader.wait();
        true
    } else {
        loader.wait_for(Duration::from_millis(timeout_ms))
    }
}

/// The wake function and its context, called from whichever thread answers.
struct Wake {
    wake: unsafe extern "C" fn(*mut c_void),
    context: *mut c_void,
}

impl Wake {
    fn call(&self) {
        // SAFETY: as margen_loader_set_wake's contract.
        unsafe { (self.wake)(self.context) }
    }
}

// SAFETY: margen_loader_set_wake documents that wake(context) is called from any thread.
unsafe impl Send for Wake {}
// SAFETY: as above.
unsafe impl Sync for Wake {}

/// # Safety
/// `loader` is live; `wake(context)` may be called from any thread until it is replaced.
#[no_mangle]
pub unsafe extern "C" fn margen_loader_set_wake(loader: *mut LoaderHandle, wake: sys::margen_loader_wake_fn, context: *mut c_void) {
    // SAFETY: live.
    let loader = unsafe { &(*loader).0 };
    let wake = wake.map(|wake| Wake { wake, context });
    loader.signal().set_wake(wake.map(|wake| -> Box<dyn Fn() + Send + Sync> {
        Box::new(move || wake.call())
    }));
}
