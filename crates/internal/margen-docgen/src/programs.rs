// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The programs the site shows (`docs/site/programs`) and what each one printed when it last ran on the real engine.
//!
//! A page never holds code of its own: it names a program, so nothing on the site is code that has not run.
//! `docs/site/programs/run.sh` runs them and `check.py` compares what they print with the results read here.

use crate::lang::Lang;
use std::collections::BTreeMap;
use std::path::Path;

/// One program, as a reader sees it.
#[derive(Clone, Debug)]
pub struct Program {
    /// Its file name: `read.py`.
    pub file: String,
    /// The source, without the licence header and without the `[step ...]` marks.
    pub code: String,
    /// What it printed, if a result is recorded.
    pub output: Option<String>,
    /// The lines between `[step name]` marks, for the demo on the home page.
    pub steps: Vec<(String, String)>,
    /// The code between `[example Interface.member]` and `[example end]`, without the lines that print its results.
    pub examples: Vec<(String, String)>,
}

#[derive(Default)]
pub struct Programs {
    programs: BTreeMap<(Lang, String), Program>,
    /// Results without a program of the same name (`executable`), and extra files (`c/helpers.h`).
    outputs: BTreeMap<(Lang, String), String>,
    /// The reference's programs as they are in the repository, to compare with what is generated now.
    sources: BTreeMap<(Lang, String), String>,
    files: BTreeMap<String, String>,
    /// Pictures the programs drew, by name: the bytes of `pictures/<name>.png`.
    pub pictures: BTreeMap<String, Vec<u8>>,
}

/// Where the programs of each language are, and their extension.
const FOLDERS: &[(Lang, &str, &str)] = &[(Lang::Python, "python", "py"), (Lang::Bun, "bun", "js"), (Lang::Rust, "rust/src/bin", "rs"), (Lang::Cpp, "cpp", "cpp"), (Lang::C, "c", "c")];

impl Programs {
    /// Reads every program and result under `dir`. A directory without programs (the tests' fixture) gives none.
    pub fn load(dir: &Path) -> Result<Programs, String> {
        let mut p = Programs::default();
        for (lang, folder, extension) in FOLDERS {
            for (name, text) in files_in(&dir.join(folder), extension)? {
                if name == "reference" {
                    p.sources.insert((*lang, name.clone()), text.clone());
                }
                p.programs.insert((*lang, name.clone()), parse(format!("{name}.{extension}"), &text));
            }
            for (name, text) in files_in(&dir.join("output").join(lang.slug()), "txt")? {
                match p.programs.get_mut(&(*lang, name.clone())) {
                    Some(program) => program.output = Some(text),
                    None => {
                        p.outputs.insert((*lang, name), text);
                    }
                }
            }
        }
        for file in ["c/helpers.h", "cmake/CMakeLists.txt", "pages/reference.html"] {
            if let Ok(text) = std::fs::read_to_string(dir.join(file)) {
                p.files.insert(file.to_string(), parse(String::new(), &text).code);
            }
        }
        if let Ok(entries) = std::fs::read_dir(dir.join("pictures")) {
            for path in entries.flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|e| e == "png")) {
                let bytes = std::fs::read(&path).map_err(|e| format!("cannot read {}: {e}", path.display()))?;
                p.pictures.insert(path.file_stem().unwrap_or_default().to_string_lossy().into_owned(), bytes);
            }
        }
        Ok(p)
    }

    pub fn get(&self, lang: Lang, name: &str) -> Option<&Program> {
        self.programs.get(&(lang, name.to_string()))
    }

    /// A program with everything a page leaves out; only kept for `reference`.
    pub fn source(&self, lang: Lang, name: &str) -> Option<&str> {
        self.sources.get(&(lang, name.to_string())).map(String::as_str)
    }

    pub fn output(&self, lang: Lang, name: &str) -> Option<&str> {
        self.outputs.get(&(lang, name.to_string())).map(String::as_str)
    }

    pub fn file(&self, path: &str) -> Option<&str> {
        self.files.get(path).map(String::as_str)
    }

    pub fn names(&self, lang: Lang) -> impl Iterator<Item = &str> {
        self.programs.keys().filter(move |(l, _)| *l == lang).map(|(_, n)| n.as_str())
    }
}

fn files_in(dir: &Path, extension: &str) -> Result<Vec<(String, String)>, String> {
    let Ok(entries) = std::fs::read_dir(dir) else { return Ok(Vec::new()) };
    let mut out = Vec::new();
    for path in entries.flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|e| e == extension)) {
        let text = std::fs::read_to_string(&path).map_err(|e| format!("cannot read {}: {e}", path.display()))?;
        out.push((path.file_stem().unwrap_or_default().to_string_lossy().into_owned(), text));
    }
    out.sort();
    Ok(out)
}

/// The name in a `[step name]` mark, in any language's comment.
fn step_name(line: &str) -> Option<&str> {
    mark(line, "step")
}

/// The name in a `[kind name]` mark.
pub fn mark<'a>(line: &'a str, kind: &str) -> Option<&'a str> {
    let text = line.trim().trim_start_matches(['/', '#', '*', ' ']).trim_end_matches(['/', '*', ' ']);
    text.strip_prefix('[')?.strip_prefix(kind)?.strip_prefix(' ')?.strip_suffix(']')
}

/// The examples of a program that has many (`reference.*`).
fn examples(text: &str) -> Vec<(String, String)> {
    let mut out = Vec::new();
    let mut open: Option<(String, Vec<&str>)> = None;
    for line in text.lines() {
        match (mark(line, "example"), &mut open) {
            (Some("end"), _) => {
                if let Some((name, lines)) = open.take() {
                    out.push((name, dedent(&lines)));
                }
            }
            (Some(name), _) => open = Some((name.to_string(), Vec::new())),
            (None, Some((_, lines))) if !line.trim_start().starts_with("show_") => lines.push(line),
            _ => {}
        }
    }
    out
}

/// The lines without the indentation they share.
fn dedent(lines: &[&str]) -> String {
    let shared = lines.iter().filter(|l| !l.trim().is_empty()).map(|l| l.len() - l.trim_start().len()).min().unwrap_or(0);
    lines.iter().map(|l| l.get(shared..).unwrap_or("")).collect::<Vec<_>>().join("\n").trim_matches('\n').to_string()
}

fn parse(file: String, text: &str) -> Program {
    let mut lines = text.lines().peekable();
    // The licence header is the first comment; the reader has no use for it.
    if text.contains("SPDX-License-Identifier") {
        while lines.peek().is_some_and(|l| !l.trim().is_empty()) {
            lines.next();
        }
    }
    let mut code: Vec<&str> = Vec::new();
    let mut steps: Vec<(String, Vec<&str>)> = Vec::new();
    let mut open = false;
    for line in lines {
        if let Some(name) = step_name(line) {
            open = name != "end";
            if open {
                steps.push((name.to_string(), Vec::new()));
            }
            continue;
        }
        if open {
            if let Some((_, body)) = steps.last_mut() {
                body.push(line);
            }
        }
        code.push(line);
    }
    let steps = steps.into_iter().map(|(name, body)| (name, body.iter().map(|l| l.trim()).collect::<Vec<_>>().join("\n"))).collect();
    Program { file, code: code.join("\n").trim_matches('\n').to_string(), output: None, steps, examples: examples(text) }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_program_loses_its_header_and_its_marks() {
        let p = parse("a.py".into(), "# SPDX-License-Identifier: MIT OR Apache-2.0\n# Copyright\n\nimport x\n# [step open]\nw = x()\n# [step end]\nprint(w)\n");
        assert_eq!(p.code, "import x\nw = x()\nprint(w)");
        assert_eq!(p.steps, [("open".to_string(), "w = x()".to_string())]);
    }

    #[test]
    fn marks_are_found_in_every_comment_style() {
        assert_eq!(step_name("    /* [step draw] */"), Some("draw"));
        assert_eq!(step_name("// [step end]"), Some("end"));
        assert_eq!(step_name("value = 1  # a step"), None);
    }
}
