//! The crate's boundary: what its native sources may contain and include. gfxtypes sits on margen-wtf alone, so
//! every engine header its code includes must be one of its own or one of margen-wtf's; nothing from the
//! rasteriser (Skia), fonts, images, the DOM or anything else above it.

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
fn only_platform_value_code_lives_here() {
    let files = native_files();
    assert!(files.len() > 150, "the crate holds the value types: {} files", files.len());
    for file in &files {
        assert!(file.starts_with("Source/WebCore/platform/"), "{file} is not WebCore platform code");
        assert!(!file.contains("/skia/") && !file.contains("ThirdParty"), "{file}");
        let name = file.rsplit('/').next().unwrap();
        // The paint vocabulary (graphics contexts, images, gradients, display lists, filter effects) and fonts belong to
        // the crates above. Paths are values here: their geometry needs no rasteriser, and the platform path a paint
        // backend makes is installed through PathBackend.h. The filter operation list is the platform form of a CSS
        // `filter` value; the filter effects that draw it are paintlist's.
        // The values those are made from are here: a gradient's colour stops, and the parameters, geometry and input
        // list of a filter effect, which the SVG filter elements parse and keep without the effects.
        let values = ["GradientColorStop.", "GradientColorStops.", "FilterEffectValues.h", "FilterEffectGeometry.h", "FilterEffectVector.h"];
        for upper in ["GraphicsContext", "NativeImage", "Font", "Gradient", "DisplayList", "Image.", "FE", "FilterEffect", "PaintBackend"] {
            assert!(!name.starts_with(upper) || values.iter().any(|v| name.starts_with(v)), "{file} belongs to a paint crate");
        }
        assert!(!name.starts_with("ImageBuffer") || name == "ImageBufferFormat.h", "{file} belongs to a paint crate");
        assert!(!name.starts_with("Path") || ["PathSegment", "PathElement", "Path.", "PathImpl", "PathStream", "PathTraversalState", "PathBackend"].iter().any(|p| name.starts_with(p)), "{file}");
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

/// Conditions that hold only on Apple ports (CoreGraphics, CoreFoundation, Cocoa), which this port never compiles:
/// includes inside such a block are not part of this crate's closure.
const APPLE_ONLY: [&str; 6] =
    ["USE(CG)", "USE(CF)", "PLATFORM(COCOA)", "PLATFORM(IOS_FAMILY)", "PLATFORM(MAC)", "OS(DARWIN)"];

#[test]
fn includes_resolve_to_this_crate_or_margen_wtf() {
    let native = crate_dir().join("native");
    let wtf_native = sibling("margen-wtf/native");
    let mut own_names = BTreeSet::new();
    for file in native_files() {
        own_names.insert(file.rsplit('/').next().unwrap().to_string());
    }
    let mut wtf_files = Vec::new();
    files_under(&wtf_native.join("Source/WebCore"), &mut wtf_files);
    let wtf_webcore: BTreeSet<String> =
        wtf_files.iter().map(|f| f.file_name().unwrap().to_string_lossy().into_owned()).collect();

    let mut failures = Vec::new();
    for file in native_files() {
        let text = fs::read_to_string(native.join(&file)).unwrap();
        // One entry per open #if: whether that branch is compiled only on Apple ports.
        let mut apple_only: Vec<bool> = Vec::new();
        for line in text.lines() {
            let trimmed = line.trim_start();
            let Some(rest) = trimmed.strip_prefix('#').map(str::trim_start) else { continue };
            let is_apple = |condition: &str| {
                APPLE_ONLY.iter().any(|marker| condition.contains(marker) && !condition.contains(&format!("!{marker}")))
            };
            if rest.starts_with("if") {
                apple_only.push(is_apple(rest));
                continue;
            }
            if let Some(condition) = rest.strip_prefix("elif") {
                if let Some(top) = apple_only.last_mut() {
                    *top = is_apple(condition);
                }
                continue;
            }
            if rest.starts_with("else") {
                if let Some(top) = apple_only.last_mut() {
                    *top = false;
                }
                continue;
            }
            if rest.starts_with("endif") {
                apple_only.pop();
                continue;
            }
            if apple_only.iter().any(|&apple| apple) {
                continue;
            }
            let Some(spec) = rest.strip_prefix("include").or_else(|| rest.strip_prefix("import")) else { continue };
            let spec = spec.trim();
            let (quoted, name) = match spec.chars().next() {
                Some('"') => (true, spec[1..].split('"').next().unwrap()),
                Some('<') => (false, spec[1..].split('>').next().unwrap()),
                _ => continue,
            };
            let lowered = name.to_ascii_lowercase();
            let file_name = name.rsplit('/').next().unwrap();
            let skia_style =
                file_name.starts_with("Sk") && file_name.chars().nth(2).is_some_and(|c| c.is_ascii_uppercase());
            if lowered.contains("skia") || skia_style {
                failures.push(format!("{file}: Skia include {name}"));
                continue;
            }
            let ok = if quoted {
                own_names.contains(name) || wtf_webcore.contains(name)
            } else if let Some(header) = name.strip_prefix("WebCore/") {
                own_names.contains(header) || wtf_webcore.contains(header)
            } else if name.starts_with("wtf/") {
                wtf_native.join("Source/WTF").join(name).is_file()
            } else {
                // Standard and C library headers: no directory, or a plain system header.
                !name.contains('/') || name.starts_with("sys/")
            };
            if !ok {
                failures.push(format!("{file}: #include {spec}"));
            }
        }
    }
    assert!(failures.is_empty(), "includes outside gfxtypes and margen-wtf:\n{}", failures.join("\n"));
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
