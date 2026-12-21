//! The Unicode bidirectional algorithm (UAX #9).

use alloc::vec::Vec;

/// The Unicode bidirectional algorithm's result for one paragraph.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct BidiParagraph {
    /// The paragraph's embedding level: even is left to right, odd is right to left.
    pub level: u8,
    /// The resolved level of every byte of the paragraph's text (every byte of a character has its level).
    pub levels: Vec<u8>,
}

/// Run the bidirectional algorithm over `text`. `base_level` forces the paragraph level (0 or 1); `None` takes it
/// from the first strong character (rules P2 and P3). One entry per paragraph.
pub fn bidi_paragraphs(text: &str, base_level: Option<u8>) -> Vec<BidiParagraph> {
    let data = icu_properties::CodePointMapData::<icu_properties::props::BidiClass>::new();
    let level = base_level.map(unicode_bidi::Level::new).and_then(Result::ok);
    let info = unicode_bidi::BidiInfo::new_with_data_source(&data, text, level);
    info.paragraphs
        .iter()
        .map(|p| BidiParagraph {
            level: p.level.number(),
            levels: info.levels[p.range.clone()].iter().map(|l| l.number()).collect(),
        })
        .collect()
}

/// The bidirectional class of a character (`L`, `R`, `AL`, `EN`, ...), as its short Unicode name.
pub fn bidi_class(c: char) -> &'static str {
    use icu_properties::props::BidiClass;
    let class = icu_properties::CodePointMapData::<BidiClass>::new().get(c);
    icu_properties::PropertyNamesShort::<BidiClass>::new()
        .get(class)
        .unwrap_or("")
}
