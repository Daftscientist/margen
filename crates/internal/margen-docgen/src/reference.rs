//! The descriptions in `docs/reference`: one Markdown file per interface, written by hand.
//!
//! The format, which `docs/reference/README.md` explains for writers:
//!
//! ~~~text
//! ---
//! interface: Element
//! spec: https://dom.spec.whatwg.org/#interface-element
//! mdn: https://developer.mozilla.org/en-US/docs/Web/API/Element
//! engine: none
//! ---
//!
//! # Element
//!
//! What the interface is, in plain English (Markdown).
//!
//! ## getAttribute
//!
//! What the member does.
//!
//! Returns: what it returns.
//! Errors: what it raises, by DOMException name.
//! Engine: none | Style | Layout   (only when it differs from the interface's)
//! Spec: a link                    (only when the default anchor is wrong)
//! MDN: a link, or none
//! Note: anything else worth knowing (may repeat)
//!
//! ```example
//! value = element.getAttribute("href")
//! ```
//! ~~~
//!
//! A member's `example` block is written once in the web's notation and shown in every language ([`crate::example`]).
//! A block in a language (```` ```c ````, `rust`, `cpp`, `python`, `ts`) replaces the generated example for that language.

use crate::lang::Lang;
use std::collections::BTreeMap;
use std::path::Path;

/// Which engine a member needs in the window's engine list (docs/BINDINGS.md, "The public API").
#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub enum Engine {
    None,
    Style,
    Layout,
    Animations,
    /// What it answers depends on layout, and no engine of a window gives it that yet: it answers without.
    LayoutLater,
}

impl Engine {
    pub fn parse(s: &str) -> Result<Engine, String> {
        match s.trim().to_ascii_lowercase().as_str() {
            "none" | "" => Ok(Engine::None),
            "style" => Ok(Engine::Style),
            "layout" => Ok(Engine::Layout),
            "animations" => Ok(Engine::Animations),
            "layout, later" => Ok(Engine::LayoutLater),
            other => Err(format!("unknown engine {other:?} (none, Style, Layout, Animations or `Layout, later`)")),
        }
    }
    pub fn label(self) -> &'static str {
        match self {
            Engine::None => "none",
            Engine::Style => "Style",
            Engine::Layout | Engine::LayoutLater => "Layout",
            Engine::Animations => "Animations",
        }
    }
}

/// What we wrote about one member (or about the interface itself).
#[derive(Clone, Debug, Default)]
pub struct Description {
    /// Markdown.
    pub text: String,
    pub returns: Option<String>,
    pub errors: Option<String>,
    pub engine: Option<Engine>,
    pub spec: Option<String>,
    /// `Some("")` when the writer said `MDN: none`.
    pub mdn: Option<String>,
    pub notes: Vec<String>,
    /// The example in web notation.
    pub example: Option<String>,
    /// Hand-written examples that replace the generated one, per language.
    pub examples: BTreeMap<Lang, String>,
}

impl Description {
    /// The first sentence of the text, for tables and indexes.
    pub fn summary(&self) -> String {
        first_sentence(&self.text)
    }
}

/// One file of `docs/reference`.
#[derive(Clone, Debug)]
pub struct Page {
    /// Relative path, for messages (`docs/reference/Element.md`).
    pub path: String,
    pub interface: String,
    pub spec: Option<String>,
    pub mdn: Option<String>,
    pub engine: Engine,
    /// The interface's own description.
    pub intro: Description,
    pub example: Option<String>,
    /// Member descriptions by web name, in file order.
    pub members: Vec<(String, Description)>,
}

impl Page {
    pub fn member(&self, name: &str) -> Option<&Description> {
        self.members.iter().find(|(n, _)| n == name).map(|(_, d)| d)
    }
}

#[derive(Clone, Debug, Default)]
pub struct Reference {
    /// Pages by interface name.
    pub pages: BTreeMap<String, Page>,
}

impl Reference {
    /// Reads every `*.md` file of `dir` except `README.md`.
    pub fn load(dir: &Path) -> Result<Reference, String> {
        let mut pages = BTreeMap::new();
        let mut entries: Vec<_> = std::fs::read_dir(dir).map_err(|e| format!("cannot read {}: {e}", dir.display()))?.flatten().map(|e| e.path()).collect();
        entries.sort();
        for path in entries {
            if path.extension().and_then(|e| e.to_str()) != Some("md") || path.file_name().and_then(|n| n.to_str()) == Some("README.md") {
                continue;
            }
            let text = std::fs::read_to_string(&path).map_err(|e| format!("cannot read {}: {e}", path.display()))?;
            let rel = format!("docs/reference/{}", path.file_name().unwrap().to_string_lossy());
            let page = parse_page(&rel, &text)?;
            if let Some(old) = pages.insert(page.interface.clone(), page) {
                return Err(format!("{rel}: {} is also described in {}", old.interface, old.path));
            }
        }
        Ok(Reference { pages })
    }
}

/// Parses one reference file.
pub fn parse_page(path: &str, text: &str) -> Result<Page, String> {
    let err = |line: usize, msg: &str| format!("{path}:{line}: {msg}");
    let lines: Vec<&str> = text.lines().collect();
    let mut i = 0;
    let mut front: BTreeMap<String, String> = BTreeMap::new();
    if lines.first().map(|l| l.trim()) == Some("---") {
        i = 1;
        while i < lines.len() && lines[i].trim() != "---" {
            let l = lines[i];
            if !l.trim().is_empty() {
                let (k, v) = l.split_once(':').ok_or_else(|| err(i + 1, "front matter lines are `key: value`"))?;
                front.insert(k.trim().to_string(), v.trim().to_string());
            }
            i += 1;
        }
        if i == lines.len() {
            return Err(err(1, "front matter is not closed with ---"));
        }
        i += 1;
    }
    let interface = front.remove("interface").ok_or_else(|| err(1, "front matter needs `interface:`"))?;
    let engine = Engine::parse(front.remove("engine").as_deref().unwrap_or("none")).map_err(|e| err(1, &e))?;
    let spec = front.remove("spec");
    let mdn = front.remove("mdn");
    if let Some(k) = front.keys().next() {
        return Err(err(1, &format!("unknown front matter key {k:?} (interface, spec, mdn, engine)")));
    }
    // Split into the intro (after `# Name`) and `## member` sections.
    let mut sections: Vec<(Option<String>, usize, Vec<&str>)> = Vec::new();
    let mut seen_title = false;
    let mut in_code = false;
    for (n, l) in lines.iter().enumerate().skip(i) {
        if l.trim_start().starts_with("```") {
            in_code = !in_code;
        }
        if !in_code && l.starts_with("# ") {
            let title = l[2..].trim();
            if title != interface {
                return Err(err(n + 1, &format!("the title should be the interface name, {interface}")));
            }
            seen_title = true;
            sections.push((None, n + 1, Vec::new()));
            continue;
        }
        if !in_code && l.starts_with("## ") {
            let name = l[3..].trim().trim_matches('`').to_string();
            sections.push((Some(name), n + 1, Vec::new()));
            continue;
        }
        match sections.last_mut() {
            Some(s) => s.2.push(l),
            None if l.trim().is_empty() => {}
            None => return Err(err(n + 1, "text before the `# Interface` title")),
        }
    }
    if !seen_title {
        return Err(err(1, &format!("no `# {interface}` title")));
    }
    let mut intro = Description::default();
    let mut members: Vec<(String, Description)> = Vec::new();
    for (name, line, body) in sections {
        let d = parse_description(&body).map_err(|e| err(line, &e))?;
        match name {
            None => intro = d,
            Some(n) => {
                if members.iter().any(|(m, _)| *m == n) {
                    return Err(err(line, &format!("{n} is described twice")));
                }
                members.push((n, d));
            }
        }
    }
    let example = intro.example.clone();
    Ok(Page { path: path.to_string(), interface, spec, mdn, engine, intro, example, members })
}

const FIELDS: &[&str] = &["Returns", "Errors", "Engine", "Spec", "MDN", "Note"];

/// Parses the body of one section: description paragraphs, `Field: value` paragraphs and code blocks.
fn parse_description(lines: &[&str]) -> Result<Description, String> {
    let mut d = Description::default();
    let mut text: Vec<String> = Vec::new();
    let mut i = 0;
    while i < lines.len() {
        let l = lines[i];
        let t = l.trim_start();
        if let Some(info) = t.strip_prefix("```") {
            let info = info.trim().to_string();
            let mut body = Vec::new();
            i += 1;
            while i < lines.len() && !lines[i].trim_start().starts_with("```") {
                body.push(lines[i]);
                i += 1;
            }
            if i == lines.len() {
                return Err("a code block is not closed".into());
            }
            i += 1;
            let code = body.join("\n");
            if info == "example" {
                if d.example.is_some() {
                    return Err("two `example` blocks in one section".into());
                }
                d.example = Some(code);
            } else if let Some(lang) = Lang::from_code_tag(&info) {
                if d.examples.insert(lang, code).is_some() {
                    return Err(format!("two {info} examples in one section"));
                }
            } else {
                text.push(format!("```{info}\n{code}\n```"));
                text.push(String::new());
            }
            continue;
        }
        // A field starts a paragraph: `Returns: ...`, continued by the following non-blank lines.
        let field = FIELDS.iter().find(|f| t.starts_with(&format!("{f}:")) && (text.is_empty() || text.last().is_some_and(|x| x.is_empty())));
        if let Some(f) = field {
            let mut value = t[f.len() + 1..].trim().to_string();
            i += 1;
            while i < lines.len() && !lines[i].trim().is_empty() && !FIELDS.iter().any(|g| lines[i].trim_start().starts_with(&format!("{g}:"))) && !lines[i].trim_start().starts_with("```") {
                value.push(' ');
                value.push_str(lines[i].trim());
                i += 1;
            }
            match *f {
                "Returns" => d.returns = Some(value),
                "Errors" => d.errors = Some(value),
                "Engine" => d.engine = Some(Engine::parse(&value)?),
                "Spec" => d.spec = Some(value),
                "MDN" => d.mdn = Some(if value.eq_ignore_ascii_case("none") { String::new() } else { value }),
                "Note" => d.notes.push(value),
                _ => unreachable!(),
            }
            continue;
        }
        text.push(l.to_string());
        i += 1;
    }
    while text.last().is_some_and(|l| l.trim().is_empty()) {
        text.pop();
    }
    while text.first().is_some_and(|l| l.trim().is_empty()) {
        text.remove(0);
    }
    d.text = text.join("\n");
    Ok(d)
}

/// The first sentence of a Markdown text, as plain-ish Markdown on one line.
pub fn first_sentence(text: &str) -> String {
    let para: String = text.split("\n\n").next().unwrap_or("").lines().map(str::trim).collect::<Vec<_>>().join(" ");
    let mut in_code = false;
    let bytes: Vec<char> = para.chars().collect();
    for (i, c) in bytes.iter().enumerate() {
        if *c == '`' {
            in_code = !in_code;
        }
        if !in_code && *c == '.' && (i + 1 == bytes.len() || bytes[i + 1] == ' ') {
            // Not after a common abbreviation.
            let before: String = bytes[..i].iter().collect();
            if before.ends_with("e.g") || before.ends_with("i.e") || before.ends_with("etc") {
                continue;
            }
            return bytes[..=i].iter().collect();
        }
    }
    para
}
