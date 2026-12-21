//! Word and sentence boundaries (UAX #29).

use alloc::vec::Vec;

/// A word boundary, with whether the text before it is a word (letters, numbers, ideographs) rather than space or
/// punctuation.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct WordBoundary {
    pub offset: usize,
    pub is_word_like: bool,
}

/// Word boundaries (UAX #29, with dictionary or model segmentation for Chinese, Japanese, Thai, Lao, Khmer and
/// Burmese), including 0 and the end. `is_word_like` describes the segment that ends at `offset`.
pub fn word_boundaries(text: &str) -> Vec<WordBoundary> {
    use icu_segmenter::options::WordBreakInvariantOptions;
    let segmenter = icu_segmenter::WordSegmenter::new_auto(WordBreakInvariantOptions::default());
    let mut iter = segmenter.segment_str(text);
    let mut out = Vec::new();
    while let Some(offset) = iter.next() {
        out.push(WordBoundary {
            offset,
            is_word_like: iter.is_word_like(),
        });
    }
    out
}

/// Sentence boundaries, including 0 and the end.
pub fn sentence_boundaries(text: &str) -> Vec<usize> {
    use icu_segmenter::options::SentenceBreakInvariantOptions;
    icu_segmenter::SentenceSegmenter::new(SentenceBreakInvariantOptions::default())
        .segment_str(text)
        .collect()
}
