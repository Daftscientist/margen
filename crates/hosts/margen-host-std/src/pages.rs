//! Memory pages from the global allocator.
//!
//! `std` has no virtual-memory calls, so pages are ordinary page-aligned allocations, committed from the start.
//! Discarding zeroes them in place (the memory is not returned to the system until it is released), and pages
//! cannot be protected; both are allowed by the platform interface.

use std::alloc::{self, Layout};
use std::ptr::NonNull;

/// The page size the engine is told. Apple's ARM processors use 16 KiB pages; the others 4 KiB.
pub(crate) const PAGE_SIZE: usize = if cfg!(all(target_vendor = "apple", target_arch = "aarch64")) { 16 * 1024 } else { 4 * 1024 };

pub(crate) fn allocate(size: usize, alignment: usize) -> Option<NonNull<u8>> {
    let layout = Layout::from_size_align(size, alignment).ok()?;
    if layout.size() == 0 {
        return None;
    }
    // SAFETY: the layout has a non-zero size.
    NonNull::new(unsafe { alloc::alloc_zeroed(layout) })
}

/// # Safety
/// `start`, `size` and `alignment` are those of one earlier `allocate`.
pub(crate) unsafe fn release(start: NonNull<u8>, size: usize, alignment: usize) {
    let layout = Layout::from_size_align(size, alignment).expect("released with the layout it was allocated with");
    // SAFETY: forwarded from the caller.
    unsafe { alloc::dealloc(start.as_ptr(), layout) }
}
