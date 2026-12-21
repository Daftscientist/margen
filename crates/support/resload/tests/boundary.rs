//! The crate's boundary: what its native sources may contain and include. resload sits on webdata, gfxtypes and
//! margen-wtf, so every engine header its code includes must be one of its own or one of theirs; nothing from the
//! page, the frame loader, the DOM, style or rendering above it.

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

/// The engine files of the crate, relative to native/ (the per-crate records excluded).
fn native_files() -> Vec<String> {
    let native = crate_dir().join("native");
    let mut files = Vec::new();
    files_under(&native, &mut files);
    let mut out: Vec<String> = files.iter().map(|f| relative(f, &native)).collect();
    out.retain(|f| !matches!(f.as_str(), "sources.txt" | "forwarding.tsv" | "PROVENANCE.tsv"));
    out.sort();
    out
}

#[test]
fn only_resource_loading_code_lives_here() {
    let files = native_files();
    assert!(files.len() > 100, "the crate holds the loading values and the cache: {} files", files.len());
    for file in &files {
        assert!(file.starts_with("Source/WebCore/"), "{file} is not WebCore code");
        let name = file.rsplit('/').next().unwrap();
        // The loaders, the frame and the page belong to the crates above; so do the cached resources that decode
        // into style sheets, fonts and SVG documents. CachedImage is here because it decodes nothing itself: the image
        // layer above creates its drawable image (CachedImageContentProvider), and the drawable images stay out.
        // (FrameLoaderTypes.h, the loader's enums, is a value header and stays.)
        for upper in ["FrameLoader.", "FrameLoaderClient", "DocumentLoader", "CachedResourceLoader", "SubresourceLoader", "ResourceLoader.", "LocalFrame", "Page."] {
            assert!(!name.starts_with(upper), "{file} belongs to the loader or the page");
        }
        for upper in ["CachedCSSStyleSheet", "CachedFont", "CachedSVG", "CachedXSL", "CachedTextTrack"] {
            assert!(!name.starts_with(upper), "{file} decodes into an upper crate's object");
        }
        for upper in ["Image.", "BitmapImage", "SVGImage.", "NativeImage", "ImageDecoder", "ImageAdapter", "ImageSource", "ImageFrame"] {
            assert!(!name.starts_with(upper), "{file} is a drawable image or decodes one: the image layer above");
        }
        for upper in ["Document.", "Element.", "Node.", "Blob.", "File.", "FileList.", "DOMFormData."] {
            assert!(!name.starts_with(upper), "{file} is a DOM object");
        }
    }
}

#[test]
fn every_file_is_recorded_once() {
    let files: BTreeSet<String> = native_files().into_iter().collect();
    let provenance = fs::read_to_string(crate_dir().join("native/PROVENANCE.tsv")).unwrap();
    let mut rows = BTreeSet::new();
    for line in provenance.lines().skip(1) {
        let file = line.split('\t').next().unwrap().strip_prefix("native/").expect("rows start with native/");
        assert!(rows.insert(file.to_string()), "{file} has two PROVENANCE.tsv rows");
    }
    assert_eq!(rows, files, "PROVENANCE.tsv lists exactly the crate's files");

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

/// Conditions that hold only on ports or features this port never compiles: Apple's (CoreGraphics, CoreFoundation,
/// Cocoa, Lockdown Mode), Quick Look previews and file package replacement. Includes inside such a block are not
/// part of this crate's closure.
const NOT_COMPILED: [&str; 9] = [
    "ENABLE(LOCKDOWN_MODE_API)",
    "USE(CG)",
    "USE(CF)",
    "PLATFORM(COCOA)",
    "PLATFORM(IOS_FAMILY)",
    "PLATFORM(MAC)",
    "OS(DARWIN)",
    "USE(QUICK_LOOK)",
    "ENABLE(FILE_REPLACEMENT)",
];

/// The file names under `dir` (recursively).
fn names_under(dir: &Path) -> BTreeSet<String> {
    let mut files = Vec::new();
    if dir.is_dir() {
        files_under(dir, &mut files);
    }
    files.iter().map(|f| f.file_name().unwrap().to_string_lossy().into_owned()).collect()
}

#[test]
fn includes_resolve_to_this_crate_or_the_crates_below() {
    let native = crate_dir().join("native");
    let wtf_native = sibling("margen-wtf/native");
    // Quoted includes resolve through every directory of the crate and of the crates below (margen-build).
    let mut names = names_under(&native.join("Source/WebCore"));
    for below in ["webdata/native/Source/WebCore", "webdata/native/generated", "gfxtypes/native/Source/WebCore", "margen-wtf/native/Source/WebCore"] {
        names.extend(names_under(&sibling(below)));
    }

    let mut failures = Vec::new();
    for file in native_files() {
        let text = fs::read_to_string(native.join(&file)).unwrap();
        // One entry per open #if: whether that branch is compiled only on ports or with features this one lacks.
        let mut not_compiled: Vec<bool> = Vec::new();
        for line in text.lines() {
            let trimmed = line.trim_start();
            let Some(rest) = trimmed.strip_prefix('#').map(str::trim_start) else { continue };
            let is_off = |condition: &str| {
                NOT_COMPILED.iter().any(|marker| condition.contains(marker) && !condition.contains(&format!("!{marker}")))
            };
            if rest.starts_with("if") {
                not_compiled.push(is_off(rest));
                continue;
            }
            if let Some(condition) = rest.strip_prefix("elif") {
                if let Some(top) = not_compiled.last_mut() {
                    *top = is_off(condition);
                }
                continue;
            }
            if rest.starts_with("else") {
                if let Some(top) = not_compiled.last_mut() {
                    *top = false;
                }
                continue;
            }
            if rest.starts_with("endif") {
                not_compiled.pop();
                continue;
            }
            if not_compiled.iter().any(|&off| off) {
                continue;
            }
            let Some(spec) = rest.strip_prefix("include").or_else(|| rest.strip_prefix("import")) else { continue };
            let spec = spec.trim();
            let (quoted, name) = match spec.chars().next() {
                Some('"') => (true, spec[1..].split('"').next().unwrap()),
                Some('<') => (false, spec[1..].split('>').next().unwrap()),
                _ => continue,
            };
            let ok = if quoted {
                names.contains(name.rsplit('/').next().unwrap())
            } else if let Some(header) = name.strip_prefix("WebCore/") {
                names.contains(header.rsplit('/').next().unwrap())
            } else if name.starts_with("pal/") {
                wtf_native.join("Source/WebCore/PAL").join(name).is_file()
            } else if name.starts_with("wtf/") {
                wtf_native.join("Source/WTF").join(name).is_file()
            } else {
                // Standard and C library headers (no directory, or a plain system header) and ICU's.
                !name.contains('/') || name.starts_with("sys/") || name.starts_with("unicode/")
            };
            if !ok {
                failures.push(format!("{file}: #include {spec}"));
            }
        }
    }
    assert!(failures.is_empty(), "includes outside resload and the crates below it:\n{}", failures.join("\n"));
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
