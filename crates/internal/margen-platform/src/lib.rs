//! Everything the Margen engine needs from outside, as one interface the host implements.
//!
//! The engine's crates are independent of the operating system and the processor: none of them includes an OS
//! header or uses Rust's `std`. What only the system around the engine can give (threads, locks, clocks, memory
//! pages, the bounds of the current stack, installed fonts, files, the time zone and random bytes) the engine asks for
//! here, and the program supplies it by installing a [`Platform`]: a *host*.
//!
//! - **Ready-made hosts** live outside the engine. `margen-host-std` implements this interface with Rust's `std` for
//!   Linux, macOS and Windows; `margen-host-test` is a host with no `std` at all, single-threaded, with a clock the
//!   program moves, for tests and for proving that the engine runs without an operating system.
//! - **Threads are optional.** A host that gives none ([`Platform::threads`] returns `None`) gets a single-threaded
//!   engine: locks become checks that nothing waits on itself, thread-local storage becomes one table, and the
//!   engine never asks for a second thread.
//! - **Two ways in.** Rust code uses the functions and types of this crate ([`time`], [`random`], [`pages`],
//!   [`stack`], [`thread`], [`sync`], [`tls`], [`fonts`], [`files`], [`system`]). C and C++ code (WebKit's WTF) calls
//!   the same functions through the C header `include/margen/platform.h`, whose functions are defined in Rust in this crate.
//!
//! # Installing a host
//!
//! A host is installed once per process, before the engine is first used, with [`install`]. A host may also
//! install itself as the *default* ([`install_default`]), which an explicit [`install`] replaces as long as nothing
//! has used the platform yet; `margen-host-std` does that when it is linked in, so that programs and tests on an
//! ordinary operating system need no set-up. Using the engine with no host installed stops the program with a
//! message saying so.
//!
//! ```
//! # struct MyHost;
//! # impl margen_platform::Platform for MyHost {
//! #     fn monotonic_nanos(&self) -> u64 { 0 }
//! #     fn wall_nanos(&self) -> i64 { 0 }
//! #     fn fill_random(&self, _: &mut [u8]) -> Result<(), margen_platform::Unavailable> { Err(margen_platform::Unavailable) }
//! #     fn page_size(&self) -> usize { 4096 }
//! #     fn allocate_pages(&self, _: usize, _: usize) -> Option<core::ptr::NonNull<u8>> { None }
//! #     unsafe fn release_pages(&self, _: core::ptr::NonNull<u8>, _: usize, _: usize) {}
//! #     unsafe fn discard_pages(&self, _: core::ptr::NonNull<u8>, _: usize) {}
//! #     fn current_stack(&self) -> Option<margen_platform::StackRange> { None }
//! #     fn idle(&self, _: u64) {}
//! # }
//! static HOST: MyHost = MyHost;
//! margen_platform::install(&HOST).expect("installed once, before the engine is used");
//! ```
#![no_std]
#![deny(unsafe_op_in_unsafe_fn)]

extern crate alloc;

mod ffi;
pub mod files;
pub mod fonts;
mod host;
pub mod pages;
pub mod random;
mod single;
pub mod stack;
pub mod sync;
pub mod system;
pub mod thread;
pub mod time;
pub mod tls;

pub use files::{DirectoryEntry, FileInfo, FileKind, Files};
pub use fonts::{FontData, FontFace, FontStyle, Fonts};
pub use host::{host, install, install_default, installed, AlreadyInstalled};
pub use stack::StackRange;
pub use time::Instant;
pub use thread::{JoinError, PanicPayload, SpawnError, ThreadHandle, Threads};
pub use system::{LocalTimeOffset, MemoryStatus};
pub use sync::{Condvar, Mutex, Once, OnceLock, RawCondvar, RawMutex};
pub use tls::{TlsDestructor, TlsKey};

use core::ptr::NonNull;

/// A service the host does not provide.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Unavailable;

impl core::fmt::Display for Unavailable {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.write_str("the platform host does not provide this service")
    }
}

/// How pages may be accessed, for [`Platform::protect_pages`].
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum PageAccess {
    /// Neither read nor written: touching the pages is a fault (a guard region).
    None,
    /// Read only.
    Read,
    /// Read and written.
    ReadWrite,
}

/// What the engine needs from the system around it. A program installs one implementation with [`install`].
///
/// Every method may be called from any thread the engine runs on, so an implementation is [`Sync`]. Methods
/// that cannot fail have no error: a host that cannot give the time, for example, cannot run the engine.
pub trait Platform: Sync {
    /// Nanoseconds on a clock that never goes backwards and is not changed by adjusting the wall clock. Its
    /// origin is the host's choice (boot, process start, zero for a test host).
    fn monotonic_nanos(&self) -> u64;

    /// The wall clock: nanoseconds since 1970-01-01 00:00:00 UTC, negative before it. It can jump when the
    /// system's time is set.
    fn wall_nanos(&self) -> i64;

    /// Fills `buffer` with random bytes of cryptographic quality, or fails. A host with no such source returns
    /// [`Unavailable`] rather than weaker bytes: the engine uses these for secrets, such as hash table salts.
    fn fill_random(&self, buffer: &mut [u8]) -> Result<(), Unavailable>;

    /// The size of a memory page: a power of two, at most 64 KiB. [`allocate_pages`](Self::allocate_pages),
    /// [`discard_pages`](Self::discard_pages) and [`protect_pages`](Self::protect_pages) work in multiples of it.
    fn page_size(&self) -> usize;

    /// Allocates `size` bytes of pages aligned to `alignment`, reading as zero. `size` is a multiple of the page
    /// size and `alignment` a power of two no smaller than it. `None` when the memory is not available.
    fn allocate_pages(&self, size: usize, alignment: usize) -> Option<NonNull<u8>>;

    /// Gives back pages from [`allocate_pages`](Self::allocate_pages).
    ///
    /// # Safety
    /// `start`, `size` and `alignment` are exactly those of one earlier allocation, which nothing uses any more.
    unsafe fn release_pages(&self, start: NonNull<u8>, size: usize, alignment: usize);

    /// Says that the contents of these pages are no longer needed: the host may take the memory back, and the
    /// pages read as zero afterwards. They stay allocated.
    ///
    /// # Safety
    /// The range is page-aligned and inside one allocation, and nothing reads the old contents.
    unsafe fn discard_pages(&self, start: NonNull<u8>, size: usize);

    /// Changes how pages may be accessed, if the host can. Returns `false` when it cannot (no memory
    /// protection), which the engine accepts: protection only turns a bug into a fault sooner.
    ///
    /// The pages are those of an [`allocate_pages`](Self::allocate_pages) allocation, or page-aligned memory of
    /// the program itself: WTF makes its configuration page (a page-aligned global) read-only once start-up is
    /// over.
    ///
    /// # Safety
    /// The range is page-aligned and inside one allocation or one page-aligned global, and nothing accesses it in
    /// a way the new access forbids.
    unsafe fn protect_pages(&self, start: NonNull<u8>, size: usize, access: PageAccess) -> bool {
        let _ = (start, size, access);
        false
    }

    /// The stack of the calling thread, so that deep recursion (parsing a deeply nested document, for example)
    /// can stop before it overflows. A range smaller than the real stack is safe; a larger one is not. `None`
    /// when the host cannot tell; the engine then assumes a small stack (see [`stack::current`]).
    fn current_stack(&self) -> Option<StackRange>;

    /// The calling thread has nothing to do for `nanos` nanoseconds. A host with threads sleeps; a test host may
    /// move its clock forward instead. With no threads this is how a timed wait passes.
    fn idle(&self, nanos: u64);

    /// The host's threads, or `None` for a single-threaded engine.
    fn threads(&self) -> Option<&dyn Threads> {
        None
    }

    /// The fonts installed on the system, or `None` when the host offers none (documents then use the fonts
    /// they load themselves).
    fn fonts(&self) -> Option<&dyn Fonts> {
        None
    }

    /// The files a document may name, or `None` when documents have no files: every path then names nothing.
    fn files(&self) -> Option<&dyn Files> {
        None
    }

    /// The local time zone's offset from UTC at `unix_seconds` (seconds since 1970-01-01 00:00:00 UTC). A host
    /// that does not know the time zone keeps this answer: local time is UTC.
    fn local_time_offset(&self, unix_seconds: i64) -> LocalTimeOffset {
        let _ = unix_seconds;
        LocalTimeOffset::default()
    }

    /// The machine's memory and this process's share of it. `None` when the host cannot tell; the engine then
    /// never thinks it is short of memory by itself, and the program says so when it is.
    fn memory_status(&self) -> Option<MemoryStatus> {
        None
    }

    /// How many threads can usefully run at once.
    fn processor_count(&self) -> usize {
        1
    }

    /// The number of this process, which the engine puts in messages.
    fn process_id(&self) -> u32 {
        1
    }
}
