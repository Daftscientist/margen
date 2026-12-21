//! Clocks, random bytes, pages and stack bounds from the std host.

use std::time::{SystemTime, UNIX_EPOCH};

use margen_platform::{pages, random, stack, time};

#[test]
fn clocks() {
    let first = time::monotonic_nanos();
    std::thread::sleep(std::time::Duration::from_millis(2));
    let second = time::monotonic_nanos();
    assert!(second >= first + 2_000_000, "{first} then {second}");

    let wall = time::wall_nanos();
    let system = SystemTime::now().duration_since(UNIX_EPOCH).unwrap().as_nanos() as i64;
    assert!((system - wall).abs() < 5_000_000_000, "the wall clock is the system's");

    let before = time::monotonic_nanos();
    time::idle(1_000_000);
    assert!(time::monotonic_nanos() >= before + 1_000_000, "idle sleeps");
}

#[test]
fn random_bytes_come_from_the_system() {
    let mut a = [0u8; 32];
    let mut b = [0u8; 32];
    random::fill(&mut a).unwrap();
    random::fill(&mut b).unwrap();
    assert_ne!(a, b);
    assert_ne!(a, [0; 32]);
}

#[test]
fn pages_are_aligned_zeroed_and_discardable() {
    let page = pages::size();
    assert!(page.is_power_of_two() && page >= 4096);
    let start = pages::allocate(3 * page, 64 * 1024).unwrap();
    assert_eq!(start.as_ptr() as usize % (64 * 1024), 0);
    unsafe {
        let bytes = std::slice::from_raw_parts_mut(start.as_ptr(), 3 * page);
        assert!(bytes.iter().all(|&b| b == 0));
        bytes.fill(0x5A);
        pages::discard(start.add(page), page);
        let bytes = std::slice::from_raw_parts(start.as_ptr(), 3 * page);
        assert!(bytes[..page].iter().all(|&b| b == 0x5A));
        assert!(bytes[page..2 * page].iter().all(|&b| b == 0));
        pages::release(start, 3 * page, 64 * 1024);
    }
}

#[inline(never)]
fn deeper(depth: usize, range: margen_platform::StackRange) -> bool {
    let marker = [0u8; 64];
    let here = std::hint::black_box(&marker) as *const _ as usize;
    if depth == 0 {
        range.contains(here)
    } else {
        deeper(depth - 1, range)
    }
}

#[test]
fn stack_of_a_started_thread_is_its_own() {
    let handle = margen_platform::thread::spawn(
        1 << 20,
        Box::new(|| {
            let range = stack::current();
            assert!(range.size() >= 512 * 1024 && range.size() <= 1 << 20, "{range:?}");
            assert!(deeper(100, range), "deeper frames are inside the range");
            assert_eq!(stack::current(), range, "the range is fixed for the thread");
        }),
    )
    .unwrap();
    margen_platform::thread::join(handle).unwrap();
}

#[test]
fn stack_of_another_thread_is_assumed_small() {
    std::thread::spawn(|| {
        let range = stack::current();
        assert_eq!(range.size(), margen_host_std::FOREIGN_STACK_SIZE);
        assert!(deeper(10, range));
    })
    .join()
    .unwrap();
}
