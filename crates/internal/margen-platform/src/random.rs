//! Random bytes of cryptographic quality.

use crate::{host, Unavailable};

/// Fills `buffer` from the host's random source (see [`Platform::fill_random`](crate::Platform::fill_random)).
pub fn fill(buffer: &mut [u8]) -> Result<(), Unavailable> {
    if buffer.is_empty() {
        return Ok(());
    }
    host().fill_random(buffer)
}
