//! `margen-bindgen`: reads WebKit's WebIDL files and writes Margen's C ABI (headers, C++ glue, Rust wrappers) and the
//! coverage report. See README.md.

use margen_bindgen::{generate, Options};
use std::path::PathBuf;
use std::process::ExitCode;

const USAGE: &str = "\
usage: margen-bindgen [--root DIR] [--webcore DIR] [--features FILE] [--engine-headers DIR]... [--out DIR]
                      [--coverage FILE] [--check | --list-inputs]

Generates the C ABI of Margen's web APIs from WebKit's WebIDL files.

  --root DIR            the Margen checkout (default: found from the current directory)
  --webcore DIR         WebCore sources with the .idl files (default: ROOT/webkit/Source/WebCore)
  --features FILE       engine feature switches (default: ROOT/crates/margen-wtf/native/config/cmakeconfig.h)
  --engine-headers DIR  more directories with engine headers; the glue includes only headers found in WEBCORE
                        or these (default: every ROOT/crates/*/native, crates/support/*/native and crates/internal/*/native)
  --out DIR             where to write the generated tree (default: ROOT/crates/margen-bindgen/generated)
  --coverage FILE       where to write the coverage report (default: ROOT/crates/margen-bindgen/COVERAGE.md)
  --check               write nothing; exit 1 if any output file differs from what is on disk
  --list-inputs         print the IDL files the output depends on (relative to WEBCORE) and exit
";

fn find_root() -> Option<PathBuf> {
    let mut dir = std::env::current_dir().ok()?;
    loop {
        if dir.join("webkit/Source/WebCore").is_dir() && dir.join("crates").is_dir() {
            return Some(dir);
        }
        if !dir.pop() {
            return None;
        }
    }
}

fn main() -> ExitCode {
    let mut args = std::env::args().skip(1);
    let mut root = None;
    let mut webcore = None;
    let mut features = None;
    let mut engine_headers = Vec::new();
    let mut out = None;
    let mut coverage = None;
    let mut check = false;
    let mut list_inputs = false;
    while let Some(a) = args.next() {
        let mut value = |name: &str| match args.next() {
            Some(v) => Ok(PathBuf::from(v)),
            None => Err(format!("{name} needs a value")),
        };
        let r = match a.as_str() {
            "--root" => value(&a).map(|v| root = Some(v)),
            "--webcore" => value(&a).map(|v| webcore = Some(v)),
            "--features" => value(&a).map(|v| features = Some(v)),
            "--engine-headers" => value(&a).map(|v| engine_headers.push(v)),
            "--out" => value(&a).map(|v| out = Some(v)),
            "--coverage" => value(&a).map(|v| coverage = Some(v)),
            "--check" => {
                check = true;
                Ok(())
            }
            "--list-inputs" => {
                list_inputs = true;
                Ok(())
            }
            "-h" | "--help" => {
                print!("{USAGE}");
                return ExitCode::SUCCESS;
            }
            other => Err(format!("unknown argument {other}")),
        };
        if let Err(e) = r {
            eprintln!("margen-bindgen: {e}\n\n{USAGE}");
            return ExitCode::from(2);
        }
    }
    let Some(root) = root.or_else(find_root) else {
        eprintln!("margen-bindgen: cannot find the Margen checkout; pass --root");
        return ExitCode::from(2);
    };
    if engine_headers.is_empty() {
        // Every crate's engine sources, generated headers included (HTMLNames.h, EventInterfaces.h, ...).
        let mut dirs: Vec<PathBuf> =
            ["crates", "crates/support", "crates/internal"].iter().flat_map(|g| std::fs::read_dir(root.join(g)).map(|rd| rd.flatten().map(|e| e.path().join("native")).filter(|p| p.is_dir()).collect::<Vec<_>>()).unwrap_or_default()).collect();
        dirs.sort();
        engine_headers.extend(dirs);
    }
    let opts = Options {
        webcore: webcore.unwrap_or_else(|| root.join("webkit/Source/WebCore")),
        features: features.unwrap_or_else(|| root.join("crates/internal/margen-wtf/native/config/cmakeconfig.h")),
        engine_headers,
    };
    if list_inputs {
        return match margen_bindgen::input_files(&opts) {
            Ok(files) => {
                for f in files {
                    println!("{f}");
                }
                ExitCode::SUCCESS
            }
            Err(e) => {
                eprintln!("margen-bindgen: {e}");
                ExitCode::FAILURE
            }
        };
    }
    let out = out.unwrap_or_else(|| root.join("crates/internal/margen-bindgen/generated"));
    let coverage = coverage.unwrap_or_else(|| root.join("crates/internal/margen-bindgen/COVERAGE.md"));
    let output = match generate(&opts) {
        Ok(o) => o,
        Err(e) => {
            eprintln!("margen-bindgen: {e}");
            return ExitCode::FAILURE;
        }
    };
    let mut files: Vec<(PathBuf, String)> = output.files.iter().map(|(p, t)| (out.join(p), t.clone())).collect();
    files.push((coverage, output.coverage.clone()));
    if check {
        let mut stale = 0;
        for (p, t) in &files {
            if std::fs::read_to_string(p).ok().as_deref() != Some(t.as_str()) {
                println!("out of date: {}", p.display());
                stale += 1;
            }
        }
        for p in margen_bindgen::list_files(&out) {
            if !files.iter().any(|(f, _)| *f == p) {
                println!("no longer generated: {}", p.display());
                stale += 1;
            }
        }
        if stale > 0 {
            println!("{stale} file(s) differ; run margen-bindgen to regenerate");
            return ExitCode::FAILURE;
        }
        println!("generated output is up to date ({} files)", files.len());
        return ExitCode::SUCCESS;
    }
    if out.is_dir() {
        if let Err(e) = std::fs::remove_dir_all(&out) {
            eprintln!("margen-bindgen: cannot clear {}: {e}", out.display());
            return ExitCode::FAILURE;
        }
    }
    for (p, t) in &files {
        if let Some(parent) = p.parent() {
            if let Err(e) = std::fs::create_dir_all(parent) {
                eprintln!("margen-bindgen: cannot create {}: {e}", parent.display());
                return ExitCode::FAILURE;
            }
        }
        if let Err(e) = std::fs::write(p, t) {
            eprintln!("margen-bindgen: cannot write {}: {e}", p.display());
            return ExitCode::FAILURE;
        }
    }
    for w in &output.warnings {
        eprintln!("margen-bindgen: warning: {w}");
    }
    println!("{}", output.summary);
    ExitCode::SUCCESS
}
