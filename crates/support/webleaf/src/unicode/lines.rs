//! Line breaking (UAX #14) with the CSS `line-break` and `word-break` tailorings.

use alloc::vec::Vec;
use icu_locale_core::LanguageIdentifier;

/// The CSS `line-break` property.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum LineBreak {
    Loose,
    Normal,
    #[default]
    Strict,
    Anywhere,
}

/// The CSS `word-break` property.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum WordBreak {
    #[default]
    Normal,
    BreakAll,
    KeepAll,
}

/// Tailoring of line breaking, as CSS Text defines it.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct LineBreakOptions<'a> {
    pub line_break: LineBreak,
    pub word_break: WordBreak,
    /// The language of the text (a BCP 47 tag such as `ja`); `loose` and `normal` allow more breaks in some of them.
    pub language: Option<&'a str>,
}

/// A place where a line may (or must) end.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct LineBreakOpportunity {
    /// Byte offset into the text; the break is before the character that starts there.
    pub offset: usize,
    /// A hard break (after a newline, say): the line must end here.
    pub mandatory: bool,
}

/// Every line break opportunity of `text`, in order, ending with the end of the text.
pub fn line_breaks(text: &str, options: LineBreakOptions<'_>) -> Vec<LineBreakOpportunity> {
    use icu_segmenter::options::{LineBreakOptions as Icu, LineBreakStrictness as S, LineBreakWordOption as W};
    use icu_segmenter::LineSegmenter;
    let language: Option<LanguageIdentifier> = options.language.and_then(|l| l.parse().ok());
    let mut icu = Icu::default();
    icu.strictness = Some(match options.line_break {
        LineBreak::Loose => S::Loose,
        LineBreak::Normal => S::Normal,
        LineBreak::Strict => S::Strict,
        LineBreak::Anywhere => S::Anywhere,
    });
    icu.word_option = Some(match options.word_break {
        WordBreak::Normal => W::Normal,
        WordBreak::BreakAll => W::BreakAll,
        WordBreak::KeepAll => W::KeepAll,
    });
    icu.content_locale = language.as_ref();
    let segmenter = LineSegmenter::new_auto(icu);
    let iter = segmenter.segment_str(text);
    let mut out = Vec::new();
    // ICU4X's stable API reports where a line may end, not whether it must. A break is mandatory after a hard line
    // break character (UAX #14 rules LB4 and LB5) and at the end of the text (LB3).
    for offset in iter {
        let mandatory = offset == text.len()
            || text[..offset]
                .chars()
                .next_back()
                .is_some_and(|c| matches!(c, '\n' | '\r' | '\u{B}' | '\u{C}' | '\u{85}' | '\u{2028}' | '\u{2029}'));
        out.push(LineBreakOpportunity { offset, mandatory });
    }
    out
}
