//! The interface on a host with no threads: the single-threaded engine's locks, waits and thread-local slots, and
//! the C functions of include/margen/platform.h, which forward to the same code.
//!
//! The host here is the smallest that works: a clock moved by `idle`, a counter for random bytes, the global
//! allocator for pages. One test function, because the host is installed once per process.

use std::ffi::c_void;
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::ptr::{self, NonNull};
use std::sync::atomic::{AtomicU64, Ordering};

use margen_platform::sync::{Condvar, Mutex};
use margen_platform::{pages, random, stack, thread, time, tls, Platform, SpawnError, StackRange, Unavailable};

struct OneThread {
    clock: AtomicU64,
}

impl Platform for OneThread {
    fn monotonic_nanos(&self) -> u64 {
        self.clock.load(Ordering::SeqCst)
    }
    fn wall_nanos(&self) -> i64 {
        1_000_000_000 + self.clock.load(Ordering::SeqCst) as i64
    }
    fn fill_random(&self, buffer: &mut [u8]) -> Result<(), Unavailable> {
        buffer.iter_mut().enumerate().for_each(|(i, byte)| *byte = i as u8 + 1);
        Ok(())
    }
    fn page_size(&self) -> usize {
        4096
    }
    fn allocate_pages(&self, size: usize, alignment: usize) -> Option<NonNull<u8>> {
        let layout = std::alloc::Layout::from_size_align(size, alignment).ok()?;
        NonNull::new(unsafe { std::alloc::alloc_zeroed(layout) })
    }
    unsafe fn release_pages(&self, start: NonNull<u8>, size: usize, alignment: usize) {
        unsafe { std::alloc::dealloc(start.as_ptr(), std::alloc::Layout::from_size_align(size, alignment).unwrap()) }
    }
    unsafe fn discard_pages(&self, start: NonNull<u8>, size: usize) {
        unsafe { start.as_ptr().write_bytes(0, size) }
    }
    fn current_stack(&self) -> Option<StackRange> {
        None
    }
    fn idle(&self, nanos: u64) {
        self.clock.fetch_add(nanos, Ordering::SeqCst);
    }
}

static HOST: OneThread = OneThread { clock: AtomicU64::new(0) };

extern "C" {
    fn margen_platform_threads_available() -> bool;
    fn margen_platform_thread_current_id() -> u64;
    fn margen_platform_thread_spawn(entry: extern "C" fn(*mut c_void), argument: *mut c_void, stack: usize, handle: *mut u64) -> bool;
    fn margen_platform_mutex_new() -> *mut c_void;
    fn margen_platform_mutex_lock(mutex: *mut c_void);
    fn margen_platform_mutex_try_lock(mutex: *mut c_void) -> bool;
    fn margen_platform_mutex_unlock(mutex: *mut c_void);
    fn margen_platform_mutex_free(mutex: *mut c_void);
    fn margen_platform_condvar_new() -> *mut c_void;
    fn margen_platform_condvar_wait(condvar: *mut c_void, mutex: *mut c_void, timeout: u64) -> bool;
    fn margen_platform_condvar_free(condvar: *mut c_void);
    fn margen_platform_tls_create(destructor: Option<unsafe extern "C" fn(*mut c_void)>) -> u32;
    fn margen_platform_tls_get(key: u32) -> *mut c_void;
    fn margen_platform_tls_set(key: u32, value: *mut c_void);
    fn margen_platform_fill_random(buffer: *mut u8, length: usize) -> bool;
    fn margen_platform_page_size() -> usize;
    fn margen_platform_pages_allocate(size: usize, alignment: usize) -> *mut c_void;
    fn margen_platform_pages_release(start: *mut c_void, size: usize, alignment: usize);
    fn margen_platform_pages_protect(start: *mut c_void, size: usize, readable: bool, writable: bool) -> bool;
    fn margen_platform_current_stack(origin: *mut *mut c_void, limit: *mut *mut c_void);
    fn margen_platform_monotonic_nanos() -> u64;
    fn margen_platform_fonts_list() -> *mut c_void;
    fn margen_platform_font_list_length(list: *const c_void) -> usize;
    fn margen_platform_font_list_free(list: *mut c_void);
}

extern "C" fn never_runs(_: *mut c_void) {
    unreachable!("a single-threaded host starts no thread");
}

#[test]
fn single_threaded_host() {
    margen_platform::install(&HOST).unwrap();
    assert!(margen_platform::install(&HOST).is_err(), "a host is installed once");

    // Threads: none.
    assert!(!thread::available());
    assert_eq!(thread::current_id(), thread::SINGLE_THREAD_ID);
    assert_eq!(thread::spawn(0, Box::new(|| {})).unwrap_err(), SpawnError::Unsupported);

    // A lock: taken, refused while held, freed; taking it again while held stops the program.
    let mutex = Mutex::new(5);
    {
        let mut guard = mutex.lock();
        *guard += 1;
        assert!(mutex.try_lock().is_none());
        let again = catch_unwind(AssertUnwindSafe(|| drop(mutex.lock())));
        assert!(again.is_err(), "waiting on itself must stop, not hang");
    }
    // The panic above happened before the second lock was taken, so the first guard's drop freed the lock.
    assert_eq!(*mutex.lock(), 6);

    // A timed wait lets the time pass through the host's idle; an untimed one would never end.
    let condvar = Condvar::new();
    let before = time::monotonic_nanos();
    let (guard, notified) = condvar.wait_timeout(mutex.lock(), 250);
    assert!(!notified);
    assert_eq!(time::monotonic_nanos(), before + 250);
    let forever = catch_unwind(AssertUnwindSafe(|| drop(condvar.wait(guard))));
    assert!(forever.is_err());

    // Thread-local slots: one table.
    let key = tls::create(None).unwrap();
    assert!(tls::get(key).is_null());
    let mut value = 7u32;
    tls::set(key, (&raw mut value).cast());
    assert_eq!(tls::get(key), (&raw mut value).cast());
    unsafe { tls::delete(key) };

    // Random bytes, pages, stack.
    let mut bytes = [0u8; 4];
    random::fill(&mut bytes).unwrap();
    assert_eq!(bytes, [1, 2, 3, 4]);
    assert_eq!(pages::size(), 4096);
    let block = pages::allocate(5000, 16384).unwrap();
    assert_eq!(block.as_ptr() as usize % 16384, 0);
    unsafe {
        assert!(std::slice::from_raw_parts(block.as_ptr(), 8192).iter().all(|&b| b == 0));
        block.as_ptr().write_bytes(0xAB, 8192);
        pages::discard(block, 8192);
        assert!(std::slice::from_raw_parts(block.as_ptr(), 8192).iter().all(|&b| b == 0));
        pages::release(block, 5000, 16384);
    }
    let here = 0u8;
    let range = stack::current();
    assert_eq!(range.size(), stack::ASSUMED_STACK_SIZE);
    assert!(range.origin < &raw const here as usize, "the assumed range starts below the caller");

    // Fonts: none.
    assert!(margen_platform::fonts::faces().is_empty());

    // The C functions, as WTF calls them.
    unsafe {
        assert!(!margen_platform_threads_available());
        assert_eq!(margen_platform_thread_current_id(), 1);
        let mut handle = 0;
        assert!(!margen_platform_thread_spawn(never_runs, ptr::null_mut(), 0, &mut handle));

        let mutex = margen_platform_mutex_new();
        margen_platform_mutex_lock(mutex);
        assert!(!margen_platform_mutex_try_lock(mutex));
        let condvar = margen_platform_condvar_new();
        let before = margen_platform_monotonic_nanos();
        assert!(!margen_platform_condvar_wait(condvar, mutex, 1_000));
        assert_eq!(margen_platform_monotonic_nanos(), before + 1_000);
        margen_platform_mutex_unlock(mutex);
        assert!(margen_platform_mutex_try_lock(mutex));
        margen_platform_mutex_unlock(mutex);
        margen_platform_condvar_free(condvar);
        margen_platform_mutex_free(mutex);

        let key = margen_platform_tls_create(None);
        assert_ne!(key, u32::MAX);
        margen_platform_tls_set(key, 0x10 as *mut c_void);
        assert_eq!(margen_platform_tls_get(key) as usize, 0x10);

        let mut bytes = [0u8; 3];
        assert!(margen_platform_fill_random(bytes.as_mut_ptr(), bytes.len()));
        assert_eq!(bytes, [1, 2, 3]);
        assert!(margen_platform_fill_random(ptr::null_mut(), 0));

        assert_eq!(margen_platform_page_size(), 4096);
        let start = margen_platform_pages_allocate(1, 1);
        assert!(!start.is_null());
        assert_eq!(start as usize % 4096, 0);
        assert!(!margen_platform_pages_protect(start, 4096, false, false), "this host has no memory protection");
        margen_platform_pages_release(start, 1, 1);

        let (mut origin, mut limit) = (ptr::null_mut(), ptr::null_mut());
        margen_platform_current_stack(&mut origin, &mut limit);
        assert_eq!(origin as usize - limit as usize, stack::ASSUMED_STACK_SIZE);

        let fonts = margen_platform_fonts_list();
        assert_eq!(margen_platform_font_list_length(fonts), 0);
        margen_platform_font_list_free(fonts);
    }
}
