//! Threads and thread-local slots on `std::thread`.

use std::cell::Cell;
use std::collections::HashMap;
use std::ffi::c_void;
use std::ptr;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Mutex, OnceLock, PoisonError};
use std::thread::JoinHandle;

use std::panic::{self, AssertUnwindSafe};

use margen_platform::{
    JoinError, PanicPayload, RawCondvar, RawMutex, SpawnError, ThreadHandle, Threads, TlsDestructor, TlsKey,
};

use crate::stack;
use crate::sync::{StdCondvar, StdMutex};

/// The stack of a started thread when the engine asks for the default: what `std` gives its own threads.
const DEFAULT_STACK_SIZE: usize = 2 * 1024 * 1024;

/// How many times the destructors of a thread's slots run, when destructors store values again.
const DESTRUCTOR_ROUNDS: usize = 4;

pub(crate) struct StdThreads {
    /// The registered thread-local slots: for each key, whether it is in use and its destructor.
    keys: Mutex<Vec<Option<Option<TlsDestructor>>>>,
    /// Threads started and not yet joined or detached.
    running: OnceLock<Mutex<HashMap<u64, JoinHandle<()>>>>,
    next_handle: AtomicU64,
}

impl StdThreads {
    pub(crate) const fn new() -> Self {
        StdThreads { keys: Mutex::new(Vec::new()), running: OnceLock::new(), next_handle: AtomicU64::new(1) }
    }

    fn running(&self) -> std::sync::MutexGuard<'_, HashMap<u64, JoinHandle<()>>> {
        self.running.get_or_init(Default::default).lock().unwrap_or_else(PoisonError::into_inner)
    }

    fn destructor(&self, key: usize) -> Option<TlsDestructor> {
        self.keys.lock().unwrap_or_else(PoisonError::into_inner).get(key).copied().flatten().flatten()
    }
}

static NEXT_THREAD_ID: AtomicU64 = AtomicU64::new(1);

thread_local! {
    static THREAD_ID: Cell<u64> = const { Cell::new(0) };
    /// The calling thread's slot values. A raw pointer, so that this thread-local has no destructor of its own and
    /// stays readable while the destructors of the slots run (they may read and set slots, as WTF's do).
    static VALUES: Cell<*mut Vec<*mut c_void>> = const { Cell::new(ptr::null_mut()) };
    /// Runs the slots' destructors when the thread ends. Touched when a thread first stores a value.
    static END_OF_THREAD: EndOfThread = const { EndOfThread };
}

struct EndOfThread;

impl Drop for EndOfThread {
    fn drop(&mut self) {
        let threads = &crate::HOST.threads;
        for _ in 0..DESTRUCTOR_ROUNDS {
            let mut ran = false;
            let mut key = 0;
            while let Some(value) = take_value(key) {
                if !value.is_null() {
                    if let Some(destructor) = threads.destructor(key) {
                        // SAFETY: the destructor was registered for this slot, and the value is this thread's.
                        unsafe { destructor(value) };
                        ran = true;
                    }
                }
                key += 1;
            }
            if !ran {
                break;
            }
        }
        let values = VALUES.with(|values| values.replace(ptr::null_mut()));
        if !values.is_null() {
            // SAFETY: the pointer came from Box::into_raw in `values_mut`, and the thread is ending.
            drop(unsafe { Box::from_raw(values) });
        }
    }
}

/// Takes this thread's value of slot `key` out (leaving null); `None` past the last slot this thread has.
fn take_value(key: usize) -> Option<*mut c_void> {
    VALUES.with(|values| {
        let values = values.get();
        if values.is_null() {
            return None;
        }
        // SAFETY: the vector belongs to this thread, and no reference to it outlives this call.
        unsafe { (&mut *values).get_mut(key).map(|value| std::mem::replace(value, ptr::null_mut())) }
    })
}

fn current_id() -> u64 {
    THREAD_ID
        .try_with(|id| {
            if id.get() == 0 {
                id.set(NEXT_THREAD_ID.fetch_add(1, Ordering::Relaxed));
            }
            id.get()
        })
        // Only while the thread is ending, after its id is gone: a fresh number is still unique.
        .unwrap_or_else(|_| NEXT_THREAD_ID.fetch_add(1, Ordering::Relaxed))
}

impl Threads for StdThreads {
    fn spawn(&self, stack_size: usize, main: Box<dyn FnOnce() + Send>) -> Result<ThreadHandle, SpawnError> {
        let stack_size = if stack_size == 0 { DEFAULT_STACK_SIZE } else { stack_size };
        let thread = std::thread::Builder::new()
            .stack_size(stack_size)
            .spawn(move || {
                stack::enter_started_thread(stack_size);
                main();
            })
            .map_err(|_| SpawnError::Failed)?;
        let handle = self.next_handle.fetch_add(1, Ordering::Relaxed);
        self.running().insert(handle, thread);
        Ok(ThreadHandle(handle))
    }

    fn join(&self, thread: ThreadHandle) -> Result<(), JoinError> {
        let handle = self.running().remove(&thread.0).ok_or(JoinError::UnknownThread)?;
        handle.join().map_err(|_| JoinError::Abnormal)
    }

    fn detach(&self, thread: ThreadHandle) {
        // Dropping a JoinHandle detaches the thread.
        drop(self.running().remove(&thread.0));
    }

    fn current_id(&self) -> u64 {
        current_id()
    }

    fn yield_now(&self) {
        std::thread::yield_now()
    }

    fn tls_create(&self, destructor: Option<TlsDestructor>) -> Option<TlsKey> {
        let mut keys = self.keys.lock().unwrap_or_else(PoisonError::into_inner);
        let key = match keys.iter().position(Option::is_none) {
            Some(free) => {
                keys[free] = Some(destructor);
                free
            }
            None => {
                keys.push(Some(destructor));
                keys.len() - 1
            }
        };
        u32::try_from(key).ok().filter(|&key| key != u32::MAX).map(TlsKey)
    }

    unsafe fn tls_delete(&self, key: TlsKey) {
        if let Some(entry) = self.keys.lock().unwrap_or_else(PoisonError::into_inner).get_mut(key.0 as usize) {
            *entry = None;
        }
    }

    fn tls_get(&self, key: TlsKey) -> *mut c_void {
        VALUES
            .try_with(|values| {
                let values = values.get();
                if values.is_null() {
                    return ptr::null_mut();
                }
                // SAFETY: the vector belongs to this thread, and no reference to it outlives this call.
                unsafe { (&*values).get(key.0 as usize).copied().unwrap_or(ptr::null_mut()) }
            })
            .unwrap_or(ptr::null_mut())
    }

    fn tls_set(&self, key: TlsKey, value: *mut c_void) {
        let key = key.0 as usize;
        let _ = VALUES.try_with(|values| {
            if values.get().is_null() {
                if value.is_null() {
                    return;
                }
                values.set(Box::into_raw(Box::new(Vec::new())));
                // Make sure the destructors run when this thread ends. If the thread is already ending, the
                // values stored now are not destroyed (as with POSIX after its last round).
                let _ = END_OF_THREAD.try_with(|_| {});
            }
            // SAFETY: the vector belongs to this thread, and no reference to it outlives this call.
            let values = unsafe { &mut *values.get() };
            if values.len() <= key {
                if value.is_null() {
                    return;
                }
                values.resize(key + 1, ptr::null_mut());
            }
            values[key] = value;
        });
    }

    fn new_mutex(&self) -> Box<dyn RawMutex> {
        Box::new(StdMutex::new())
    }

    fn new_condvar(&self) -> Box<dyn RawCondvar> {
        Box::new(StdCondvar::new())
    }

    fn catch_panic(&self, body: &mut dyn FnMut()) -> Result<(), PanicPayload> {
        // The engine hands the payload to the thread that asked for the work, which resumes it; nothing observes
        // the state `body` leaves behind in between.
        panic::catch_unwind(AssertUnwindSafe(body))
    }

    fn resume_panic(&self, payload: PanicPayload) -> ! {
        panic::resume_unwind(payload)
    }
}

#[cfg(test)]
mod tests {
    use std::panic::{catch_unwind, AssertUnwindSafe};
    use std::sync::atomic::{AtomicUsize, Ordering};
    use std::sync::Barrier;

    use margen_platform::{thread, Once, OnceLock};

    // The host installs itself before main (the default feature auto-install), so margen-platform's own
    // one-time initialisation and panic forwarding run on these threads.

    #[test]
    fn once_runs_its_function_once_across_threads() {
        static ONCE: Once = Once::new();
        static RUNS: AtomicUsize = AtomicUsize::new(0);
        static VALUE: OnceLock<u32> = OnceLock::new();
        let start = Barrier::new(8);
        std::thread::scope(|scope| {
            for i in 0..8 {
                let start = &start;
                scope.spawn(move || {
                    start.wait();
                    ONCE.call_once(|| {
                        std::thread::sleep(std::time::Duration::from_millis(5));
                        RUNS.fetch_add(1, Ordering::SeqCst);
                    });
                    assert!(ONCE.is_completed(), "call_once returns after the function has run");
                    assert!(*VALUE.get_or_init(|| i) < 8);
                });
            }
        });
        assert_eq!(RUNS.load(Ordering::SeqCst), 1);
        assert_eq!(VALUE.set(99), Err(99), "a set cell keeps its value");
    }

    #[test]
    fn a_panicking_once_is_poisoned_and_a_once_lock_retries() {
        let once = Once::new();
        assert!(catch_unwind(AssertUnwindSafe(|| once.call_once(|| panic!("first")))).is_err());
        assert!(!once.is_completed());
        assert!(catch_unwind(AssertUnwindSafe(|| once.call_once(|| ()))).is_err(), "poisoned");

        let cell = OnceLock::new();
        assert!(catch_unwind(AssertUnwindSafe(|| cell.get_or_init(|| -> u8 { panic!("first") }))).is_err());
        assert_eq!(cell.get(), None);
        assert_eq!(*cell.get_or_init(|| 7), 7, "the next initialiser runs");
    }

    #[test]
    fn a_caught_panic_is_resumed_on_another_thread() {
        let caught = std::thread::spawn(|| thread::catch_panic(|| -> u8 { panic!("in a job") }).err().expect("caught"))
            .join()
            .expect("the panic did not escape catch_panic");
        let resumed = catch_unwind(AssertUnwindSafe(move || thread::resume_panic(caught))).expect_err("resumed");
        assert_eq!(resumed.downcast_ref::<&str>(), Some(&"in a job"));
        assert_eq!(thread::catch_panic(|| 6 * 7).ok(), Some(42));
    }
}
