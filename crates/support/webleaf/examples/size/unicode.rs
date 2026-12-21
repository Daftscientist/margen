// Size probe (see compare/size.sh): the smallest program that uses the whole `unicode` feature.
use webleaf::unicode::*;
fn main() {
    let text = std::env::args().nth(1).unwrap();
    println!("{}", line_breaks(&text, LineBreakOptions::default()).len());
    println!(
        "{} {} {}",
        grapheme_boundaries(&text).len(),
        word_boundaries(&text).len(),
        sentence_boundaries(&text).len()
    );
    println!(
        "{} {}",
        normalize(&text, Normalization::Nfc),
        normalize(&text, Normalization::Nfkd)
    );
    println!(
        "{} {} {}",
        to_uppercase(&text, Some("tr")),
        to_lowercase(&text, None),
        case_fold(&text, false)
    );
    println!("{:?} {}", bidi_paragraphs(&text, None), bidi_class('a'));
}
