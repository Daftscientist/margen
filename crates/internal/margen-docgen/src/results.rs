// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! What the examples of the reference gave when they last ran.
//!
//! The program `reference` of each language (made by [`crate::trials`]) prints `== Interface.member`, then the results,
//! then `done` if the example ran to its end. Only such an example reaches a page. `check.py` makes sure that the recorded results belong to the programs as they are, and [`Results::check`] that
//! the programs belong to the sources.

use crate::lang::Lang;
use crate::programs::Programs;
use crate::{trials, Docs};
use std::collections::BTreeMap;

#[derive(Default)]
pub struct Results {
    /// By language and "Interface.member": the code and its results.
    ran: BTreeMap<(Lang, String), (String, String)>,
    /// What did not run to its end, with what it printed.
    failed: Vec<(Lang, String, String)>,
}

/// Why an example stopped.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Failure {
    /// The engine has the member, and a setting that nothing can change turns it off.
    SwitchedOff,
    Broken,
}

impl Results {
    pub fn load(programs: &Programs) -> Results {
        let mut out = Results::default();
        for lang in Lang::SHOWN {
            if let Some(program) = programs.get(lang, "reference") {
                let printed = parse(program.output.as_deref().unwrap_or_default());
                for (name, code) in &program.examples {
                    match printed.get(name.as_str()) {
                        Some((result, true)) => {
                            out.ran.insert((lang, name.clone()), (code.clone(), result.clone()));
                        }
                        Some((result, false)) => out.failed.push((lang, name.clone(), result.clone())),
                        None => {}
                    }
                }
            }
        }
        out
    }

    /// The example of a member, if it ran: its code and its results.
    pub fn shown(&self, lang: Lang, interface: &str, member: &str) -> Option<(String, String)> {
        self.ran.get(&(lang, format!("{interface}.{member}"))).cloned()
    }

    pub fn count(&self, lang: Lang) -> usize {
        self.ran.keys().filter(|(l, _)| *l == lang).count()
    }

    /// The examples of a language that stopped with an error, and the error.
    pub fn failed(&self, lang: Lang) -> impl Iterator<Item = (&str, &str)> {
        self.failed.iter().filter(move |(l, ..)| *l == lang).map(|(_, name, result)| (name.as_str(), result.as_str()))
    }

    /// Why the example of a member stopped, if it did.
    pub fn failure(&self, lang: Lang, interface: &str, member: &str) -> Option<Failure> {
        let name = format!("{interface}.{member}");
        let (_, error) = self.failed(lang).find(|(n, _)| *n == name)?;
        Some(if error.contains("disabled by a runtime setting") { Failure::SwitchedOff } else { Failure::Broken })
    }

    /// Says when the generated programs are not the ones the sources give now.
    pub fn check(&self, docs: &Docs) -> Vec<String> {
        let mut problems = Vec::new();
        // The tests' fixture has a program and no sources for it.
        if docs.trials.objects.is_empty() {
            return problems;
        }
        for lang in Lang::SHOWN {
            let Some(committed) = docs.programs.source(lang, "reference") else { continue };
            match trials::program(docs, lang) {
                Err(e) => problems.push(e),
                Ok(now) if now != committed => problems.push(format!("docs/site/programs/{} is out of date: run `cargo run -p margen-docgen -- programs`, then record their results (docs/site/programs/README.md)", trials::path(lang))),
                Ok(_) => {}
            }
        }
        problems
    }
}

/// The blocks of a program's output: what each printed, and whether it ran to its end.
fn parse(output: &str) -> BTreeMap<&str, (String, bool)> {
    let mut out = BTreeMap::new();
    for block in output.split("== ").skip(1) {
        let (name, rest) = block.split_once('\n').unwrap_or((block, ""));
        let done = rest == "done\n" || rest.ends_with("\ndone\n");
        let result = rest.strip_suffix("done\n").unwrap_or(rest).trim_end().to_string();
        out.insert(name, (result, done));
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn an_example_counts_only_if_it_ran_to_its_end() {
        let blocks = parse("== A.a\nx = 1\ndone\n== A.b\n! no\n== A.c\ndone\n");
        assert_eq!(blocks["A.a"], ("x = 1".to_string(), true));
        assert_eq!(blocks["A.b"], ("! no".to_string(), false));
        assert_eq!(blocks["A.c"], (String::new(), true));
    }
}
