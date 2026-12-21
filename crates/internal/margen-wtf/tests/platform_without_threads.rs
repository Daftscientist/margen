//! With a platform host that has no threads, the engine runs on the program's one thread.
//!
//! The test installs a host that forwards everything to margen-host-std except threads, which it does not offer,
//! before anything uses the default host. WTF's locks, conditions and thread-local storage then come from
//! margen-platform's single-threaded fallbacks, the engine thread is the calling thread, and the run loop, its
//! dispatched functions and its timers work as before. The host is process-wide, so every check runs in this one
//! test.

use std::cell::Cell;
use std::ptr::NonNull;
use std::rc::Rc;
use std::sync::atomic::{AtomicBool, Ordering};
use std::thread;
use std::time::{Duration, Instant};

use margen_platform::{Fonts, PageAccess, Platform, StackRange, Unavailable};
use margen_wtf::{engine, HostLoop, Timer};

/// margen-host-std without its threads.
struct NoThreads;

static HOST: NoThreads = NoThreads;

fn std_host() -> &'static dyn Platform {
    &margen_host_std::HOST
}

impl Platform for NoThreads {
    fn monotonic_nanos(&self) -> u64 {
        std_host().monotonic_nanos()
    }
    fn wall_nanos(&self) -> i64 {
        std_host().wall_nanos()
    }
    fn fill_random(&self, buffer: &mut [u8]) -> Result<(), Unavailable> {
        std_host().fill_random(buffer)
    }
    fn page_size(&self) -> usize {
        std_host().page_size()
    }
    fn allocate_pages(&self, size: usize, alignment: usize) -> Option<NonNull<u8>> {
        std_host().allocate_pages(size, alignment)
    }
    unsafe fn release_pages(&self, start: NonNull<u8>, size: usize, alignment: usize) {
        // SAFETY: forwarded unchanged; the caller keeps the contract.
        unsafe { std_host().release_pages(start, size, alignment) }
    }
    unsafe fn discard_pages(&self, start: NonNull<u8>, size: usize) {
        // SAFETY: as above.
        unsafe { std_host().discard_pages(start, size) }
    }
    unsafe fn protect_pages(&self, start: NonNull<u8>, size: usize, access: PageAccess) -> bool {
        // SAFETY: as above.
        unsafe { std_host().protect_pages(start, size, access) }
    }
    fn current_stack(&self) -> Option<StackRange> {
        std_host().current_stack()
    }
    fn idle(&self, nanos: u64) {
        std_host().idle(nanos)
    }
    fn fonts(&self) -> Option<&dyn Fonts> {
        std_host().fonts()
    }
}

#[test]
fn the_engine_runs_on_the_one_thread() {
    margen_platform::install(&HOST).expect("a default host that is still unused can be replaced");
    assert!(!margen_platform::thread::available());

    // The first job makes this thread the engine thread, and WebKit's main thread; jobs run here, directly.
    let here = thread::current().id();
    assert!(engine::run(engine::is_engine_thread));
    assert!(engine::is_engine_thread());
    assert_eq!(engine::run(|| thread::current().id()), here);
    assert_eq!(margen_platform::thread::current_id(), margen_platform::thread::SINGLE_THREAD_ID);

    // A panic in a job reaches the caller, and the engine keeps working.
    let caught = std::panic::catch_unwind(|| engine::run(|| panic!("a job that fails")));
    assert!(caught.is_err());
    assert_eq!(engine::run(|| 6 * 7), 42);

    // The run loop: a dispatched function and a timer run in the passes the program drives.
    let host = HostLoop::attach().expect("this thread is WebKit's main thread");
    static DISPATCHED: AtomicBool = AtomicBool::new(false);
    host.dispatcher().dispatch(|| DISPATCHED.store(true, Ordering::SeqCst));
    let fired = Rc::new(Cell::new(0));
    let timer = Timer::new(&host, {
        let fired = fired.clone();
        move || fired.set(fired.get() + 1)
    });
    timer.start_one_shot(Duration::from_millis(1));
    assert!(timer.is_active());

    let deadline = Instant::now() + Duration::from_secs(10);
    while fired.get() == 0 && Instant::now() < deadline {
        let now = Instant::now();
        let next = host.run_pending(now);
        // Wait as the host would, on the platform: with no threads, its idle call is the only way to wait.
        if let Some(next) = next {
            margen_platform::time::idle(next.saturating_duration_since(Instant::now()).as_nanos() as u64);
        }
    }
    assert!(DISPATCHED.load(Ordering::SeqCst), "the dispatched function ran during a pass");
    assert_eq!(fired.get(), 1, "the timer fired once");
    assert!(!timer.is_active());
}
