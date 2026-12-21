//! The bounds of the current thread's stack.
//!
//! Stacks grow downwards on every processor the engine supports (x86, ARM, RISC-V, and the shadow stack of
//! WebAssembly), so a stack is the addresses from `limit` (lowest usable) up to `origin` (where it starts).

use crate::host;

/// The usable part of a thread's stack: from `limit` (inclusive, the lowest address recursion may reach) up to
/// `origin` (exclusive, where the stack starts).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct StackRange {
    /// Where the stack starts: its highest address, exclusive.
    pub origin: usize,
    /// The lowest address the thread may use.
    pub limit: usize,
}

impl StackRange {
    /// The range of `size` bytes just below `origin`.
    pub const fn below(origin: usize, size: usize) -> Self {
        StackRange { origin, limit: origin.saturating_sub(size) }
    }

    /// The `size` bytes below the caller's current stack position. A host that only knows how large a thread's
    /// stack is (not where it starts) can use this at the start of the thread: everything above the caller is
    /// left out, so the range is never larger than the real one as long as `size` is not.
    #[inline(never)]
    pub fn below_here(size: usize) -> Self {
        let marker = 0u8;
        let here = core::hint::black_box(&marker) as *const u8 as usize;
        Self::below(here, size)
    }

    /// Its size in bytes.
    pub const fn size(&self) -> usize {
        self.origin - self.limit
    }

    /// Whether `address` is inside the range.
    pub const fn contains(&self, address: usize) -> bool {
        address < self.origin && address >= self.limit
    }
}

/// What the engine assumes of a thread whose host cannot tell its stack: this many bytes below the point where
/// the engine first asked. Small on purpose, so that it is not larger than any real thread's stack.
pub const ASSUMED_STACK_SIZE: usize = 128 * 1024;

/// The calling thread's stack as the host reports it, or, when the host cannot tell, the
/// [`ASSUMED_STACK_SIZE`] bytes below the caller.
pub fn current() -> StackRange {
    match host().current_stack() {
        Some(range) => range,
        None => StackRange::below_here(ASSUMED_STACK_SIZE),
    }
}
