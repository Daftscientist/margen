// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The short sentences of the reference (`docs/reference/*.tsv`): what each interface, member and argument is, and the
//! task each member is listed under. `docs/reference/README.md` explains the files to writers.

use crate::lang::Lang;
use std::collections::{BTreeMap, BTreeSet};
use std::path::Path;

/// One interface of the reference: the section of the menu it is in, its web name and one sentence.
#[derive(Clone, Debug)]
pub struct InterfaceLine {
    pub section: String,
    pub name: String,
    pub sentence: String,
}

#[derive(Default)]
pub struct Words {
    /// `interfaces.tsv`, in its order.
    pub interfaces: Vec<InterfaceLine>,
    /// `members.tsv`: `Interface.member` or `member`, then a sentence.
    members: BTreeMap<String, String>,
    /// `params.tsv`: `Interface.member.argument` or `argument`, then a few words. `bun:` before it is for one language.
    params: BTreeMap<String, String>,
    /// `groups.tsv`: the task, then patterns of member names, or `Interface.member` for one interface's member.
    groups: Vec<(String, Vec<String>)>,
}

/// The group of a member that no line of `groups.tsv` names.
pub const OTHER: &str = "More";

impl Words {
    pub fn load(dir: &Path) -> Result<Words, String> {
        let mut words = Words::default();
        for [section, name, sentence] in rows::<3>(&dir.join("interfaces.tsv"))? {
            words.interfaces.push(InterfaceLine { section, name, sentence });
        }
        words.members = rows::<2>(&dir.join("members.tsv"))?.into_iter().map(|[k, v]| (k, v)).collect();
        words.params = rows::<2>(&dir.join("params.tsv"))?.into_iter().map(|[k, v]| (k, v)).collect();
        for [group, names] in rows::<2>(&dir.join("groups.tsv"))? {
            words.groups.push((group, names.split(' ').map(String::from).collect()));
        }
        Ok(words)
    }

    pub fn interface(&self, name: &str) -> Option<&InterfaceLine> {
        self.interfaces.iter().find(|i| i.name == name)
    }

    pub fn member(&self, interface: &str, member: &str) -> Option<&str> {
        self.members.get(&format!("{interface}.{member}")).or_else(|| self.members.get(member)).map(String::as_str)
    }

    /// The keys of `members.tsv` that [`Words::member`] would use for these members leave out: rows nobody reads.
    pub fn unused_members(&self, used: &[(String, String)]) -> Vec<String> {
        self.members
            .keys()
            .filter(|key| match key.split_once('.') {
                Some((interface, member)) => !used.iter().any(|(i, m)| i == interface && m == member),
                None => !used.iter().any(|(i, m)| m == *key && !self.members.contains_key(&format!("{i}.{m}"))),
            })
            .cloned()
            .collect()
    }

    /// What an argument is in one language, where that takes something else than the others do.
    pub fn param_in(&self, lang: Lang, interface: &str, member: &str, argument: &str) -> Option<&str> {
        self.params.get(&format!("{}:{interface}.{member}.{argument}", lang.slug())).map(String::as_str).or_else(|| self.param(interface, member, argument))
    }

    /// What an argument is; `argument` in snake_case.
    pub fn param(&self, interface: &str, member: &str, argument: &str) -> Option<&str> {
        self.params.get(&format!("{interface}.{member}.{argument}")).or_else(|| self.params.get(argument)).map(String::as_str)
    }

    /// The sets of settings whose fields have words here: `EventInit` for `EventInit.bubbles`.
    pub fn dictionaries(&self) -> BTreeSet<&str> {
        self.params.keys().filter_map(|k| k.split_once('.')).filter(|(_, field)| !field.contains('.')).map(|(d, _)| d).collect()
    }

    /// What a field of a set of settings does; `field` in snake_case.
    pub fn field(&self, dictionary: &str, field: &str) -> Option<&str> {
        self.params.get(&format!("{dictionary}.{field}")).map(String::as_str)
    }

    /// Where a member stands on its page: the group's place, its place in the group, and the group's name. A line that
    /// names the member with its interface wins over one that names it alone.
    pub fn place(&self, interface: &str, member: &str) -> (usize, usize, &str) {
        let full = format!("{interface}.{member}");
        let find = |wanted: &dyn Fn(&str) -> bool| self.groups.iter().enumerate().find_map(|(g, (title, names))| Some((g, names.iter().position(|n| wanted(n))?, title.as_str())));
        let found = find(&|n| n == full).or_else(|| find(&|n| n == member || n.strip_suffix('*').is_some_and(|start| member.starts_with(start))));
        if let Some((g, at, title)) = found {
            // "More" comes before the old names and the constants, which few readers want.
            let late = matches!(title, "Accessibility" | "Old names" | "Constants");
            return (if late { g + 100 } else { g }, at, title);
        }
        // `ELEMENT_NODE`: the web writes its constants in capitals.
        if member.contains('_') && !member.contains(|c: char| c.is_ascii_lowercase()) {
            return (199, 0, "Constants");
        }
        (99, 0, OTHER)
    }
}

/// A file of two columns, in its order.
pub fn pairs(path: &Path) -> Result<Vec<(String, String)>, String> {
    Ok(rows::<2>(path)?.into_iter().map(|[a, b]| (a, b)).collect())
}

/// A file of `N` columns with tabs between them; empty lines and lines that start with `#` do not count.
pub(crate) fn rows<const N: usize>(path: &Path) -> Result<Vec<[String; N]>, String> {
    // The tests' fixture may leave a file out.
    let Ok(text) = std::fs::read_to_string(path) else { return Ok(Vec::new()) };
    let mut out = Vec::new();
    for (n, line) in text.lines().enumerate().filter(|(_, l)| !l.is_empty() && !l.starts_with('#')) {
        let cells: Vec<String> = line.split('\t').map(String::from).collect();
        out.push(cells.try_into().map_err(|_| format!("{}:{}: needs {N} columns with tabs between them", path.display(), n + 1))?);
    }
    Ok(out)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_line_for_one_interface_wins() {
        let line = |title: &str, names: &str| (title.to_string(), names.split(' ').map(String::from).collect());
        let words = Words { groups: vec![line("Classes", "add remove"), line("Tree", "append Element.remove")], ..Words::default() };
        assert_eq!(words.place("DOMTokenList", "remove"), (0, 1, "Classes"));
        assert_eq!(words.place("Element", "remove"), (1, 1, "Tree"));
        assert_eq!(words.place("Element", "id").2, OTHER);
    }
}
