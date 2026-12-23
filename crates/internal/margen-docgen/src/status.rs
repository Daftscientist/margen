// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The status page: the one place on the site that says what works and what does not.
//!
//! Nothing here is written by hand that could go out of date. What each language can do is read from its binding and
//! from the programs that ran in it; the parts of the engine and the test results come from the README's tables, which
//! the repository's own checks keep current.

use crate::lang::Lang;
use crate::markdown::{self, escape, Heading};
use crate::page::{Page, Piece, Section};
use crate::{refpages, Docs};
use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write;
use std::path::Path;

/// What proves that a language can do a job.
enum Proof {
    /// The binding has this member.
    Member(&'static str, &'static str),
    /// This program ran in the language (or one of these, where the name differs: "threads worker").
    Program(&'static str),
}

impl Proof {
    fn holds(&self, docs: &Docs, lang: Lang) -> bool {
        match self {
            Proof::Member(interface, member) => docs.surface.has(lang, interface, member),
            Proof::Program(names) => names.split(' ').any(|name| docs.programs.get(lang, name).is_some_and(|p| p.output.is_some())),
        }
    }
}

/// The badge of a tile of the home page's "What will you make?", from the same proofs as the table of jobs: nothing where
/// every language can do it.
pub fn badge(docs: &Docs, tile: &str) -> Result<String, String> {
    let proof = match tile {
        "interfaces" => INTERFACES,
        "renderer" => Proof::Program("renderer"),
        "tools" => Proof::Member("Element", "innerHTML"),
        // Every language can make a picture, but not of every page. The README says of which.
        "images" => {
            let paint = docs.facts.parts.iter().find(|(part, _)| part == "Paint").map(|(_, today)| today.as_str()).unwrap_or_default();
            return Ok(if paint.starts_with("Simple pages") { "Simple pages".into() } else { String::new() });
        }
        _ => return Err(format!("home.html: {{{{badge {tile}}}}} is no tile that status.rs knows")),
    };
    let able: Vec<String> = Lang::SHOWN.into_iter().filter(|l| proof.holds(docs, *l)).map(|l| l.title().to_string()).collect();
    Ok(match able.as_slice() {
        [] => "In progress".into(),
        [one] => format!("{one} only"),
        all if all.len() == Lang::SHOWN.len() => String::new(),
        some => refpages::and(some),
    })
}

/// The jobs of the first table, with the guides that explain them (the first one a language has is linked).
const JOBS: &[(&str, Proof, &str)] = &[
    ("Open HTML and XML", Proof::Member("Window", "constructor"), "find"),
    ("Read names and attributes", Proof::Member("Element", "getAttribute"), "find"),
    ("Read and write text", Proof::Member("Node", "textContent"), "find"),
    ("Change the page", Proof::Member("Node", "appendChild"), "change"),
    ("Listen to events", Proof::Member("EventTarget", "addEventListener"), "events"),
    ("Work from several threads", Proof::Program("threads worker"), "threads async"),
    ("Make a PNG with a command", Proof::Program("demo"), ""),
    ("Find with CSS selectors", Proof::Member("Document", "querySelector"), "find"),
    ("Write HTML back out", Proof::Member("Element", "innerHTML"), "change"),
    ("Read computed styles", Proof::Member("Window", "getComputedStyle"), "style"),
    ("Edit style sheets", Proof::Member("CSSStyleSheet", "insertRule"), "reference/CSSStyleSheet"),
    ("Measure boxes", Proof::Program("measure"), "measure"),
    ("Make a PNG in your code", Proof::Program("picture"), "pictures"),
    ("Drive your own renderer", Proof::Program("renderer"), "pictures"),
    ("Step animations", Proof::Program("animate"), "parts"),
    // The home page's first tile leads to this row: its badge has the same proof.
    ("Show an app interface", INTERFACES, ""),
];

/// What proves that a language can show an interface: the window takes the pointer.
const INTERFACES: Proof = Proof::Member("Window", "pointer");

/// Words that lead a search to a part of this page, by the part's id.
pub const SEARCH: &[(&str, &str)] = &[
    ("packages-and-computers", "mac, macOS, Windows, ARM, platform, operating system"),
    ("the-parts-of-the-engine", "flexbox, grid, SVG, animations"),
];

/// The parts of the README that the page shows.
#[derive(Default)]
pub struct Facts {
    /// The "Status" table: a part, and what it does today.
    pub parts: Vec<(String, String)>,
    /// The web-platform-tests table: area, engine tests passing ("1 of 2") and their share, script tests passing and
    /// their share, share of all test files covered.
    pub tests: Vec<[String; 6]>,
    pub measured: String,
}

impl Facts {
    /// Reads the README's text.
    pub fn read(readme: &str) -> Result<Facts, String> {
        let mut facts = Facts::default();
        let status = readme.split("\n## Status\n").nth(1).ok_or("README.md has no `## Status` section")?;
        for row in table(status).skip(1) {
            if let [part, today] = row.as_slice() {
                facts.parts.push((part.clone(), today.clone()));
            }
        }
        let results = readme.split("<!-- wpt-results:begin -->").nth(1).and_then(|t| t.split("<!-- wpt-results:end -->").next()).ok_or("README.md has no wpt-results marks")?;
        for row in table(results).skip(1) {
            if let [area, engine, engine_share, scripts, scripts_share, _, coverage] = row.as_slice() {
                facts.tests.push([area, engine, engine_share, scripts, scripts_share, coverage].map(String::clone).map(|c| c.replace("**", "")));
            }
        }
        facts.measured = results.split("Measured on ").nth(1).and_then(|t| t.split(' ').next()).unwrap_or_default().to_string();
        if facts.parts.is_empty() || facts.tests.is_empty() || facts.measured.is_empty() {
            return Err("README.md: the status table or the test results are not where status.rs looks".into());
        }
        Ok(facts)
    }
}

/// The crates that `docs/STATUS.md` says a program can use on their own: those named in the first column of its table,
/// except the ones that are planned or run in the whole engine only.
pub fn standalone_crates(status: &str, root: &Path) -> BTreeSet<String> {
    let mut out = BTreeSet::new();
    for row in table(status).skip(1) {
        let [names, state, ..] = row.as_slice() else { continue };
        if state.starts_with("Planned") || state.starts_with("**In the whole engine") {
            continue;
        }
        // The names between backticks. A row may also name folders and tools, which are not crates to use.
        out.extend(names.split('`').skip(1).step_by(2).filter(|n| !n.contains('/') && root.join("crates").join(n).is_dir()).map(String::from));
    }
    out
}

/// "Early version", for a language that does fewer than half of the jobs yet; its first page shows it beside the title.
pub fn part(docs: &Docs, lang: Lang) -> Option<&'static str> {
    let can = JOBS.iter().filter(|(_, proof, _)| proof.holds(docs, lang)).count();
    (can * 2 < JOBS.len()).then_some("Early version")
}

/// The page "Use one part" lists exactly the crates that work on their own.
pub fn check_crates(docs: &Docs) -> Vec<String> {
    let listed: BTreeSet<String> = docs.crates.iter().map(|(name, _)| name.clone()).collect();
    let missing = docs.standalone.difference(&listed).map(|n| format!("docs/site/crates.tsv: {n} is missing, and docs/STATUS.md says that it works on its own"));
    let extra = listed.difference(&docs.standalone).map(|n| format!("docs/site/crates.tsv: {n} is listed, but docs/STATUS.md does not say that it works on its own"));
    missing.chain(extra).collect()
}

/// The rows of the first Markdown table in `text`, without its separator line.
fn table(text: &str) -> impl Iterator<Item = Vec<String>> + '_ {
    text.lines()
        .skip_while(|l| !l.starts_with('|'))
        .take_while(|l| l.starts_with('|'))
        .filter(|l| !l.contains("---"))
        .map(|l| l.trim().trim_matches('|').split('|').map(|c| c.trim().to_string()).collect())
}

pub fn page(docs: &Docs) -> Page {
    let mut pieces = Vec::new();
    pieces.push(jobs(docs));
    pieces.push(waiting(docs));
    pieces.push(Piece::Markdown(packages(docs)));
    let mut parts = String::from("## The parts of the engine\n\n| Part | Today |\n|---|---|\n");
    for (part, today) in &docs.facts.parts {
        writeln!(parts, "| {part} | {} |", crate_free(today)).unwrap();
    }
    pieces.push(Piece::Markdown(parts));
    pieces.push(tests(docs));
    pieces.push(Piece::Markdown(format!(
        "## More\n\nThe [full status]({0}/docs/STATUS.md) covers every crate. The [roadmap]({0}/docs/ROADMAP.md) says what comes next.\n",
        format_args!("{}/blob/main", crate::pages::REPO)
    )));
    Page {
        path: "status".into(),
        section: Section::Site,
        title: "Status".into(),
        summary: "What works in Margen today, in each language.".into(),
        short: Some("Reading, changing and styling pages works, and simple pages become pictures. Nothing is released yet, so you build Margen yourself.".into()),
        pieces,
    }
}

/// The README's table links to pages of the repository; the site shows the words.
fn crate_free(text: &str) -> String {
    markdown::plain(&text.replace('|', "\\|"))
}

/// Which language can do which job.
fn jobs(docs: &Docs) -> Piece {
    let id = "what-works-in-each-language";
    let title = "What works in each language";
    let mut html = format!("{}<div class=\"table\"><table class=\"jobs\"><thead><tr><th scope=\"col\">Job</th>", markdown::heading(2, id, title));
    let mut md = format!("## {title}\n\n| Job |");
    for lang in Lang::SHOWN {
        write!(html, "<th scope=\"col\"><img src=\"assets/logos/{}.svg\" alt=\"\"><span>{}</span></th>", lang.slug(), lang.title()).unwrap();
        write!(md, " {} |", lang.title()).unwrap();
    }
    html.push_str("</tr></thead><tbody>");
    writeln!(md, "\n|---|---|---|---|---|---|").unwrap();
    for (job, proof, guides) in JOBS {
        write!(html, "<tr id=\"{}\"><th scope=\"row\"><span>{}</span></th>", markdown::slug(job), escape(job)).unwrap();
        write!(md, "| {job} |").unwrap();
        for lang in Lang::SHOWN {
            let works = proof.holds(docs, lang);
            // A job without a guide of its own is explained by the page of its object.
            let guide = guides.split(' ').find(|s| s.starts_with("reference/") || docs.guides.iter().any(|g| g.lang == Some(lang) && g.slug == *s));
            let path = match guide {
                Some(slug) => format!("{}/{slug}", lang.slug()),
                None => "learn/pictures".into(),
            };
            let label = format!("{} in {}: {}", escape(job), lang.title(), if works { "yes" } else { "not yet" });
            if !works {
                write!(html, "<td><span class=\"no\" role=\"img\" aria-label=\"{label}\"></span></td>").unwrap();
            } else if guide.is_some() || job.contains("command") {
                write!(html, "<td><a class=\"yes\" href=\"{path}.html\" aria-label=\"{label}, read how\"></a></td>").unwrap();
            } else {
                write!(html, "<td><span class=\"yes\" role=\"img\" aria-label=\"{label}\"></span></td>").unwrap();
            }
            write!(md, " {} |", if works { "yes" } else { "not yet" }).unwrap();
        }
        html.push_str("</tr>");
        md.push('\n');
    }
    html.push_str("<tr><th scope=\"row\">Calls in the reference</th>");
    md.push_str("| Calls in the reference |");
    for lang in Lang::SHOWN {
        let calls = calls(docs, lang);
        write!(html, "<td><a class=\"count\" href=\"{}/reference/index.html\">{calls}</a></td>", lang.slug()).unwrap();
        write!(md, " {calls} |").unwrap();
    }
    html.push_str("</tr></tbody></table></div><p>The list is made from the code each time these docs are built.</p>");
    Piece::Html { html, markdown: md, headings: vec![Heading { level: 2, id: id.into(), text: title.into() }] }
}

/// How many members of a language work today.
pub fn calls(docs: &Docs, lang: Lang) -> usize {
    refpages::interfaces(docs, lang).iter().map(|(_, i, _)| refpages::members(docs, lang, i).iter().filter(|m| m.works()).count()).sum()
}

/// The members that exist and do not do their job yet, by the badge they have in the reference. C has every member, so it
/// says it for all languages.
fn waiting(docs: &Docs) -> Piece {
    let (id, title) = ("calls-that-do-not-work-yet", "Calls that do not work yet");
    let mut by_badge: BTreeMap<&str, Vec<String>> = BTreeMap::new();
    for (_, interface, _) in refpages::interfaces(docs, Lang::C) {
        for m in refpages::members(docs, Lang::C, interface).iter().filter(|m| !m.works()) {
            by_badge.entry(m.badge.unwrap_or_default()).or_default().push(format!("{interface}.{}", m.web));
        }
    }
    let text = "The reference marks each of them with a badge. The rest ran before these docs were built.";
    let mut html = format!("{}<p>{text}</p>", markdown::heading(2, id, title));
    let mut md = format!("## {title}\n\n{text}\n");
    for (badge, names) in &by_badge {
        let list: String = names.iter().map(|n| format!("<code>{}</code> ", refpages::breakable(n))).collect();
        write!(html, "<details class=\"fold\"><summary>{badge} ({})</summary><p class=\"names\">{list}</p></details>", names.len()).unwrap();
        writeln!(md, "\n**{badge} ({}):** {}", names.len(), names.join(", ")).unwrap();
    }
    Piece::Html { html, markdown: md, headings: vec![Heading { level: 2, id: id.into(), text: title.into() }] }
}

fn packages(docs: &Docs) -> String {
    let today = docs.facts.parts.iter().find(|(p, _)| p == "Packages").map(|(_, t)| t.as_str()).unwrap_or_default();
    format!("## Packages and computers\n\n{}. Until then, each language's install page shows how to build it.\n\nMargen is built and tested on Linux with 64-bit Intel and AMD processors.\n", today.trim_end_matches('.'))
}

/// The web-platform-tests results.
fn tests(docs: &Docs) -> Piece {
    let (id, title) = ("how-close-to-a-browser", "How close to a browser");
    let all = docs.facts.tests.iter().find(|r| r[0] == "All");
    let mut html = markdown::heading(2, id, title);
    let mut md = format!("## {title}\n\n");
    if let Some([_, engine, engine_share, scripts, scripts_share, coverage]) = all {
        let text = format!("Browsers share a big set of tests, the web platform tests. Margen passes **{engine_share}** of those that need no script, {engine}. It passes **{scripts_share}** of those that are scripts, {scripts}. Both come from {coverage} of the test files that matter to it.");
        write!(html, "<p>{}</p>", markdown::inline(&text)).unwrap();
        writeln!(md, "{text}\n").unwrap();
    }
    html.push_str("<ul class=\"bars\">");
    writeln!(md, "| Area | Without a script | Share | Scripts | Share |\n|---|---|---|---|---|").unwrap();
    for [area, engine, engine_share, scripts, scripts_share, _] in docs.facts.tests.iter().filter(|r| r[0] != "All") {
        // An area without tests of the first kind shows its scripts.
        let (share, small) = if engine.starts_with(|c: char| c.is_ascii_digit()) { (engine_share, format!("{engine}, scripts {scripts_share}")) } else { (scripts_share, format!("{scripts} scripts")) };
        write!(html, "<li><span>{}</span><b>{share}</b><i style=\"--share:{share}\"></i><small>{small}</small></li>", escape(area)).unwrap();
        writeln!(md, "| {area} | {engine} | {engine_share} | {scripts} | {scripts_share} |").unwrap();
    }
    let note = format!("Measured on {}.", docs.facts.measured);
    write!(html, "</ul><p class=\"note\">{note}</p>").unwrap();
    writeln!(md, "\n{note}").unwrap();
    Piece::Html { html, markdown: md, headings: vec![Heading { level: 2, id: id.into(), text: title.into() }] }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_readme_tables_are_read() {
        let readme = "# x\n\n## Status\n\n| Part | Today |\n|---|---|\n| Paint | Simple pages |\n\n<!-- wpt-results:begin -->\n| Area | e | c | s | c | f | v |\n|---|---:|---:|---:|---:|---:|---:|\n| **All** | **1 of 2** | **50%** | **3 of 4** | **75%** | **1 of 9** | **3%** |\n\nMeasured on 2026-01-02 at\n<!-- wpt-results:end -->\n";
        let facts = Facts::read(readme).unwrap();
        assert_eq!(facts.parts, [("Paint".to_string(), "Simple pages".to_string())]);
        assert_eq!(facts.tests, [["All", "1 of 2", "50%", "3 of 4", "75%", "3%"].map(String::from)]);
        assert_eq!(facts.measured, "2026-01-02");
    }

    #[test]
    fn a_moved_table_is_an_error() {
        assert!(Facts::read("## Something else").is_err());
    }
}
