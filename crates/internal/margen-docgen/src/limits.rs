// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The limits that keep the guides short, checked by `margen-docgen check` and so on every push.
//!
//! Code, tables' code spans and what a program prints do not count: they are what the reader came for. Everything else
//! on a guide page does.

use crate::guides::Guide;
use crate::markdown;

/// Words of prose a page may have.
pub const HOME: usize = 120;
pub const QUICKSTART: usize = 200;
pub const GUIDE: usize = 350;
/// Sentences in the "In short" box, and in a paragraph; words in a paragraph.
pub const INTRO_SENTENCES: usize = 2;
pub const PARAGRAPH_SENTENCES: usize = 3;
pub const PARAGRAPH_WORDS: usize = 45;

/// The words a reader reads in a piece of Markdown, without code blocks and directives.
pub fn words(text: &str) -> usize {
    let mut in_code = false;
    text.lines()
        .filter(|l| {
            let fence = l.trim_start().starts_with("```");
            in_code ^= fence;
            !fence && !in_code && !l.contains("|---")
        })
        .map(count)
        .sum()
}

/// The words of one line. A `{{member}}` counts as the one word it becomes.
fn count(line: &str) -> usize {
    let line = line.trim();
    if line.starts_with("{{") && line.ends_with("}}") {
        return 0;
    }
    markdown::plain(line).split(|c: char| c.is_whitespace() || c == '|').filter(|w| w.chars().any(char::is_alphanumeric)).count()
}

/// Sentences: ends of one, followed by a space or nothing, outside code spans.
pub fn sentences(text: &str) -> usize {
    let plain: String = text.split('`').step_by(2).collect::<Vec<_>>().join("x");
    let ends = plain.trim().split_whitespace().filter(|w| w.trim_end_matches([')', '"', '*']).ends_with(['.', '!', '?', ':'])).count();
    ends.max(usize::from(!plain.trim().is_empty()))
}

/// Everything wrong with a guide.
pub fn check(guide: &Guide) -> Vec<String> {
    let source = guide.source();
    let mut problems = Vec::new();
    let limit = if guide.slug == "quickstart" { QUICKSTART } else { GUIDE };
    let total = words(&guide.body) + count(&guide.short);
    if total > limit {
        problems.push(format!("{source}: {total} words, and the limit is {limit}"));
    }
    if sentences(&guide.short) > INTRO_SENTENCES {
        problems.push(format!("{source}: `short` has more than {INTRO_SENTENCES} sentences"));
    }
    for paragraph in paragraphs(&guide.body) {
        let (n, s) = (count(&paragraph), sentences(&paragraph));
        if n > PARAGRAPH_WORDS || s > PARAGRAPH_SENTENCES {
            problems.push(format!("{source}: a paragraph of {n} words and {s} sentences (at most {PARAGRAPH_WORDS} and {PARAGRAPH_SENTENCES}): {:.50}...", paragraph));
        }
    }
    problems
}

/// The paragraphs and list items of a guide, each as one line.
fn paragraphs(body: &str) -> Vec<String> {
    let mut out: Vec<String> = Vec::new();
    let mut open = false;
    let mut in_code = false;
    for line in body.lines() {
        let l = line.trim();
        if l.starts_with("```") {
            in_code = !in_code;
            open = false;
        } else if in_code || l.is_empty() || l.starts_with(['#', '|']) || (l.starts_with("{{") && l.ends_with("}}")) {
            open = false;
        } else if open && !l.starts_with("- ") {
            let last = out.last_mut().expect("a paragraph is open");
            last.push(' ');
            last.push_str(l);
        } else {
            out.push(l.trim_start_matches("- ").to_string());
            open = true;
        }
    }
    out
}

/// The words of the finished home page between its header and its footer: the text a visitor reads. Code does not count,
/// and neither do the words inside a drawing (between `<!-- drawing -->` and `<!-- /drawing -->`) or those that stand
/// hidden behind the chosen language (`<!-- other languages -->`).
pub fn home_words(page: &str) -> usize {
    let page = ["drawing", "other languages"].iter().fold(page.to_string(), |page, part| {
        let (open, close) = (format!("<!-- {part} -->"), format!("<!-- /{part} -->"));
        let mut kept = page.split(&open);
        let first = kept.next().unwrap_or_default().to_string();
        kept.fold(first, |out, text| out + text.split_once(&close).map_or(text, |(_, after)| after))
    });
    let main = page.split("<main").nth(1).and_then(|t| t.split("</main>").next()).unwrap_or(&page);
    let mut text = String::new();
    let mut rest = main.split_once('>').map_or(main, |(_, r)| r);
    while let Some(open) = rest.find('<') {
        text.push_str(&rest[..open]);
        text.push(' ');
        // What a drawing, a script or a style holds is not text.
        let skip = ["svg", "script", "style", "code"].iter().find(|t| rest[open + 1..].starts_with(*t));
        let end = match skip {
            Some(tag) => rest[open..].find(&format!("</{tag}>")).map(|n| open + n + tag.len() + 3),
            None => rest[open..].find('>').map(|n| open + n + 1),
        };
        rest = &rest[end.unwrap_or(rest.len())..];
    }
    text.push_str(rest);
    text.split_whitespace().filter(|w| w.chars().any(char::is_alphanumeric)).count()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn guide(slug: &str, body: &str) -> Guide {
        crate::guides::parse(None, slug, &format!("---\ntitle: T\nsummary: S.\nshort: One. Two.\n---\n{body}")).unwrap()
    }

    #[test]
    fn code_and_directives_are_not_prose() {
        assert_eq!(words("Two words.\n\n```sh\nmany words in code\n```\n\n{{program read}}\n"), 2);
        assert_eq!(words("| A | b c |\n|---|---|\n| [link text](x.md) | `code` |\n"), 6);
    }

    #[test]
    fn only_the_text_of_the_home_page_counts() {
        assert_eq!(home_words("<p>no</p><main id=\"m\"><h1>Two words</h1><svg><text>no</text></svg><code>a.b()</code> end</main> no"), 3);
        assert_eq!(home_words("<main>One <!-- drawing --><b>no no</b><!-- /drawing --> two</main>"), 2);
        assert_eq!(home_words("<main>One<!-- other languages --><b>no no</b><!-- /other languages --> two</main>"), 2);
    }

    #[test]
    fn a_long_guide_is_a_problem() {
        assert!(check(&guide("a", &"A few words here.\n\n".repeat(80))).is_empty());
        assert_eq!(check(&guide("a", &"A few words here.\n\n".repeat(90))).len(), 1);
        assert_eq!(check(&guide("quickstart", &"A few words here.\n\n".repeat(60))).len(), 1);
    }

    #[test]
    fn a_long_paragraph_is_a_problem() {
        assert_eq!(check(&guide("a", "One. Two. Three. Four.\n")).len(), 1);
        assert_eq!(check(&guide("a", &format!("{}.\n", "word ".repeat(46)))).len(), 1);
        assert!(check(&guide("a", "One. Two.\n\nThree. Four.\n")).is_empty());
    }
}
