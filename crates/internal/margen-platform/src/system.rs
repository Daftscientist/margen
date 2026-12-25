//! Facts about the machine and the process, each with an answer that is right when the host does not know.

use crate::host;

/// The difference between local time and UTC at one moment.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct LocalTimeOffset {
    /// Seconds to add to UTC to get local time, daylight saving included.
    pub seconds: i32,
    /// Whether daylight saving time is in force.
    pub daylight_saving: bool,
}

/// How much memory there is, and how much of it this process uses.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MemoryStatus {
    /// The machine's memory, in bytes.
    pub total: u64,
    /// The memory this process occupies, in bytes.
    pub used_by_process: u64,
}

/// How many threads can usefully run at once; at least 1.
pub fn processor_count() -> usize {
    host().processor_count().max(1)
}

/// The number of this process, for messages.
pub fn process_id() -> u32 {
    host().process_id()
}

/// The machine's memory and this process's share of it, if the host knows.
pub fn memory_status() -> Option<MemoryStatus> {
    host().memory_status()
}

/// The local time zone's offset at `unix_seconds` (seconds since 1970-01-01 00:00:00 UTC).
pub fn local_time_offset(unix_seconds: i64) -> LocalTimeOffset {
    host().local_time_offset(unix_seconds)
}
