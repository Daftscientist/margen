//! The engine thread: the one thread of the process on which WebKit's code runs.
//!
//! WebKit's engine belongs to one thread, its main thread. Atom strings, and with them every element, attribute and
//! font family name, live in a table of the thread that created them; the name tables (`HTMLNames`, `SVGNames`, ...)
//! are built once, on one thread; documents, nodes and most engine objects count their references without
//! synchronisation. So every Margen crate whose native code touches any of that runs it here: [`run`] sends a job to
//! the engine thread and waits for its result. Calls from any thread are serialised onto it, so a program may use
//! the Rust APIs of several crates (parse CSS, build a DOM, shape text) from any of its threads and they all see the
//! same atoms, the same name tables and the same documents.
//!
//! The thread is started on first use. Before its first job it becomes WebKit's main thread (`WTF::initializeMainThread`)
//! and builds the common atom strings. Anything else a crate needs once before its native code can run (the name
//! tables, registering a DOM layer) is an [`Initializer`]: a static the crate declares and runs its jobs through,
//! which runs once, on the engine thread, before the first of them.
//!
//! ```
//! use margen_wtf::engine::{self, Initializer};
//!
//! fn build_tables() { /* one-time native set-up, run on the engine thread */ }
//! static TABLES: Initializer = Initializer::new("example tables", build_tables);
//!
//! // Runs on the engine thread, after `build_tables` has run there once.
//! let answer = TABLES.run(|| 6 * 7);
//! assert_eq!(answer, 42);
//! assert!(!engine::is_engine_thread());
//! assert!(engine::run(engine::is_engine_thread));
//! ```
//!
//! # The run loop
//!
//! The engine thread does nothing but run jobs; it has no event loop of its own and never runs WebKit's timers or
//! dispatched functions by itself. The host drives WebKit's run loop ([`HostLoop`](crate::HostLoop)) as before, on
//! this thread: [`run_pending`] runs one pass there and says when to call it next, and a waker set with
//! [`HostLoop::set_waker`](crate::HostLoop::set_waker) (inside a job) tells the host when to call it earlier.
//!
//! ```
//! use std::time::Instant;
//! use margen_wtf::{engine, HostLoop};
//!
//! engine::run(|| HostLoop::attach().expect("the engine thread is WebKit's main thread").set_waker(|| { /* wake the host */ }));
//! let next = engine::run_pending(Instant::now());
//! # let _ = next;
//! ```
//!
//! Because the engine thread is WebKit's main thread, no other thread can be: calling
//! [`HostLoop::attach`](crate::HostLoop::attach) on a thread of the host's own, before the engine thread starts,
//! takes the role first; the engine thread then stops, and every [`run`] fails with a message saying so. Attach the
//! loop inside a job instead, as above.
//!
//! # While the engine thread waits for another thread
//!
//! The engine thread can be in the middle of a job that is waiting for another thread: the C library runs a callback
//! on the thread whose call caused it, and waits there (margen-abi, "Threads"). A job that the waiting thread then asks
//! for cannot go through the queue, which nobody is reading. The library that does the waiting says how to reach the
//! engine thread instead ([`set_waiting_route`]), and [`run`] takes that way first.
//!
//! # The platform
//!
//! The engine thread is started through margen-platform, like every thread WTF starts, so the platform host knows its
//! stack, and the engine's queue and locks are the host's too: this module uses no `std`. With the default feature
//! `std-host`, margen-host-std is that host.
//!
//! A host may have no threads (margen_platform::Platform::threads): the program then has one thread, and that thread
//! is the engine thread. The first [`run`] makes it WebKit's main thread, and every job runs where it is called,
//! directly; a panic in a job goes straight to the caller. Such a host promises that the engine is used from that
//! one thread only.
//!
//! # A thread of the program's own
//!
//! A program that calls the engine's C functions from its own thread (a language binding: Python, Bun, C) cannot
//! afford a hop to another thread on every call. [`adopt`] makes the calling thread the engine thread instead of
//! starting one: every job asked for on it runs there directly, the initializers included. Only that thread may then
//! use the engine; a [`run`] from any other thread fails with a message that says so.

use alloc::boxed::Box;
use alloc::collections::VecDeque;
use alloc::sync::Arc;
use core::ffi::c_void;
use core::fmt;
use core::sync::atomic::{AtomicU64, Ordering};

use margen_platform::sync::{Condvar, Mutex, Once, OnceLock};
use margen_platform::thread::{self as platform_thread, PanicPayload, SpawnError};

use crate::host_loop::LoopTime;
use crate::HostLoop;

use crate::sys::margen_engine_thread_start;

// The native code calls margen-platform's C functions (margen/platform.h); naming the crate links them in.
extern crate margen_platform;
// The ready-made host on Rust's std, which installs itself as the default host when the program starts.
#[cfg(feature = "std-host")]
extern crate margen_host_std;

/// The stack of the engine thread. The HTML parser and the tree algorithms recurse with the depth of the document.
const STACK_SIZE: usize = 64 << 20;

/// The platform's number for the engine thread ([`margen_platform::thread::current_id`]), or 0 before it starts.
static ENGINE_THREAD: AtomicU64 = AtomicU64::new(0);

/// Why the engine thread stopped, when it could not become WebKit's main thread.
const NOT_MAIN_THREAD: &str = "another thread is already WebKit's main thread, so the margen engine thread cannot be: \
                               call HostLoop::attach() inside margen_wtf::engine::run(), not on a thread of your own";

/// Why a job from another thread cannot run, when a thread of the program's own is the engine thread ([`adopt`]).
const ADOPTED_ELSEWHERE: &str = "the margen engine belongs to the program thread that adopted it (margen_wtf::engine::adopt): \
                                 use the engine from that thread";

/// Why the engine thread is not running, when the platform host could not start it.
const NO_THREADS: &str = "the platform host refused to start the margen engine thread: it has no threads";
const SPAWN_FAILED: &str = "the platform host could not start the margen engine thread";
/// Why the engine thread stopped, when a job panicked and the platform host could not catch the panic.
const UNCAUGHT_PANIC: &str = "a job panicked on the engine thread, and the platform host does not catch panics \
                              (margen_platform::Threads::catch_panic)";

/// The jobs waiting for the engine thread, in the order they arrived.
struct Queue {
    state: Mutex<QueueState>,
    ready: Condvar,
}

struct QueueState {
    jobs: VecDeque<EngineJob>,
    /// False once the engine thread has stopped (or never started): nothing would run a job sent now.
    open: bool,
}

static QUEUE: Queue = Queue { state: Mutex::new(QueueState { jobs: VecDeque::new(), open: true }), ready: Condvar::new() };

impl Queue {
    /// Queues a job for the engine thread; gives it back when the engine thread has stopped.
    fn send(&self, job: EngineJob) -> Result<(), EngineJob> {
        let mut state = self.state.lock();
        if !state.open {
            return Err(job);
        }
        state.jobs.push_back(job);
        drop(state);
        self.ready.notify_one();
        Ok(())
    }

    /// The next job, waiting for one.
    fn receive(&self) -> EngineJob {
        let mut state = self.state.lock();
        loop {
            if let Some(job) = state.jobs.pop_front() {
                return job;
            }
            state = self.ready.wait(state);
        }
    }

    /// Stops taking jobs, with the reason, and drops the ones waiting: each of their callers then wakes up and fails
    /// with that reason.
    fn close(&self, reason: &'static str) {
        let _ = STOPPED.set(reason);
        let waiting = {
            let mut state = self.state.lock();
            state.open = false;
            core::mem::take(&mut state.jobs)
        };
        drop(waiting);
    }
}

/// Which thread is the engine thread: none yet, the one [`run`] starts, or one of the program's own ([`adopt`]).
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
enum Owner {
    Nobody,
    Started,
    Adopted,
}

static OWNER: Mutex<Owner> = Mutex::new(Owner::Nobody);

/// Why [`adopt`] could not make the calling thread the engine thread.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum AdoptError {
    /// The engine thread has started already ([`run`] was called first, from any thread).
    EngineThreadRunning,
    /// Another thread of the program adopted the engine first.
    AdoptedElsewhere,
    /// Another thread is WebKit's main thread already (it attached the run loop, or called
    /// `margen_init_document_thread` itself).
    NotMainThread,
}

impl fmt::Display for AdoptError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(match self {
            AdoptError::EngineThreadRunning => "the margen engine thread is running already, so another thread cannot become the engine thread",
            AdoptError::AdoptedElsewhere => "another thread of the program is the margen engine thread already",
            AdoptError::NotMainThread => NOT_MAIN_THREAD,
        })
    }
}

impl core::error::Error for AdoptError {}

/// Makes the calling thread the engine thread, instead of starting one: WebKit's main thread, with the common atom
/// strings built. From then on every job asked for on this thread ([`run`], [`Initializer::ensure`]) runs here
/// directly, and a job asked for on any other thread fails, saying which thread owns the engine. Called again on the
/// same thread, it does nothing.
///
/// For programs that call the engine's C functions from a thread of their own, where a hop to another thread on every
/// call would cost more than the call (see the module documentation).
pub fn adopt() -> Result<(), AdoptError> {
    if is_engine_thread() {
        return Ok(());
    }
    if !platform_thread::available() {
        // The program's one thread is the engine thread anyway.
        run_without_threads(|| ());
        return Ok(());
    }
    let mut owner = OWNER.lock();
    match *owner {
        Owner::Started => return Err(AdoptError::EngineThreadRunning),
        Owner::Adopted => return Err(AdoptError::AdoptedElsewhere),
        Owner::Nobody => {}
    }
    // SAFETY: no preconditions; it runs once, on the adopting thread, before any job.
    if !unsafe { margen_engine_thread_start() } {
        return Err(AdoptError::NotMainThread);
    }
    *owner = Owner::Adopted;
    ENGINE_THREAD.store(platform_thread::current_id(), Ordering::Release);
    Ok(())
}

/// Starts the engine thread the first time it is called; fails when a thread of the program's own adopted the engine.
fn start_engine_thread() {
    {
        let mut owner = OWNER.lock();
        if *owner == Owner::Adopted {
            drop(owner);
            panic!("{ADOPTED_ELSEWHERE}");
        }
        *owner = Owner::Started;
    }
    static STARTED: Once = Once::new();
    STARTED.call_once(|| {
        let engine = platform_thread::spawn(
            STACK_SIZE,
            Box::new(|| {
                // SAFETY: no preconditions; it runs once, on this thread, before any job.
                if !unsafe { margen_engine_thread_start() } {
                    // Every job would run on a thread that is not WebKit's main thread and trip its assertions, or
                    // mix two atom tables. Stop instead: the jobs waiting and every later `run` fail with the reason.
                    QUEUE.close(NOT_MAIN_THREAD);
                    return;
                }
                ENGINE_THREAD.store(platform_thread::current_id(), Ordering::Release);
                // If a job's panic gets past it (a host that does not catch panics), the thread ends: say why.
                struct Stopping;
                impl Drop for Stopping {
                    fn drop(&mut self) {
                        QUEUE.close(UNCAUGHT_PANIC);
                    }
                }
                let _stopping = Stopping;
                loop {
                    let job = QUEUE.receive();
                    job();
                }
            }),
        );
        match engine {
            Ok(thread) => platform_thread::detach(thread),
            Err(SpawnError::Unsupported) => QUEUE.close(NO_THREADS),
            Err(SpawnError::Failed) => QUEUE.close(SPAWN_FAILED),
        }
    });
}

/// [`run`] when the platform host has no threads: the program's one thread is the engine thread.
fn run_without_threads<T>(job: impl FnOnce() -> T) -> T {
    static STARTED: Once = Once::new();
    STARTED.call_once(|| {
        // SAFETY: no preconditions; it runs once, on the only thread, before any job.
        if unsafe { margen_engine_thread_start() } {
            ENGINE_THREAD.store(platform_thread::SINGLE_THREAD_ID, Ordering::Release);
        } else {
            let _ = STOPPED.set(NOT_MAIN_THREAD);
        }
    });
    if STOPPED.get().is_some() {
        stopped();
    }
    job()
}

/// A job on its way to the engine thread.
pub type EngineJob = Box<dyn FnOnce() + Send + 'static>;

/// Runs a job on the engine thread while that thread is waiting for the calling thread, and returns once it has run.
/// Gives the job back, not run, when the engine thread is not waiting for this thread. See [`set_waiting_route`].
pub type WaitingRoute = fn(EngineJob) -> Result<(), EngineJob>;

static WAITING_ROUTE: OnceLock<WaitingRoute> = OnceLock::new();

/// Tells [`run`] how to reach the engine thread from a thread that the engine thread is waiting for (see the module
/// documentation). For the one library that makes the engine thread wait, margen-abi; the first call wins.
pub fn set_waiting_route(route: WaitingRoute) {
    let _ = WAITING_ROUTE.set(route);
}

/// Set when the engine thread stopped instead of running jobs, with the reason.
static STOPPED: OnceLock<&'static str> = OnceLock::new();

fn stopped() -> ! {
    panic!("the margen engine thread has stopped: {}", STOPPED.get().copied().unwrap_or("unknown reason"));
}

/// Whether the engine has the thread that [`run`] starts, so that every other thread hands its jobs over to it. False before
/// the first job, for a thread the program gave ([`adopt`]), and on a platform without threads.
pub fn has_its_own_thread() -> bool {
    *OWNER.lock() == Owner::Started
}

/// Whether the calling thread is the engine thread (inside a [`run`] job).
pub fn is_engine_thread() -> bool {
    // Before the engine thread exists no thread is it, and the platform host need not be asked (asking would fix
    // the default host before the program had a chance to install its own).
    match ENGINE_THREAD.load(Ordering::Acquire) {
        0 => false,
        engine => engine == platform_thread::current_id(),
    }
}

/// Starts the engine thread if it is not running yet, and waits until it is WebKit's main thread. Every [`run`] does
/// this; a program may call it first to make sure no other thread takes the role.
pub fn start() {
    run(|| ());
}

/// Where a job's result goes: the caller of [`run`] waits on it.
struct Reply<T> {
    outcome: Mutex<Outcome<T>>,
    ready: Condvar,
}

enum Outcome<T> {
    Waiting,
    Returned(T),
    Panicked(PanicPayload),
    /// The job was dropped without running: the engine thread stopped.
    Dropped,
}

/// The job's end of a [`Reply`]: it answers once, and answers [`Outcome::Dropped`] if dropped without answering.
struct Replier<T> {
    reply: Arc<Reply<T>>,
    answered: bool,
}

impl<T> Replier<T> {
    fn answer(mut self, outcome: Outcome<T>) {
        self.set(outcome);
    }

    fn set(&mut self, outcome: Outcome<T>) {
        self.answered = true;
        *self.reply.outcome.lock() = outcome;
        self.reply.ready.notify_one();
    }
}

impl<T> Drop for Replier<T> {
    fn drop(&mut self) {
        if !self.answered {
            self.set(Outcome::Dropped);
        }
    }
}

/// Runs `job` on the engine thread and returns its result. Called on the engine thread itself (from inside another
/// job, or from a callback the native code makes during one), it runs `job` there directly.
///
/// The calling thread waits until the job has run. Jobs from different threads run one at a time, in the order they
/// arrive. A panic in `job` is caught on the engine thread, which keeps running, and resumed on the calling thread
/// (when the platform host catches panics: [`margen_platform::Threads::catch_panic`]; margen-host-std does).
pub fn run<T: Send>(job: impl FnOnce() -> T + Send) -> T {
    if is_engine_thread() {
        return job();
    }
    if !platform_thread::available() {
        return run_without_threads(job);
    }
    start_engine_thread();
    let reply = Arc::new(Reply { outcome: Mutex::new(Outcome::Waiting), ready: Condvar::new() });
    let replier = Replier { reply: reply.clone(), answered: false };
    let task: Box<dyn FnOnce() + Send + '_> = Box::new(move || {
        let outcome = match platform_thread::catch_panic(job) {
            Ok(value) => Outcome::Returned(value),
            Err(payload) => Outcome::Panicked(payload),
        };
        replier.answer(outcome);
    });
    // SAFETY: the task may borrow from the caller's frame, so its lifetime is erased only to cross the queue. This
    // function does not return before the task is gone: the reply is set once the task has run, or when the task
    // (which owns the replier) has been dropped, run or not. A task the queue refuses comes back and is dropped here.
    let task: EngineJob = unsafe { core::mem::transmute::<Box<dyn FnOnce() + Send + '_>, EngineJob>(task) };
    // The engine thread may be waiting for this very thread (a callback): then it takes the job directly.
    let unrouted = match WAITING_ROUTE.get() {
        Some(route) => route(task).err(),
        None => Some(task),
    };
    if let Some(task) = unrouted {
        if let Err(refused) = QUEUE.send(task) {
            drop(refused);
            stopped();
        }
    }
    let mut outcome = reply.outcome.lock();
    loop {
        match core::mem::replace(&mut *outcome, Outcome::Waiting) {
            Outcome::Waiting => outcome = reply.ready.wait(outcome),
            Outcome::Returned(value) => return value,
            Outcome::Panicked(payload) => {
                drop(outcome);
                platform_thread::resume_panic(payload)
            }
            Outcome::Dropped => {
                drop(outcome);
                stopped()
            }
        }
    }
}

/// Queues `job` for the engine thread and returns without waiting for it to run. Jobs run in the order they were queued,
/// together with those of [`run`]; this holds on the engine thread too, where the job runs after the current one. The
/// one exception is a thread of the program's own that adopted the engine ([`adopt`]) or a platform without threads:
/// nothing reads a queue there, so the job runs in place.
///
/// For callers that cannot afford to block inside [`run`]: the C library's hand-over of a foreign thread's call, which
/// must stay free to run the callbacks that call causes (margen-abi, "Threads"), and finalisers. Only a call that comes
/// before the engine thread has started waits, for it to start. A panic in `job` is caught and dropped on the engine
/// thread, which keeps running. Panics when the engine thread cannot run jobs (a thread of the program's own adopted the
/// engine and this is another one, or the single thread of a platform without threads is not WebKit's main thread);
/// callers that must not unwind catch it with [`margen_platform::thread::catch_panic`].
pub fn post(job: impl FnOnce() + Send + 'static) {
    if !platform_thread::available() {
        run_without_threads(job);
        return;
    }
    if *OWNER.lock() == Owner::Adopted {
        if !is_engine_thread() {
            panic!("{ADOPTED_ELSEWHERE}");
        }
        job();
        return;
    }
    // An engine thread that cannot become WebKit's main thread drops the jobs waiting for it. A caller of [`run`] is
    // told; a posted job would just vanish, with whoever waits for what it does. So nothing is posted before the thread
    // is known to run jobs.
    if ENGINE_THREAD.load(Ordering::Acquire) == 0 {
        start();
    }
    let task: EngineJob = Box::new(move || {
        let _ = platform_thread::catch_panic(job);
    });
    if let Err(refused) = QUEUE.send(task) {
        drop(refused);
        stopped();
    }
}

/// Runs one pass of WebKit's run loop on the engine thread: [`HostLoop::run_pending`] there. Returns when to call it
/// next, as that does. Attaching the loop is part of the call, so a host needs nothing else to drive it.
pub fn run_pending<T: LoopTime>(now: T) -> Option<T> {
    run(move || HostLoop::attach().expect("the engine thread is WebKit's main thread").run_pending(now))
}

/// Something a crate needs done once, on the engine thread, before its native code can run: building the name
/// tables, registering a DOM layer with the engine's layer registry.
///
/// A crate declares it as a `static` and runs its jobs through it ([`Initializer::run`]), or calls
/// [`Initializer::ensure`] first. It runs once per process, on the engine thread, before the first such job,
/// whichever thread asked. An initializer that builds on another crate's (the DOM needs the name tables) calls that
/// one's [`ensure`](Initializer::ensure) first; it is on the engine thread already, so that runs directly.
///
/// If the initializer panics, the job that asked for it fails with that panic, and so does every later use.
pub struct Initializer {
    name: &'static str,
    initialize: fn(),
    once: Once,
}

impl Initializer {
    /// An initializer that runs `initialize` once. `name` says what it sets up, for messages.
    pub const fn new(name: &'static str, initialize: fn()) -> Initializer {
        Initializer { name, initialize, once: Once::new() }
    }

    /// What it sets up.
    pub fn name(&self) -> &'static str {
        self.name
    }

    /// Whether it has run.
    pub fn is_done(&self) -> bool {
        self.once.is_completed()
    }

    /// Runs the initializer on the engine thread unless it has run already. From any thread.
    pub fn ensure(&'static self) {
        if self.is_done() {
            return;
        }
        run(|| self.ensure_here());
    }

    /// Runs `job` on the engine thread, after this initializer. See [`run`].
    pub fn run<T: Send>(&'static self, job: impl FnOnce() -> T + Send) -> T {
        run(|| {
            self.ensure_here();
            job()
        })
    }

    fn ensure_here(&self) {
        debug_assert!(is_engine_thread());
        self.once.call_once(self.initialize);
    }
}

impl fmt::Debug for Initializer {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_struct("Initializer").field("name", &self.name).field("done", &self.is_done()).finish()
    }
}

/// A native pointer (an engine object: a `WebCore::Node*`, a font cascade, a decoder) carried into a [`run`] job.
/// The object behind it is used only by native code on the engine thread, so the pointer may cross threads.
///
/// Read the pointer with [`NativePtr::get`] inside the job: a closure that named the field would capture the bare
/// pointer, which cannot cross threads.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct NativePtr(*mut c_void);

impl NativePtr {
    pub fn new<T>(pointer: *mut T) -> NativePtr {
        NativePtr(pointer.cast())
    }

    /// For pointers to objects the engine only reads through.
    pub fn from_const<T>(pointer: *const T) -> NativePtr {
        NativePtr(pointer.cast_mut().cast())
    }

    pub fn get<T>(self) -> *mut T {
        self.0.cast()
    }

    pub fn is_null(self) -> bool {
        self.0.is_null()
    }
}

// SAFETY: the pointee is touched only on the engine thread (see the type's documentation).
unsafe impl Send for NativePtr {}
// SAFETY: as for Send; sharing the pointer value gives no access to the pointee outside the engine thread.
unsafe impl Sync for NativePtr {}
