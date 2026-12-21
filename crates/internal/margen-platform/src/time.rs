//! Clocks.

use crate::host;

/// Nanoseconds on the host's monotonic clock (see [`Platform::monotonic_nanos`](crate::Platform::monotonic_nanos)).
pub fn monotonic_nanos() -> u64 {
    host().monotonic_nanos()
}

/// Nanoseconds since the Unix epoch on the host's wall clock (see [`Platform::wall_nanos`](crate::Platform::wall_nanos)).
pub fn wall_nanos() -> i64 {
    host().wall_nanos()
}

/// Lets the calling thread do nothing for `nanos` nanoseconds (see [`Platform::idle`](crate::Platform::idle)).
pub fn idle(nanos: u64) {
    host().idle(nanos)
}
