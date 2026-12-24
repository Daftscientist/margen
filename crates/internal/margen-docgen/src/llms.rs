// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! For agents: `llms.txt`, an index of the pages as Markdown (the format of llmstxt.org), and one
//! `llms-full-<language>.txt` for each language with all of its pages in one file.

use crate::lang::Lang;
use crate::page::{Page, Section};
use std::fmt::Write;

/// `llms.txt`.
pub fn index(pages: &[Page]) -> String {
    let mut o = String::from("# Margen\n\n> HTML and CSS for any program. Build interfaces, make images and edit pages from your own code, in Python, Bun, Rust, C++ or C. No browser needed.\n\n");
    o.push_str("Every page is also plain Markdown: replace `.html` with `.md`. A call is at `<language>/reference/<Interface>.md`, under the anchor of its web name. A language's reference lists only what that language has. Every program was run, and shows what it printed.\n\n");
    o.push_str("## Everything about one language in one file\n\n");
    for lang in Lang::SHOWN {
        writeln!(o, "- [{}](llms-full-{}.txt)", lang.title(), lang.slug()).unwrap();
    }
    let mut section = |title: &str, wanted: &dyn Fn(&Page) -> bool| {
        write!(o, "\n## {title}\n\n").unwrap();
        for p in pages.iter().filter(|p| wanted(p)) {
            writeln!(o, "- [{}]({}.md): {}", p.title, p.path, p.summary).unwrap();
        }
    };
    section("Learn Margen", &|p| p.section == Section::Learn);
    section("Status", &|p| p.section == Section::Site);
    for lang in Lang::SHOWN {
        section(lang.title(), &|p| p.section == Section::Lang(lang) && (!p.path.contains("/reference/") || p.path.ends_with("/index")));
    }
    o
}

/// `llms-full-<language>.txt`: "Learn Margen", then the language's guides and reference.
pub fn full(lang: Lang, pages: &[Page]) -> String {
    let mut o = format!("# Margen for {0}, complete\n\nEvery guide and reference page for {0}. Each page starts with its path on the site.\n", lang.title());
    for p in pages.iter().filter(|p| p.section.lang().is_none_or(|l| l == lang)) {
        write!(o, "\n---\n\nPage: {}.md\n\n{}", p.path, p.markdown()).unwrap();
    }
    o
}
