//! The `margen-docgen` command: builds the documentation site, the editor files and the example files.
//!
//! ```text
//! margen-docgen site     [--root DIR] [--out DIR]   the site, default target/margen-docs
//! margen-docgen editor   [--root DIR] [--check]     crates/internal/margen-docgen/generated/editor
//! margen-docgen examples [--root DIR] [--out DIR]   every example as a file to check, default target/margen-doc-examples
//! margen-docgen check    [--root DIR]               only check the sources
//! ```

use margen_docgen::{editor, site, Inputs};
use std::path::{Path, PathBuf};
use std::process::ExitCode;

const USAGE: &str = "usage: margen-docgen <site|editor|examples|check> [--root DIR] [--out DIR] [--check]";

fn write_all(out: &Path, files: &[(String, Vec<u8>)]) -> Result<(), String> {
    if out.exists() {
        std::fs::remove_dir_all(out).map_err(|e| format!("cannot clear {}: {e}", out.display()))?;
    }
    for (path, bytes) in files {
        let p = out.join(path);
        if let Some(d) = p.parent() {
            std::fs::create_dir_all(d).map_err(|e| format!("cannot create {}: {e}", d.display()))?;
        }
        std::fs::write(&p, bytes).map_err(|e| format!("cannot write {}: {e}", p.display()))?;
    }
    Ok(())
}

/// Compares generated files with the committed ones: every file the same, and no extra file.
fn check_dir(out: &Path, files: &[(String, Vec<u8>)]) -> Result<(), String> {
    let mut stale = Vec::new();
    for (path, bytes) in files {
        match std::fs::read(out.join(path)) {
            Ok(b) if &b == bytes => {}
            _ => stale.push(path.clone()),
        }
    }
    let mut on_disk = Vec::new();
    collect(out, out, &mut on_disk);
    for p in on_disk {
        if !files.iter().any(|(f, _)| *f == p) {
            stale.push(format!("{p} (no longer generated)"));
        }
    }
    if stale.is_empty() {
        Ok(())
    } else {
        Err(format!("{} is stale; run `cargo run -p margen-docgen -- editor`:\n  {}", out.display(), stale.join("\n  ")))
    }
}

fn collect(root: &Path, dir: &Path, out: &mut Vec<String>) {
    let Ok(rd) = std::fs::read_dir(dir) else { return };
    for e in rd.flatten() {
        let p = e.path();
        if p.is_dir() {
            collect(root, &p, out);
        } else if let Ok(rel) = p.strip_prefix(root) {
            out.push(rel.to_string_lossy().replace('\\', "/"));
        }
    }
}

fn run() -> Result<(), String> {
    let mut args = std::env::args().skip(1);
    let cmd = args.next().ok_or(USAGE)?;
    let mut root = PathBuf::from(".");
    let mut out: Option<PathBuf> = None;
    let mut check = false;
    while let Some(a) = args.next() {
        match a.as_str() {
            "--root" => root = PathBuf::from(args.next().ok_or(USAGE)?),
            "--out" => out = Some(PathBuf::from(args.next().ok_or(USAGE)?)),
            "--check" => check = true,
            _ => return Err(USAGE.into()),
        }
    }
    let inputs = Inputs::for_checkout(&root);
    let docs = margen_docgen::load(&inputs)?;
    match cmd.as_str() {
        "check" => {
            let (described, all) = margen_docgen::pages::coverage_totals(&docs);
            println!("documentation sources are consistent: {} interfaces, {described} of {all} members described", docs.api.interfaces.len());
        }
        "site" => {
            let theme = site::Theme::load(&inputs.site.join("theme"))?;
            let files = site::build(&docs, &theme, Some(&inputs.brand))?;
            let out = out.unwrap_or_else(|| root.join("target/margen-docs"));
            write_all(&out, &files)?;
            println!("wrote {} files to {}", files.len(), out.display());
        }
        "editor" => {
            let files: Vec<(String, Vec<u8>)> = editor::files(&docs).into_iter().map(|(p, t)| (p, t.into_bytes())).collect();
            let out = out.unwrap_or_else(|| root.join("crates/internal/margen-docgen/generated/editor"));
            if check {
                check_dir(&out, &files)?;
                println!("{} is up to date ({} files)", out.display(), files.len());
            } else {
                write_all(&out, &files)?;
                println!("wrote {} files to {}", files.len(), out.display());
            }
        }
        "examples" => {
            let files: Vec<(String, Vec<u8>)> = editor::extract_examples(&docs)?.into_iter().map(|(p, t)| (p, t.into_bytes())).collect();
            let out = out.unwrap_or_else(|| root.join("target/margen-doc-examples"));
            write_all(&out, &files)?;
            println!("wrote {} examples to {}", files.len(), out.display());
        }
        _ => return Err(USAGE.into()),
    }
    Ok(())
}

fn main() -> ExitCode {
    match run() {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("margen-docgen: {e}");
            ExitCode::FAILURE
        }
    }
}
