// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The reference: one page for each interface a language has, with its members grouped by task.
//!
//! What a page lists comes from the language's own binding ([`crate::surface`]); what it says comes from the
//! descriptions ([`crate::reference`], [`crate::words`]). So a member is there exactly when the language has it, with
//! the signature it really has, and names in a description are turned into the language's names.

use crate::api::MemberKind;
use crate::highlight;
use crate::lang::{self, Lang};
use crate::markdown::{self, escape, Heading};
use crate::page::{self, Page, Piece, Section};
use crate::pages;
use crate::reference::{first_sentence, Engine};
use crate::results::Failure;
use crate::surface::Declaration;
use crate::Docs;
use margen_bindgen::naming;
use margen_bindgen::types::Ty;
use std::collections::BTreeMap;
use std::fmt::Write;

/// One argument, as the signature declares it.
#[derive(Clone, Debug, PartialEq)]
pub struct Param {
    pub name: String,
    pub ty: String,
    /// What it is when left out; empty for an argument that must be given.
    pub default: String,
}

/// A page with more members than this shows their names, sentences and signatures, and folds the rest away.
const LONG_PAGE: usize = 40;
const NEEDS_LAYOUT: &str = "Not finished: needs layout";
const SWITCHED_OFF: &str = "Switched off";
const BROKEN: &str = "Does not work yet";

/// Everything a page shows about one member. All text is Markdown.
pub struct MemberDoc {
    /// The web name, which is also its anchor.
    pub web: String,
    pub name: String,
    pub group: String,
    pub signatures: Vec<String>,
    /// The form that can be awaited, by name.
    pub awaitable: Option<String>,
    pub sentence: String,
    /// What is worth knowing beyond the sentence, shown folded.
    pub more: Vec<String>,
    pub params: Vec<(Param, String)>,
    /// The settings an argument is made of, by the argument's name: `bubbles` of `eventInitDict`, with words.
    pub fields: Vec<(String, Vec<(String, String)>)>,
    pub returns: Option<String>,
    pub errors: Option<String>,
    /// A few words when it does not work everywhere yet, shown as a badge that links to the status page.
    pub badge: Option<&'static str>,
    pub import: Option<String>,
    /// C only: who owns what.
    pub ownership: Vec<String>,
    /// Code, and what it gives.
    pub example: Option<(String, String)>,
    pub spec: String,
    pub mdn: Option<String>,
    /// Text that names something the language does not have.
    pub strange: Vec<String>,
}

impl MemberDoc {
    /// Whether calling it does its job today.
    pub fn works(&self) -> bool {
        !self.badge.is_some_and(|b| [NEEDS_LAYOUT, SWITCHED_OFF, BROKEN].contains(&b))
    }
}

/// The members of an interface a language has, in the order the page shows them.
pub fn members(docs: &Docs, lang: Lang, interface: &str) -> Vec<MemberDoc> {
    let Some(declared) = docs.surface.members(lang, interface) else { return Vec::new() };
    let mut out: Vec<MemberDoc> = declared.iter().map(|(web, d)| member_doc(docs, lang, interface, web, d)).collect();
    out.sort_by_key(|m| {
        let (group, at, _) = docs.words.place(interface, &m.web);
        (group, at, m.name.clone())
    });
    out
}

fn member_doc(docs: &Docs, lang: Lang, interface: &str, web: &str, declarations: &[Declaration]) -> MemberDoc {
    let iface = docs.api.interfaces.get(interface);
    let member = iface.and_then(|i| i.members.iter().find(|m| m.name == web));
    let page = docs.reference.pages.get(interface);
    let description = page.and_then(|p| p.member(web));
    let say = |text: &str| localize(docs, lang, interface, text);

    let strange = description.map(|d| [Some(first_sentence(&d.text)), d.returns.clone(), d.errors.clone()].into_iter().flatten().filter(|t| !say(t).1).collect()).unwrap_or_default();
    let (sentence, mut more) = match description {
        Some(d) => {
            let sentence = first_sentence(&d.text);
            let rest = d.text.split_whitespace().collect::<Vec<_>>().join(" ");
            let rest = rest.strip_prefix(sentence.as_str()).unwrap_or("").trim().to_string();
            (say(&sentence).0, [rest].into_iter().chain(d.notes.iter().cloned()).filter(|t| !t.is_empty()).collect())
        }
        None => (say(docs.words.member(interface, web).unwrap_or_default()).0, Vec::new()),
    };
    // A sentence about something the language does not have would only confuse.
    more = more.iter().map(|t| sentences(t).iter().map(|s| say(s)).filter(|(_, known)| *known).map(|(s, _)| s).collect::<Vec<_>>().join(" ")).filter(|t| !t.is_empty()).map(|t| capital(&t)).collect();

    let first = &declarations[0];
    let params = if (interface, web) == ("Window", "constructor") {
        window_settings(lang)
    } else {
        declarations.iter().filter(|d| !d.setter).max_by_key(|d| d.signature.len()).map(|d| params(lang, &d.signature)).unwrap_or_default()
    };
    let fields = params.iter().map(|p| (p.name.clone(), fields(docs, lang, &p.ty))).filter(|(_, f)| !f.is_empty()).collect();
    let params = params
        .into_iter()
        .map(|p| {
            let key = snake(&p.name);
            // Python takes a set of settings as arguments of the call: each is a field of the dictionary.
            let field = || member?.functions.iter().flat_map(|f| &f.params).find_map(|q| match q.ty.inner() {
                Ty::Dictionary(d) => docs.words.field(d, &key),
                Ty::Union(u) => u.members.iter().find_map(|t| if let Ty::Dictionary(d) = t.inner() { docs.words.field(d, &key) } else { None }),
                _ => None,
            });
            let words = docs.words.param_in(lang, interface, web, &key).or_else(field).unwrap_or_default().to_string();
            (p, words)
        })
        .collect();
    let fails = member.is_some_and(|m| m.functions.iter().any(|f| f.status));
    let errors = match description.and_then(|d| d.errors.as_ref()) {
        Some(e) => Some(pages::errors_text(lang, &say(e).0)),
        // The compiler already refuses an argument of the wrong kind.
        None if matches!(lang, Lang::Rust | Lang::Cpp | Lang::C) => None,
        None if fails && member.is_some_and(|m| m.setter().is_some()) => Some(format!("{} when you set it to a value of the wrong kind.", pages::error_in(lang, "TypeError").unwrap_or_default())),
        None if fails && member.is_some_and(|m| !m.functions.iter().all(|f| f.params.is_empty())) => Some(format!("{} for an argument of the wrong kind.", pages::error_in(lang, "TypeError").unwrap_or_default())),
        None => None,
    };
    let engine = match (iface, member) {
        (Some(i), Some(m)) => pages::member_engine(i, m, page, description),
        _ => Engine::None,
    };
    MemberDoc {
        web: web.to_string(),
        name: first.name.clone(),
        group: docs.words.place(interface, web).2.to_string(),
        signatures: declarations.iter().filter(|d| !d.signature.is_empty()).map(|d| d.signature.clone()).chain(functions_taken(docs, lang, declarations)).collect(),
        awaitable: docs.surface.awaitable(lang, interface, web).map(String::from),
        sentence,
        more,
        params,
        fields,
        returns: description.and_then(|d| d.returns.as_ref()).map(|r| say(r).0).map(|r| {
            // A `margen_string` is a struct, so it is its text that can be missing.
            let string = lang == Lang::C && declarations.iter().any(|d| d.signature.starts_with("margen_string ") || d.signature.contains("margen_string* result"));
            if string { r.replace("`NULL`", "a string whose `data` is `NULL`") } else { r }
        }),
        errors,
        badge: match (engine, docs.examples.failure(lang, interface, web)) {
            (Engine::LayoutLater, _) => Some(NEEDS_LAYOUT),
            (_, Some(Failure::SwitchedOff)) => Some(SWITCHED_OFF),
            (_, Some(Failure::Broken)) => Some(BROKEN),
            (Engine::Style, None) => Some("Needs the style engine"),
            (Engine::Layout, None) => Some("Needs the layout engine"),
            (Engine::Animations, None) => Some("Needs the animations engine"),
            (Engine::None, None) => None,
        },
        import: Some(first.home.replace("margen::", "")).filter(|h| !h.is_empty()).map(|h| format!("use margen::{h};")),
        ownership: if lang == Lang::C { member.map(|m| m.functions.iter().flat_map(pages::c_ownership).fold(Vec::new(), |mut all, line| { if !all.contains(&line) { all.push(line) } all })).unwrap_or_default() } else { Vec::new() },
        // Without layout a member may answer, but not with the truth.
        example: docs.examples.shown(lang, interface, web).filter(|_| engine != Engine::LayoutLater),
        spec: match (iface, member) {
            (Some(i), Some(m)) if !i.margen_only => pages::member_spec(i, m, description),
            _ => String::new(),
        },
        mdn: match (iface, member) {
            (Some(i), Some(m)) if m.kind != MemberKind::Constant => pages::member_mdn(i, m, description),
            _ => None,
        },
        strange,
    }
}

/// C only: what the functions that a call takes must look like. `margen_free_fn` is everywhere the same and has its words.
fn functions_taken(docs: &Docs, lang: Lang, declarations: &[Declaration]) -> Vec<String> {
    let all = declarations.iter().filter(|_| lang == Lang::C).flat_map(|d| docs.surface.callbacks(&d.signature)).filter(|c| !c.contains("margen_free_fn"));
    all.map(String::from).fold(Vec::new(), |mut out, c| { if !out.contains(&c) { out.push(c) } out })
}

/// The fields of the set of settings that `ty` names, with their words (`EventInit.bubbles` in `params.tsv`), as far as the
/// language has them.
fn fields(docs: &Docs, lang: Lang, ty: &str) -> Vec<(String, String)> {
    let names = |word: &str, name: &str| word == name || word.strip_prefix(name).is_some_and(|rest| rest.starts_with("Or") || rest.starts_with("_or_"));
    let words: Vec<&str> = ty.split(|c: char| !c.is_ascii_alphanumeric() && c != '_').collect();
    for dictionary in docs.words.dictionaries() {
        let name = lang::type_name(lang, dictionary);
        if words.iter().any(|w| names(w, &name)) {
            return docs.surface.fields(lang, &name).iter().filter_map(|f| Some((f.clone(), docs.words.field(dictionary, &snake(f))?.to_string()))).collect();
        }
    }
    Vec::new()
}

/// The settings of a window. Most languages take them as one object, whose signature does not name them.
pub fn window_settings(lang: Lang) -> Vec<Param> {
    ["html", "width", "height", "devicePixelRatio", "engines", "colorScheme", "mediaType", "contentType", "baseURL"]
        .map(|name| Param { name: if lang == Lang::Bun { name.into() } else { naming::snake(name) }, ty: String::new(), default: String::new() })
        .into()
}

/// The arguments in a signature, without the object itself and without C's place for the result.
pub fn params(lang: Lang, signature: &str) -> Vec<Param> {
    let Some(open) = signature.find('(') else { return Vec::new() };
    let mut depth = 0;
    let mut parts = vec![String::new()];
    let mut previous = ' ';
    for c in signature[open..].chars() {
        match c {
            '(' | '[' | '<' | '{' => depth += 1,
            '>' if previous == '-' => {} // the arrow of a function's type
            ')' | ']' | '>' | '}' => depth -= 1,
            _ => {}
        }
        previous = c;
        if depth == 0 {
            break;
        }
        match c {
            ',' if depth == 1 => parts.push(String::new()),
            '(' if depth == 1 => {}
            c => parts.last_mut().expect("there is always one part").push(c),
        }
    }
    parts
        .iter()
        .map(|p| p.trim())
        .filter(|p| !p.is_empty() && !matches!(*p, "&self" | "self" | "void" | "*" | "/"))
        .filter_map(|p| {
            let (head, default) = p.split_once(" = ").map_or((p, ""), |(h, d)| (h, d));
            let (name, ty) = match lang {
                Lang::Rust | Lang::Python | Lang::Bun => head.split_once(": ").unwrap_or((head, "")),
                Lang::C | Lang::Cpp => {
                    let at = head.rfind([' ', '*', '&'])? + 1;
                    (&head[at..], head[..at].trim())
                }
            };
            if lang == Lang::C && matches!(name, "self" | "result") {
                return None;
            }
            let optional = name.ends_with('?');
            let default = if optional && default.is_empty() { "optional" } else { default };
            Some(Param { name: name.trim_end_matches('?').to_string(), ty: ty.trim().to_string(), default: default.to_string() })
        })
        .collect()
}

/// An argument's name in snake_case, without the marks a language puts around it: `...tokens`, `*tokens`, `type_`.
fn snake(name: &str) -> String {
    let name = name.trim_start_matches(['.', '*']).trim_end_matches('_');
    if name.contains('_') { name.to_string() } else { naming::snake(name) }
}

/// Splits Markdown text into sentences.
fn sentences(text: &str) -> Vec<String> {
    let mut out = Vec::new();
    let mut rest = text.trim();
    while !rest.is_empty() {
        let s = first_sentence(rest);
        let used = rest.strip_prefix(s.as_str()).map_or(rest.len(), |_| s.len());
        out.push(rest[..used].to_string());
        rest = rest[used..].trim_start();
    }
    out
}

/// Turns the web names in a description into the language's names. Also says whether the language has all of them.
///
/// Only code spans are looked at: `getAttribute`, `classList.add` and `Node`, but not `"beforeend"` or `<div>`. In "the
/// `id` attribute" and "a `click` event" they are words of HTML, which are the same in every language.
pub fn localize(docs: &Docs, lang: Lang, interface: &str, text: &str) -> (String, bool) {
    let mut out = String::new();
    let mut known = true;
    let parts: Vec<&str> = text.split('`').collect();
    for (n, part) in parts.iter().copied().enumerate() {
        if n % 2 == 0 {
            out.push_str(&name_nothing(lang, &unlink(part)));
            continue;
        }
        let of_html = parts.get(n + 1).is_some_and(|after| after.starts_with(" attribute") || after.starts_with(" event")) && !part.contains(|c: char| c.is_ascii_uppercase());
        if of_html {
            write!(out, "`{part}`").unwrap();
            continue;
        }
        let start = out.len();
        let call = part.ends_with("()");
        let name = part.trim_end_matches("()");
        let word = !name.is_empty() && name.chars().all(|c| c.is_ascii_alphanumeric() || c == '.');
        let said = if !word { local_expression(docs, lang, interface, part) } else { local_name(docs, lang, interface, name).map(|n| if call && n != part { format!("{n}()") } else { n }) };
        match said {
            Some(said) => write!(out, "`{said}`").unwrap(),
            None => {
                known = false;
                write!(out, "`{part}`").unwrap();
            }
        }
        if out[start..].trim_matches('`') != part {
            fit_article(&mut out, start);
        }
    }
    (out, known)
}

/// "an `Attr`" is "a `margen_attr`" in C: the article before the name at `start` follows the name as the language has it.
fn fit_article(text: &mut String, start: usize) {
    let name = text[start..].trim_start_matches('`').to_ascii_lowercase();
    let before = &text[..start];
    let word = before.trim_end().rsplit([' ', '\n', '(']).next().unwrap_or_default();
    // How a name with `u` is said depends on the word, so its article stays.
    if !before.ends_with([' ', '\n']) || !matches!(word, "a" | "an" | "A" | "An") || name.starts_with('u') {
        return;
    }
    let fits = if name.starts_with(['a', 'e', 'i', 'o']) || name.starts_with("html") { "n" } else { "" };
    let at = before.trim_end().len() - word.len();
    let article = format!("{}{fits}", &word[..1]);
    text.replace_range(at..at + word.len(), &article);
}

/// A call or an access in a description, such as `getAttribute("href")` or `link.href`, with the language's names.
fn local_expression(docs: &Docs, lang: Lang, interface: &str, code: &str) -> Option<String> {
    let end = code.find(|c: char| !c.is_ascii_alphanumeric()).unwrap_or(code.len());
    let name = &code[..end];
    if code[end..].starts_with('(') && name.contains(|c: char| c.is_ascii_uppercase()) {
        return local_name(docs, lang, interface, name).map(|n| n + &code[end..]);
    }
    Some(code.to_string())
}

/// "the element, or null" with the language's own word for null, and Python's for true and false.
fn name_nothing(lang: Lang, text: &str) -> String {
    let words: &[(&str, &str)] = match lang {
        Lang::Python => &[("null", "`None`"), ("true", "`True`"), ("false", "`False`")],
        Lang::Rust => &[("null", "`None`")],
        Lang::Cpp => &[("null", "`std::nullopt`")],
        Lang::C => &[("null", "`NULL`")],
        Lang::Bun => &[("null", "`null`")],
    };
    let is_word = |c: char| c.is_ascii_alphanumeric() || matches!(c, '_' | '-');
    let mut out = String::new();
    for piece in text.split_inclusive(|c| !is_word(c)) {
        let word = piece.trim_end_matches(|c| !is_word(c));
        match words.iter().find(|(w, _)| *w == word) {
            Some((_, said)) => out.push_str(&piece.replacen(word, said, 1)),
            None => out.push_str(piece),
        }
    }
    out
}

/// `[Node](Node.md)` as its text: descriptions are shown where such a link may lead nowhere.
fn unlink(text: &str) -> String {
    let mut out = String::new();
    let mut rest = text;
    while let Some(at) = rest.find("](") {
        let Some(open) = rest[..at].rfind('[') else { break };
        let Some(end) = rest[at..].find(')') else { break };
        write!(out, "{}{}", &rest[..open], &rest[open + 1..at]).unwrap();
        rest = &rest[at + end + 1..];
    }
    out + rest
}

/// What a language calls a web name used in a description; `None` if the web has it and the language does not.
fn local_name(docs: &Docs, lang: Lang, interface: &str, name: &str) -> Option<String> {
    let mut near: Vec<String> = vec![interface.to_string()];
    near.extend(docs.api.ancestors(interface));
    near.extend(["Element", "Node", "Document", "HTMLElement", "Event", "EventTarget", "DOMTokenList", "CSSStyleDeclaration", "Window", "NodeList"].map(String::from));
    let find = |owners: &[String], member: &str| owners.iter().find_map(|i| docs.surface.declarations(lang, i, member)).map(|d| d[0].name.clone());
    // Is it the name of a member of the web at all? `div` and `href` in a description are HTML, not members, unless a
    // word in the middle has a capital letter.
    let looks_like_member = |m: &str| m.starts_with(|c: char| c.is_ascii_lowercase()) && m.contains(|c: char| c.is_ascii_uppercase());
    if let Some((owner, member)) = name.split_once('.') {
        if docs.api.interfaces.contains_key(owner) {
            let mut owners = vec![owner.to_string()];
            owners.extend(docs.api.ancestors(owner));
            return find(&owners, member);
        }
        // `link.href`: a variable, and a member that the language must have.
        return docs.surface.find(lang, member).map(|n| if lang == Lang::C { n } else { format!("{owner}.{n}") });
    }
    if docs.api.interfaces.contains_key(name) {
        return docs.surface.members(lang, name).map(|_| lang::type_name(lang, name));
    }
    match find(&near, name) {
        None if name != interface && web_only(docs, lang, interface, name) => None,
        Some(n) if looks_like_member(name) || docs.surface.has(lang, interface, name) => Some(n),
        _ if looks_like_member(name) => docs.surface.find(lang, name),
        _ => Some(name.to_string()),
    }
}

/// Whether a word such as `remove` names a member of this interface or of its parents that the language does not have.
fn web_only(docs: &Docs, lang: Lang, interface: &str, word: &str) -> bool {
    std::iter::once(interface.to_string()).chain(docs.api.ancestors(interface)).any(|i| docs.api.interfaces.get(&i).is_some_and(|i| i.members.iter().any(|m| m.name == word)) && !docs.surface.has(lang, &i, word))
}

/// The page's title: the type's name, or the namespace's.
pub fn title(lang: Lang, interface: &str) -> String {
    lang::type_name(lang, interface)
}

/// The interfaces a language has, in the order of the menu, with the section of each.
pub fn interfaces(docs: &Docs, lang: Lang) -> Vec<(&str, &str, &str)> {
    docs.words.interfaces.iter().filter(|i| docs.surface.members(lang, &i.name).is_some()).map(|i| (i.section.as_str(), i.name.as_str(), i.sentence.as_str())).collect()
}

/// The page of one interface.
pub fn interface_page(docs: &Docs, lang: Lang, interface: &str) -> Page {
    let sentence = docs.words.interface(interface).map(|i| i.sentence.clone()).unwrap_or_default();
    let members = members(docs, lang, interface);
    let mut pieces = Vec::new();
    let parents: Vec<String> = docs.api.ancestors(interface).into_iter().filter(|a| docs.surface.members(lang, a).is_some()).collect();
    let mut intro = String::new();
    if !parents.is_empty() {
        let links: Vec<String> = parents.iter().map(|p| format!("[`{}`]({p}.md)", lang::type_name(lang, p))).collect();
        writeln!(intro, "It also has everything from {}.", and(&links)).unwrap();
    }
    if lang == Lang::C {
        writeln!(intro, "\nIts header is `margen/margen.h`.").unwrap();
    }
    pieces.push(Piece::Markdown(intro));
    if members.len() > 3 {
        pieces.push(overview(&members));
    }
    let links = type_links(docs, lang, interface);
    let mut group = "";
    for member in &members {
        if member.group != group {
            group = &member.group;
            let id = format!("group-{}", markdown::slug(group));
            pieces.push(Piece::Html { html: markdown::heading(2, &id, &escape(group)), markdown: format!("## {group}"), headings: vec![Heading { level: 2, id, text: group.to_string() }] });
        }
        pieces.push(member_piece(lang, member, members.len() > LONG_PAGE, &page::root_of(&format!("{}/reference/{interface}", lang.slug())), &links));
    }
    Page { path: format!("{}/reference/{interface}", lang.slug()), section: Section::Lang(lang), title: title(lang, interface), summary: sentence.clone(), short: Some(sentence + &guide_sentence(docs, lang, interface)), pieces }
}

/// The guides that show the most used objects at work; the first that a language has is named on the object's page.
const GUIDES: &[(&str, &[&str])] = &[
    ("Window", &["settings"]),
    ("Document", &["find"]),
    ("Element", &["find"]),
    ("Node", &["change"]),
    ("EventTarget", &["events"]),
    ("Event", &["events"]),
    ("EventListener", &["events"]),
    ("MutationObserver", &["events"]),
    ("CSSStyleDeclaration", &["style"]),
];

/// "See [Listen to events](../events.md).", where there is one.
fn guide_sentence(docs: &Docs, lang: Lang, interface: &str) -> String {
    let slugs = GUIDES.iter().find(|(i, _)| *i == interface).map_or(&[][..], |(_, s)| *s);
    let guide = slugs.iter().find_map(|s| docs.guides.iter().find(|g| g.lang == Some(lang) && g.slug == *s));
    guide.map(|g| format!(" See [{}](../{}.md).", g.title, g.slug)).unwrap_or_default()
}

/// Where the types in a signature lead, by name: every type that has a page, but not the page's own.
pub type Links = BTreeMap<String, String>;

/// What a language calls the web's `DOMException`.
pub fn error_class(lang: Lang) -> &'static str {
    if matches!(lang, Lang::Python | Lang::Bun) { "DOMException" } else { "DomException" }
}

fn type_links(docs: &Docs, lang: Lang, interface: &str) -> Links {
    let mut links: Links = interfaces(docs, lang).iter().filter(|(_, i, _)| *i != interface).map(|(_, i, _)| (title(lang, i), format!("{i}.html"))).collect();
    if lang != Lang::C && docs.guides.iter().any(|g| g.lang == Some(lang) && g.slug == "errors") {
        links.insert(error_class(lang).into(), "../errors.html".into());
    }
    links
}

/// "a, b and c".
pub fn and(words: &[String]) -> String {
    match words {
        [] => String::new(),
        [one] => one.clone(),
        [start @ .., last] => format!("{} and {last}", start.join(", ")),
    }
}

/// Every member of the page with its sentence, by task: rows on a wide screen, stacked on a phone.
fn overview(members: &[MemberDoc]) -> Piece {
    let mut html = String::from("<div class=\"overview\">");
    let mut md = String::new();
    let mut group = "";
    for m in members {
        if m.group != group {
            if !group.is_empty() {
                html.push_str("</ul></details>");
            }
            let quiet = matches!(m.group.as_str(), "Accessibility" | "Old names" | "Constants");
            write!(html, "<details{}><summary>{}</summary><ul>", if quiet { "" } else { " open" }, escape(&m.group)).unwrap();
            write!(md, "\n**{}**\n\n", m.group).unwrap();
            group = &m.group;
        }
        // Read aloud, a name must not fall into the parts it may break into.
        let label = escape(&format!("{}: {}", m.name, markdown::plain(&m.sentence)));
        write!(html, "<li><a href=\"#{0}\" aria-label=\"{label}\"><code>{1}</code><span>{2}</span></a></li>", m.web, breakable(&m.name), markdown::inline(&m.sentence)).unwrap();
        writeln!(md, "- [`{}`](#{}): {}", m.name, m.web, m.sentence).unwrap();
    }
    html.push_str("</ul></details></div>");
    Piece::Html { html, markdown: md, headings: Vec::new() }
}

/// A name that may break after `_` or before a capital letter, so that long names fit a phone.
pub fn breakable(name: &str) -> String {
    markdown::breakable(&escape(name))
}

/// A signature in colour. A long one wraps: the name keeps its bracket and breaks only between its words, and an arrow
/// stays whole. A type with a page of its own leads there.
fn signature_html(lang: Lang, code: &str, links: &Links) -> String {
    const NAME: &str = "<span class=\"f\">";
    let coloured = highlight::highlight(lang.code(), code).replace("-&gt;", "<span class=\"to\">-&gt;</span>");
    let mut parts = coloured.split(NAME);
    let mut out = parts.next().unwrap_or_default().to_string();
    for part in parts {
        match part.split_once("</span>(") {
            Some((name, after)) if !name.contains('<') => write!(out, "<span class=\"call\">{NAME}{}</span>(</span><wbr>{after}", markdown::breakable(name)).unwrap(),
            _ => write!(out, "{NAME}{part}").unwrap(),
        }
    }
    link_types(&out, links)
}

/// Turns the names of types into links, and lets long names break. Only text is looked at, never a tag, and not the name
/// of the call: `addEventListener` is not about its `Event`.
fn link_types(html: &str, links: &Links) -> String {
    let mut out = String::new();
    let mut in_name = false;
    for (n, part) in html.split('<').enumerate() {
        let (tag, text) = if n == 0 { ("", part) } else { part.split_once('>').map_or((part, ""), |(t, rest)| (t, rest)) };
        if n > 0 {
            write!(out, "<{tag}>").unwrap();
        }
        in_name = if in_name { tag != "/span" } else { tag == "span class=\"f\"" };
        for word in text.split_inclusive(|c: char| !c.is_ascii_alphanumeric() && c != '_') {
            let name = word.trim_end_matches(|c: char| !c.is_ascii_alphanumeric() && c != '_');
            match links.get(name).filter(|_| !in_name) {
                Some(to) => write!(out, "<a href=\"{to}\">{}</a>", markdown::long_name(name)).unwrap(),
                None => out.push_str(&markdown::long_name(name)),
            }
            out.push_str(&word[name.len()..]);
        }
    }
    out
}

pub fn member_piece(lang: Lang, m: &MemberDoc, folded: bool, root: &str, links: &Links) -> Piece {
    let mut html = String::new();
    let mut md = String::new();
    let line = |html: &mut String, md: &mut String, label: &str, text: &str| {
        write!(html, "<dt>{label}</dt><dd>{}</dd>", markdown::inline(text)).unwrap();
        writeln!(md, "- **{label}:** {text}").unwrap();
    };
    write!(html, "<section class=\"member\" id=\"{0}\"><h3><a href=\"#{0}\" aria-label=\"{2}\">{1}</a>", m.web, breakable(&m.name), escape(&m.name)).unwrap();
    writeln!(md, "### `{}` {{#{}}}\n", m.name, m.web).unwrap();
    if let Some(badge) = m.badge {
        write!(html, "<a class=\"badge\" href=\"{root}status.html#calls-that-do-not-work-yet\">{badge}</a>").unwrap();
        writeln!(md, "*{badge}.*\n").unwrap();
    }
    write!(html, "</h3><p>{}</p>", markdown::inline(&m.sentence)).unwrap();
    writeln!(md, "{}\n", m.sentence).unwrap();
    if !m.signatures.is_empty() {
        let code = m.signatures.join("\n");
        write!(html, "<pre class=\"sig\" tabindex=\"0\"><code>{}</code></pre>", signature_html(lang, &code, links)).unwrap();
        writeln!(md, "```{}\n{code}\n```\n", lang.code()).unwrap();
    }
    if folded {
        // site.js opens it when a link leads to this member.
        html.push_str("<details class=\"fold rest\"><summary>Details and example</summary>");
    }
    html.push_str("<dl>");
    if let Some(import) = &m.import {
        line(&mut html, &mut md, "Needs", &format!("`{import}`"));
    }
    if !m.params.is_empty() {
        html.push_str("<dt>Takes</dt><dd><ul class=\"params\">");
        writeln!(md, "- **Takes:**").unwrap();
        for (p, words) in &m.params {
            let default = match p.default.as_str() {
                "" => String::new(),
                "optional" => " (optional)".into(),
                d => format!(" (`{d}` when left out)"),
            };
            write!(html, "<li><code>{}</code> {}{}", escape(&p.name), markdown::inline(words), markdown::inline(&default)).unwrap();
            writeln!(md, "  - `{}`: {words}{default}", p.name).unwrap();
            if let Some((_, fields)) = m.fields.iter().find(|(of, _)| *of == p.name) {
                html.push_str("<ul class=\"params\">");
                for (field, words) in fields {
                    write!(html, "<li><code>{}</code> {}</li>", escape(field), markdown::inline(words)).unwrap();
                    writeln!(md, "    - `{field}`: {words}").unwrap();
                }
                html.push_str("</ul>");
            }
            html.push_str("</li>");
        }
        html.push_str("</ul></dd>");
    }
    if let Some(r) = &m.returns {
        line(&mut html, &mut md, "Gives", &capital(r));
    }
    if let Some(e) = &m.errors {
        line(&mut html, &mut md, "Errors", &capital(e));
    }
    if let Some(name) = &m.awaitable {
        line(&mut html, &mut md, "Async", &format!("`{name}` takes the same and does the same. `await` it."));
    }
    html.push_str("</dl>");
    if let Some((code, result)) = &m.example {
        let after = if result.trim().is_empty() { String::new() } else { page::output_html("Gives", result) };
        html.push_str(&page::code_html(lang.code(), "Example", code, &after));
        writeln!(md, "\nExample:\n\n```{}\n{code}\n```", lang.code()).unwrap();
        if !after.is_empty() {
            writeln!(md, "\nGives:\n\n```text\n{}\n```", result.trim_end()).unwrap();
        }
    }
    for (label, texts) in [("Who owns what", &m.ownership), ("More about it", &m.more)] {
        if texts.is_empty() {
            continue;
        }
        write!(html, "<details class=\"fold\"><summary>{label}</summary>").unwrap();
        writeln!(md, "\n{label}:\n").unwrap();
        for t in texts {
            write!(html, "<p>{}</p>", markdown::inline(t)).unwrap();
            writeln!(md, "- {t}").unwrap();
        }
        html.push_str("</details>");
    }
    let mut links = Vec::new();
    if let Some(mdn) = &m.mdn {
        links.push(format!("[MDN]({mdn})"));
    }
    if !m.spec.is_empty() {
        links.push(format!("[Specification]({})", m.spec));
    }
    if !links.is_empty() {
        write!(html, "<p class=\"links\">{}</p>", markdown::inline(&links.join(" "))).unwrap();
        writeln!(md, "\n{}", links.join(", ")).unwrap();
    }
    html.push_str(if folded { "</details></section>" } else { "</section>" });
    Piece::Html { html, markdown: md, headings: Vec::new() }
}

fn capital(text: &str) -> String {
    let mut chars = text.chars();
    chars.next().map(|c| c.to_uppercase().collect::<String>() + chars.as_str()).unwrap_or_default()
}

/// The first page of a language's reference: every interface, the most used first.
pub fn index_page(docs: &Docs, lang: Lang) -> Page {
    let mut html = String::new();
    let mut md = String::new();
    let mut headings = Vec::new();
    let mut section = "";
    let list = interfaces(docs, lang);
    let count = crate::status::calls(docs, lang);
    for (group, name, sentence) in &list {
        if *group != section {
            if !section.is_empty() {
                html.push_str("</ul>");
            }
            let id = markdown::slug(group);
            write!(html, "{}<ul class=\"cards\">", markdown::heading(2, &id, &escape(group))).unwrap();
            writeln!(md, "\n## {group}\n").unwrap();
            headings.push(Heading { level: 2, id, text: group.to_string() });
            section = group;
        }
        let shown = title(lang, name);
        write!(html, "<li><a href=\"{name}.html\"><code>{}</code><span>{}</span></a></li>", breakable(&shown), markdown::inline(sentence)).unwrap();
        writeln!(md, "- [`{shown}`]({name}.md): {sentence}").unwrap();
    }
    html.push_str("</ul>");
    if lang == Lang::C && !docs.library.is_empty() {
        let (title, sentence) = (crate::library::TITLE, crate::library::SENTENCE);
        write!(html, "<h2 id=\"library\"><a href=\"#library\">Under all of it</a></h2><ul class=\"cards\"><li><a href=\"{0}.html\"><b>{title}</b><span>{sentence}</span></a></li></ul>", crate::library::SLUG).unwrap();
        writeln!(md, "\n## Under all of it {{#library}}\n\n- [{title}]({}.md): {sentence}", crate::library::SLUG).unwrap();
        headings.push(Heading { level: 2, id: "library".into(), text: "Under all of it".into() });
    }
    for (title, words, page) in example_pages(docs) {
        write!(html, "<details class=\"fold\"><summary>{title}</summary><p>{}</p>{}</details>", markdown::inline(words), page::code_html("html", "fruit.html", page, "")).unwrap();
        writeln!(md, "\n## {title}\n\n{words}\n\n```html\n{page}\n```").unwrap();
    }
    html.push_str("<p>What does not work yet is on the <a href=\"../../status.html\">status page</a>.</p>");
    md.push_str("\nWhat does not work yet is on the [status page](../../status.md).\n");
    let short = format!("Everything you can call from {}: {count} calls on {} kinds of object.", lang.title(), list.len());
    Page {
        path: format!("{}/reference/index", lang.slug()),
        section: Section::Lang(lang),
        title: "Reference".into(),
        summary: format!("Every call Margen has for {}.", lang.title()),
        short: Some(short),
        pieces: vec![Piece::Html { html, markdown: md, headings }],
    }
}

/// The pages that the examples start from: a title, what an example calls their parts, and the page.
fn example_pages(docs: &Docs) -> Vec<(&'static str, &'static str, &str)> {
    let pages = [
        ("The page in the examples", "`document` is this page, and `element` its `.card`.", "pages/reference.html"),
        ("The page in examples of layout", "Examples that need the layout engine start from this page. Its window has both engines.", "pages/boxes.html"),
    ];
    pages.into_iter().filter_map(|(title, words, path)| Some((title, words, docs.programs.file(path)?))).collect()
}

/// What a writer must fix: members without a sentence, sentences nobody reads, arguments without words.
pub fn check(docs: &Docs) -> Vec<String> {
    let mut problems = Vec::new();
    let mut undescribed = Vec::new();
    for lang in Lang::ALL {
        for interface in docs.surface.interfaces(lang) {
            if docs.words.interface(interface).is_none() {
                problems.push(format!("docs/reference/interfaces.tsv: no line for {interface}, which {} has", lang.title()));
            }
            for m in members(docs, lang, interface) {
                let key = format!("{interface}.{}", m.web);
                if m.sentence.is_empty() && !problems.iter().any(|p| p.contains(&key)) {
                    problems.push(format!("docs/reference/members.tsv: no sentence for {key}"));
                }
                // The first sentence, the result and the errors are always shown, so they may name only what the language has.
                problems.extend(m.strange.iter().map(|t| format!("docs/reference/{interface}.md: {} has nothing of this name, in {key}: {t}", lang.title())));
                for (p, words) in &m.params {
                    if words.is_empty() {
                        problems.push(format!("docs/reference/params.tsv: no words for `{}` of {key} ({})", p.name, lang.title()));
                    }
                }
                let described = docs.reference.pages.get(interface).and_then(|p| p.member(&m.web)).is_some();
                if !described {
                    undescribed.push((interface.to_string(), m.web.clone()));
                }
            }
        }
    }
    problems.extend(docs.words.unused_members(&undescribed).into_iter().map(|k| format!("docs/reference/members.tsv: {k} is used by no page")));
    for line in &docs.words.interfaces {
        if !Lang::ALL.iter().any(|l| docs.surface.members(*l, &line.name).is_some()) {
            problems.push(format!("docs/reference/interfaces.tsv: no language has {}", line.name));
        }
    }
    problems
}

#[cfg(test)]
mod tests {
    use super::*;

    fn names(lang: Lang, signature: &str) -> Vec<String> {
        params(lang, signature).into_iter().map(|p| format!("{}|{}|{}", p.name, p.ty, p.default)).collect()
    }

    #[test]
    fn arguments_are_read_from_every_language() {
        assert_eq!(names(Lang::Rust, "fn set(&self, name: &str, f: Option<&[Node]>) -> Result<(), E>"), ["name|&str|", "f|Option<&[Node]>|"]);
        assert_eq!(names(Lang::C, "margen_status f(margen_node* self, margen_str name, bool* result)"), ["name|margen_str|"]);
        assert_eq!(names(Lang::Cpp, "void f(std::string_view name, const X& options = {})"), ["name|std::string_view|", "options|const X&|{}"]);
        assert_eq!(names(Lang::Python, "f(name: str, value: str | None = None) -> None"), ["name|str|", "value|str | None|None"]);
        assert_eq!(names(Lang::Bun, "f(name: string, value?: string): void"), ["name|string|", "value|string|optional"]);
        assert_eq!(names(Lang::Rust, "fn id(&self) -> String"), Vec::<String>::new());
    }

    #[test]
    fn the_arrow_of_a_function_type_closes_nothing() {
        assert_eq!(names(Lang::Rust, "fn f(&self, g: impl Fn(&A) -> R + Send, n: u32) -> R"), ["g|impl Fn(&A) -> R + Send|", "n|u32|"]);
    }

    #[test]
    fn a_long_page_folds_the_details_of_its_members() {
        let member = MemberDoc { web: "id".into(), name: "id".into(), group: "Attributes".into(), signatures: vec!["id: str".into()], awaitable: None, sentence: "The id.".into(), more: Vec::new(), params: Vec::new(), fields: Vec::new(), returns: None, errors: Some("a".into()), badge: None, import: None, ownership: Vec::new(), example: None, spec: String::new(), mdn: None, strange: Vec::new() };
        let html = |folded| match member_piece(Lang::Python, &member, folded, "", &Links::new()) {
            Piece::Html { html, .. } => html,
            Piece::Markdown(text) => text,
        };
        let (before, after) = html(true).split_once("<details class=\"fold rest\">").map(|(b, a)| (b.to_string(), a.to_string())).unwrap();
        assert!(before.contains("The id.") && before.contains("class=\"sig\"") && after.contains("Errors") && after.ends_with("</details></section>"));
        assert!(!html(false).contains("<details"));
    }

    #[test]
    fn a_type_with_a_page_is_a_link() {
        let links = Links::from([("Node".to_string(), "Node.html".to_string()), ("DomException".to_string(), "../errors.html".to_string())]);
        let html = signature_html(Lang::Rust, "fn append_child(&self, node: &Node) -> Result<Node, DomException>", &links);
        assert_eq!(html.matches("<a href=\"Node.html\">Node</a>").count(), 2, "{html}");
        assert!(html.contains("<a href=\"../errors.html\">DomException</a>") && !html.contains(">node</a>"), "{html}");
        let long = signature_html(Lang::C, "void f(const margen_add_event_listener_options_or_bool* options)", &links);
        assert!(long.contains("margen_<wbr>add_<wbr>event_"), "{long}");
        // The name of a call may break at a word that is also a type.
        let links = Links::from([("Event".to_string(), "Event.html".to_string())]);
        let html = signature_html(Lang::Bun, "addEventListener(type: string, event: Event): void", &links);
        assert_eq!(html.matches("<a ").count(), 1, "{html}");
        assert!(html.contains("add<wbr>Event<wbr>Listener</span>") && html.contains("event: <span class=\"t\"><a href=\"Event.html\">Event</a></span>"), "{html}");
    }

    #[test]
    fn null_is_said_as_the_language_says_it() {
        assert_eq!(name_nothing(Lang::Python, "the element, or null; true if annulled"), "the element, or `None`; `True` if annulled");
        assert_eq!(name_nothing(Lang::Cpp, "or null."), "or `std::nullopt`.");
        assert_eq!(name_nothing(Lang::C, "true or null"), "true or `NULL`");
    }

    #[test]
    fn text_splits_into_sentences() {
        assert_eq!(sentences("One. Two `a.b`. Three"), ["One.", "Two `a.b`.", "Three"]);
    }
}
