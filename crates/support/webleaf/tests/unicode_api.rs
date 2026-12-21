//! The adapter's own behaviour (the conformance files test the algorithms; these test what webleaf adds on top).
#![cfg(all(
    feature = "unicode-normalization",
    feature = "unicode-case",
    feature = "unicode-bidi",
    feature = "unicode-words",
    feature = "unicode-graphemes",
    feature = "unicode-lines"
))]

use webleaf::unicode::*;

#[test]
fn case_mapping_follows_language_and_context() {
    assert_eq!(to_uppercase("stra\u{DF}e", None), "STRASSE");
    assert_eq!(to_uppercase("istanbul", Some("tr")), "\u{130}STANBUL");
    assert_eq!(to_lowercase("DIYARBAKIR", Some("tr")), "d\u{131}yarbak\u{131}r");
    // The final sigma takes its final form only at the end of a word.
    assert_eq!(
        to_lowercase("\u{39F}\u{394}\u{3A5}\u{3A3}\u{3A3}\u{395}\u{3A5}\u{3A3}", None),
        "\u{3BF}\u{3B4}\u{3C5}\u{3C3}\u{3C3}\u{3B5}\u{3C5}\u{3C2}"
    );
    assert_eq!(case_fold("Stra\u{DF}e", false), "strasse");
    assert_eq!(case_fold("I", true), "\u{131}");
    // A tag that is not a language falls back to no tailoring.
    assert_eq!(to_uppercase("i", Some("not a tag!")), "I");
}

#[test]
fn line_breaking_follows_the_css_properties() {
    let breaks = |text: &str, options| line_breaks(text, options).iter().map(|b| b.offset).collect::<Vec<_>>();
    let default = LineBreakOptions::default();
    assert_eq!(breaks("ab cd", default), [0, 3, 5]);
    // line-break: anywhere allows a break between any two characters; word-break: break-all inside words.
    assert_eq!(
        breaks(
            "abcd",
            LineBreakOptions {
                line_break: LineBreak::Anywhere,
                ..default
            }
        ),
        [0, 1, 2, 3, 4]
    );
    assert_eq!(
        breaks(
            "abcd",
            LineBreakOptions {
                word_break: WordBreak::BreakAll,
                ..default
            }
        ),
        [0, 1, 2, 3, 4]
    );
    // word-break: keep-all does not break between Han characters, normal does.
    assert_eq!(
        breaks(
            "\u{4E2D}\u{6587}",
            LineBreakOptions {
                word_break: WordBreak::KeepAll,
                ..default
            }
        ),
        [0, 6]
    );
    assert_eq!(breaks("\u{4E2D}\u{6587}", default), [0, 3, 6]);
    // A small kana may start a line only when line-break is loose (CSS Text 3, line-break: loose).
    let small_tsu = "\u{3042}\u{3063}";
    assert_eq!(
        breaks(
            small_tsu,
            LineBreakOptions {
                line_break: LineBreak::Strict,
                ..default
            }
        ),
        [0, 6]
    );
    assert_eq!(
        breaks(
            small_tsu,
            LineBreakOptions {
                line_break: LineBreak::Loose,
                ..default
            }
        ),
        [0, 3, 6]
    );
}

#[test]
fn hard_breaks_are_mandatory() {
    let b = line_breaks("a\nb c", LineBreakOptions::default());
    let mandatory: Vec<usize> = b.iter().filter(|b| b.mandatory).map(|b| b.offset).collect();
    assert_eq!(mandatory, [2, 5]);
}

#[test]
fn segmentation() {
    // A flag is one grapheme cluster, a family of emoji joined with ZWJ too.
    assert_eq!(grapheme_boundaries("\u{1F1E9}\u{1F1EA}e\u{301}"), [0, 8, 11]);
    let words = word_boundaries("Hello, world");
    assert_eq!(words.iter().map(|w| w.offset).collect::<Vec<_>>(), [0, 5, 6, 7, 12]);
    assert_eq!(
        words.iter().map(|w| w.is_word_like).collect::<Vec<_>>(),
        [false, true, false, false, true]
    );
    assert_eq!(sentence_boundaries("One. Two? Three"), [0, 5, 10, 15]);
    // Thai has no spaces: the word boundaries come from the dictionary model.
    assert!(word_boundaries("\u{E2A}\u{E27}\u{E31}\u{E2A}\u{E14}\u{E35}\u{E04}\u{E23}\u{E31}\u{E1A}").len() > 2);
}

#[test]
fn normalization_forms() {
    assert_eq!(normalize("e\u{301}", Normalization::Nfc), "\u{E9}");
    assert_eq!(normalize("\u{E9}", Normalization::Nfd), "e\u{301}");
    assert_eq!(normalize("\u{FB01}", Normalization::Nfkc), "fi");
    assert!(matches!(
        normalize("plain", Normalization::Nfc),
        std::borrow::Cow::Borrowed(_)
    ));
    assert!(is_normalized("\u{E9}", Normalization::Nfc));
    assert!(!is_normalized("e\u{301}", Normalization::Nfc));
}

#[test]
fn bidi() {
    let text = "abc \u{5D0}\u{5D1}\u{5D2}";
    let p = &bidi_paragraphs(text, None)[0];
    assert_eq!(p.level, 0);
    assert_eq!(&p.levels[..4], [0, 0, 0, 0]);
    assert!(p.levels[4..].iter().all(|&l| l == 1));
    // A paragraph that starts with a right-to-left letter is right to left, and the base level can be forced.
    assert_eq!(bidi_paragraphs("\u{5D0}b", None)[0].level, 1);
    assert_eq!(bidi_paragraphs("\u{5D0}b", Some(0))[0].level, 0);
    assert_eq!(bidi_paragraphs("a\nb", None).len(), 2);
    assert_eq!(bidi_class('a'), "L");
    assert_eq!(bidi_class('\u{5D0}'), "R");
    assert_eq!(bidi_class('\u{627}'), "AL");
    assert_eq!(bidi_class('1'), "EN");
}
