//! Clocks.

use core::ops::{Add, AddAssign, Sub};
use core::time::Duration;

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

/// A point on the host's monotonic clock, in nanoseconds from the host's origin: the `core` counterpart of
/// `std::time::Instant`, for programs and engine code with no `std`.
///
/// Like `std::time::Instant` it is only compared with and measured against other instants of the same clock; unlike
/// it, the count is visible ([`as_nanos`](Self::as_nanos)), because a host with a clock of its own (a test, a
/// recording being replayed) makes instants from its own counts.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub struct Instant(u64);

impl Instant {
    /// The current time on the host's monotonic clock.
    pub fn now() -> Instant {
        Instant(monotonic_nanos())
    }

    /// The instant `nanos` nanoseconds after the clock's origin.
    pub const fn from_nanos(nanos: u64) -> Instant {
        Instant(nanos)
    }

    /// Nanoseconds since the clock's origin.
    pub const fn as_nanos(self) -> u64 {
        self.0
    }

    /// The time from `earlier` to this instant, or `None` if `earlier` is later.
    pub fn checked_duration_since(self, earlier: Instant) -> Option<Duration> {
        self.0.checked_sub(earlier.0).map(Duration::from_nanos)
    }

    /// The time from `earlier` to this instant, or zero if `earlier` is later.
    pub fn saturating_duration_since(self, earlier: Instant) -> Duration {
        self.checked_duration_since(earlier).unwrap_or(Duration::ZERO)
    }

    /// This instant moved forward by `duration`, or `None` past the end of the clock.
    pub fn checked_add(self, duration: Duration) -> Option<Instant> {
        u64::try_from(duration.as_nanos()).ok().and_then(|nanos| self.0.checked_add(nanos)).map(Instant)
    }

    /// This instant moved back by `duration`, or `None` before the clock's origin.
    pub fn checked_sub(self, duration: Duration) -> Option<Instant> {
        u64::try_from(duration.as_nanos()).ok().and_then(|nanos| self.0.checked_sub(nanos)).map(Instant)
    }
}

impl Add<Duration> for Instant {
    type Output = Instant;

    /// # Panics
    /// Past the end of the clock (about 584 years after its origin).
    fn add(self, duration: Duration) -> Instant {
        self.checked_add(duration).expect("margen-platform: an instant past the end of the clock")
    }
}

impl AddAssign<Duration> for Instant {
    fn add_assign(&mut self, duration: Duration) {
        *self = *self + duration;
    }
}

impl Sub<Duration> for Instant {
    type Output = Instant;

    /// # Panics
    /// Before the clock's origin.
    fn sub(self, duration: Duration) -> Instant {
        self.checked_sub(duration).expect("margen-platform: an instant before the clock's origin")
    }
}

impl Sub<Instant> for Instant {
    type Output = Duration;

    /// The time from `earlier` to this instant, or zero if `earlier` is later (as `std::time::Instant` does).
    fn sub(self, earlier: Instant) -> Duration {
        self.saturating_duration_since(earlier)
    }
}
