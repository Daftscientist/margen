// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! A page of the site, before it becomes HTML and Markdown.
//!
//! A page is a list of pieces. Most are Markdown, which serves both outputs. A piece that HTML can show better (a
//! diagram, a program with its result, a member of the reference) carries its HTML and its Markdown side by side.

use crate::highlight;
use crate::lang::Lang;
use crate::markdown::{self, escape, Heading};

/// The part of the site a page belongs to, which decides its menu.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Section {
    /// "Learn Margen": no language.
    Learn,
    Lang(Lang),
    /// The status page and the page for a wrong address.
    Site,
}

impl Section {
    pub fn lang(self) -> Option<Lang> {
        match self {
            Section::Lang(l) => Some(l),
            _ => None,
        }
    }
}

#[derive(Clone, Debug)]
pub enum Piece {
    Markdown(String),
    Html { html: String, markdown: String, headings: Vec<Heading> },
}

impl Piece {
    /// The piece with a line of Markdown under it.
    pub fn followed_by(self, line: &str) -> Piece {
        match self {
            Piece::Markdown(text) => Piece::Markdown(format!("{text}\n\n{line}")),
            Piece::Html { html, markdown, headings } => Piece::Html { html: html + &crate::markdown::render(line).html, markdown: format!("{markdown}\n\n{line}"), headings },
        }
    }
}

#[derive(Clone, Debug)]
pub struct Page {
    /// Relative to the site's root, without an extension: `python/reference/Element`.
    pub path: String,
    pub section: Section,
    pub title: String,
    /// One sentence for search engines and lists.
    pub summary: String,
    /// The "In short" box under the title.
    pub short: Option<String>,
    pub pieces: Vec<Piece>,
}

/// A page's body as HTML, with its headings.
pub struct Body {
    pub html: String,
    pub headings: Vec<Heading>,
}

impl Page {
    /// The body, without the title and the "In short" box, which the site's template places.
    pub fn html(&self) -> Body {
        let mut body = Body { html: String::new(), headings: Vec::new() };
        for piece in &self.pieces {
            match piece {
                Piece::Markdown(text) => {
                    let rendered = markdown::render(text);
                    body.html.push_str(&rendered.html);
                    body.headings.extend(rendered.headings);
                }
                Piece::Html { html, headings, .. } => {
                    body.html.push_str(html);
                    body.html.push('\n');
                    body.headings.extend(headings.iter().cloned());
                }
            }
        }
        body
    }

    /// The whole page as Markdown.
    pub fn markdown(&self) -> String {
        let mut out = format!("# {}\n\n", self.title);
        if let Some(short) = &self.short {
            out.push_str(&format!("**In short:** {short}\n\n"));
        }
        for piece in &self.pieces {
            let text = match piece {
                Piece::Markdown(text) => text,
                Piece::Html { markdown, .. } => markdown,
            };
            if !text.trim().is_empty() {
                out.push_str(text.trim());
                out.push_str("\n\n");
            }
        }
        out.truncate(out.trim_end().len());
        out.push('\n');
        out
    }
}

/// The way from one page to another, both relative to the site's root and without an extension.
pub fn relative(from: &str, to: &str) -> String {
    let from: Vec<&str> = from.split('/').collect();
    let to: Vec<&str> = to.split('/').collect();
    let shared = from.iter().zip(&to).take(from.len() - 1).take_while(|(a, b)| a == b).count().min(to.len() - 1);
    format!("{}{}", "../".repeat(from.len() - 1 - shared), to[shared..].join("/"))
}

/// The way from a page to the site's root: `../` for each folder it is in.
pub fn root_of(path: &str) -> String {
    "../".repeat(path.matches('/').count())
}

/// A code block with its file's name and a copy button; `after` is put inside the same frame (a program's result).
pub fn code_html(code_tag: &str, title: &str, code: &str, after: &str) -> String {
    let head = if title.is_empty() { String::new() } else { format!("<span class=\"file\">{}</span>", escape(title)) };
    format!(
        "<div class=\"code\"><div class=\"code-head\">{head}<button class=\"copy\" type=\"button\">Copy</button></div><pre tabindex=\"0\"><code>{}</code></pre>{after}</div>",
        highlight::highlight(code_tag, code)
    )
}

/// What a program printed, as the end of its code block.
pub fn output_html(label: &str, output: &str) -> String {
    format!("<div class=\"out\"><span>{}</span><pre tabindex=\"0\">{}</pre></div>", escape(label), escape(output.trim_end()))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ways_between_pages_are_relative() {
        assert_eq!(relative("index", "learn/index"), "learn/index");
        assert_eq!(relative("python/read", "python/change"), "change");
        assert_eq!(relative("python/read", "python/reference/Node"), "reference/Node");
        assert_eq!(relative("python/reference/Element", "python/read"), "../read");
        assert_eq!(relative("python/reference/Element", "status"), "../../status");
        assert_eq!(relative("learn/index", "python/index"), "../python/index");
    }
}
