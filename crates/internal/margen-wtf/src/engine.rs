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
//! # The platform
//!
//! The engine thread is started through margen-platform, like every thread WTF starts, so the platform host knows its
//! stack. With the default feature `std-host`, margen-host-std is that host.
//!
//! A host may have no threads (margen_platform::Platform::threads): the program then has one thread, and that thread
//! is the engine thread. The first [`run`] makes it WebKit's main thread, and every job runs where it is called,
//! directly; a panic in a job goes straight to the caller.

use std::cell::Cell;
use std::ffi::c_void;
use std::fmt;
use std::panic::{self, AssertUnwindSafe};
use std::sync::{mpsc, Mutex, Once, OnceLock};
use std::time::Instant;

use crate::HostLoop;

use crate::sys::margen_engine_thread_start;

// The native code calls margen-platform's C functions (margen/platform.h); naming the crate links them in.
extern crate margen_platform;
// The ready-made host on Rust's std, which installs itself as the default host when the program starts.
#[cfg(feature = "std-host")]
extern crate margen_host_std;

type Job = Box<dyn FnOnce() + Send + 'static>;

/// The stack of the engine thread. The HTML parser and the tree algorithms recurse with the depth of the document.
const STACK_SIZE: usize = 64 << 20;

thread_local! {
    static ON_ENGINE_THREAD: Cell<bool> = const { Cell::new(false) };
}

/// Why the engine thread stopped, when it could not become WebKit's main thread.
const NOT_MAIN_THREAD: &str = "another thread is already WebKit's main thread, so the margen engine thread cannot be: \
                               call HostLoop::attach() inside margen_wtf::engine::run(), not on a thread of your own";

/// Why the engine thread is not running, when the platform host could not start it.
const NO_THREADS: &str = "the platform host refused to start the margen engine thread: it has no threads";
const SPAWN_FAILED: &str = "the platform host could not start the margen engine thread";

fn jobs() -> &'static Mutex<mpsc::Sender<Job>> {
    static JOBS: OnceLock<Mutex<mpsc::Sender<Job>>> = OnceLock::new();
    JOBS.get_or_init(|| {
        let (sender, receiver) = mpsc::channel::<Job>();
        let engine = margen_platform::thread::spawn(
            STACK_SIZE,
            Box::new(move || {
                // SAFETY: no preconditions; it runs once, on this thread, before any job.
                if !unsafe { margen_engine_thread_start() } {
                    // Every job would run on a thread that is not WebKit's main thread and trip its assertions, or
                    // mix two atom tables. Stop instead: the jobs waiting and every later `run` fail with the reason.
                    let _ = STOPPED.set(NOT_MAIN_THREAD);
                    return;
                }
                ON_ENGINE_THREAD.with(|on| on.set(true));
                for job in receiver {
                    job();
                }
            }),
        );
        match engine {
            Ok(thread) => margen_platform::thread::detach(thread),
            // The receiver went with the closure, so every `run` fails with this reason.
            Err(error) => {
                let _ = STOPPED.set(match error {
                    margen_platform::thread::SpawnError::Unsupported => NO_THREADS,
                    margen_platform::thread::SpawnError::Failed => SPAWN_FAILED,
                });
            }
        }
        Mutex::new(sender)
    })
}

/// [`run`] when the platform host has no threads: the program's one thread is the engine thread.
fn run_without_threads<T>(job: impl FnOnce() -> T) -> T {
    static STARTED: Once = Once::new();
    STARTED.call_once(|| {
        // SAFETY: no preconditions; it runs once, on the only thread, before any job.
        if unsafe { margen_engine_thread_start() } {
            ON_ENGINE_THREAD.with(|on| on.set(true));
        } else {
            let _ = STOPPED.set(NOT_MAIN_THREAD);
        }
    });
    if !is_engine_thread() {
        if STOPPED.get().is_some() {
            stopped();
        }
        panic!("the platform host has no threads, yet the margen engine was used from a second thread");
    }
    job()
}

/// Set when the engine thread stopped instead of running jobs, with the reason.
static STOPPED: OnceLock<&'static str> = OnceLock::new();

fn stopped() -> ! {
    panic!("the margen engine thread has stopped: {}", STOPPED.get().copied().unwrap_or("unknown reason"));
}

/// Whether the calling thread is the engine thread (inside a [`run`] job).
pub fn is_engine_thread() -> bool {
    ON_ENGINE_THREAD.with(Cell::get)
}

/// Starts the engine thread if it is not running yet, and waits until it is WebKit's main thread. Every [`run`] does
/// this; a program may call it first to make sure no other thread takes the role.
pub fn start() {
    run(|| ());
}

/// Runs `job` on the engine thread and returns its result. Called on the engine thread itself (from inside another
/// job, or from a callback the native code makes during one), it runs `job` there directly.
///
/// The calling thread waits until the job has run. Jobs from different threads run one at a time, in the order they
/// arrive. A panic in `job` is caught on the engine thread, which keeps running, and resumed on the calling thread.
pub fn run<T: Send>(job: impl FnOnce() -> T + Send) -> T {
    if is_engine_thread() {
        return job();
    }
    if !margen_platform::thread::available() {
        return run_without_threads(job);
    }
    let (done_sender, done) = mpsc::sync_channel(1);
    let task: Box<dyn FnOnce() + Send + '_> = Box::new(move || {
        let _ = done_sender.send(panic::catch_unwind(AssertUnwindSafe(job)));
    });
    // SAFETY: the task may borrow from the caller's frame, so its lifetime is erased only to cross the channel. This
    // function does not return before the task is gone: `done` yields once the task has run, and disconnects only
    // when the task (which owns `done_sender`) has been dropped, run or not. A task the channel refuses is dropped
    // here, inside `send`'s error value, before `recv` returns.
    let task: Job = unsafe { std::mem::transmute::<Box<dyn FnOnce() + Send + '_>, Job>(task) };
    let sent = jobs().lock().unwrap_or_else(|poisoned| poisoned.into_inner()).send(task);
    if sent.is_err() {
        stopped();
    }
    match done.recv() {
        Ok(Ok(value)) => value,
        Ok(Err(payload)) => panic::resume_unwind(payload),
        Err(_) => stopped(),
    }
}

/// Runs one pass of WebKit's run loop on the engine thread: [`HostLoop::run_pending`] there. Returns when to call it
/// next, as that does. Attaching the loop is part of the call, so a host needs nothing else to drive it.
pub fn run_pending(now: Instant) -> Option<Instant> {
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
