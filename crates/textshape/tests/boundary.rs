//! The crate's boundary: what its native sources are and what they may include. textshape sits on margen-wtf,
//! gfxtypes and webnames, so every engine header its code includes must be its own or one of theirs: nothing from
//! the CSS parser, the DOM, style, rendering, the paint layers or the font backend (Skia, HarfBuzz, fontconfig).

use std::collections::BTreeSet;
use std::fs;
use std::path::{Path, PathBuf};

fn crate_dir() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR"))
}

fn files_under(dir: &Path, out: &mut Vec<PathBuf>) {
    for entry in fs::read_dir(dir).unwrap_or_else(|e| panic!("{}: {e}", dir.display())) {
        let path = entry.unwrap().path();
        if path.is_dir() {
            files_under(&path, out);
        } else {
            out.push(path);
        }
    }
}

fn relative(path: &Path, base: &Path) -> String {
    path.strip_prefix(base).unwrap().to_string_lossy().replace('\\', "/")
}

/// The engine files of a crate, relative to its native/ (the per-crate records excluded).
fn native_files(crate_dir: &Path) -> Vec<String> {
    let native = crate_dir.join("native");
    let mut files = Vec::new();
    files_under(&native, &mut files);
    let mut out: Vec<String> = files.iter().map(|f| relative(f, &native)).collect();
    out.retain(|f| !matches!(f.as_str(), "sources.txt" | "forwarding.tsv" | "PROVENANCE.tsv"));
    out.sort();
    out
}

#[test]
fn every_file_is_recorded_once() {
    let files: BTreeSet<String> = native_files(&crate_dir()).into_iter().collect();
    let provenance = fs::read_to_string(crate_dir().join("native/PROVENANCE.tsv")).unwrap();
    let mut rows = BTreeSet::new();
    for line in provenance.lines().skip(1) {
        let file = line.split('\t').next().unwrap().strip_prefix("native/").expect("rows start with native/");
        assert!(rows.insert(file.to_string()), "{file} has two PROVENANCE.tsv rows");
    }
    assert_eq!(rows, files, "PROVENANCE.tsv lists exactly the crate's files");

    // Everything the crate holds is compiled: no source waits here for a backend it cannot link.
    let sources = fs::read_to_string(crate_dir().join("native/sources.txt")).unwrap();
    let units: Vec<&str> = sources.lines().filter(|l| !l.is_empty()).collect();
    let cpp: BTreeSet<String> = files.iter().filter(|f| f.ends_with(".cpp")).cloned().collect();
    let listed: BTreeSet<String> = units.iter().map(|l| l.strip_prefix("native/").unwrap().to_string()).collect();
    assert_eq!(units.len(), listed.len(), "sources.txt lists a translation unit twice");
    assert_eq!(listed, cpp, "sources.txt compiles every .cpp file of the crate");

    let forwarding = fs::read_to_string(crate_dir().join("native/forwarding.tsv")).unwrap();
    for line in forwarding.lines() {
        let (name, target) = line.split_once('\t').unwrap();
        assert!(name.starts_with("WebCore/"), "{line}");
        assert!(files.contains(target), "forwarding.tsv: {target} is not a file of this crate");
    }
}

/// The base names of the headers a crate holds.
fn header_names(crate_dir: &Path) -> BTreeSet<String> {
    native_files(crate_dir)
        .into_iter()
        .filter(|f| f.ends_with(".h"))
        .map(|f| f.rsplit('/').next().unwrap().to_string())
        .collect()
}

#[test]
fn includes_stay_inside_the_crate_and_below_it() {
    let crates = crate_dir().parent().unwrap().to_path_buf();
    let mut allowed = header_names(&crate_dir());
    for below in ["margen-wtf", "gfxtypes", "webnames"] {
        allowed.extend(header_names(&crates.join(below)));
    }
    let mut problems = Vec::new();
    for file in native_files(&crate_dir()).into_iter().chain(["../shim/textshape_ffi.cpp".to_string()]) {
        let text = fs::read_to_string(crate_dir().join("native").join(&file)).unwrap();
        // Conditional blocks for other ports (Core Text, Cocoa, Windows, Cairo) are not compiled here; their
        // includes are skipped. Each entry says whether the block being read is another port's.
        let mut other_port: Vec<bool> = Vec::new();
        for line in text.lines() {
            let line = line.trim_start();
            if let Some(condition) = line.strip_prefix("#if") {
                let other = ["USE(CORE_TEXT)", "PLATFORM(COCOA)", "PLATFORM(WIN)", "USE(CAIRO)", "PLATFORM(IOS"].iter().any(|p| condition.contains(p));
                other_port.push(other && !condition.contains('!') && !condition.contains("||"));
                continue;
            }
            if line.starts_with("#else") || line.starts_with("#elif") {
                if let Some(top) = other_port.last_mut() {
                    *top = false;
                }
                continue;
            }
            if line.starts_with("#endif") {
                other_port.pop();
                continue;
            }
            if other_port.iter().any(|&o| o) {
                continue;
            }
            let Some(rest) = line.strip_prefix("#include") else { continue };
            let rest = rest.trim();
            let close = match rest.chars().next() {
                Some('"') => '"',
                Some('<') => '>',
                _ => continue,
            };
            let name = rest[1..].split(close).next().unwrap();
            // WebKit's own names (<WebCore/X.h>, <wtf/X.h>, <pal/X.h>, or "X.h") resolve to the crates' headers by
            // base name.
            let engine = close == '"' || name.starts_with("WebCore/") || name.starts_with("wtf/") || name.starts_with("pal/");
            if !engine {
                // System headers: the C and C++ libraries and ICU, nothing from the font backend.
                assert!(
                    !name.starts_with("skia/") && !name.starts_with("hb") && !name.starts_with("fontconfig") && !name.starts_with("ft2build"),
                    "{file} includes the font backend's {name}"
                );
                continue;
            }
            let base = name.rsplit('/').next().unwrap();
            if !allowed.contains(base) {
                problems.push(format!("{file}: {name}"));
            }
        }
    }
    assert!(problems.is_empty(), "includes that are neither this crate's nor a crate below it:\n{}", problems.join("\n"));
}
