//! Installing a host: a default host yields to an explicit one until the platform is used, and stays after.
//! One test function, because the host is installed once per process.

use std::ptr::NonNull;

use margen_platform::{Platform, StackRange, Unavailable};

/// A host whose clock reads its own number, so the test can tell which host answers.
struct Numbered(u64);

impl Platform for Numbered {
    fn monotonic_nanos(&self) -> u64 {
        self.0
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

static FIRST_DEFAULT: Numbered = Numbered(1);
static SECOND_DEFAULT: Numbered = Numbered(2);
static EXPLICIT: Numbered = Numbered(3);
static LATE: Numbered = Numbered(4);

#[test]
fn default_then_explicit_then_fixed() {
    assert!(margen_platform::installed().is_none());
    let no_host = std::panic::catch_unwind(margen_platform::time::monotonic_nanos);
    assert!(no_host.is_err(), "using the platform with no host stops with a message");

    margen_platform::install_default(&FIRST_DEFAULT).unwrap();
    assert!(margen_platform::install_default(&SECOND_DEFAULT).is_err(), "the first default stays");
    assert_eq!(margen_platform::installed().unwrap().monotonic_nanos(), 1);

    // Nothing has used the default yet, so an explicit host replaces it.
    margen_platform::install(&EXPLICIT).unwrap();
    assert_eq!(margen_platform::time::monotonic_nanos(), 3);
    assert!(margen_platform::install(&LATE).is_err(), "an explicit host stays");
    assert!(margen_platform::install_default(&LATE).is_err());
    assert_eq!(margen_platform::time::monotonic_nanos(), 3);

    // A random source that fails is reported, not papered over.
    assert!(margen_platform::random::fill(&mut [0; 4]).is_err());
    assert!(margen_platform::random::fill(&mut []).is_ok(), "nothing asked, nothing to fail");
}
