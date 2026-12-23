// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The page "Strings and errors" of the C reference: the types and functions that every other call uses, which are in
//! `margen/abi.h` and belong to no interface.
//!
//! Their words are in `docs/reference/library.tsv`; their declarations and the status codes are read from the header.

use crate::lang::Lang;
use crate::markdown::{self, escape, Heading};
use crate::page::{Page, Piece, Section};
use crate::refpages::{self, MemberDoc};
use crate::words;
use crate::Docs;
use std::fmt::Write;
use std::path::Path;

pub const TITLE: &str = "Strings and errors";
pub const SENTENCE: &str = "The strings and status codes that every call uses.";
pub const SLUG: &str = "strings-and-errors";
const HEADER: &str = "crates/internal/margen-abi/include/margen/abi.h";

/// What the page shows; empty for sources without a `library.tsv`.
#[derive(Default)]
pub struct Library {
    pub entries: Vec<Entry>,
    /// The status codes with their numbers, in the header's order.
    pub codes: Vec<(String, String)>,
}

pub struct Entry {
    pub group: String,
    pub name: String,
    pub sentence: String,
    pub more: String,
    pub declaration: String,
}

impl Library {
    pub fn load(reference: &Path, root: &Path) -> Result<Library, String> {
        let source = reference.join("library.tsv");
        let rows = words::rows::<4>(&source)?;
        if rows.is_empty() {
            return Ok(Library::default());
        }
        let path = root.join(HEADER);
        let header = std::fs::read_to_string(&path).map_err(|e| format!("cannot read {}: {e}", path.display()))?;
        let entries = rows
            .into_iter()
            .map(|[group, name, sentence, more]| {
                let declaration = declaration(&header, &name).ok_or_else(|| format!("{}: {HEADER} does not declare {name}", source.display()))?;
                Ok(Entry { group, name, sentence, more, declaration })
            })
            .collect::<Result<_, String>>()?;
        Ok(Library { entries, codes: codes(&header) })
    }

    pub fn is_empty(&self) -> bool {
        self.entries.is_empty()
    }
}

/// The declaration of a function or a type, without the marks that only matter to a compiler.
fn declaration(header: &str, name: &str) -> Option<String> {
    let lines: Vec<&str> = header.lines().collect();
    let one_line = |l: &str| l.starts_with("typedef ") && l.ends_with(&format!(" {name};"));
    if let Some(line) = lines.iter().find(|l| one_line(l)) {
        return Some(line.to_string());
    }
    if let Some(start) = lines.iter().position(|l| *l == format!("typedef struct {name} {{")) {
        let end = start + lines[start..].iter().position(|l| *l == format!("}} {name};"))?;
        return Some(lines[start..=end].join("\n"));
    }
    let line = lines.iter().find(|l| (l.starts_with("MARGEN_API ") || l.starts_with("static inline ")) && [" ", "*"].iter().any(|before| l.contains(&format!("{before}{name}("))))?;
    let text = line.trim_start_matches("MARGEN_API ").trim_start_matches("static inline ").trim_end_matches(';');
    text.ends_with(')').then(|| format!("{text};"))
}

/// `#define MARGEN_SYNTAX_ERR 12`: every status, `MARGEN_OK` first.
fn codes(header: &str) -> Vec<(String, String)> {
    let all = header.lines().filter_map(|l| l.strip_prefix("#define ")?.split_once(' '));
    all.filter(|(name, value)| (*name == "MARGEN_OK" || name.ends_with("_ERR") || name.ends_with("_ERROR")) && value.parse::<u32>().is_ok()).map(|(n, v)| (n.to_string(), v.to_string())).collect()
}

pub fn path() -> String {
    format!("{}/reference/{SLUG}", Lang::C.slug())
}

pub fn page(docs: &Docs) -> Page {
    let mut pieces = Vec::new();
    let mut group = "";
    for entry in &docs.library.entries {
        if entry.group != group {
            group = &entry.group;
            pieces.push(Piece::Markdown(format!("## {group}\n")));
        }
        let member = MemberDoc {
            web: entry.name.clone(),
            name: entry.name.clone(),
            group: entry.group.clone(),
            signatures: vec![entry.declaration.clone()],
            awaitable: None,
            sentence: [entry.sentence.as_str(), entry.more.as_str()].join(" ").trim().to_string(),
            more: Vec::new(),
            params: Vec::new(),
            fields: Vec::new(),
            returns: None,
            errors: None,
            badge: None,
            import: None,
            ownership: Vec::new(),
            example: None,
            spec: String::new(),
            mdn: None,
            strange: Vec::new(),
        };
        pieces.push(refpages::member_piece(Lang::C, &member, false, "../../", &refpages::Links::new()));
    }
    let (id, title) = ("status-codes", "Status codes");
    let mut html = format!("{}<div class=\"table codes\"><table><thead><tr><th>Status</th><th>Number</th></tr></thead><tbody>", markdown::heading(2, id, title));
    let mut md = format!("## {title}\n\n| Status | Number |\n|---|---|\n");
    for (name, value) in &docs.library.codes {
        write!(html, "<tr><td><code>{}</code></td><td>{}</td></tr>", refpages::breakable(name), escape(value)).unwrap();
        writeln!(md, "| `{name}` | {value} |").unwrap();
    }
    html.push_str("</tbody></table></div>");
    pieces.push(Piece::Html { html, markdown: md, headings: vec![Heading { level: 2, id: id.into(), text: title.into() }] });
    pieces.push(Piece::Markdown("The guides say more about [errors](../errors.md) and about [who owns what](../ownership.md).\n".into()));
    Page { path: path(), section: Section::Lang(Lang::C), title: TITLE.into(), summary: SENTENCE.into(), short: Some(format!("{SENTENCE} They are in `margen/abi.h`, which `margen/margen.h` includes.")), pieces }
}

#[cfg(test)]
mod tests {
    use super::*;

    const TEXT: &str = "#define MARGEN_OK 0\n#define MARGEN_SYNTAX_ERR 12\n#define MARGEN_ABI_VERSION 1\ntypedef int32_t margen_status;\ntypedef struct margen_str {\n    size_t len;\n} margen_str;\nMARGEN_API const char* margen_status_name(margen_status status);\nstatic inline margen_str margen_str_from_cstr(const char* s)\n{\n";

    #[test]
    fn declarations_are_read_from_the_header() {
        let of = |name| declaration(TEXT, name);
        assert_eq!(of("margen_status").unwrap(), "typedef int32_t margen_status;");
        assert_eq!(of("margen_str").unwrap(), "typedef struct margen_str {\n    size_t len;\n} margen_str;");
        assert_eq!(of("margen_status_name").unwrap(), "const char* margen_status_name(margen_status status);");
        assert_eq!(of("margen_str_from_cstr").unwrap(), "margen_str margen_str_from_cstr(const char* s);");
        assert_eq!(of("margen_nothing"), None);
    }

    #[test]
    fn the_status_codes_have_their_numbers() {
        assert_eq!(codes(TEXT), [("MARGEN_OK".to_string(), "0".to_string()), ("MARGEN_SYNTAX_ERR".to_string(), "12".to_string())]);
    }
}
