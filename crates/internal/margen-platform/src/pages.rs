//! Memory pages, for the engine's own allocators.
//!
//! Memory for ordinary objects comes from the program's global allocator, not from here.

use core::ptr::NonNull;

use crate::{host, PageAccess};

/// The host's page size: a power of two, at most [`MAX_PAGE_SIZE`].
pub fn size() -> usize {
    let size = host().page_size();
    assert!(size.is_power_of_two() && size <= MAX_PAGE_SIZE, "margen-platform: the host's page size {size} is not a power of two up to 64 KiB");
    size
}

/// The largest page size the engine supports.
pub const MAX_PAGE_SIZE: usize = 64 * 1024;

/// Allocates zeroed pages (see [`Platform::allocate_pages`](crate::Platform::allocate_pages)). `size` is rounded
/// up to whole pages and `alignment` to at least one page.
pub fn allocate(size: usize, alignment: usize) -> Option<NonNull<u8>> {
    let page = self::size();
    let size = size.checked_add(page - 1)? & !(page - 1);
    let alignment = alignment.max(page).checked_next_power_of_two()?;
    if size == 0 {
        return None;
    }
    host().allocate_pages(size, alignment)
}

/// Gives back pages from [`allocate`].
///
/// # Safety
/// As [`Platform::release_pages`](crate::Platform::release_pages), with `size` and `alignment` as passed to
/// [`allocate`] (they are rounded the same way).
pub unsafe fn release(start: NonNull<u8>, size: usize, alignment: usize) {
    let page = self::size();
    let size = (size + page - 1) & !(page - 1);
    let alignment = alignment.max(page).next_power_of_two();
    // SAFETY: forwarded from the caller.
    unsafe { host().release_pages(start, size, alignment) }
}

/// Discards the contents of pages (see [`Platform::discard_pages`](crate::Platform::discard_pages)).
///
/// # Safety
/// As [`Platform::discard_pages`](crate::Platform::discard_pages).
pub unsafe fn discard(start: NonNull<u8>, size: usize) {
    // SAFETY: forwarded from the caller.
    unsafe { host().discard_pages(start, size) }
}

/// Changes page access if the host can (see [`Platform::protect_pages`](crate::Platform::protect_pages)).
///
/// # Safety
/// As [`Platform::protect_pages`](crate::Platform::protect_pages).
pub unsafe fn protect(start: NonNull<u8>, size: usize, access: PageAccess) -> bool {
    // SAFETY: forwarded from the caller.
    unsafe { host().protect_pages(start, size, access) }
}
