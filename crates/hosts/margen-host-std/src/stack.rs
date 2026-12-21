//! Stack bounds.
//!
//! `std` cannot say where a thread's stack is. The threads this host starts know their size, so their range is
//! measured from the top of the thread's first function. For any other thread (the program's main thread, a
//! thread started without this host) the range is [`FOREIGN_STACK_SIZE`] below the point where the engine first
//! asked: smaller than any real stack on the supported systems, so recursion checks stop early rather than late.

use std::cell::Cell;

use margen_platform::StackRange;

/// The stack assumed for a thread this host did not start: 256 KiB, a quarter of the smallest default main-thread
/// stack of the supported systems (1 MiB on Windows).
pub const FOREIGN_STACK_SIZE: usize = 256 * 1024;

/// Room left for what sits above a started thread's first function (the runtime's start-up frames and
/// thread-local data) and for the guard page.
const TOP_RESERVE: usize = 64 * 1024;

thread_local! {
    static STACK: Cell<Option<StackRange>> = const { Cell::new(None) };
}

/// Records the stack of a thread this host started, at the top of its first function.
#[inline(never)]
pub(crate) fn enter_started_thread(stack_size: usize) {
    let usable = stack_size.saturating_sub(TOP_RESERVE).max(stack_size / 2);
    STACK.with(|stack| stack.set(Some(StackRange::below_here(usable))));
}

pub(crate) fn current() -> StackRange {
    STACK
        .try_with(|stack| match stack.get() {
            Some(range) => range,
            None => {
                let range = StackRange::below_here(FOREIGN_STACK_SIZE);
                stack.set(Some(range));
                range
            }
        })
        // While the thread is ending, its thread-local data may be gone: measure from here.
        .unwrap_or_else(|_| StackRange::below_here(FOREIGN_STACK_SIZE / 4))
}
