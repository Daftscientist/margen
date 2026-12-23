//! The accessibility tree's boundary, checked on the source text of the crates.
//!
//! The crate's own build compiles all of its C++ against the crates below it and links nothing else, so a use of the page,
//! the layout engine or a painter fails there. These tests see what that build does not:
//!
//! - every file of the crate is recorded once (`native/PROVENANCE.tsv`, `native/sources.txt`, `native/forwarding.tsv`);
//! - no other crate includes one of the tree's headers. The DOM, style and the render tree tell the tree about changes
//!   through `AXNotificationSink`, an interface of `domtree`;
//! - the tree asks for no platform: a platform's accessibility API (AT-SPI, UI Automation, NSAccessibility) is a bridge that
//!   a host installs through `AXPlatformBridge.h`.

use std::collections::BTreeSet;
use std::fs;
use std::path::{Path, PathBuf};

/// Where the tree's code is, under native/.
const TREE: &str = "Source/WebCore/accessibility/";

/// The crate's test on the whole engine: a program of its own, built by the engine job.
const ENGINE_TEST: &str = "Source/Margen/axtree_plumbing.cpp";

fn crate_dir() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR"))
}

fn files_under(dir: &Path, out: &mut Vec<PathBuf>) {
    let Ok(entries) = fs::read_dir(dir) else { return };
    for entry in entries {
        let path = entry.unwrap().path();
        if path.is_dir() {
            files_under(&path, out);
        } else {
            out.push(path);
        }
    }
}

/// The engine files of this crate, relative to native/ (the crate's records excluded).
fn native_files() -> BTreeSet<String> {
    let native = crate_dir().join("native");
    let mut files = Vec::new();
    files_under(&native, &mut files);
    files
        .iter()
        .map(|file| file.strip_prefix(&native).unwrap().to_string_lossy().replace('\\', "/"))
        .filter(|file| !matches!(file.as_str(), "sources.txt" | "forwarding.tsv" | "PROVENANCE.tsv"))
        .collect()
}

fn record(name: &str) -> String {
    fs::read_to_string(crate_dir().join("native").join(name)).unwrap()
}

/// The name of the file that a line includes, without its directories.
fn included(line: &str) -> Option<&str> {
    let spec = line.trim_start().strip_prefix('#')?.trim_start().strip_prefix("include")?.trim_start();
    let name = spec.get(1..)?.split(['"', '>']).next()?;
    name.rsplit('/').next()
}

#[test]
fn every_file_is_recorded_once() {
    let files = native_files();
    assert!(files.len() >= 85, "the crate holds the accessibility tree: {} files", files.len());
    for file in &files {
        assert!(file.starts_with(TREE) || file == ENGINE_TEST, "{file} is not accessibility code");
    }

    let provenance = record("PROVENANCE.tsv");
    let rows: Vec<&str> = provenance.lines().skip(1).map(|line| line.split('\t').next().unwrap()).collect();
    let recorded: BTreeSet<String> = rows.iter().map(|row| row.strip_prefix("native/").unwrap().to_string()).collect();
    assert_eq!(rows.len(), recorded.len(), "PROVENANCE.tsv lists a file twice");
    assert_eq!(recorded, files, "PROVENANCE.tsv lists exactly the crate's files");

    let sources = record("sources.txt");
    let units: BTreeSet<String> = sources.lines().map(|line| line.strip_prefix("native/").unwrap().to_string()).collect();
    assert_eq!(sources.lines().count(), units.len(), "sources.txt lists a translation unit twice");
    let cpp: BTreeSet<String> = files.iter().filter(|f| f.starts_with(TREE) && f.ends_with(".cpp")).cloned().collect();
    assert_eq!(units, cpp, "sources.txt lists every .cpp file of the tree");

    let forwarding = record("forwarding.tsv");
    let targets: BTreeSet<String> = forwarding.lines().map(|line| line.split_once('\t').unwrap().1.to_string()).collect();
    let headers: BTreeSet<String> = files.iter().filter(|f| f.ends_with(".h")).cloned().collect();
    assert_eq!(targets, headers, "forwarding.tsv names every header of the crate");
}

#[test]
fn no_other_crate_includes_the_tree() {
    let own: BTreeSet<String> =
        native_files().iter().filter(|f| f.ends_with(".h")).map(|f| f.rsplit('/').next().unwrap().to_string()).collect();
    assert!(own.contains("AXObjectCache.h") && own.contains("AccessibilityObject.h"));

    let crates = crate_dir().parent().unwrap().to_path_buf();
    let mut directories = Vec::new();
    for group in ["", "support", "internal"] {
        for entry in fs::read_dir(crates.join(group)).unwrap() {
            let directory = entry.unwrap().path();
            // Skia is third-party code with no engine code in it.
            if directory != crate_dir() && directory.join("native").is_dir() && !directory.ends_with("margen-skia") {
                directories.push(directory);
            }
        }
    }

    let mut scanned = 0;
    let mut failures = Vec::new();
    for directory in directories {
        let mut files = Vec::new();
        files_under(&directory.join("native"), &mut files);
        files_under(&directory.join("shim"), &mut files);
        for file in files.iter().filter(|f| f.extension().is_some_and(|e| e == "h" || e == "cpp")) {
            // The programs in Source/Margen test the whole engine, and may include any of it.
            if file.components().any(|part| part.as_os_str() == "Margen") {
                continue;
            }
            let Ok(text) = fs::read_to_string(file) else { continue };
            scanned += 1;
            for header in text.lines().filter_map(included).filter(|header| own.contains(*header)) {
                failures.push(format!("{} includes {header}", file.display()));
            }
        }
    }
    assert!(scanned > 3000, "scanned only {scanned} files: the crates were not found");
    assert!(failures.is_empty(), "a crate below the accessibility tree includes it:\n{}", failures.join("\n"));
}

#[test]
fn the_tree_asks_for_no_platform_and_no_second_thread() {
    // Spelled as a use in code, so that a comment may still explain what is not here.
    let uses = ["#if PLATFORM(", "#if !PLATFORM(", "#if USE(ATSPI", "#include <glib", "#include <gio", "std::thread", "std::mutex", "BinarySemaphore", "Lock ", "Thread::create"];
    let mut failures = Vec::new();
    for file in native_files().iter().filter(|f| f.starts_with(TREE)) {
        assert!(!file.to_lowercase().contains("atspi"), "{file}: the AT-SPI bridge is a host adapter");
        let text = fs::read_to_string(crate_dir().join("native").join(file)).unwrap();
        for (number, line) in text.lines().enumerate() {
            let code = line.split("//").next().unwrap();
            for name in uses.iter().filter(|name| code.contains(**name)) {
                failures.push(format!("{file}:{}: {name}", number + 1));
            }
        }
    }
    assert!(failures.is_empty(), "the accessibility tree names a platform or a thread:\n{}", failures.join("\n"));
}
