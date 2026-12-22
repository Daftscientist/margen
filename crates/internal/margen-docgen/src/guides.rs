//! The guides in `docs/site/guides`: each written once, shown in every language it applies to.
//!
//! A guide is Markdown with a front matter block:
//!
//! ```text
//! ---
//! title: Getting started
//! order: 1
//! summary: Install Margen and write a first program.
//! languages: all            (or a list: c)
//! ---
//! ```
//!
//! In the body:
//!
//! - A code block tagged with a language (`rust`, `c`, `cpp`, `python`, `ts`) appears only on that language's page; any
//!   other block (`sh`, `html`, `css`, `text`, `webidl`) appears on every page. Language blocks are checked by the docs
//!   workflow (compiled or parsed, see [`crate::editor::extract_examples`]) unless the tag says `nocheck`, and the page
//!   says so under each checked block.
//! - An `example` block is written once in the web's notation, as in the reference ([`crate::example`]), and shown in
//!   each language with that language's real signatures. A variable used before it is assigned is an object the reader
//!   already has: named after its interface (`window`, `document`, `event`), or else an element.
//! - `::: c cpp` ... `:::` keeps a passage for the languages named.
//! - `{{Element.querySelector}}` becomes the member's name in the page's language, linked to its reference entry;
//!   `{{Element}}` links the interface, and `{{reference}}` the reference index. Use these rather than relative links
//!   to reference pages, which exist only on the site.

use crate::api::Api;
use crate::example::Example;
use crate::lang::{self, Lang};
use margen_bindgen::types::Ty;
use std::path::Path;

#[derive(Clone, Debug)]
pub struct Guide {
    pub slug: String,
    pub title: String,
    pub order: i32,
    pub summary: String,
    pub languages: Vec<Lang>,
    pub body: String,
}

/// A code block of a guide, for checking.
#[derive(Clone, Debug)]
pub struct CodeBlock {
    pub lang: Lang,
    pub code: String,
    pub checked: bool,
    /// Rendered from an `example` block, rather than written by hand in this language.
    pub generated: bool,
    /// For a rendered block, the objects it uses without making them (the reader's `window`, `element`), named as in
    /// the language, with their types: a checked file declares them as parameters.
    pub free: Vec<(String, Ty)>,
}

pub fn load(dir: &Path) -> Result<Vec<Guide>, String> {
    let mut out = Vec::new();
    let mut entries: Vec<_> = std::fs::read_dir(dir).map_err(|e| format!("cannot read {}: {e}", dir.display()))?.flatten().map(|e| e.path()).collect();
    entries.sort();
    for p in entries {
        if p.extension().and_then(|e| e.to_str()) != Some("md") {
            continue;
        }
        let text = std::fs::read_to_string(&p).map_err(|e| format!("cannot read {}: {e}", p.display()))?;
        let slug = p.file_stem().unwrap().to_string_lossy().to_string();
        out.push(parse(&slug, &text).map_err(|e| format!("docs/site/guides/{slug}.md: {e}"))?);
    }
    out.sort_by(|a, b| (a.order, &a.slug).cmp(&(b.order, &b.slug)));
    Ok(out)
}

pub fn parse(slug: &str, text: &str) -> Result<Guide, String> {
    let rest = text.strip_prefix("---\n").ok_or("a guide starts with a --- front matter block")?;
    let end = rest.find("\n---\n").ok_or("the front matter is not closed with ---")?;
    let (front, body) = (&rest[..end], &rest[end + 5..]);
    let mut g = Guide { slug: slug.to_string(), title: String::new(), order: 100, summary: String::new(), languages: Lang::ALL.to_vec(), body: body.trim_start().to_string() };
    for line in front.lines() {
        let Some((k, v)) = line.split_once(':') else { continue };
        let v = v.trim();
        match k.trim() {
            "title" => g.title = v.to_string(),
            "order" => g.order = v.parse().map_err(|_| "order is a number")?,
            "summary" => g.summary = v.to_string(),
            "languages" if v == "all" => {}
            "languages" => g.languages = v.split_whitespace().map(|l| Lang::from_slug(l).ok_or_else(|| format!("unknown language {l}"))).collect::<Result<_, _>>()?,
            other => return Err(format!("unknown front matter key {other}")),
        }
    }
    if g.title.is_empty() {
        return Err("the front matter needs a title".into());
    }
    Ok(g)
}

/// Is a code block's info string for a language, and is it checked?
fn block_lang(info: &str) -> (Option<Lang>, bool) {
    let mut words = info.split_whitespace();
    let lang = words.next().and_then(Lang::from_code_tag);
    let nocheck = info.split_whitespace().any(|w| w == "nocheck");
    (lang, !nocheck)
}

/// What a checked block is checked against, said under it.
pub fn check_note(lang: Lang) -> &'static str {
    match lang {
        Lang::C => "Checked: compiled in CI against the generated C headers.",
        Lang::Cpp => "Checked: compiled in CI against the generated C++ declarations.",
        Lang::Rust => "Checked: parsed in CI.",
        Lang::Python => "Checked: parsed in CI.",
        Lang::Bun => "Checked: parsed in CI.",
    }
}

/// The interface of a variable in a guide's `example` block that is not named after one (`link`, `card`): guides talk
/// about elements most.
pub const EXAMPLE_CONTEXT: &str = "Element";

/// The code blocks of a guide in every language, for the checks: the hand-written ones, and each `example` block as
/// it is shown in every language.
pub fn code_blocks(api: &Api, g: &Guide) -> Vec<CodeBlock> {
    let mut out = Vec::new();
    let mut lines = g.body.lines();
    while let Some(l) = lines.next() {
        if let Some(info) = l.trim_start().strip_prefix("```") {
            let (lang, checked) = block_lang(info);
            let mut code = Vec::new();
            for m in lines.by_ref() {
                if m.trim_start().starts_with("```") {
                    break;
                }
                code.push(m);
            }
            if let Some(lang) = lang {
                out.push(CodeBlock { lang, code: code.join("\n"), checked, generated: false, free: Vec::new() });
            } else if info.trim() == "example" {
                let Ok(r) = Example::parse(&code.join("\n")).and_then(|e| e.resolve(api, EXAMPLE_CONTEXT)) else { continue };
                for lang in g.languages.iter().copied() {
                    let free = r.vars.iter().filter(|v| v.free).map(|v| (crate::example::var_ident(lang, &v.name), v.ty.inner().clone())).collect();
                    out.push(CodeBlock { lang, code: r.render(api, lang), checked: true, generated: true, free });
                }
            }
        }
    }
    out
}

/// Expands `{{Interface.member}}` and `{{Interface}}` for a language. Links are relative to `/<lang>/guides/`.
fn expand_refs(api: &Api, lang: Lang, line: &str) -> Result<String, String> {
    let mut out = String::new();
    let mut rest = line;
    while let Some(start) = rest.find("{{") {
        let end = rest[start..].find("}}").ok_or("`{{` without `}}`")? + start;
        out.push_str(&rest[..start]);
        let target = rest[start + 2..end].trim();
        if target == "reference" {
            out.push_str("[reference](../reference/index.md)");
            rest = &rest[end + 2..];
            continue;
        }
        let (iname, member) = match target.split_once('.') {
            Some((i, m)) => (i, Some(m)),
            None => (target, None),
        };
        let iface = api.interfaces.get(iname).ok_or_else(|| format!("{{{{{target}}}}}: no interface {iname}"))?;
        match member {
            None => out.push_str(&format!("[`{}`](../reference/{iname}.md)", lang::type_name(lang, iname))),
            Some(m) => {
                let (owner, mm) = api.find_member(iname, m).ok_or_else(|| format!("{{{{{target}}}}}: {iname} has no member {m}"))?;
                let _ = iface;
                out.push_str(&format!("[`{}`](../reference/{}.md#{})", lang::member_name(lang, owner, mm), owner.name, mm.name));
            }
        }
        rest = &rest[end + 2..];
    }
    out.push_str(rest);
    Ok(out)
}

/// The guide as Markdown for one language.
pub fn render(api: &Api, g: &Guide, lang: Lang) -> Result<String, String> {
    let mut out = format!("# {}\n\n", g.title);
    let mut keep_stack: Vec<bool> = Vec::new();
    let mut lines = g.body.lines().peekable();
    while let Some(l) = lines.next() {
        let keep = keep_stack.iter().all(|k| *k);
        let t = l.trim();
        if let Some(langs) = t.strip_prefix(":::") {
            let langs = langs.trim();
            if langs.is_empty() {
                keep_stack.pop().ok_or("`:::` closes nothing")?;
            } else {
                let ls: Vec<Lang> = langs.split_whitespace().map(|s| Lang::from_slug(s).ok_or_else(|| format!("unknown language {s} after :::"))).collect::<Result<_, _>>()?;
                keep_stack.push(ls.contains(&lang));
            }
            continue;
        }
        if let Some(info) = l.trim_start().strip_prefix("```") {
            let (blang, checked) = block_lang(info);
            let mut code = Vec::new();
            for m in lines.by_ref() {
                if m.trim_start().starts_with("```") {
                    break;
                }
                code.push(m);
            }
            if !keep {
                continue;
            }
            if info.trim() == "example" {
                let r = Example::parse(&code.join("\n")).and_then(|e| e.resolve(api, EXAMPLE_CONTEXT)).map_err(|e| format!("{}: example: {e}", g.slug))?;
                out.push_str(&format!("```{}\n{}\n```\n\n*{}*\n", lang.code(), r.render(api, lang).trim_end(), check_note(lang)));
                continue;
            }
            match blang {
                Some(bl) if bl != lang => {}
                Some(bl) => {
                    out.push_str(&format!("```{}\n{}\n```\n", bl.code(), code.join("\n")));
                    if checked {
                        out.push_str(&format!("\n*{}*\n", check_note(bl)));
                    }
                }
                None => out.push_str(&format!("```{}\n{}\n```\n", info.split_whitespace().next().unwrap_or(""), code.join("\n"))),
            }
            continue;
        }
        if keep {
            out.push_str(&expand_refs(api, lang, l)?);
            out.push('\n');
        }
    }
    if !keep_stack.is_empty() {
        return Err(format!("{}: a `::: languages` passage is not closed", g.slug));
    }
    // Collapse the blank lines left by passages for other languages.
    let mut clean = String::new();
    let mut blank = 0;
    for l in out.lines() {
        if l.trim().is_empty() {
            blank += 1;
            if blank > 1 {
                continue;
            }
        } else {
            blank = 0;
        }
        clean.push_str(l);
        clean.push('\n');
    }
    Ok(clean)
}
