//! The link between the C++ half of this crate and the engine thread.
//!
//! The C++ runtime (`cxx/abi.cpp`) hands a call from a foreign thread to the document thread. The document thread is
//! WebKit's main thread, which in a program of Margen's crates is the engine thread that `margen-wtf` starts, and
//! `margen-wtf` is Rust. These functions are how the C++ reaches it.

use core::ffi::c_void;
use margen_platform::sync::OnceLock;
use margen_wtf::engine::EngineJob;

/// The C++ runtime's way to the engine thread while that thread waits for the caller (`cxx/engine_link.h`).
type Route = unsafe extern "C" fn(job: unsafe extern "C" fn(*mut c_void), context: *mut c_void) -> bool;

/// Set by the first hand-over, which comes before any callback.
static ROUTE: OnceLock<Route> = OnceLock::new();

fn through_waiting_call(job: EngineJob) -> Result<(), EngineJob> {
    unsafe extern "C" fn run(context: *mut c_void) {
        // SAFETY: `context` is the slot below, which lives until the route returns.
        let slot = unsafe { &mut *context.cast::<Option<EngineJob>>() };
        if let Some(job) = slot.take() {
            job(); // catches its own panics (margen_wtf::engine::run), so nothing unwinds into the C++
        }
    }
    let Some(route) = ROUTE.get() else { return Err(job) };
    let mut slot = Some(job);
    // SAFETY: the route calls `run` at most once, with the slot, and returns after it has finished.
    unsafe { route(run, (&mut slot as *mut Option<EngineJob>).cast()) };
    match slot {
        Some(job) => Err(job),
        None => Ok(()),
    }
}

/// A context pointer that may cross to the engine thread: the C++ side keeps the object it points to alive until
/// the job has finished.
struct Context(*mut c_void);

// SAFETY: the pointer is only handed back to the job function, on the engine thread, while its owner waits.
unsafe impl Send for Context {}

/// Queues `job(context)` for the engine thread and returns at once; the C++ runtime waits for the job's completion
/// itself, because it must stay free to run callbacks on the waiting thread meanwhile. Returns false, running
/// nothing, when the engine thread cannot run it: another thread of the program adopted the engine, or the thread
/// that is WebKit's main thread is not the engine thread.
///
/// It also lets `margen_wtf::engine::run` work inside a callback: while the engine thread waits for a callback to
/// return, it reads only the queue of the call that caused it, so a Rust job asked for on the callback's thread has to
/// go by `waiting_route`.
#[no_mangle]
pub unsafe extern "C" fn margen_abi_post_to_engine_thread(job: unsafe extern "C" fn(*mut c_void), context: *mut c_void, waiting_route: Route) -> bool {
    ROUTE.get_or_init(|| {
        margen_wtf::engine::set_waiting_route(through_waiting_call);
        waiting_route
    });
    let context = Context(context);
    margen_platform::thread::catch_panic(move || {
        margen_wtf::engine::post(move || {
            let context = context;
            // SAFETY: the C++ runtime's contract: `job` may be called with `context` once, on the engine thread.
            unsafe { job(context.0) }
        })
    })
    .is_ok()
}

/// Makes the calling thread the engine thread (`margen_init_document_thread`): `margen-wtf` has to know, so that it
/// runs what this thread asks of it in place and never starts an engine thread that could not become WebKit's main
/// thread. False when another thread is the engine thread already.
#[no_mangle]
pub extern "C" fn margen_abi_adopt_engine_thread() -> bool {
    margen_platform::thread::catch_panic(|| margen_wtf::engine::adopt().is_ok()).unwrap_or(false)
}
