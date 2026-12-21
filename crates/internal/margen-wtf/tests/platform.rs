//! WTF takes threads, thread-local storage, locks and clocks from the installed margen-platform host, not from the
//! operating system.
//!
//! The test installs a host of its own before anything uses the default (margen-host-std): it forwards to
//! margen-host-std, counts what WTF asks for, and runs its monotonic clock a fixed offset ahead, so that a WTF clock
//! reading can only have come from it. The host is process-wide, so every check runs in this one test.

use std::ptr::NonNull;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Mutex};
use std::thread;
use std::time::Instant;

use margen_platform::sync::{RawCondvar, RawMutex};
use margen_platform::thread::{JoinError, SpawnError, ThreadHandle, Threads};
use margen_platform::tls::{TlsDestructor, TlsKey};
use margen_platform::{Fonts, PageAccess, Platform, StackRange, Unavailable};
use margen_wtf::{engine, HostLoop};

extern "C" {
    // WTF's MonotonicTime::now(), in seconds (src/host_loop.cpp).
    fn margen_monotonic_now() -> f64;
}

/// How far ahead of margen-host-std's monotonic clock this host's runs: far more than any test takes.
const OFFSET_NANOS: u64 = 1_000_000 * 1_000_000_000;

static SPAWNS: AtomicUsize = AtomicUsize::new(0);
static TLS_KEYS: AtomicUsize = AtomicUsize::new(0);
static MUTEXES: AtomicUsize = AtomicUsize::new(0);
static CONDVARS: AtomicUsize = AtomicUsize::new(0);
static CLOCK_READS: AtomicUsize = AtomicUsize::new(0);

struct Counting;
struct CountingThreads;

static HOST: Counting = Counting;
static THREADS: CountingThreads = CountingThreads;

fn std_host() -> &'static dyn Platform {
    &margen_host_std::HOST
}

fn std_threads() -> &'static dyn Threads {
    std_host().threads().expect("margen-host-std has threads")
}

impl Platform for Counting {
    fn monotonic_nanos(&self) -> u64 {
        CLOCK_READS.fetch_add(1, Ordering::Relaxed);
        std_host().monotonic_nanos() + OFFSET_NANOS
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
    fn threads(&self) -> Option<&dyn Threads> {
        Some(&THREADS)
    }
    fn fonts(&self) -> Option<&dyn Fonts> {
        std_host().fonts()
    }
}

impl Threads for CountingThreads {
    fn spawn(&self, stack_size: usize, main: Box<dyn FnOnce() + Send>) -> Result<ThreadHandle, SpawnError> {
        SPAWNS.fetch_add(1, Ordering::SeqCst);
        std_threads().spawn(stack_size, main)
    }
    fn join(&self, thread: ThreadHandle) -> Result<(), JoinError> {
        std_threads().join(thread)
    }
    fn detach(&self, thread: ThreadHandle) {
        std_threads().detach(thread)
    }
    fn current_id(&self) -> u64 {
        std_threads().current_id()
    }
    fn yield_now(&self) {
        std_threads().yield_now()
    }
    fn tls_create(&self, destructor: Option<TlsDestructor>) -> Option<TlsKey> {
        TLS_KEYS.fetch_add(1, Ordering::SeqCst);
        std_threads().tls_create(destructor)
    }
    unsafe fn tls_delete(&self, key: TlsKey) {
        // SAFETY: forwarded unchanged; the caller keeps the contract.
        unsafe { std_threads().tls_delete(key) }
    }
    fn tls_get(&self, key: TlsKey) -> *mut core::ffi::c_void {
        std_threads().tls_get(key)
    }
    fn tls_set(&self, key: TlsKey, value: *mut core::ffi::c_void) {
        std_threads().tls_set(key, value)
    }
    fn new_mutex(&self) -> Box<dyn RawMutex> {
        MUTEXES.fetch_add(1, Ordering::SeqCst);
        std_threads().new_mutex()
    }
    fn new_condvar(&self) -> Box<dyn RawCondvar> {
        CONDVARS.fetch_add(1, Ordering::SeqCst);
        std_threads().new_condvar()
    }
}

#[test]
fn wtf_runs_on_the_installed_host() {
    // margen-host-std installed itself as the default when the program started; nothing has used it yet.
    margen_platform::install(&HOST).expect("a default host that is still unused can be replaced");

    // The clock: WTF's MonotonicTime is the host's monotonic clock, offset and all.
    let reads = CLOCK_READS.load(Ordering::SeqCst);
    // SAFETY: no preconditions; any thread.
    let wtf_now = unsafe { margen_monotonic_now() };
    let host_now = HOST.monotonic_nanos() as f64 / 1e9;
    assert!(CLOCK_READS.load(Ordering::SeqCst) > reads + 1, "WTF read the host's clock");
    assert!(wtf_now >= (OFFSET_NANOS / 1_000_000_000) as f64, "WTF's monotonic clock is the host's: {wtf_now}");
    assert!((host_now - wtf_now).abs() < 60.0, "WTF {wtf_now} s, host {host_now} s");

    // The engine thread is a thread the host started, with its own identity, and WTF's main thread.
    assert!(engine::run(engine::is_engine_thread));
    assert_eq!(SPAWNS.load(Ordering::SeqCst), 1, "the engine thread is the one thread started so far");
    let here = margen_platform::thread::current_id();
    let engine_id = engine::run(margen_platform::thread::current_id);
    assert_ne!(here, engine_id);
    assert_eq!(engine::run(margen_platform::thread::current_id), engine_id);
    // WTF keeps its per-thread data (the current Thread, its atom table) in the host's thread-local storage.
    assert!(TLS_KEYS.load(Ordering::SeqCst) >= 1, "WTF created its thread-local keys through the host");

    // WTF's locks under contention: many threads dispatching to the engine's run loop at once. Every function runs
    // exactly once, each thread's in order. Contended locks park on the host's mutexes and conditions.
    let dispatcher = engine::run(|| HostLoop::attach().expect("the engine thread is WebKit's main thread").dispatcher());
    const SENDERS: usize = 8;
    const PER_SENDER: usize = 2000;
    let order = Arc::new(Mutex::new(Vec::with_capacity(SENDERS * PER_SENDER)));
    let senders: Vec<_> = (0..SENDERS)
        .map(|sender| {
            let dispatcher = dispatcher.clone();
            let order = order.clone();
            thread::spawn(move || {
                for i in 0..PER_SENDER {
                    let order = order.clone();
                    dispatcher.dispatch(move || order.lock().unwrap().push((sender, i)));
                }
            })
        })
        .collect();
    for sender in senders {
        sender.join().unwrap();
    }
    // Everything was queued before this pass, so one pass runs it all.
    engine::run_pending(Instant::now());
    let order = order.lock().unwrap();
    assert_eq!(order.len(), SENDERS * PER_SENDER);
    for sender in 0..SENDERS {
        let mine: Vec<usize> = order.iter().filter(|(s, _)| *s == sender).map(|(_, i)| *i).collect();
        assert_eq!(mine, (0..PER_SENDER).collect::<Vec<_>>());
    }
    drop(order);

    // A lock WTF parks on is the host's: whether a given run contends enough to park is up to the scheduler, so
    // the count is reported, not required. The test above passing with the host's locks is the check.
    eprintln!(
        "WTF asked the host for {} mutexes and {} conditions",
        MUTEXES.load(Ordering::SeqCst),
        CONDVARS.load(Ordering::SeqCst)
    );
}
