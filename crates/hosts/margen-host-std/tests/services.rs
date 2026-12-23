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

#[test]
fn files_are_the_systems() {
    use margen_platform::{files, FileKind};

    let directory = std::env::temp_dir().join(format!("margen-host-std-files-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&directory);
    std::fs::create_dir_all(directory.join("inner")).unwrap();
    std::fs::write(directory.join("a.txt"), b"hello").unwrap();
    let path = |name: &str| directory.join(name).to_str().unwrap().to_owned();

    let info = files::info(&path("a.txt"), true).unwrap();
    assert_eq!((info.kind, info.size), (FileKind::Regular, 5));
    let modified = info.modified_nanos.unwrap();
    assert!((time::wall_nanos() - modified).abs() < 60_000_000_000, "written just now");
    assert_eq!(files::info(&path("inner"), true).unwrap().kind, FileKind::Directory);
    assert_eq!(files::info(&path("missing"), true), None);

    assert_eq!(files::read(&path("a.txt")).unwrap(), b"hello");
    assert_eq!(files::read(&path("missing")), None);

    let mut entries: Vec<_> = files::list(directory.to_str().unwrap()).unwrap().into_iter().map(|e| (e.name, e.kind)).collect();
    entries.sort_by(|a, b| a.0.cmp(&b.0));
    assert_eq!(entries, [("a.txt".to_owned(), FileKind::Regular), ("inner".to_owned(), FileKind::Directory)]);

    assert!(!files::remove(&path("inner")), "only files");
    assert!(files::remove(&path("a.txt")));
    assert!(!files::remove(&path("a.txt")), "already gone");
    std::fs::remove_dir_all(&directory).unwrap();
}

#[test]
fn the_machine_is_known() {
    use margen_platform::system;

    let memory = system::memory_status().expect("known on Linux, macOS and Windows");
    assert!(memory.total > 64 << 20, "{memory:?}");
    assert!(memory.used_by_process > 0 && memory.used_by_process < memory.total, "{memory:?}");
    assert!(system::processor_count() >= 1);
    assert_eq!(system::process_id(), std::process::id());

    // Every time zone is within a day of UTC, in whole minutes since 1972.
    for unix_seconds in [1_700_000_000, 1_720_000_000] {
        let offset = system::local_time_offset(unix_seconds);
        assert!(offset.seconds.abs() < 86_400 && offset.seconds % 60 == 0, "{offset:?}");
    }
}
