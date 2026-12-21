//! The one installed host of the process.

use core::cell::UnsafeCell;
use core::sync::atomic::{AtomicU8, Ordering};

use crate::Platform;

/// Nothing installed yet.
const EMPTY: u8 = 0;
/// An install is writing the slot.
const WRITING: u8 = 1;
/// A default host is installed and nothing has used it: an explicit install may still replace it.
const DEFAULT: u8 = 2;
/// The host is fixed for the life of the process.
const FIXED: u8 = 3;

static STATE: AtomicU8 = AtomicU8::new(EMPTY);

struct Slot(UnsafeCell<Option<&'static dyn Platform>>);

// SAFETY: the slot is written only by the thread that moved STATE to WRITING, and read only after STATE was seen
// as DEFAULT or FIXED (acquire), which the writer published (release) after writing.
unsafe impl Sync for Slot {}

static SLOT: Slot = Slot(UnsafeCell::new(None));

/// A host was already installed and has been used (or was installed explicitly), so it stays.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct AlreadyInstalled;

impl core::fmt::Display for AlreadyInstalled {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.write_str("a margen platform host is already installed for this process")
    }
}

/// Installs the host of this process. It replaces a default host that nothing has used yet; otherwise it fails if
/// a host is already installed. The host then stays for the life of the process.
pub fn install(host: &'static dyn Platform) -> Result<(), AlreadyInstalled> {
    loop {
        let state = STATE.load(Ordering::Acquire);
        match state {
            EMPTY | DEFAULT => {
                if STATE.compare_exchange(state, WRITING, Ordering::Acquire, Ordering::Relaxed).is_ok() {
                    // SAFETY: this thread holds WRITING, so nobody else reads or writes the slot.
                    unsafe { *SLOT.0.get() = Some(host) };
                    STATE.store(FIXED, Ordering::Release);
                    return Ok(());
                }
            }
            WRITING => core::hint::spin_loop(),
            _ => return Err(AlreadyInstalled),
        }
    }
}

/// Installs `host` as the default: used if nothing else is installed before the engine first needs a host. Does
/// nothing (and fails) when a host is already installed. Ready-made hosts call this when they are linked in.
pub fn install_default(host: &'static dyn Platform) -> Result<(), AlreadyInstalled> {
    loop {
        match STATE.compare_exchange(EMPTY, WRITING, Ordering::Acquire, Ordering::Relaxed) {
            Ok(_) => {
                // SAFETY: this thread holds WRITING.
                unsafe { *SLOT.0.get() = Some(host) };
                STATE.store(DEFAULT, Ordering::Release);
                return Ok(());
            }
            Err(WRITING) => core::hint::spin_loop(),
            Err(_) => return Err(AlreadyInstalled),
        }
    }
}

/// The installed host, if any, without fixing a default host in place.
pub fn installed() -> Option<&'static dyn Platform> {
    loop {
        match STATE.load(Ordering::Acquire) {
            EMPTY => return None,
            WRITING => core::hint::spin_loop(),
            // SAFETY: DEFAULT and FIXED are published after the slot was written.
            _ => return unsafe { *SLOT.0.get() },
        }
    }
}

/// The installed host. The first call fixes a default host in place, so a later [`install`] fails.
///
/// # Panics
/// When no host is installed: the engine cannot run without one.
pub fn host() -> &'static dyn Platform {
    loop {
        match STATE.load(Ordering::Acquire) {
            // SAFETY: FIXED is published after the slot was written, and the slot never changes afterwards.
            FIXED => return unsafe { (*SLOT.0.get()).unwrap_unchecked() },
            DEFAULT => {
                // Fix the default host before handing it out; if an explicit install wins the race, loop and use
                // that one instead.
                let _ = STATE.compare_exchange(DEFAULT, FIXED, Ordering::Acquire, Ordering::Acquire);
            }
            WRITING => core::hint::spin_loop(),
            _ => no_host(),
        }
    }
}

#[cold]
#[inline(never)]
fn no_host() -> ! {
    panic!(
        "margen-platform: no platform host is installed. Link margen-host-std (it installs itself), call \
         margen_host_std::install(), or install your own host with margen_platform::install() before using the engine"
    )
}
