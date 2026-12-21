//! Grapheme cluster boundaries (UAX #29).

use alloc::vec::Vec;

/// Boundaries between user-perceived characters (extended grapheme clusters), including 0 and the end.
pub fn grapheme_boundaries(text: &str) -> Vec<usize> {
    icu_segmenter::GraphemeClusterSegmenter::new()
        .segment_str(text)
        .collect()
}
