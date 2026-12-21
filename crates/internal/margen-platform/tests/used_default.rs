//! A default host that the engine has used stays: an explicit install afterwards fails rather than swapping hosts
//! under running code.

use std::ptr::NonNull;

use margen_platform::{Platform, StackRange, Unavailable};

struct Fixed;

impl Platform for Fixed {
    fn monotonic_nanos(&self) -> u64 {
        42
    }
    fn wall_nanos(&self) -> i64 {
        0
    }
    fn fill_random(&self, _: &mut [u8]) -> Result<(), Unavailable> {
        Err(Unavailable)
    }
    fn page_size(&self) -> usize {
        4096
    }
    fn allocate_pages(&self, _: usize, _: usize) -> Option<NonNull<u8>> {
        None
    }
    unsafe fn release_pages(&self, _: NonNull<u8>, _: usize, _: usize) {}
    unsafe fn discard_pages(&self, _: NonNull<u8>, _: usize) {}
    fn current_stack(&self) -> Option<StackRange> {
        None
    }
    fn idle(&self, _: u64) {}
}

static DEFAULT: Fixed = Fixed;
static LATE: Fixed = Fixed;

#[test]
fn used_default_is_fixed() {
    margen_platform::install_default(&DEFAULT).unwrap();
    assert_eq!(margen_platform::time::monotonic_nanos(), 42);
    assert_eq!(margen_platform::install(&LATE), Err(margen_platform::AlreadyInstalled));
}
