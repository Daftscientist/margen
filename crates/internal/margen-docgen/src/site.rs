// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The documentation site: every page as HTML and as Markdown at the same path, with menus and search.
//!
//! ```text
//! index.html                           the home page
//! learn/<guide>.html                   "Learn Margen", which knows no language
//! <lang>/index.html                    a language's home
//! <lang>/<guide>.html                  its guides
//! <lang>/reference/index.html          its reference, and one page for each interface it has
//! status.html                          what works today
//! 404.html                             for a wrong address
//! <lang>/search.json                   the search index of the language
//! llms.txt, llms-full-<lang>.txt       for agents (see crate::llms)
//! assets/                              the theme (docs/site/theme), pictures and icons
//! ```
//!
//! Every link is relative, so the site works under any path. Only `404.html` is served for addresses at any depth, so
//! it alone needs to know where the site is ([`Options::base`]).

use crate::lang::Lang;
use crate::markdown::{self, escape, Heading};
use crate::page::{self, relative, Page, Piece, Section};
use crate::{guides, home, library, llms, refpages, status, Docs};
use margen_bindgen::naming;
use margen_bindgen::types::Ty;
use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write;
use std::path::Path;

/// One output file: path relative to the site root, and its bytes.
pub type File = (String, Vec<u8>);

pub struct Options {
    /// The path the site is served under, with a slash at both ends.
    pub base: String,
}

impl Default for Options {
    fn default() -> Options {
        Options { base: "/margen/".into() }
    }
}

/// The theme (`docs/site/theme`): templates (`*.html`) filled in here, and files copied as they are (`assets/`).
pub struct Theme {
    templates: BTreeMap<String, String>,
    assets: Vec<File>,
}

impl Theme {
    pub fn load(dir: &Path) -> Result<Theme, String> {
        let mut theme = Theme { templates: BTreeMap::new(), assets: Vec::new() };
        for name in ["head", "header", "footer", "page", "home"] {
            let path = dir.join(format!("{name}.html"));
            theme.templates.insert(name.into(), std::fs::read_to_string(&path).map_err(|e| format!("cannot read {}: {e}", path.display()))?);
        }
        collect(&dir.join("assets"), "assets", &mut theme.assets)?;
        Ok(theme)
    }

    /// A template with the shared parts put in.
    fn template(&self, name: &str) -> String {
        let part = |name: &str| self.templates[name].trim_end().to_string();
        part(name).replace("{{head}}", &part("head")).replace("{{header}}", &part("header")).replace("{{footer}}", &part("footer"))
    }
}

fn collect(dir: &Path, to: &str, out: &mut Vec<File>) -> Result<(), String> {
    let Ok(entries) = std::fs::read_dir(dir) else { return Ok(()) };
    for path in entries.flatten().map(|e| e.path()) {
        let to = format!("{to}/{}", path.file_name().unwrap_or_default().to_string_lossy());
        if path.is_dir() {
            collect(&path, &to, out)?;
        } else if !to.ends_with(".license") {
            // (A `.license` file states the licence of the file beside it, for the repository.)
            out.push((to, std::fs::read(&path).map_err(|e| format!("cannot read {}: {e}", path.display()))?));
        }
    }
    Ok(())
}

/// Every page but the home page, in reading order.
pub fn pages(docs: &Docs) -> Result<Vec<Page>, String> {
    let mut out = Vec::new();
    for guide in docs.guides.iter().filter(|g| g.lang.is_none()) {
        out.push(guides::page(docs, guide)?);
    }
    for lang in Lang::ALL {
        for guide in docs.guides.iter().filter(|g| g.lang == Some(lang)) {
            let mut page = guides::page(docs, guide)?;
            if guide.slug == "index" {
                page.pieces.push(language_home(docs, lang));
            }
            out.push(page);
        }
        out.push(refpages::index_page(docs, lang));
        if lang == Lang::C && !docs.library.is_empty() {
            out.push(library::page(docs));
        }
        for (_, interface, _) in refpages::interfaces(docs, lang) {
            out.push(refpages::interface_page(docs, lang, interface));
        }
    }
    out.push(status::page(docs));
    Ok(out)
}

/// The tiles of a language's home: its guides by group, and its reference.
fn language_home(docs: &Docs, lang: Lang) -> Piece {
    let mut html = format!("<div class=\"start\"><a class=\"go-first\" href=\"install.html\"><b>Install</b><span>Get it running</span></a><a class=\"go-first two\" href=\"quickstart.html\"><b>Quickstart</b><span>Your first page</span></a><a class=\"go-first three\" href=\"reference/index.html\"><b>Reference</b><span>{} calls</span></a></div>", status::calls(docs, lang));
    let mut md = String::from("- [Install](install.md)\n- [Quickstart](quickstart.md)\n- [Reference](reference/index.md)\n");
    let mut headings = Vec::new();
    // What else belongs to the start (the helpers of C) follows the three tiles, without a heading.
    let mut group = "Start";
    html.push_str("<ul class=\"cards\">");
    for guide in docs.guides.iter().filter(|g| g.lang == Some(lang) && !matches!(g.slug.as_str(), "index" | "install" | "quickstart")) {
        if guide.group != group && guide.group != "Cookbook" {
            html.push_str("</ul>");
            group = &guide.group;
            let title = if group == "Tasks" { "What do you want to do?" } else { group };
            let id = markdown::slug(title);
            write!(html, "{}<ul class=\"cards\">", markdown::heading(2, &id, &escape(title))).unwrap();
            writeln!(md, "\n## {title}\n").unwrap();
            headings.push(Heading { level: 2, id, text: title.into() });
        }
        write!(html, "<li><a href=\"{}.html\"><b>{}</b><span>{}</span></a></li>", guide.slug, escape(&guide.title), markdown::inline(&guide.summary)).unwrap();
        writeln!(md, "- [{}]({}.md): {}", guide.title, guide.slug, guide.summary).unwrap();
    }
    html.push_str("</ul>");
    Piece::Html { html: html.replace("<ul class=\"cards\"></ul>", ""), markdown: md, headings }
}

/// The links to this page in every language, or to the language's home (`class="away"`) where it has no such page.
fn languages(docs: &Docs, paths: &[String], page: &Page) -> String {
    let rest = page.section.lang().and_then(|_| page.path.split_once('/')).map(|(_, r)| r);
    // One subject under the names that the languages give it.
    const SUBJECTS: &[&[&str]] = &[&["read", "find"], &["async", "threads"], &["memory", "lifetimes", "ownership"]];
    let twins = |rest: &str| SUBJECTS.iter().find(|names| names.contains(&rest)).copied().unwrap_or_default().iter().map(|name| name.to_string());
    let learn = docs.guides.iter().find(|g| g.lang.is_none() && g.path() == page.path);
    let mut out = String::new();
    for lang in Lang::SHOWN {
        let same = rest.and_then(|r| std::iter::once(r.to_string()).chain(twins(r)).map(|r| format!("{}/{r}", lang.slug())).find(|p| paths.contains(p)));
        let away = if rest.is_some() && same.is_none() { format!(" class=\"away\" aria-label=\"{}, which has no such page\"", lang.title()) } else { String::new() };
        // A page of "Learn Margen" leads to the guide that it names itself.
        let own = learn.and_then(|g| guides::in_language(docs, g, lang)).map(guides::Guide::path);
        let target = same.or(own).unwrap_or_else(|| format!("{}/index", lang.slug()));
        let current = if page.section.lang() == Some(lang) { " aria-current=\"true\"" } else { "" };
        let root = page::root_of(&page.path);
        write!(out, "<a href=\"{}.html\" data-lang=\"{1}\"{current}{away}><img src=\"{root}assets/logos/{1}.svg\" alt=\"\">{2}</a>", relative(&page.path, &target), lang.slug(), lang.title()).unwrap();
    }
    out
}

/// The button of the bar at the thumb that opens the languages. In a language's pages it says which one you are in; on
/// the others the style sheet shows the one you chose before, if you did.
fn language_button(page: &Page) -> String {
    let (label, inside) = match page.section.lang() {
        Some(l) => (format!(" aria-label=\"Language: {}\"", l.title()), format!("<img src=\"{}assets/logos/{}.svg\" alt=\"\">{}", page::root_of(&page.path), l.slug(), l.title())),
        None => {
            let root = page::root_of(&page.path);
            let picks: String = Lang::SHOWN.iter().map(|l| format!("<span data-pick=\"{0}\"><img src=\"{root}assets/logos/{0}.svg\" alt=\"\">{1}</span>", l.slug(), l.title())).collect();
            (String::new(), format!("<span class=\"any\"><svg viewBox=\"0 0 24 24\" aria-hidden=\"true\"><path d=\"m9 7-5 5 5 5M15 7l5 5-5 5\"/></svg>Language</span>{picks}"))
        }
    };
    format!("<a href=\"#site-languages\" data-open=\"languages\"{label}>{inside}</a>")
}

/// The menu of the part of the site a page is in.
fn menu(docs: &Docs, page: &Page) -> String {
    let mut out = String::new();
    let link = |path: &str, text: &str| {
        let current = if path == page.path { " aria-current=\"page\"" } else { "" };
        format!("<li><a href=\"{}.html\"{current}>{}</a></li>", relative(&page.path, path), escape(text))
    };
    let lang = page.section.lang();
    let title = lang.map_or("Learn Margen".to_string(), |l| l.title().to_string());
    write!(out, "<h2>{title}</h2><ul>").unwrap();
    let mut group = String::new();
    for guide in docs.guides.iter().filter(|g| g.lang == lang) {
        if guide.group != group && guide.group != "Cookbook" {
            group = guide.group.clone();
            write!(out, "</ul><h2>{}</h2><ul>", escape(&group)).unwrap();
        }
        let text = if guide.slug == "index" && lang.is_some() { "Overview" } else { &guide.title };
        out.push_str(&link(&guide.path(), text));
    }
    out.push_str("</ul>");
    if let Some(lang) = lang {
        let library = if lang == Lang::C && !docs.library.is_empty() { link(&library::path(), library::TITLE) } else { String::new() };
        write!(out, "<h2>Reference</h2><ul>{}{library}</ul>", link(&format!("{}/reference/index", lang.slug()), "All of it")).unwrap();
        let mut section = "";
        for (group, interface, _) in refpages::interfaces(docs, lang) {
            if group != section {
                if !section.is_empty() {
                    out.push_str("</ul></details>");
                }
                let here = refpages::interfaces(docs, lang).iter().any(|(g, i, _)| *g == group && page.path == format!("{}/reference/{i}", lang.slug()));
                write!(out, "<details{}><summary>{}</summary><ul>", if here { " open" } else { "" }, escape(group)).unwrap();
                section = group;
            }
            let path = format!("{}/reference/{interface}", lang.slug());
            out.push_str(&link(&path, &refpages::title(lang, interface)).replace("_", "_<wbr>"));
        }
        out.push_str("</ul></details>");
    }
    out.push_str("<p class=\"elsewhere\">");
    if Section::lang(page.section).is_some() {
        write!(out, "<a href=\"{}.html\">Learn Margen</a>", relative(&page.path, "learn/index")).unwrap();
    }
    let here = if page.path == "status" { " aria-current=\"page\"" } else { "" };
    write!(out, "<a href=\"{}.html\"{here}>Status</a>", relative(&page.path, "status")).unwrap();
    out.push_str("</p>");
    out.replace("<ul></ul>", "")
}

/// "On this page".
fn contents(headings: &[Heading]) -> String {
    let shown: Vec<&Heading> = headings.iter().filter(|h| h.level == 2).collect();
    if shown.len() < 2 {
        return String::new();
    }
    let items: String = shown.iter().map(|h| format!("<li><a href=\"#{}\">{}</a></li>", escape(&h.id), escape(&h.text))).collect();
    format!("<nav class=\"toc\" aria-label=\"On this page\"><h2>On this page</h2><ul>{items}</ul></nav>")
}

/// Links to the guides before and after this one.
fn neighbours(docs: &Docs, page: &Page) -> String {
    let list: Vec<&guides::Guide> = docs.guides.iter().filter(|g| Section::lang(page.section) == g.lang).collect();
    let Some(at) = list.iter().position(|g| g.path() == page.path) else { return String::new() };
    let link = |g: &guides::Guide, class: &str, label: &str| format!("<a class=\"{class}\" href=\"{}.html\"><small>{label}</small>{}</a>", relative(&page.path, &g.path()), escape(&g.title));
    let before = at.checked_sub(1).map(|n| link(list[n], "before", "Before")).unwrap_or_default();
    let after = list.get(at + 1).map(|g| link(g, "after", "Next")).unwrap_or_default();
    format!("<nav class=\"neighbours\" aria-label=\"Other guides\">{before}{after}</nav>")
}

/// Fills what every template has: the title, the way to the root, the language and the Markdown twin.
fn finish(template: String, title: &str, description: &str, root: &str, lang: Option<Lang>, markdown_twin: &str) -> String {
    let shown = lang.unwrap_or(Lang::Python).slug();
    template
        .replace("{{title}}", &escape(title))
        .replace("{{description}}", &escape(description))
        .replace("{{markdown}}", markdown_twin)
        .replace("{{lang}}", lang.map_or("", Lang::slug))
        .replace("{{shown-lang}}", shown)
        .replace("{{repository}}", crate::pages::REPO)
        .replace("{{root}}", root)
}

/// One page as HTML. `root` is the way to the site's root.
pub fn html_page(docs: &Docs, theme: &Theme, paths: &[String], page: &Page, root: &str) -> String {
    let body = page.html();
    let lang = page.section.lang();
    let title = match lang {
        Some(l) if page.title.contains(l.title()) => page.title.clone(),
        Some(l) => format!("{} in {}", page.title, l.title()),
        None => page.title.clone(),
    };
    let is_code = page.path.contains("/reference/") && !page.path.ends_with("/index") && !page.title.contains(' ');
    let heading = if is_code { format!("<code>{}</code>", refpages::breakable(&page.title)) } else { escape(&page.title) };
    let short = page.short.as_ref().map(|s| format!("<p class=\"short\"><b>In short</b> {}</p>", markdown::inline(s))).unwrap_or_default();
    let part = lang.filter(|_| page.path.ends_with("/index") && !page.path.contains("/reference/")).and_then(|l| status::part(docs, l));
    let badge = part.map(|words| format!("<a class=\"part\" href=\"{root}status.html#what-works-in-each-language\"><span class=\"badge\">{words}</span></a>")).unwrap_or_default();
    let kind = match page.path.as_str() {
        p if p.contains("/reference/") => "reference",
        p if p.ends_with("/index") && lang.is_some() => "language",
        "status" => "status",
        _ => "guide",
    };
    let twin = format!("{}.md", page.path.rsplit('/').next().unwrap_or("index"));
    let filled = theme
        .template("page")
        .replace("{{kind}}", kind)
        .replace("{{heading}}", &heading)
        .replace("{{badge}}", &badge)
        .replace("{{language-button}}", &language_button(page))
        .replace("{{short}}", &short)
        .replace("{{languages}}", &languages(docs, paths, page))
        .replace("{{menu}}", &menu(docs, page))
        .replace("{{contents}}", &contents(&body.headings))
        .replace("{{neighbours}}", &neighbours(docs, page))
        .replace("{{content}}", &body.html);
    finish(filled, &format!("{title} | Margen"), &page.summary, root, lang, &twin)
}

pub fn json_string(s: &str) -> String {
    let mut o = String::from("\"");
    for c in s.chars() {
        match c {
            '"' => o.push_str("\\\""),
            '\\' => o.push_str("\\\\"),
            '\n' => o.push_str("\\n"),
            c if (c as u32) < 0x20 => write!(o, "\\u{:04x}", c as u32).unwrap(),
            c => o.push(c),
        }
    }
    o.push('"');
    o
}

/// A language's search index: `[title, address, kind, sentence, other name]` for each guide, section, member and type.
/// The addresses are relative to the site's root; the other name is the web's, so that a search for either finds it, or
/// the words that lead to a guide. An attribute that holds an object has the object's type as a sixth field, so that
/// `class_list.add` finds `add`. A name of the web that the language does not have yet leads to where that is said.
pub fn search_index(docs: &Docs, lang: Lang, pages: &[Page]) -> String {
    let mut entries: Vec<String> = Vec::new();
    let mut push = |fields: &[&str]| entries.push(format!("[{}]", fields.iter().map(|f| json_string(f)).collect::<Vec<_>>().join(",")));
    let search: BTreeMap<String, &str> = docs.guides.iter().map(|g| (g.path(), g.search.as_str())).collect();
    let mine = |p: &&Page| p.section.lang().is_none_or(|l| l == lang) && !p.path.contains("/reference/");
    let anchors = |slug: &str| -> Option<(&Page, String)> {
        let page = pages.iter().find(|p| p.path == format!("{}/{slug}", lang.slug()))?;
        Some((page, page.html().html))
    };
    for page in pages.iter().filter(mine) {
        let kind = if page.section.lang().is_some() { "Guide" } else { "Learn" };
        // A guide is also found by the name of its file and by the words in its front matter.
        let file = page.path.rsplit('/').next().unwrap_or_default().replace('-', " ");
        let words = format!("{file} {}", search.get(&page.path).unwrap_or(&""));
        push(&[&page.title, &format!("{}.html", page.path), kind, &markdown::plain(&page.summary), words.trim()]);
        for h in page.html().headings.iter().filter(|h| h.level == 2 && h.id != "in-your-language") {
            let words = status::SEARCH.iter().find(|(id, _)| page.path == "status" && *id == h.id).map_or("", |(_, words)| words);
            push(&[&h.text, &format!("{}.html#{}", page.path, h.id), &page.title, "", words]);
        }
    }
    // The names that have a row of their own.
    let mut names: BTreeSet<String> = refpages::interfaces(docs, lang).iter().map(|(_, i, _)| refpages::title(lang, i)).collect();
    if lang == Lang::C {
        names.extend(docs.library.entries.iter().map(|e| e.name.clone()).chain(docs.library.codes.iter().map(|(code, _)| code.clone())));
    }
    // The guide to errors explains the one that a failed call gives, and lists the others by name.
    let errors = anchors("errors");
    if let Some((page, _)) = errors.as_ref().filter(|_| lang != Lang::C) {
        let first = page.html().headings.iter().find(|h| h.level == 2).map(|h| format!("#{}", h.id)).unwrap_or_default();
        push(&["DomException", &format!("{}.html{first}", page.path), "Error", &markdown::plain(&page.summary), "DOMException"]);
        names.insert("DomException".into());
    }
    for (_, interface, sentence) in refpages::interfaces(docs, lang) {
        let name = refpages::title(lang, interface);
        let path = format!("{}/reference/{interface}.html", lang.slug());
        push(&[&name, &path, "API", &markdown::plain(sentence), if name == interface { "" } else { interface }]);
        for m in refpages::members(docs, lang, interface) {
            let url = format!("{path}#{}", m.web);
            let sentence = markdown::plain(&m.sentence);
            let web = if m.web == m.name { "" } else { m.web.as_str() };
            match type_held(docs, lang, interface, &m.web) {
                Some(held) => push(&[&m.name, &url, &name, &sentence, web, &held]),
                None => push(&[&m.name, &url, &name, &sentence, web]),
            }
            // The other names of the same member: the call that sets it, one with other arguments, the one to await.
            let declared = docs.surface.declarations(lang, interface, &m.web).into_iter().flatten().map(|d| &d.name);
            for other in declared.chain(&m.awaitable).filter(|n| **n != m.name).collect::<BTreeSet<_>>() {
                push(&[other, &url, &name, &sentence, ""]);
            }
            // The types that only signatures name lead to the first member that takes or gives them.
            for named in m.signatures.iter().flat_map(|s| types_in(lang, s)).filter(|t| !names.contains(t)).collect::<BTreeSet<_>>() {
                push(&[&named, &url, "Type", &format!("{} uses it.", m.name), ""]);
                names.insert(named);
            }
            for error in m.errors.iter().flat_map(|e| crate::pages::errors_in(lang, e)) {
                if names.insert(error.clone()) {
                    let row = errors.as_ref().filter(|(_, html)| html.contains(&format!("id=\"{error}\""))).map(|_| format!("#{error}")).unwrap_or_default();
                    push(&[&error, &format!("{}/errors.html{row}", lang.slug()), "Error", &format!("{} can fail with it.", m.name), ""]);
                }
            }
        }
    }
    // The settings of a window are no members, but a reader looks for them like for one.
    if let Some(page) = pages.iter().find(|p| p.path == format!("{}/settings", lang.slug())) {
        for setting in refpages::window_settings(lang) {
            let words = docs.words.param("Window", "constructor", &naming::snake(&setting.name)).unwrap_or_default();
            push(&[&setting.name, &format!("{}.html", page.path), &page.title, &markdown::plain(words), ""]);
        }
    }
    if lang == Lang::C {
        let path = format!("{}.html", library::path());
        for entry in &docs.library.entries {
            push(&[&entry.name, &format!("{path}#{}", entry.name), library::TITLE, &markdown::plain(&entry.sentence), ""]);
        }
        for (code, number) in &docs.library.codes {
            push(&[code, &format!("{path}#status-codes"), library::TITLE, &format!("Status {number}."), ""]);
        }
    }
    // What the web has, C has already and this language does not.
    let missing = format!("Not in {} yet", lang.title());
    let not_yet = |slug: &str| anchors(slug).filter(|(_, html)| html.contains("id=\"not-yet\"")).map(|(page, _)| format!("{}.html#not-yet", page.path));
    let (reading, events) = (not_yet("read"), not_yet("events"));
    let mut shown: BTreeMap<&str, Option<&str>> = BTreeMap::new();
    for (_, interface, _) in refpages::interfaces(docs, Lang::C) {
        // What you would read a page or hear of events with is explained by the guide to that; the rest by the status page.
        let to = match interface {
            "Node" | "Document" | "Element" | "Text" | "CharacterData" | "NodeList" | "HTMLCollection" => reading.as_deref(),
            "Event" | "EventTarget" => events.as_deref(),
            _ => None,
        };
        if docs.surface.members(lang, interface).is_none() {
            shown.insert(interface, to);
        }
        for m in docs.surface.members(Lang::C, interface).into_iter().flat_map(|m| m.keys()).filter(|m| *m != "constructor" && docs.surface.find(lang, m).is_none()) {
            let to = if m == "click" { events.as_deref() } else { to };
            let place = shown.entry(m).or_default();
            *place = place.or(to);
        }
    }
    // A name of the web that leads to a guide of another language is no less missing here.
    let known = |word: &str| docs.surface.find(lang, word).is_some() || docs.guides.iter().any(|g| g.lang == Some(lang) && g.search.contains(word));
    for word in docs.guides.iter().filter(|g| g.lang != Some(lang)).flat_map(|g| g.search.split(", ")) {
        if word.starts_with(|c: char| c.is_ascii_lowercase()) && word.contains(|c: char| c.is_ascii_uppercase()) && word.chars().all(|c| c.is_ascii_alphanumeric()) && !known(word) {
            shown.entry(word).or_default();
        }
    }
    for (name, to) in shown {
        push(&[name, to.unwrap_or("status.html#what-works-in-each-language"), &missing, "", ""]);
    }
    format!("[\n{}\n]\n", entries.join(",\n"))
}

/// The type of the object that an attribute holds, if it has a page: `DOMTokenList` for `Element.classList`.
fn type_held(docs: &Docs, lang: Lang, interface: &str, member: &str) -> Option<String> {
    let member = docs.api.interfaces.get(interface)?.members.iter().find(|m| m.name == member)?;
    match member.getter()?.ret.inner() {
        Ty::Interface(name) => docs.surface.members(lang, name).map(|_| refpages::title(lang, name)),
        _ => None,
    }
}

/// The names of types in a signature: `EventInit`, or `margen_event_init` in C.
fn types_in(lang: Lang, signature: &str) -> Vec<String> {
    let words = signature.split(|c: char| !c.is_ascii_alphanumeric() && c != '_');
    let is_type = |w: &&str| match lang {
        // A function ends in its bracket; everything else that starts so is a type.
        Lang::C => w.starts_with("margen_") && !signature.contains(&format!("{w}(")),
        _ => w.len() > 4 && w.starts_with(|c: char| c.is_ascii_uppercase()) && w.contains(|c: char| c.is_ascii_lowercase()) && w[1..].contains(|c: char| c.is_ascii_uppercase()),
    };
    words.filter(is_type).map(String::from).collect()
}

/// Ids that a page has twice, where a link could only lead to the first.
pub fn double_ids(files: &[File]) -> Vec<String> {
    let mut problems = Vec::new();
    for (path, bytes) in files.iter().filter(|(p, _)| p.ends_with(".html")) {
        let text = String::from_utf8_lossy(bytes);
        let mut seen = BTreeSet::new();
        // Only inside tags: a page may show HTML as text.
        for id in text.split('<').filter_map(|t| t.split('>').next()?.split(" id=\"").nth(1)?.split('"').next()) {
            if !seen.insert(id) {
                problems.push(format!("{path}: the id {id:?} is there twice"));
            }
        }
    }
    problems
}

/// Builds the whole site. `brand` is the brand pack directory, whose icons are copied into `assets/`.
pub fn build(docs: &Docs, theme: &Theme, brand: Option<&Path>, options: &Options) -> Result<Vec<File>, String> {
    let mut files: Vec<File> = Vec::new();
    let pages = pages(docs)?;
    let paths: Vec<String> = pages.iter().map(|p| p.path.clone()).collect();
    for page in &pages {
        files.push((format!("{}.md", page.path), page.markdown().into_bytes()));
        files.push((format!("{}.html", page.path), html_page(docs, theme, &paths, page, &page::root_of(&page.path)).into_bytes()));
    }
    let description = "Build interfaces, make images and edit pages with HTML and CSS, from Python, Bun, Rust, C++ or C.";
    let home = home::fill(docs, &theme.template("home"))?;
    files.push(("index.html".into(), finish(home, "Margen: HTML and CSS for any program", description, "", None, "index.md").into_bytes()));
    files.push(("index.md".into(), home::markdown().into_bytes()));
    for lang in Lang::ALL {
        files.push((format!("{}/search.json", lang.slug()), search_index(docs, lang, &pages).into_bytes()));
        files.push((format!("llms-full-{}.txt", lang.slug()), llms::full(lang, &pages).into_bytes()));
    }
    files.push(("llms.txt".into(), llms::index(&pages).into_bytes()));
    files.push((".nojekyll".into(), Vec::new()));
    let missing = Page {
        path: "404".into(),
        section: Section::Site,
        title: "There is no page here".into(),
        summary: "This address leads nowhere.".into(),
        short: None,
        pieces: vec![Piece::Html { html: "<p class=\"short\">The page may have moved. <span class=\"by-script\"><a href=\"index.html\" data-open=\"search\">Search for it</a>, or start </span><span class=\"no-script\">Start </span>again from the <a href=\"index.html\">home page</a>.</p><div class=\"start\"><a class=\"go-first\" href=\"index.html\"><b>Home</b><span>Start again</span></a><a class=\"go-first two\" href=\"learn/index.html\"><b>Learn</b><span>What Margen is</span></a><a class=\"go-first three\" href=\"status.html\"><b>Status</b><span>What works today</span></a></div>".into(), markdown: String::new(), headings: Vec::new() }],
    };
    let html = html_page(docs, theme, &paths, &missing, &options.base);
    // It is the one page without a Markdown twin: the links to it go.
    let html = without_links_to(&html, "404.md");
    files.push(("404.html".into(), rooted(&html, &options.base).into_bytes()));
    files.extend(theme.assets.iter().cloned());
    for (name, bytes) in &docs.programs.pictures {
        files.push((format!("assets/pictures/{name}.png"), bytes.clone()));
    }
    if let Some(brand) = brand {
        for (from, to) in [("favicons/favicon.svg", "assets/favicon.svg"), ("favicons/favicon-32.png", "assets/favicon-32.png"), ("favicons/favicon-180.png", "assets/apple-touch-icon.png")] {
            let bytes = std::fs::read(brand.join(from)).map_err(|e| format!("cannot read {}: {e}", brand.join(from).display()))?;
            files.push((to.to_string(), bytes));
        }
    }
    files.sort_by(|a, b| a.0.cmp(&b.0));
    match double_ids(&files) {
        problems if problems.is_empty() => Ok(files),
        problems => Err(format!("{} id(s) used twice:\n  {}", problems.len(), problems.join("\n  "))),
    }
}

/// The page without its `<a>` and `<link>` elements that lead to `target`.
fn without_links_to(html: &str, target: &str) -> String {
    let mut out = html.to_string();
    while let Some(at) = out.find(&format!("href=\"{target}\"")) {
        let start = out[..at].rfind('<').unwrap_or(at);
        let end = if out[start..].starts_with("<a") { out[at..].find("</a>").map(|n| at + n + 4) } else { out[at..].find('>').map(|n| at + n + 1) };
        out.replace_range(start..end.unwrap_or(out.len()), "");
    }
    out
}

/// Makes the relative links of a page at the site's root start at `base`, so that they work from any address.
fn rooted(html: &str, base: &str) -> String {
    let mut out = String::new();
    let mut rest = html;
    while let Some((at, attribute)) = ["href=\"", "src=\""].iter().filter_map(|a| rest.find(a).map(|n| (n, *a))).min() {
        let start = at + attribute.len();
        out.push_str(&rest[..start]);
        rest = &rest[start..];
        if !rest.starts_with(['/', '#']) && !rest.starts_with("http") && !rest.starts_with("data:") {
            out.push_str(base);
        }
    }
    out + rest
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_page_without_a_twin_has_no_link_to_it() {
        assert_eq!(without_links_to(r#"<link rel="x" href="404.md"><p><a href="a.md">a</a><a class="b" href="404.md">text</a></p>"#, "404.md"), r#"<p><a href="a.md">a</a></p>"#);
    }

    #[test]
    fn links_of_the_404_page_start_at_the_base() {
        assert_eq!(rooted(r##"<a href="x.html"><img src="/m/a.svg"><a href="#c"><a href="https://e.org">"##, "/m/"), r##"<a href="/m/x.html"><img src="/m/a.svg"><a href="#c"><a href="https://e.org">"##);
    }
}
