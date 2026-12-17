//! The engine thread: the font layer keeps family names as WebKit atom strings, which belong to the thread that
//! created them, so every call into the native code runs on one thread that the crate starts on first use. Calls
//! from any thread are serialized onto it.

use std::sync::mpsc;
use std::sync::{Mutex, OnceLock};

extern "C" {
    fn margen_textshape_initialize();
}

type Job = Box<dyn FnOnce() + Send>;

/// Run `job` on the engine thread and return its result.
pub(crate) fn on_engine_thread<T: Send + 'static>(job: impl FnOnce() -> T + Send + 'static) -> T {
    static ENGINE: OnceLock<Mutex<mpsc::Sender<Job>>> = OnceLock::new();
    let sender = ENGINE.get_or_init(|| {
        let (tx, rx) = mpsc::channel::<Job>();
        std::thread::Builder::new()
            .name("textshape engine".into())
            .spawn(move || {
                unsafe { margen_textshape_initialize() };
                for job in rx {
                    job();
                }
            })
            .expect("spawn the textshape engine thread");
        Mutex::new(tx)
    });
    let (done_tx, done_rx) = mpsc::channel();
    sender
        .lock()
        .expect("the textshape engine thread is running")
        .send(Box::new(move || {
            let _ = done_tx.send(job());
        }))
        .expect("the textshape engine thread is running");
    done_rx.recv().expect("the textshape engine thread answered")
}

/// A pointer to a native object that only the engine thread touches. It is moved to the engine thread inside jobs.
#[derive(Clone, Copy, Debug)]
pub(crate) struct Native(pub(crate) *mut std::ffi::c_void);

// The object behind the pointer is only ever used from inside `on_engine_thread` jobs, one at a time.
unsafe impl Send for Native {}
unsafe impl Sync for Native {}

impl Native {
    /// The pointer. A method rather than the field, so that a closure captures the whole `Native` (which is `Send`)
    /// instead of the raw pointer inside it.
    pub(crate) fn ptr(self) -> *mut std::ffi::c_void {
        self.0
    }
}

/// A string the native side allocated with malloc, copied into Rust and freed.
pub(crate) unsafe fn take_string(ptr: *mut std::os::raw::c_char, len: usize) -> Option<String> {
    extern "C" {
        fn margen_textshape_string_free(s: *mut std::os::raw::c_char);
    }
    if ptr.is_null() {
        return None;
    }
    let bytes = std::slice::from_raw_parts(ptr.cast::<u8>(), len);
    let string = String::from_utf8_lossy(bytes).into_owned();
    margen_textshape_string_free(ptr);
    Some(string)
}
