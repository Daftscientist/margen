// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The guides: `docs/site/guides/<guide>.md` for "Learn Margen", which knows no language, and
//! `docs/site/guides/<language>/<guide>.md`, written for that language.
//!
//! A guide is Markdown with a front matter block (`docs/site/README.md` explains it to writers). It holds no code that
//! could be wrong: `{{program read}}` on a line of its own shows a program and what it printed, and `{{Element.id}}`
//! names a member as the language does and links to it. Naming a program, a member or a page that does not exist is an
//! error, so a guide cannot promise what a language does not have.

use crate::lang::{self, Lang};
use crate::markdown::{self, escape};
use crate::page::{self, relative, Page, Piece, Section};
use crate::programs::Program;
use crate::{pages, refpages, Docs};
use std::collections::BTreeMap;
use std::fmt::Write;
use std::path::Path;

#[derive(Clone, Debug)]
pub struct Guide {
    /// `None` for "Learn Margen".
    pub lang: Option<Lang>,
    pub slug: String,
    pub title: String,
    /// The heading it is listed under in the menu.
    pub group: String,
    pub order: i32,
    pub summary: String,
    pub short: String,
    /// Words that lead a search here and are not on the page, such as the message of the error it solves.
    pub search: String,
    pub body: String,
}

impl Guide {
    /// Where its page is: `learn/threads`, `python/read`.
    pub fn path(&self) -> String {
        format!("{}/{}", folder(self.lang), self.slug)
    }
    /// Its source file, for messages.
    pub fn source(&self) -> String {
        match self.lang {
            Some(l) => format!("docs/site/guides/{}/{}.md", l.slug(), self.slug),
            None => format!("docs/site/guides/{}.md", self.slug),
        }
    }
}

fn folder(lang: Option<Lang>) -> &'static str {
    lang.map_or("learn", Lang::slug)
}

/// The groups of a language's menu, in order.
pub const GROUPS: &[&str] = &["Start", "Tasks", "Cookbook"];

/// Reads every guide: those of "Learn Margen" first, then each language's, each in menu order.
pub fn load(dir: &Path) -> Result<Vec<Guide>, String> {
    let mut guides = Vec::new();
    for lang in std::iter::once(None).chain(Lang::ALL.map(Some)) {
        let folder = lang.map_or_else(|| dir.to_path_buf(), |l| dir.join(l.slug()));
        let Ok(entries) = std::fs::read_dir(&folder) else { continue };
        let mut found = Vec::new();
        for path in entries.flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|e| e == "md")) {
            let text = std::fs::read_to_string(&path).map_err(|e| format!("cannot read {}: {e}", path.display()))?;
            found.push(parse(lang, &path.file_stem().unwrap_or_default().to_string_lossy(), &text)?);
        }
        // The first page of a part has no group and comes first; a language's own group comes last.
        let group_order = |g: &Guide| if g.group.is_empty() { 0 } else { 1 + GROUPS.iter().position(|x| *x == g.group).unwrap_or(GROUPS.len()) };
        found.sort_by(|a, b| (group_order(a), a.order, &a.slug).cmp(&(group_order(b), b.order, &b.slug)));
        guides.extend(found);
    }
    Ok(guides)
}

/// Parses one guide.
pub fn parse(lang: Option<Lang>, slug: &str, text: &str) -> Result<Guide, String> {
    let mut guide = Guide { lang, slug: slug.into(), title: String::new(), group: String::new(), order: 0, summary: String::new(), short: String::new(), search: String::new(), body: String::new() };
    let source = guide.source();
    let (front, body) = text.strip_prefix("---\n").and_then(|t| t.split_once("\n---\n")).ok_or_else(|| format!("{source}: a guide starts with a front matter block between --- lines"))?;
    for line in front.lines() {
        let (key, value) = line.split_once(':').ok_or_else(|| format!("{source}: front matter lines are `key: value`"))?;
        let value = value.trim();
        let value = value.strip_prefix('"').and_then(|v| v.strip_suffix('"')).unwrap_or(value).to_string();
        match key.trim() {
            "title" => guide.title = value,
            "group" => guide.group = value,
            "order" => guide.order = value.parse().map_err(|_| format!("{source}: order is a number"))?,
            "summary" => guide.summary = value,
            "short" => guide.short = value,
            "search" => guide.search = value,
            other => return Err(format!("{source}: unknown front matter key {other:?} (title, group, order, summary, short, search)")),
        }
    }
    for (key, value) in [("title", &guide.title), ("summary", &guide.summary), ("short", &guide.short)] {
        if value.is_empty() {
            return Err(format!("{source}: front matter needs `{key}:`"));
        }
    }
    guide.body = body.to_string();
    Ok(guide)
}

/// Builds a guide's page.
pub fn page(docs: &Docs, guide: &Guide) -> Result<Page, String> {
    let mut page = Page {
        path: guide.path(),
        section: guide.lang.map_or(Section::Learn, Section::Lang),
        title: guide.title.clone(),
        summary: guide.summary.clone(),
        short: Some(inline(docs, guide, &guide.short)?),
        pieces: Vec::new(),
    };
    let mut text = String::new();
    let mut in_code = false;
    for line in guide.body.lines() {
        if line.starts_with("```") {
            in_code = !in_code;
        }
        let directive = line.trim().strip_prefix("{{").and_then(|l| l.strip_suffix("}}")).filter(|d| !in_code && !d.contains("}}"));
        match directive.map(|d| block(docs, guide, d)).transpose()?.flatten() {
            Some(piece) => {
                page.pieces.push(Piece::Markdown(std::mem::take(&mut text)));
                page.pieces.push(piece);
            }
            None => {
                text.push_str(&if in_code { line.to_string() } else { inline(docs, guide, line)? });
                text.push('\n');
            }
        }
    }
    page.pieces.push(Piece::Markdown(text));
    Ok(page)
}

/// Expands what may stand inside a line: links to other guides, `{{status}}`, `{{home}}` and members.
fn inline(docs: &Docs, guide: &Guide, line: &str) -> Result<String, String> {
    let from = guide.path();
    let mut out = String::new();
    let mut rest = line;
    while let Some(start) = rest.find("{{") {
        let end = rest[start..].find("}}").ok_or("`{{` without `}}`")? + start;
        out.push_str(&rest[..start]);
        let name = rest[start + 2..end].trim();
        match name {
            "status" => write!(out, "[Status]({}.md)", relative(&from, "status")).unwrap(),
            "home" => write!(out, "[home page]({}.md)", relative(&from, "index")).unwrap(),
            _ => out.push_str(&member_link(docs, guide, name)?),
        }
        rest = &rest[end + 2..];
    }
    out.push_str(rest);
    guide_links(docs, guide, &out)
}

/// `[text](../threads.md)`, which is right for the source file, becomes a link that is right for the page.
fn guide_links(docs: &Docs, guide: &Guide, line: &str) -> Result<String, String> {
    let mut out = String::new();
    let mut rest = line;
    while let Some(at) = rest.find("](") {
        let end = rest[at..].find(')').ok_or("a link without `)`")? + at;
        let url = &rest[at + 2..end];
        out.push_str(&rest[..at + 2]);
        if url.contains("://") || url.starts_with('#') || url.contains("status.md") || url.contains("index.md") || url.contains("reference/") {
            out.push_str(url);
        } else {
            let (file, place) = url.split_once('#').map_or((url, String::new()), |(f, p)| (f, format!("#{p}")));
            let slug = file.strip_suffix(".md").ok_or_else(|| format!("{url}: a link to a guide ends in .md"))?;
            let (lang, slug) = match (slug.strip_prefix("../"), slug.split_once('/')) {
                (Some(other), _) => match other.split_once('/') {
                    Some((l, s)) => (Lang::from_slug(l), s),
                    None => (None, other),
                },
                (None, Some((l, s))) => (Lang::from_slug(l), s),
                (None, None) => (guide.lang, slug),
            };
            let target = docs.guides.iter().find(|g| g.lang == lang && g.slug == slug).ok_or_else(|| format!("{url}: there is no such guide"))?;
            write!(out, "{}.md{place}", relative(&guide.path(), &target.path())).unwrap();
        }
        rest = &rest[end..];
    }
    out.push_str(rest);
    Ok(out)
}

/// `{{Element.getAttribute}}`, `{{Node.textContent=}}` (the call that sets it) or `{{Event}}`, as the language says it.
/// `{{Element.downcast as Element.downcast(node)}}` is a link to the same place, in other words.
fn member_link(docs: &Docs, guide: &Guide, name: &str) -> Result<String, String> {
    let lang = guide.lang.ok_or_else(|| format!("{{{{{name}}}}}: a guide of \"Learn Margen\" cannot name a member"))?;
    let (name, words) = name.split_once(" as ").map_or((name, None), |(n, w)| (n, Some(w)));
    let missing = || format!("{{{{{name}}}}}: {} does not have it", lang.title());
    let from = guide.path();
    let (interface, member) = name.split_once('.').map_or((name, None), |(i, m)| (i, Some(m)));
    let to = relative(&from, &format!("{}/reference/{interface}", lang.slug()));
    let Some(member) = member else {
        docs.surface.members(lang, interface).ok_or_else(missing)?;
        return Ok(format!("[`{}`]({to}.md)", words.map_or_else(|| lang::type_name(lang, interface), str::to_string)));
    };
    let (member, setter) = member.strip_suffix('=').map_or((member, false), |m| (m, true));
    let declarations = docs.surface.declarations(lang, interface, member).ok_or_else(missing)?;
    let declaration = declarations.iter().find(|d| d.setter == setter).ok_or_else(missing)?;
    Ok(format!("[`{}`]({to}.md#{member})", words.unwrap_or(&declaration.name)))
}

/// A directive on a line of its own; `None` if it is one of the inline ones.
fn block(docs: &Docs, guide: &Guide, directive: &str) -> Result<Option<Piece>, String> {
    let (kind, name) = directive.split_once(' ').unwrap_or((directive, ""));
    let lang = || guide.lang.ok_or_else(|| format!("{{{{{directive}}}}}: only a language's guide can show a program"));
    let missing = || format!("{{{{{directive}}}}}: there is none");
    Ok(Some(match kind {
        "program" => {
            // `{{program quickstart as src/main.rs}}`: a reader saves it under another name than ours.
            let (name, file) = name.split_once(" as ").map_or((name, None), |(n, f)| (n, Some(f)));
            let program = docs.programs.get(lang()?, name).ok_or_else(missing)?;
            let piece = program_piece(lang()?, program, file.unwrap_or(&program.file));
            if is_first_with_helpers(docs, guide, name) {
                piece.followed_by("Uses [`helpers.h`](helpers.md).")
            } else {
                piece
            }
        }
        "output" => {
            let text = docs.programs.output(lang()?, name).ok_or_else(missing)?.trim_end();
            Piece::Html { html: format!("<div class=\"code\">{}</div>", page::output_html("Prints", text)), markdown: format!("```text\n{text}\n```"), headings: Vec::new() }
        }
        "file" => {
            let text = docs.programs.file(name).ok_or_else(missing)?;
            let title = name.rsplit('/').next().unwrap_or(name);
            let tag = if title.ends_with(".h") { "c" } else { "cmake" };
            Piece::Html { html: page::code_html(tag, title, text, ""), markdown: format!("`{title}`\n\n```{tag}\n{text}\n```"), headings: Vec::new() }
        }
        "picture" => {
            let picture = docs.programs.pictures.get(name).ok_or_else(missing)?;
            let (width, height) = png_size(picture).ok_or_else(|| format!("{{{{{directive}}}}}: not a PNG"))?;
            let to = relative(&guide.path(), &format!("assets/pictures/{name}.png"));
            let alt = "The picture that Margen drew";
            Piece::Html { html: format!("<figure class=\"picture\"><img src=\"{to}\" width=\"{width}\" height=\"{height}\" alt=\"{alt}\" loading=\"lazy\"><figcaption>Drawn by Margen</figcaption></figure>"), markdown: format!("![{alt}]({to})"), headings: Vec::new() }
        }
        "diagram" => {
            let (html, alt) = docs.diagrams.get(name).ok_or_else(missing)?;
            Piece::Html { html: format!("<figure class=\"dia\" role=\"img\" aria-label=\"{}\">{}</figure>", escape(alt), html.replace("{{root}}", &page::root_of(&guide.path()))), markdown: format!("*{alt}*"), headings: Vec::new() }
        }
        "in-your-language" => in_your_language(docs, guide, name)?,
        "crates" => crates_piece(docs)?,
        "names" => Piece::Markdown(names_table(docs, guide, lang()?)),
        "errors" => errors_table(docs, lang()?),
        _ => return Ok(None),
    }))
}

/// The width and height of a PNG, which stand in its first chunk. A page that knows them keeps the room for the picture.
fn png_size(bytes: &[u8]) -> Option<(u32, u32)> {
    let number = |at: usize| Some(u32::from_be_bytes(bytes.get(at..at + 4)?.try_into().ok()?));
    (bytes.get(12..16)? == b"IHDR").then_some((number(16)?, number(20)?))
}

/// Is this the first program of a C guide that includes the helpers? Below it goes a link to the page that has them.
fn is_first_with_helpers(docs: &Docs, guide: &Guide, name: &str) -> bool {
    let uses = |name: &str| docs.programs.get(Lang::C, name).is_some_and(|p| p.code.contains("\"helpers.h\""));
    let mut shown = guide.body.lines().filter_map(|l| l.trim().strip_prefix("{{program ")?.strip_suffix("}}"));
    guide.lang == Some(Lang::C) && shown.find(|n| uses(n)) == Some(name)
}

/// A program with what it printed, under the name a reader gives its file.
pub fn program_piece(lang: Lang, program: &Program, file: &str) -> Piece {
    let output = program.output.as_deref().filter(|o| !o.trim().is_empty());
    let after = output.map(|o| page::output_html("Prints", o)).unwrap_or_default();
    let mut markdown = format!("`{file}`\n\n```{}\n{}\n```", lang.code(), program.code);
    if let Some(output) = output {
        write!(markdown, "\n\nPrints:\n\n```text\n{}\n```", output.trim_end()).unwrap();
    }
    Piece::Html { html: page::code_html(lang.code(), file, &program.code, &after), markdown, headings: Vec::new() }
}

/// Links to the guide of the same subject in every language that has one: the first of `slugs` that exists.
fn in_your_language(docs: &Docs, guide: &Guide, slugs: &str) -> Result<Piece, String> {
    let mut html = String::from("<nav class=\"your-language\" aria-label=\"In your language\"><h2 id=\"in-your-language\"><a href=\"#in-your-language\">In your language</a></h2><div>");
    let mut markdown = String::from("## In your language\n\n");
    let mut found = 0;
    for lang in Lang::SHOWN {
        let Some(target) = same_subject(docs, slugs, lang) else { continue };
        let to = relative(&guide.path(), &target.path());
        let root = page::root_of(&guide.path());
        write!(html, "<a href=\"{to}.html\" data-lang=\"{}\"><img src=\"{root}assets/logos/{}.svg\" alt=\"\">{}</a>", lang.slug(), lang.slug(), lang.title()).unwrap();
        writeln!(markdown, "- [{}: {}]({to}.md)", lang.title(), target.title).unwrap();
        found += 1;
    }
    if found == 0 {
        return Err(format!("no language has a guide named {slugs}"));
    }
    html.push_str("</div></nav>");
    Ok(Piece::Html { html, markdown, headings: Vec::new() })
}

/// The guide that a page of "Learn Margen" names for a language under "In your language".
pub fn in_language<'a>(docs: &'a Docs, guide: &Guide, lang: Lang) -> Option<&'a Guide> {
    let slugs = guide.body.lines().find_map(|l| l.trim().strip_prefix("{{in-your-language ")?.strip_suffix("}}"))?;
    same_subject(docs, slugs, lang)
}

/// The first of `slugs` that a language has a guide for.
fn same_subject<'a>(docs: &'a Docs, slugs: &str, lang: Lang) -> Option<&'a Guide> {
    slugs.split(' ').find_map(|s| docs.guides.iter().find(|g| g.lang == Some(lang) && g.slug == s))
}

/// The crates a program can use on their own (`docs/site/crates.tsv`). [`crate::status::check_crates`] keeps the list true.
fn crates_piece(docs: &Docs) -> Result<Piece, String> {
    let mut markdown = String::from("| Crate | What it does |\n|---|---|\n");
    for (name, words) in &docs.crates {
        writeln!(markdown, "| [`{name}`]({}/tree/main/crates/{name}) | {words} |", crate::pages::REPO).unwrap();
    }
    Ok(Piece::Markdown(markdown))
}

/// The members a web developer looks for first, by the interface that has them.
const FAMILIAR: &[(&str, &str)] = &[
    ("Document", "querySelector"),
    ("Document", "querySelectorAll"),
    ("Document", "createElement"),
    ("Node", "appendChild"),
    ("Node", "firstChild"),
    ("Node", "textContent"),
    ("Element", "innerHTML"),
    ("Element", "tagName"),
    ("Element", "getAttribute"),
    ("Element", "setAttribute"),
    ("Element", "classList"),
    ("EventTarget", "addEventListener"),
    ("EventTarget", "dispatchEvent"),
    ("Event", "currentTarget"),
    ("Window", "getComputedStyle"),
    ("Window", "innerWidth"),
];

/// Web names next to the language's names, for the members the language has.
fn names_table(docs: &Docs, guide: &Guide, lang: Lang) -> String {
    let mut out = format!("| In the browser | In {} |\n|---|---|\n", lang.title());
    for (interface, member) in FAMILIAR {
        let Some(declarations) = docs.surface.declarations(lang, interface, member) else { continue };
        let mut names: Vec<String> = Vec::new();
        for d in declarations {
            let to = relative(&guide.path(), &format!("{}/reference/{interface}", lang.slug()));
            let name = format!("[`{}`]({to}.md#{member})", d.name);
            if !names.contains(&name) {
                names.push(name);
            }
        }
        writeln!(out, "| `{member}` | {} |", names.join(" ")).unwrap();
    }
    out
}

/// The errors that the calls of a language can fail with: the name, the code, and up to three such calls. Each row has the
/// name as its id, so that a search for the name leads to it.
fn errors_table(docs: &Docs, lang: Lang) -> Piece {
    let mut found: BTreeMap<String, Vec<String>> = BTreeMap::new();
    for (_, interface, _) in refpages::interfaces(docs, lang) {
        for m in refpages::members(docs, lang, interface).iter().filter(|m| m.works()) {
            for error in m.errors.iter().flat_map(|e| pages::errors_in(lang, e)) {
                let calls = found.entry(error).or_default();
                let link = format!("[`{}`](reference/{interface}.md#{})", m.name, m.web);
                if !calls.iter().any(|c| c.starts_with(&format!("[`{}`]", m.name))) {
                    calls.push(link);
                }
            }
        }
    }
    let mut html = String::from("<details class=\"fold\"><summary>Every name</summary><div class=\"table names\"><table><thead><tr><th>Name</th><th>Code</th><th>From, for example</th></tr></thead><tbody>");
    let mut markdown = String::from("| Name | Code | From, for example |\n|---|---|---|\n");
    for (name, calls) in &found {
        let code = pages::error_code(docs, lang, name).unwrap_or_default();
        let calls = calls[..calls.len().min(3)].join(" ");
        // The column is narrow on a phone: every name in it may break at a word.
        let cells: String = markdown::inline(&calls).replace("<wbr>", "").split_inclusive("</code>").map(|part| match part.split_once("<code>") {
            Some((before, name)) => format!("{before}<code>{}</code>", markdown::breakable(name.trim_end_matches("</code>"))),
            None => part.to_string(),
        }).collect();
        write!(html, "<tr id=\"{name}\"><td><code>{}</code></td><td>{code}</td><td>{cells}</td></tr>", markdown::breakable(name)).unwrap();
        writeln!(markdown, "| `{name}` | {code} | {calls} |").unwrap();
    }
    html.push_str("</tbody></table></div></details>");
    Piece::Html { html, markdown, headings: Vec::new() }
}
