//! The engine's platform on the host with no std: single-threaded, deterministic, and every service answering.
//! The host library is `no_std`; only this test harness uses std. One test function, because the host is
//! installed once per process.

use margen_host_test::TestHost;
use margen_platform::sync::{Condvar, Mutex};
use margen_platform::{fonts, pages, random, stack, thread, time, FontData, FontFace, FontStyle, SpawnError};

static HOST: TestHost = TestHost::new();

#[test]
fn every_service_without_an_operating_system() {
    margen_platform::install(&HOST).unwrap();

    // Clocks move only when told to, or when the engine idles.
    assert_eq!(time::monotonic_nanos(), 0);
    assert_eq!(time::wall_nanos(), margen_host_test::DEFAULT_WALL_START);
    HOST.advance(1_500);
    assert_eq!(time::monotonic_nanos(), 1_500);
    time::idle(500);
    assert_eq!(time::monotonic_nanos(), 2_000);
    HOST.set_wall(0);
    assert_eq!(time::wall_nanos(), 0);

    // No threads: a timed wait passes the time instead of blocking.
    assert!(!thread::available());
    assert_eq!(thread::spawn(0, Box::new(|| {})), Err(SpawnError::Unsupported));
    let mutex = Mutex::new(Vec::<u32>::new());
    let condvar = Condvar::new();
    mutex.lock().push(1);
    let (guard, notified) = condvar.wait_timeout(mutex.lock(), 1_000_000);
    assert!(!notified);
    assert_eq!(*guard, [1]);
    assert_eq!(time::monotonic_nanos(), 1_002_000);
    drop(guard);

    // The same seed gives the same bytes.
    HOST.seed(7);
    let mut first = [0u8; 13];
    random::fill(&mut first).unwrap();
    HOST.seed(7);
    let mut second = [0u8; 13];
    random::fill(&mut second).unwrap();
    assert_eq!(first, second);
    assert_ne!(first, [0; 13]);

    // Pages come from the global allocator.
    let start = pages::allocate(10_000, 0).unwrap();
    assert_eq!(start.as_ptr() as usize % 4096, 0);
    unsafe { pages::release(start, 10_000, 0) };

    // The stack is the stated size below where it was first asked for.
    let range = stack::current();
    assert_eq!(range.size(), margen_host_test::DEFAULT_STACK_SIZE);
    assert!(inside(range, 20), "frames below the first question are inside the range");

    // Fonts are what the program adds.
    assert!(fonts::faces().is_empty());
    let face = FontFace { family: "Test Serif".into(), weight: 400, style: FontStyle::Normal, stretch: 100, index: 0, locator: String::new() };
    HOST.add_font(face, FontData::new(vec![1u8, 2, 3]));
    let faces = fonts::faces();
    assert_eq!(faces.len(), 1);
    assert_eq!(faces[0].family, "Test Serif");
    assert_eq!(fonts::load(&faces[0]).unwrap().bytes(), [1, 2, 3]);
}

#[inline(never)]
fn inside(range: margen_platform::StackRange, depth: usize) -> bool {
    let marker = [0u8; 32];
    let here = std::hint::black_box(&marker) as *const _ as usize;
    if depth == 0 { range.contains(here) } else { inside(range, depth - 1) }
}

#[test]
fn a_host_without_random_bytes_says_so() {
    use margen_platform::Platform;
    let host = TestHost::without_random();
    assert!(host.fill_random(&mut [0; 8]).is_err());
}
