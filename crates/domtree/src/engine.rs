//! The DOM engine thread.
//!
//! WebKit's DOM belongs to one thread, the engine's main thread. Atom strings, and with them every element and
//! attribute name, live in a table of the thread that created them; the name tables (`HTMLNames`, `SVGNames`, ...)
//! are built once, on one thread; and documents, nodes and their reference counts are not synchronised. So every call
//! into the native DOM runs on one engine thread that this crate starts on first use. Calls from any thread are
//! serialised onto it and wait for their result.
//!
//! Before its first job the engine thread becomes WebKit's main thread and builds the name tables, in the order the
//! engine does at startup.
//!
//! The crates built on the tree (`markdom`, `svgdom`) call their own native functions through [`run`] too, so their
//! code sees the same thread, the same atoms and the same documents. A native pointer moves into a job inside a
//! [`NativePtr`].

use std::cell::Cell;
use std::ffi::c_void;
use std::panic::{self, AssertUnwindSafe};
use std::sync::{mpsc, Mutex, OnceLock};

extern "C" {
    fn margen_dom_engine_initialize() -> bool;
}

type Job = Box<dyn FnOnce() + Send + 'static>;

thread_local! {
    static ON_ENGINE_THREAD: Cell<bool> = const { Cell::new(false) };
}

fn engine() -> &'static Mutex<mpsc::Sender<Job>> {
    static ENGINE: OnceLock<Mutex<mpsc::Sender<Job>>> = OnceLock::new();
    ENGINE.get_or_init(|| {
        let (tx, rx) = mpsc::channel::<Job>();
        std::thread::Builder::new()
            .name("domtree engine".into())
            // The parser and the tree algorithms recurse with the depth of the document.
            .stack_size(64 << 20)
            .spawn(move || {
                ON_ENGINE_THREAD.with(|on| on.set(true));
                // SAFETY: no preconditions; it runs once, first on this thread.
                let main_thread = unsafe { margen_dom_engine_initialize() };
                assert!(
                    main_thread,
                    "another thread is already WebKit's main thread: the DOM must run on the thread that initialised WebKit"
                );
                for job in rx {
                    job();
                }
            })
            .expect("spawn the domtree engine thread");
        Mutex::new(tx)
    })
}

/// Runs `job` on the engine thread and returns its result. Called on the engine thread itself (from inside another
/// job), it runs `job` there directly.
///
/// A panic in `job` is caught on the engine thread, which keeps running, and resumed on the calling thread.
pub fn run<T: Send>(job: impl FnOnce() -> T + Send) -> T {
    if ON_ENGINE_THREAD.with(Cell::get) {
        return job();
    }
    let (done_tx, done_rx) = mpsc::sync_channel(1);
    let task: Box<dyn FnOnce() + Send + '_> = Box::new(move || {
        let _ = done_tx.send(panic::catch_unwind(AssertUnwindSafe(job)));
    });
    // SAFETY: the task may borrow from the caller's frame, so its lifetime is erased only to cross the channel. This
    // function does not return before the task is gone: `done_rx` yields once the task has run, and disconnects only
    // when the task (which owns `done_tx`) has been dropped, run or not. A task the channel refuses is dropped here.
    let task: Job = unsafe { std::mem::transmute::<Box<dyn FnOnce() + Send + '_>, Job>(task) };
    let sent = engine().lock().unwrap_or_else(|poisoned| poisoned.into_inner()).send(task);
    sent.unwrap_or_else(|_| panic!("the domtree engine thread has stopped"));
    match done_rx.recv() {
        Ok(Ok(value)) => value,
        Ok(Err(payload)) => panic::resume_unwind(payload),
        Err(_) => panic!("the domtree engine thread stopped before answering"),
    }
}

/// A native pointer (a `WebCore::Node*` or another engine object) carried into a [`run`] job. It is only dereferenced
/// by native code on the engine thread, so it may cross threads.
///
/// Read the pointer with [`NativePtr::get`] inside the job: a closure that named the field would capture the bare
/// pointer, which cannot cross threads.
#[derive(Clone, Copy, Debug)]
pub struct NativePtr(*mut c_void);

impl NativePtr {
    pub fn new<T>(pointer: *mut T) -> NativePtr {
        NativePtr(pointer.cast())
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
