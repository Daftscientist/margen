//! A [Margen platform](margen_platform) host with no `std` and no operating system.
//!
//! It is what a test, a deterministic tool or a program on bare hardware installs, and it proves that the engine
//! needs nothing from an operating system:
//!
//! | Service | What this host gives |
//! |---|---|
//! | Threads | none: the engine runs single-threaded |
//! | Clocks | a monotonic clock and a wall clock that move only when the program calls [`TestHost::advance`] (or the engine idles) |
//! | Random bytes | a deterministic sequence from a seed, **not** random; or none at all ([`TestHost::without_random`]) |
//! | Memory pages | the program's global allocator |
//! | Stack bounds | a size the program states, below the point where the engine first asks |
//! | Fonts | the faces the program adds with [`TestHost::add_font`] |
//!
//! ```
//! use margen_host_test::TestHost;
//!
//! static HOST: TestHost = TestHost::new();
//! margen_platform::install(&HOST).unwrap();
//! let start = margen_platform::time::monotonic_nanos();
//! HOST.advance(1_000_000);
//! assert_eq!(margen_platform::time::monotonic_nanos(), start + 1_000_000);
//! assert!(!margen_platform::thread::available());
//! ```
#![no_std]
#![deny(unsafe_op_in_unsafe_fn)]

extern crate alloc;

use alloc::alloc::{alloc_zeroed, dealloc, Layout};
use alloc::vec::Vec;
use core::ptr::NonNull;
use core::sync::atomic::{AtomicBool, Ordering};

use margen_platform::{FontData, FontFace, Fonts, Platform, StackRange, Unavailable};

/// 2026-01-01 00:00:00 UTC, where the wall clock starts unless the program sets it.
pub const DEFAULT_WALL_START: i64 = 1_767_225_600 * 1_000_000_000;

/// The stack the engine is told about unless the program states another size.
pub const DEFAULT_STACK_SIZE: usize = 256 * 1024;

/// The host. Build it in a `static` with [`TestHost::new`] and install it with [`margen_platform::install`].
pub struct TestHost {
    // One lock for the 64-bit values: the 32-bit processors this host targets have no 64-bit atomics.
    state: SpinLock<State>,
    random_available: AtomicBool,
    fonts: TestFonts,
}

struct State {
    monotonic: u64,
    wall: i64,
    random: u64,
    stack_size: usize,
    /// Where the stack is measured from: the point where the engine first asked (0 until then).
    stack_origin: usize,
}

impl TestHost {
    /// Clocks at 0 and [`DEFAULT_WALL_START`], the deterministic byte sequence from seed 0, and no fonts.
    pub const fn new() -> Self {
        TestHost {
            state: SpinLock::new(State {
                monotonic: 0,
                wall: DEFAULT_WALL_START,
                random: 0,
                stack_size: DEFAULT_STACK_SIZE,
                stack_origin: 0,
            }),
            random_available: AtomicBool::new(true),
            fonts: TestFonts { faces: SpinLock::new(Vec::new()) },
        }
    }

    /// A host whose random source fails, as a host with no secure source must: for testing that the engine
    /// copes.
    pub const fn without_random() -> Self {
        let mut host = Self::new();
        host.random_available = AtomicBool::new(false);
        host
    }

    /// Moves both clocks forward by `nanos`.
    pub fn advance(&self, nanos: u64) {
        let mut state = self.state.lock();
        state.monotonic = state.monotonic.saturating_add(nanos);
        state.wall = state.wall.saturating_add(i64::try_from(nanos).unwrap_or(i64::MAX));
    }

    /// Sets the wall clock (nanoseconds since the Unix epoch). The monotonic clock is not changed.
    pub fn set_wall(&self, nanos: i64) {
        self.state.lock().wall = nanos;
    }

    /// Restarts the deterministic byte sequence from `seed`.
    pub fn seed(&self, seed: u64) {
        self.state.lock().random = seed;
    }

    /// The stack size the engine is told about, in bytes, measured below the point where it next asks.
    pub fn set_stack_size(&self, size: usize) {
        let mut state = self.state.lock();
        state.stack_size = size;
        state.stack_origin = 0;
    }

    /// Adds a font face, with its bytes, to the fonts the host offers. `face.locator` is replaced by the host's own.
    pub fn add_font(&self, mut face: FontFace, data: FontData) {
        let mut faces = self.fonts.faces.lock();
        face.locator = alloc::format!("test-font-{}", faces.len());
        faces.push((face, data));
    }

    /// The next 8 bytes of the deterministic sequence (SplitMix64).
    fn next_u64(&self) -> u64 {
        let mut state = self.state.lock();
        state.random = state.random.wrapping_add(0x9E37_79B9_7F4A_7C15);
        let mut z = state.random;
        z = (z ^ (z >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
        z ^ (z >> 31)
    }
}

impl Default for TestHost {
    fn default() -> Self {
        Self::new()
    }
}

impl Platform for TestHost {
    fn monotonic_nanos(&self) -> u64 {
        self.state.lock().monotonic
    }

    fn wall_nanos(&self) -> i64 {
        self.state.lock().wall
    }

    /// Deterministic bytes. Not random: never use this host where secrets matter.
    fn fill_random(&self, buffer: &mut [u8]) -> Result<(), Unavailable> {
        if !self.random_available.load(Ordering::Relaxed) {
            return Err(Unavailable);
        }
        for chunk in buffer.chunks_mut(8) {
            let bytes = self.next_u64().to_le_bytes();
            chunk.copy_from_slice(&bytes[..chunk.len()]);
        }
        Ok(())
    }

    fn page_size(&self) -> usize {
        4096
    }

    fn allocate_pages(&self, size: usize, alignment: usize) -> Option<NonNull<u8>> {
        let layout = Layout::from_size_align(size, alignment).ok()?;
        if layout.size() == 0 {
            return None;
        }
        // SAFETY: the layout has a non-zero size.
        NonNull::new(unsafe { alloc_zeroed(layout) })
    }

    unsafe fn release_pages(&self, start: NonNull<u8>, size: usize, alignment: usize) {
        let layout = Layout::from_size_align(size, alignment).expect("released with the layout it was allocated with");
        // SAFETY: the caller passes an allocation from allocate_pages with its layout.
        unsafe { dealloc(start.as_ptr(), layout) }
    }

    unsafe fn discard_pages(&self, start: NonNull<u8>, size: usize) {
        // SAFETY: the caller passes a range inside one allocation that nobody reads.
        unsafe { start.as_ptr().write_bytes(0, size) }
    }

    fn current_stack(&self) -> Option<StackRange> {
        let mut state = self.state.lock();
        if state.stack_origin == 0 {
            state.stack_origin = StackRange::below_here(state.stack_size).origin;
        }
        Some(StackRange::below(state.stack_origin, state.stack_size))
    }

    /// Nothing else can happen while the only thread idles, so time simply passes.
    fn idle(&self, nanos: u64) {
        self.advance(nanos);
    }

    fn fonts(&self) -> Option<&dyn Fonts> {
        Some(&self.fonts)
    }
}

struct TestFonts {
    faces: SpinLock<Vec<(FontFace, FontData)>>,
}

impl Fonts for TestFonts {
    fn faces(&self) -> Vec<FontFace> {
        self.faces.lock().iter().map(|(face, _)| face.clone()).collect()
    }

    fn load(&self, face: &FontFace) -> Option<FontData> {
        self.faces.lock().iter().find(|(known, _)| known.locator == face.locator).map(|(_, data)| data.clone())
    }
}

/// A lock of its own, so that the host works before (and without) being installed: the platform's locks are the
/// installed host's.
struct SpinLock<T> {
    locked: AtomicBool,
    value: core::cell::UnsafeCell<T>,
}

// SAFETY: `locked` gives exclusive access to the value.
unsafe impl<T: Send> Sync for SpinLock<T> {}

impl<T> SpinLock<T> {
    const fn new(value: T) -> Self {
        SpinLock { locked: AtomicBool::new(false), value: core::cell::UnsafeCell::new(value) }
    }

    fn lock(&self) -> SpinGuard<'_, T> {
        while self.locked.compare_exchange_weak(false, true, Ordering::Acquire, Ordering::Relaxed).is_err() {
            core::hint::spin_loop();
        }
        SpinGuard { lock: self }
    }
}

struct SpinGuard<'a, T> {
    lock: &'a SpinLock<T>,
}

impl<T> core::ops::Deref for SpinGuard<'_, T> {
    type Target = T;
    fn deref(&self) -> &T {
        // SAFETY: the guard holds the lock.
        unsafe { &*self.lock.value.get() }
    }
}

impl<T> core::ops::DerefMut for SpinGuard<'_, T> {
    fn deref_mut(&mut self) -> &mut T {
        // SAFETY: the guard holds the lock.
        unsafe { &mut *self.lock.value.get() }
    }
}

impl<T> Drop for SpinGuard<'_, T> {
    fn drop(&mut self) {
        self.lock.locked.store(false, Ordering::Release);
    }
}
