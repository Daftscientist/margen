//! A ready-made [Margen platform](margen_platform) host for Linux, macOS and Windows, built on Rust's `std`.
//!
//! The engine's crates never call the operating system; they ask the installed [`Platform`]. This crate is the
//! host for ordinary programs:
//!
//! | Service | From |
//! |---|---|
//! | Clocks | `std::time::Instant` (monotonic) and `SystemTime` (wall) |
//! | Random bytes | the operating system's random source, through the `getrandom` crate |
//! | Memory pages | the global allocator, page-aligned and zeroed |
//! | Stack bounds | the threads this host starts know their stack; other threads assume [`FOREIGN_STACK_SIZE`] |
//! | Threads, thread-local slots, locks | `std::thread`, `thread_local!`, `std::sync` |
//! | Files | `std::fs` |
//! | Time zone, memory use | the C library's local time; `/proc`, `proc_pid_rusage` or the Windows memory calls |
//! | Fonts | the system's font directories, read with a small OpenType name reader (see [`fonts`]) |
//!
//! # Installing
//!
//! Linking the crate is enough: with the default feature `auto-install` it installs itself as the process's
//! default host before `main` runs. A program that wants another host installs it with
//! [`margen_platform::install`] before using the engine, which replaces this default. Without the feature, call
//! [`install`].
//!
//! ```
//! margen_host_std::install().ok(); // already installed by auto-install: fine either way
//! let now = margen_platform::time::monotonic_nanos();
//! assert!(margen_platform::time::monotonic_nanos() >= now);
//! ```

mod files;
mod pages;
mod stack;
mod sync;
mod system;
mod threads;

pub mod fonts;

use std::ptr::NonNull;
use std::sync::OnceLock;
use std::time::{Duration, SystemTime, UNIX_EPOCH};

use margen_platform::{AlreadyInstalled, Files, Fonts, LocalTimeOffset, MemoryStatus, Platform, StackRange, Threads, Unavailable};

pub use stack::FOREIGN_STACK_SIZE;

/// `std`'s monotonic instant, for the engine's crates: they have no `std` of their own, and take this host's clock
/// type through this name when the host is linked in (margen-wtf's run loop accepts it, with its `std-host`
/// feature, so that programs on `std` pass `Instant::now()` as they always have).
pub use std::time::Instant;

/// The host. There is one per process: [`HOST`].
pub struct StdHost {
    threads: threads::StdThreads,
    fonts: fonts::SystemFonts,
}

/// The one instance, which [`install`] installs.
pub static HOST: StdHost = StdHost { threads: threads::StdThreads::new(), fonts: fonts::SystemFonts::new() };

/// Installs [`HOST`] as the process's platform host. Fails if another host is installed and fixed (an explicit
/// install, or a default that the engine has already used); succeeds, replacing it, over an unused default.
pub fn install() -> Result<(), AlreadyInstalled> {
    match margen_platform::installed() {
        Some(installed) if is_this_host(installed) => Ok(()),
        _ => margen_platform::install(&HOST),
    }
}

fn is_this_host(host: &dyn Platform) -> bool {
    std::ptr::addr_eq(host as *const dyn Platform, &HOST as *const StdHost)
}

/// The origin of the monotonic clock: the first time it is read.
fn clock_origin() -> Instant {
    static ORIGIN: OnceLock<Instant> = OnceLock::new();
    *ORIGIN.get_or_init(Instant::now)
}

impl Platform for StdHost {
    fn monotonic_nanos(&self) -> u64 {
        u64::try_from(clock_origin().elapsed().as_nanos()).unwrap_or(u64::MAX)
    }

    fn wall_nanos(&self) -> i64 {
        match SystemTime::now().duration_since(UNIX_EPOCH) {
            Ok(after) => i64::try_from(after.as_nanos()).unwrap_or(i64::MAX),
            Err(before) => i64::try_from(before.duration().as_nanos()).map_or(i64::MIN, |nanos| -nanos),
        }
    }

    fn fill_random(&self, buffer: &mut [u8]) -> Result<(), Unavailable> {
        getrandom::fill(buffer).map_err(|_| Unavailable)
    }

    fn page_size(&self) -> usize {
        pages::PAGE_SIZE
    }

    fn allocate_pages(&self, size: usize, alignment: usize) -> Option<NonNull<u8>> {
        pages::allocate(size, alignment)
    }

    unsafe fn release_pages(&self, start: NonNull<u8>, size: usize, alignment: usize) {
        // SAFETY: forwarded from the caller.
        unsafe { pages::release(start, size, alignment) }
    }

    unsafe fn discard_pages(&self, start: NonNull<u8>, size: usize) {
        // SAFETY: forwarded from the caller: the range is inside one allocation and nobody reads it.
        unsafe { start.as_ptr().write_bytes(0, size) }
    }

    fn current_stack(&self) -> Option<StackRange> {
        Some(stack::current())
    }

    fn idle(&self, nanos: u64) {
        std::thread::sleep(Duration::from_nanos(nanos))
    }

    fn threads(&self) -> Option<&dyn Threads> {
        Some(&self.threads)
    }

    fn fonts(&self) -> Option<&dyn Fonts> {
        Some(&self.fonts)
    }

    fn files(&self) -> Option<&dyn Files> {
        Some(&files::SystemFiles)
    }

    fn local_time_offset(&self, unix_seconds: i64) -> LocalTimeOffset {
        system::local_time_offset(unix_seconds)
    }

    fn memory_status(&self) -> Option<MemoryStatus> {
        system::memory_status()
    }

    fn processor_count(&self) -> usize {
        std::thread::available_parallelism().map_or(1, |count| count.get())
    }

    fn process_id(&self) -> u32 {
        std::process::id()
    }
}

/// Installs [`HOST`] as the default host when the program starts, before `main`. The function is placed in the
/// table of start-up functions that each executable format runs (ELF `.init_array`, Mach-O `__mod_init_func`, the
/// MSVC C runtime's `.CRT$XCU`); Rust keeps `#[used]` statics of every linked crate.
#[cfg(feature = "auto-install")]
mod auto_install {
    extern "C" fn install_at_start() {
        // A host already installed (another crate's default, or none of ours) is left in place.
        let _ = margen_platform::install_default(&super::HOST);
    }

    #[used]
    #[cfg_attr(any(target_os = "macos", target_os = "ios"), link_section = "__DATA,__mod_init_func")]
    #[cfg_attr(windows, link_section = ".CRT$XCU")]
    #[cfg_attr(not(any(target_os = "macos", target_os = "ios", windows)), link_section = ".init_array")]
    static INSTALL_AT_START: extern "C" fn() = install_at_start;
}
