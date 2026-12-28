//! The C functions of `include/margen/platform.h`, for the engine's C and C++ code. Each one forwards to the
//! Rust function of the same meaning in this crate; the header documents the contract of each.

use alloc::boxed::Box;
use alloc::vec::Vec;
use core::ffi::c_void;
use core::ptr::{self, NonNull};

use crate::files;
use crate::fonts::{self, FontData, FontFace};
use crate::sync::{RawCondvar, RawMutex};
use crate::tls::TlsKey;
use crate::{pages, random, stack, system, thread, time, tls, PageAccess, ThreadHandle};

/// `MARGEN_PLATFORM_TLS_INVALID`: the key returned when no slot could be created.
const TLS_INVALID: u32 = u32::MAX;
/// `MARGEN_PLATFORM_NO_TIMEOUT`: wait with no timeout.
const NO_TIMEOUT: u64 = u64::MAX;

#[no_mangle]
pub extern "C" fn margen_platform_monotonic_nanos() -> u64 {
    time::monotonic_nanos()
}

#[no_mangle]
pub extern "C" fn margen_platform_wall_nanos() -> i64 {
    time::wall_nanos()
}

#[no_mangle]
pub extern "C" fn margen_platform_idle(nanos: u64) {
    time::idle(nanos)
}

/// # Safety
/// `buffer` points to `length` writable bytes (or `length` is 0).
#[no_mangle]
pub unsafe extern "C" fn margen_platform_fill_random(buffer: *mut u8, length: usize) -> bool {
    if length == 0 {
        return true;
    }
    if buffer.is_null() {
        return false;
    }
    // SAFETY: the caller gives `length` writable bytes at `buffer`.
    let buffer = unsafe { core::slice::from_raw_parts_mut(buffer, length) };
    random::fill(buffer).is_ok()
}

#[no_mangle]
pub extern "C" fn margen_platform_page_size() -> usize {
    pages::size()
}

#[no_mangle]
pub extern "C" fn margen_platform_pages_allocate(size: usize, alignment: usize) -> *mut c_void {
    pages::allocate(size, alignment).map_or(ptr::null_mut(), |start| start.as_ptr().cast())
}

/// # Safety
/// As `pages::release`.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_pages_release(start: *mut c_void, size: usize, alignment: usize) {
    if let Some(start) = NonNull::new(start.cast::<u8>()) {
        // SAFETY: forwarded from the caller.
        unsafe { pages::release(start, size, alignment) }
    }
}

/// # Safety
/// As `pages::discard`.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_pages_discard(start: *mut c_void, size: usize) {
    if let Some(start) = NonNull::new(start.cast::<u8>()) {
        // SAFETY: forwarded from the caller.
        unsafe { pages::discard(start, size) }
    }
}

/// # Safety
/// As `pages::protect`.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_pages_protect(start: *mut c_void, size: usize, readable: bool, writable: bool) -> bool {
    let access = match (readable, writable) {
        (_, true) => PageAccess::ReadWrite,
        (true, false) => PageAccess::Read,
        (false, false) => PageAccess::None,
    };
    match NonNull::new(start.cast::<u8>()) {
        // SAFETY: forwarded from the caller.
        Some(start) => unsafe { pages::protect(start, size, access) },
        None => false,
    }
}

/// # Safety
/// `origin` and `limit` are valid for writes.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_current_stack(origin: *mut *mut c_void, limit: *mut *mut c_void) {
    let range = stack::current();
    // SAFETY: the caller gives two writable pointers.
    unsafe {
        *origin = range.origin as *mut c_void;
        *limit = range.limit as *mut c_void;
    }
}

#[no_mangle]
pub extern "C" fn margen_platform_threads_available() -> bool {
    thread::available()
}

/// A C thread entry and its argument, sent to the new thread.
struct CEntry {
    entry: extern "C" fn(*mut c_void),
    argument: *mut c_void,
}

// SAFETY: the C caller hands the argument over to the new thread; what it points to is the caller's to make safe.
unsafe impl Send for CEntry {}

impl CEntry {
    // Called as a method so that the closure captures the whole value (which is Send), not its raw-pointer field.
    fn run(self) {
        (self.entry)(self.argument)
    }
}

/// # Safety
/// `handle` is valid for writes.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_thread_spawn(
    entry: extern "C" fn(*mut c_void),
    argument: *mut c_void,
    stack_size: usize,
    handle: *mut u64,
) -> bool {
    let start = CEntry { entry, argument };
    match thread::spawn(stack_size, Box::new(move || start.run())) {
        Ok(ThreadHandle(value)) => {
            // SAFETY: the caller gives a writable pointer.
            unsafe { *handle = value };
            true
        }
        Err(_) => false,
    }
}

#[no_mangle]
pub extern "C" fn margen_platform_thread_join(handle: u64) -> bool {
    thread::join(ThreadHandle(handle)).is_ok()
}

#[no_mangle]
pub extern "C" fn margen_platform_thread_detach(handle: u64) {
    thread::detach(ThreadHandle(handle))
}

#[no_mangle]
pub extern "C" fn margen_platform_thread_current_id() -> u64 {
    thread::current_id()
}

#[no_mangle]
pub extern "C" fn margen_platform_thread_yield() {
    thread::yield_now()
}

#[no_mangle]
pub extern "C" fn margen_platform_tls_create(destructor: Option<unsafe extern "C" fn(*mut c_void)>) -> u32 {
    tls::create(destructor).map_or(TLS_INVALID, |TlsKey(key)| key)
}

/// # Safety
/// Nothing uses the key afterwards.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_tls_delete(key: u32) {
    // SAFETY: forwarded from the caller.
    unsafe { tls::delete(TlsKey(key)) }
}

#[no_mangle]
pub extern "C" fn margen_platform_tls_get(key: u32) -> *mut c_void {
    tls::get(TlsKey(key))
}

#[no_mangle]
pub extern "C" fn margen_platform_tls_set(key: u32, value: *mut c_void) {
    tls::set(TlsKey(key), value)
}

/// `MargenMutex` in C.
pub struct MargenMutex(Box<dyn RawMutex>);
/// `MargenCondvar` in C.
pub struct MargenCondvar(Box<dyn RawCondvar>);

#[no_mangle]
pub extern "C" fn margen_platform_mutex_new() -> *mut MargenMutex {
    Box::into_raw(Box::new(MargenMutex(crate::sync::new_raw_mutex())))
}

/// # Safety
/// `mutex` came from `margen_platform_mutex_new`, is not locked and is not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_mutex_free(mutex: *mut MargenMutex) {
    if !mutex.is_null() {
        // SAFETY: as above.
        drop(unsafe { Box::from_raw(mutex) })
    }
}

/// # Safety
/// `mutex` came from `margen_platform_mutex_new`.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_mutex_lock(mutex: *mut MargenMutex) {
    // SAFETY: as above.
    unsafe { (*mutex).0.lock() }
}

/// # Safety
/// `mutex` came from `margen_platform_mutex_new`.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_mutex_try_lock(mutex: *mut MargenMutex) -> bool {
    // SAFETY: as above.
    unsafe { (*mutex).0.try_lock() }
}

/// # Safety
/// `mutex` came from `margen_platform_mutex_new` and the calling thread holds it.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_mutex_unlock(mutex: *mut MargenMutex) {
    // SAFETY: as above.
    unsafe { (*mutex).0.unlock() }
}

#[no_mangle]
pub extern "C" fn margen_platform_condvar_new() -> *mut MargenCondvar {
    Box::into_raw(Box::new(MargenCondvar(crate::sync::new_raw_condvar())))
}

/// # Safety
/// `condvar` came from `margen_platform_condvar_new`, nothing waits on it and it is not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_condvar_free(condvar: *mut MargenCondvar) {
    if !condvar.is_null() {
        // SAFETY: as above.
        drop(unsafe { Box::from_raw(condvar) })
    }
}

/// # Safety
/// Both came from their `_new` functions and the calling thread holds `mutex`.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_condvar_wait(
    condvar: *mut MargenCondvar,
    mutex: *mut MargenMutex,
    timeout_nanos: u64,
) -> bool {
    let timeout = (timeout_nanos != NO_TIMEOUT).then_some(timeout_nanos);
    // SAFETY: as above.
    unsafe { (*condvar).0.wait(&*(*mutex).0, timeout) }
}

/// # Safety
/// `condvar` came from `margen_platform_condvar_new`.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_condvar_notify_one(condvar: *mut MargenCondvar) {
    // SAFETY: as above.
    unsafe { (*condvar).0.notify_one() }
}

/// # Safety
/// `condvar` came from `margen_platform_condvar_new`.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_condvar_notify_all(condvar: *mut MargenCondvar) {
    // SAFETY: as above.
    unsafe { (*condvar).0.notify_all() }
}

/// `MargenFontList` in C: a snapshot of the installed faces.
pub struct MargenFontList(Vec<FontFace>);
/// `MargenFontData` in C: the bytes of one font file.
pub struct MargenFontData(FontData);

/// `MargenFontFace` in C.
#[repr(C)]
pub struct MargenFontFace {
    family: *const u8,
    family_length: usize,
    weight: u16,
    stretch: u16,
    style: u8,
    index: u32,
}

#[no_mangle]
pub extern "C" fn margen_platform_fonts_list() -> *mut MargenFontList {
    Box::into_raw(Box::new(MargenFontList(fonts::faces())))
}

/// # Safety
/// `list` came from `margen_platform_fonts_list`.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_font_list_length(list: *const MargenFontList) -> usize {
    // SAFETY: as above.
    unsafe { (*list).0.len() }
}

/// # Safety
/// `list` came from `margen_platform_fonts_list` and `face` is valid for writes.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_font_list_face(list: *const MargenFontList, index: usize, face: *mut MargenFontFace) -> bool {
    // SAFETY: as above.
    let Some(entry) = (unsafe { &(*list).0 }).get(index) else { return false };
    // SAFETY: as above.
    unsafe {
        *face = MargenFontFace {
            family: entry.family.as_ptr(),
            family_length: entry.family.len(),
            weight: entry.weight,
            stretch: entry.stretch,
            style: entry.style as u8,
            index: entry.index,
        };
    }
    true
}

/// # Safety
/// `list` came from `margen_platform_fonts_list`; `bytes` and `length` are valid for writes.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_font_list_load(
    list: *const MargenFontList,
    index: usize,
    bytes: *mut *const u8,
    length: *mut usize,
) -> *mut MargenFontData {
    // SAFETY: as above.
    let Some(face) = (unsafe { &(*list).0 }).get(index) else { return ptr::null_mut() };
    let Some(data) = fonts::load(face) else { return ptr::null_mut() };
    let data = Box::new(MargenFontData(data));
    // SAFETY: as above.
    unsafe {
        *bytes = data.0.bytes().as_ptr();
        *length = data.0.bytes().len();
    }
    Box::into_raw(data)
}

/// # Safety
/// `data` came from `margen_platform_font_list_load` and is not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_font_data_free(data: *mut MargenFontData) {
    if !data.is_null() {
        // SAFETY: as above.
        drop(unsafe { Box::from_raw(data) })
    }
}

/// # Safety
/// `list` came from `margen_platform_fonts_list` and is not used afterwards (the faces' family names with it).
#[no_mangle]
pub unsafe extern "C" fn margen_platform_font_list_free(list: *mut MargenFontList) {
    if !list.is_null() {
        // SAFETY: as above.
        drop(unsafe { Box::from_raw(list) })
    }
}

/// `MargenFileInfo` in C.
#[repr(C)]
pub struct MargenFileInfo {
    size: u64,
    modified_nanos: i64,
    id: u64,
    volume: u64,
    kind: u8,
    has_modified_nanos: bool,
    has_id: bool,
    has_volume: bool,
}

/// The path a C caller gives, or `None` if it is not UTF-8 (no such file then).
///
/// # Safety
/// `path` points to `length` readable bytes, unless `length` is 0.
unsafe fn path_argument<'a>(path: *const u8, length: usize) -> Option<&'a str> {
    if length == 0 {
        return None;
    }
    // SAFETY: as above.
    core::str::from_utf8(unsafe { core::slice::from_raw_parts(path, length) }).ok()
}

/// # Safety
/// `path` points to `path_length` readable bytes and `info` is valid for writes.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_file_info(
    path: *const u8,
    path_length: usize,
    follow_links: bool,
    info: *mut MargenFileInfo,
) -> bool {
    // SAFETY: as above.
    let Some(found) = (unsafe { path_argument(path, path_length) }).and_then(|path| files::info(path, follow_links)) else {
        return false;
    };
    // SAFETY: as above.
    unsafe {
        *info = MargenFileInfo {
            size: found.size,
            modified_nanos: found.modified_nanos.unwrap_or(0),
            id: found.id.unwrap_or(0),
            volume: found.volume.unwrap_or(0),
            kind: found.kind as u8,
            has_modified_nanos: found.modified_nanos.is_some(),
            has_id: found.id.is_some(),
            has_volume: found.volume.is_some(),
        };
    }
    true
}

/// # Safety
/// `path` points to `path_length` readable bytes; `receive` may be called with `context`.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_file_read(
    path: *const u8,
    path_length: usize,
    receive: extern "C" fn(*mut c_void, *const u8, usize),
    context: *mut c_void,
) -> bool {
    // SAFETY: as above.
    let Some(bytes) = (unsafe { path_argument(path, path_length) }).and_then(files::read) else { return false };
    receive(context, bytes.as_ptr(), bytes.len());
    true
}

/// # Safety
/// `path` points to `path_length` readable bytes.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_file_remove(path: *const u8, path_length: usize) -> bool {
    // SAFETY: as above.
    unsafe { path_argument(path, path_length) }.is_some_and(files::remove)
}

/// # Safety
/// `path` points to `path_length` readable bytes; `receive` may be called with `context`.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_directory_list(
    path: *const u8,
    path_length: usize,
    receive: extern "C" fn(*mut c_void, *const u8, usize, u8),
    context: *mut c_void,
) -> bool {
    // SAFETY: as above.
    let Some(entries) = (unsafe { path_argument(path, path_length) }).and_then(files::list) else { return false };
    for entry in &entries {
        receive(context, entry.name.as_ptr(), entry.name.len(), entry.kind as u8);
    }
    true
}

/// # Safety
/// `daylight_saving` is valid for writes.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_local_time_offset(unix_seconds: i64, daylight_saving: *mut bool) -> i32 {
    let offset = system::local_time_offset(unix_seconds);
    // SAFETY: as above.
    unsafe { *daylight_saving = offset.daylight_saving };
    offset.seconds
}

/// # Safety
/// `total` and `used_by_process` are valid for writes.
#[no_mangle]
pub unsafe extern "C" fn margen_platform_memory_status(total: *mut u64, used_by_process: *mut u64) -> bool {
    let Some(status) = system::memory_status() else { return false };
    // SAFETY: as above.
    unsafe {
        *total = status.total;
        *used_by_process = status.used_by_process;
    }
    true
}

#[no_mangle]
pub extern "C" fn margen_platform_processor_count() -> usize {
    system::processor_count()
}

#[no_mangle]
pub extern "C" fn margen_platform_process_id() -> u32 {
    system::process_id()
}
