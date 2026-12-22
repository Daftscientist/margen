//! The crate's boundary: what its native sources are and what they may include. textshape sits on margen-wtf,
//! gfxtypes, webnames, resload (with webdata below it) and the drawing vocabulary (paintlist, which its text drawing
//! code records and draws glyphs through), so every engine header its code includes must be its own or one of
//! theirs: nothing from the CSS parser, the DOM, style, rendering or a paint backend. Of the system libraries it uses
//! Skia's fonts (published by margen-skia), HarfBuzz, fontconfig and FreeType, but none of Skia's drawing or GPU
//! headers: the crate measures and shapes text, and draws it only through a graphics context, never with Skia.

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
    let mut allowed = header_names(&crate_dir());
    allowed.insert("font_set.h".into());
    for below in ["margen-wtf", "gfxtypes", "webnames", "resload", "webdata", "paintlist"] {
        allowed.extend(header_names(&sibling(below)));
    }
    let mut problems = Vec::new();
    for file in native_files(&crate_dir()).into_iter().chain(["../shim/textshape_ffi.cpp".to_string(), "../shim/fonts_ffi.cpp".to_string(), "../src/MemoryFonts.cpp".to_string()]) {
        let text = fs::read_to_string(crate_dir().join("native").join(&file)).unwrap();
        // Conditional blocks for other ports (Core Text, Cocoa, Windows, Cairo, and FreeType's own font code, which
        // the Skia port replaces) are not compiled here; their includes are skipped. Each entry says whether the
        // block being read is another port's.
        let only_other_port = |condition: &str| {
            let other = ["USE(CORE_TEXT)", "PLATFORM(COCOA)", "PLATFORM(WIN)", "USE(CAIRO)", "USE(FREETYPE)", "PLATFORM(IOS"].iter().any(|p| condition.contains(p));
            other && !condition.contains('!') && !condition.contains("||")
        };
        let mut other_port: Vec<bool> = Vec::new();
        for line in text.lines() {
            let line = line.trim_start();
            if let Some(condition) = line.strip_prefix("#if") {
                other_port.push(only_other_port(condition));
                continue;
            }
            if let Some(condition) = line.strip_prefix("#elif") {
                // A branch of the same block: another port's when its own condition is.
                if let Some(top) = other_port.last_mut() {
                    *top = only_other_port(condition);
                }
                continue;
            }
            if line.starts_with("#else") {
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
                // System headers: the C and C++ libraries, ICU, HarfBuzz, fontconfig, zlib, and Skia's fonts, but
                // nothing Skia draws with: no canvas, surface, paint, path, picture or image, and no GPU backend.
                let drawing = ["skia/gpu/", "skia/core/SkCanvas.h", "skia/core/SkSurface.h", "skia/core/SkPaint.h", "skia/core/SkPath.h", "skia/core/SkPicture.h", "skia/core/SkImage.h"];
                assert!(!drawing.iter().any(|d| name.starts_with(d)), "{file} includes Skia's drawing header {name}");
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

/// A path under another crate of the workspace, such as `margen-wtf/native`. Crates live in crates/, crates/support/
/// or crates/internal/.
fn sibling(path: &str) -> std::path::PathBuf {
    let mut root = std::path::PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    while root.file_name().is_some_and(|n| n != "crates") {
        root.pop();
    }
    let name = path.split('/').next().unwrap();
    for group in ["", "support", "internal"] {
        if root.join(group).join(name).join("Cargo.toml").is_file() {
            return root.join(group).join(path);
        }
    }
    panic!("no crate {name} under {}", root.display());
}
