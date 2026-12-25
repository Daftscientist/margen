//! The time zone and the memory of the machine, which Rust's `std` does not expose. Each system has its own calls,
//! all of them in libraries every program on it already links.

use margen_platform::{LocalTimeOffset, MemoryStatus};

/// C's `struct tm` as Linux (glibc and musl) and macOS declare it.
#[cfg(all(unix, target_pointer_width = "64"))]
#[repr(C)]
struct Tm {
    seconds: i32,
    minutes: i32,
    hours: i32,
    month_day: i32,
    month: i32,
    year: i32,
    week_day: i32,
    year_day: i32,
    daylight_saving: i32,
    offset: std::ffi::c_long,
    zone: *const std::ffi::c_char,
}

#[cfg(all(unix, target_pointer_width = "64"))]
pub fn local_time_offset(unix_seconds: i64) -> LocalTimeOffset {
    extern "C" {
        #[link_name = "localtime_r"]
        fn localtime_r(time: *const i64, result: *mut Tm) -> *mut Tm;
    }
    // SAFETY: all zeroes is a valid Tm.
    let mut local: Tm = unsafe { std::mem::zeroed() };
    // SAFETY: both pointers are valid; time_t is 64 bits on every 64-bit unix.
    if unsafe { localtime_r(&unix_seconds, &mut local) }.is_null() {
        return LocalTimeOffset::default();
    }
    LocalTimeOffset { seconds: local.offset as i32, daylight_saving: local.daylight_saving > 0 }
}

/// UTC: how many bits a `time_t` has differs between the 32-bit systems.
#[cfg(all(unix, not(target_pointer_width = "64")))]
pub fn local_time_offset(_unix_seconds: i64) -> LocalTimeOffset {
    LocalTimeOffset::default()
}

#[cfg(windows)]
pub fn local_time_offset(unix_seconds: i64) -> LocalTimeOffset {
    /// C's `struct tm` in the Windows C runtime.
    #[repr(C)]
    #[derive(Default)]
    struct Tm {
        seconds: i32,
        minutes: i32,
        hours: i32,
        month_day: i32,
        month: i32,
        year: i32,
        week_day: i32,
        year_day: i32,
        daylight_saving: i32,
    }
    extern "C" {
        fn _localtime64_s(result: *mut Tm, time: *const i64) -> i32;
        fn _mkgmtime64(time: *mut Tm) -> i64;
    }
    let mut local = Tm::default();
    // SAFETY: both pointers are valid.
    if unsafe { _localtime64_s(&mut local, &unix_seconds) } != 0 {
        return LocalTimeOffset::default();
    }
    let daylight_saving = local.daylight_saving > 0;
    // Local time read as if it were UTC is off by exactly the offset.
    // SAFETY: the pointer is valid.
    let as_utc = unsafe { _mkgmtime64(&mut local) };
    if as_utc == -1 {
        return LocalTimeOffset::default();
    }
    LocalTimeOffset { seconds: (as_utc - unix_seconds) as i32, daylight_saving }
}

#[cfg(target_os = "linux")]
pub fn memory_status() -> Option<MemoryStatus> {
    /// The number, in bytes, of a line such as "MemTotal:       16384 kB".
    fn kilobytes(file: &str, name: &str) -> Option<u64> {
        let text = std::fs::read_to_string(file).ok()?;
        let line = text.lines().find_map(|line| line.strip_prefix(name))?;
        Some(line.trim().trim_end_matches("kB").trim().parse::<u64>().ok()? * 1024)
    }
    // The machine's memory does not change; the process's part is read each time.
    static TOTAL: std::sync::OnceLock<Option<u64>> = std::sync::OnceLock::new();
    let total = (*TOTAL.get_or_init(|| kilobytes("/proc/meminfo", "MemTotal:")))?;
    Some(MemoryStatus { total, used_by_process: kilobytes("/proc/self/status", "VmRSS:")? })
}

#[cfg(target_os = "macos")]
pub fn memory_status() -> Option<MemoryStatus> {
    use std::ffi::{c_char, c_int, c_void};
    /// `struct rusage_info_v0` of <sys/resource.h>.
    #[repr(C)]
    #[derive(Default)]
    struct ResourceUsage {
        uuid: [u8; 16],
        user_time: u64,
        system_time: u64,
        idle_wakeups: u64,
        interrupt_wakeups: u64,
        page_ins: u64,
        wired_size: u64,
        resident_size: u64,
        footprint: u64,
        process_start: u64,
        process_exit: u64,
    }
    extern "C" {
        fn sysctlbyname(name: *const c_char, old: *mut c_void, old_length: *mut usize, new: *mut c_void, new_length: usize) -> c_int;
        fn proc_pid_rusage(pid: c_int, flavor: c_int, buffer: *mut ResourceUsage) -> c_int;
    }
    let mut total = 0u64;
    let mut length = size_of::<u64>();
    // SAFETY: hw.memsize is a 64-bit number, for which `total` has room; nothing is set.
    if unsafe { sysctlbyname(c"hw.memsize".as_ptr(), (&raw mut total).cast(), &mut length, std::ptr::null_mut(), 0) } != 0 {
        return None;
    }
    let mut usage = ResourceUsage::default();
    // SAFETY: flavor 0 (RUSAGE_INFO_V0) fills a ResourceUsage.
    if unsafe { proc_pid_rusage(std::process::id() as c_int, 0, &mut usage) } != 0 {
        return None;
    }
    Some(MemoryStatus { total, used_by_process: usage.footprint })
}

#[cfg(windows)]
pub fn memory_status() -> Option<MemoryStatus> {
    use std::ffi::c_void;
    /// `MEMORYSTATUSEX`.
    #[repr(C)]
    #[derive(Default)]
    struct GlobalMemory {
        length: u32,
        load: u32,
        total_physical: u64,
        available_physical: u64,
        total_page_file: u64,
        available_page_file: u64,
        total_virtual: u64,
        available_virtual: u64,
        available_extended_virtual: u64,
    }
    /// `PROCESS_MEMORY_COUNTERS`.
    #[repr(C)]
    #[derive(Default)]
    struct ProcessMemory {
        length: u32,
        page_faults: u32,
        peak_working_set: usize,
        working_set: usize,
        peak_paged_pool: usize,
        paged_pool: usize,
        peak_nonpaged_pool: usize,
        nonpaged_pool: usize,
        page_file: usize,
        peak_page_file: usize,
    }
    #[link(name = "kernel32")]
    extern "system" {
        fn GlobalMemoryStatusEx(status: *mut GlobalMemory) -> i32;
        fn GetCurrentProcess() -> *mut c_void;
        fn K32GetProcessMemoryInfo(process: *mut c_void, counters: *mut ProcessMemory, length: u32) -> i32;
    }
    let mut machine = GlobalMemory { length: size_of::<GlobalMemory>() as u32, ..Default::default() };
    let mut process = ProcessMemory { length: size_of::<ProcessMemory>() as u32, ..Default::default() };
    // SAFETY: both structures carry their own size, and the current process's handle is always valid.
    let known = unsafe {
        GlobalMemoryStatusEx(&mut machine) != 0 && K32GetProcessMemoryInfo(GetCurrentProcess(), &mut process, process.length) != 0
    };
    known.then_some(MemoryStatus { total: machine.total_physical, used_by_process: process.working_set as u64 })
}

#[cfg(not(any(target_os = "linux", target_os = "macos", windows)))]
pub fn memory_status() -> Option<MemoryStatus> {
    None
}
