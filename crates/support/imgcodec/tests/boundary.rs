//! The crate's boundary: what its native sources may contain and include, and what its linked code may define.
//! imgcodec sits on resload (SharedBuffer), gfxtypes and margen-wtf, so every engine header its code includes must
//! be one of its own or one of theirs, and nothing from a paint backend (Skia), the drawable image layer
//! (NativeImage, BitmapImage), fonts, the DOM, style or rendering may be in it or linked into it.

use std::collections::BTreeSet;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;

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
fn only_image_decoding_code_lives_here() {
    let files = native_files();
    assert!(files.len() > 30, "the crate holds the decoders: {} files", files.len());
    for file in &files {
        assert!(
            file.starts_with("Source/WebCore/platform/image-decoders/") || file.starts_with("Source/WebCore/platform/graphics/"),
            "{file} is not image decoding code"
        );
        assert!(!file.contains("/skia/") && !file.contains("/cairo/"), "{file} is a paint backend's");
        let name = file.rsplit('/').next().unwrap();
        // Turning decoded pixels into a drawable image, and drawing it, belong to the paint crates.
        for upper in ["NativeImage", "BitmapImage", "ImageSource", "ImageFrame", "GraphicsContext", "ImageBuffer", "PaintBackend", "Image."] {
            assert!(!name.starts_with(upper), "{file} belongs to a paint crate");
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

/// Conditions that hold only on ports or with features this build never compiles: Apple's (CoreGraphics,
/// CoreFoundation, Cocoa, spatial photos), Cairo, and the AVIF and JPEG XL decoders (USE_AVIF and USE_JPEGXL are off
/// in the build configuration, and the build image has neither library). Includes inside such a block are not part of
/// the closure.
const NOT_COMPILED: [&str; 11] = [
    "USE(CG)",
    "USE(CF)",
    "USE(CAIRO)",
    "USE(AVIF)",
    "USE(JPEGXL)",
    "PLATFORM(COCOA)",
    "PLATFORM(IOS_FAMILY)",
    "PLATFORM(MAC)",
    "OS(DARWIN)",
    "HAVE(AVASSETREADER)",
    "ENABLE(SPATIAL_IMAGE_DETECTION)",
];

/// The file names under `dir` (recursively).
fn names_under(dir: &Path) -> BTreeSet<String> {
    let mut files = Vec::new();
    if dir.is_dir() {
        files_under(dir, &mut files);
    }
    files.iter().map(|f| f.file_name().unwrap().to_string_lossy().into_owned()).collect()
}

/// Whether a file or symbol name is Skia's: a "Sk" or "Gr" type name (SkImage, GrDirectContext), sk_sp, skgpu, or
/// anything named after Skia itself.
fn names_the_rasteriser(text: &str) -> bool {
    if text.to_ascii_lowercase().contains("skia") || text.contains("sk_sp<") || text.contains("skgpu") {
        return true;
    }
    let bytes = text.as_bytes();
    (0..bytes.len().saturating_sub(2)).any(|i| {
        let starts_word = i == 0 || !(bytes[i - 1].is_ascii_alphanumeric() || bytes[i - 1] == b'_');
        starts_word && (&bytes[i..i + 2] == b"Sk" || &bytes[i..i + 2] == b"Gr") && bytes[i + 2].is_ascii_uppercase()
    })
}

#[test]
fn includes_resolve_to_this_crate_or_the_crates_below() {
    let native = crate_dir().join("native");
    let wtf_native = sibling("margen-wtf/native");
    // Quoted includes resolve through every directory of the crate and of the crates below (margen-build): resload
    // and what it sits on (webdata, gfxtypes, margen-wtf).
    let mut names = names_under(&native.join("Source/WebCore"));
    for below in [
        "resload/native/Source/WebCore",
        "webdata/native/Source/WebCore",
        "webdata/native/generated",
        "gfxtypes/native/Source/WebCore",
        "margen-wtf/native/Source/WebCore",
    ] {
        names.extend(names_under(&sibling(below)));
    }

    let mut failures = Vec::new();
    for file in native_files() {
        let text = fs::read_to_string(native.join(&file)).unwrap();
        // One entry per open #if: whether that branch is compiled only on ports or with features this build lacks.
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
            if names_the_rasteriser(name) {
                failures.push(format!("{file}: Skia include {name}"));
                continue;
            }
            let ok = if quoted {
                // The WebP decoder includes libwebp's headers with quotes ("webp/decode.h").
                names.contains(name.rsplit('/').next().unwrap()) || name.starts_with("webp/")
            } else if let Some(header) = name.strip_prefix("WebCore/") {
                names.contains(header.rsplit('/').next().unwrap())
            } else if name.starts_with("wtf/") {
                wtf_native.join("Source/WTF").join(name).is_file()
            } else {
                // Standard and C library headers (no directory, or a plain system header), and the codec libraries'
                // own headers (png.h, jpeglib.h, lcms2.h have no directory).
                !name.contains('/') || name.starts_with("sys/")
            };
            if !ok {
                failures.push(format!("{file}: #include {spec}"));
            }
        }
    }
    assert!(failures.is_empty(), "includes outside imgcodec and the crates below it:\n{}", failures.join("\n"));
}

/// Engine classes that must not be linked into a decoder-only program: the drawable image layer, drawing, fonts,
/// the DOM, the page, style and rendering. A name matches `WebCore::<name>` when the next character does not
/// continue a lowercase word, so `Render` finds `RenderBox` but not the value type `RenderingMode` (names ending in
/// `::` match any member).
const UPPER_CLASSES: [&str; 14] = [
    "NativeImage",
    "BitmapImage",
    "GraphicsContext",
    "ImageBuffer",
    "PaintBackend",
    "Image::",
    "Font",
    "Document",
    "Node",
    "Element",
    "Page",
    "LocalFrame",
    "Style::",
    "Render",
];

fn names_upper_class(symbol: &str) -> bool {
    UPPER_CLASSES.iter().any(|upper| {
        let needle = format!("WebCore::{upper}");
        symbol.match_indices(&needle).any(|(at, _)| {
            upper.ends_with("::") || symbol[at + needle.len()..].chars().next().map_or(true, |next| !next.is_ascii_lowercase())
        })
    })
}

/// Decodes one sample of each format, so the test program links everything a program that decodes images links.
fn decode_every_format() {
    for name in ["rgba-2x2.png", "baseline-16x8.jpg", "animated-3.gif", "animated-3.webp", "rgba32-2x2.bmp", "two-sizes.ico"] {
        let bytes = fs::read(crate_dir().join("tests/data").join(name)).unwrap();
        let mut decoder = imgcodec::Decoder::new(&bytes).unwrap_or_else(|| panic!("{name}: no decoder"));
        assert!(decoder.decode_frame(0).is_some(), "{name}: the first frame decodes");
    }
}

#[test]
fn the_linked_test_program_holds_no_paint_backend_or_upper_layer_code() {
    // This test program links the crate's static library and everything decoding needs. Listing its defined symbols
    // shows what decoding really pulls in, beyond what the includes say.
    decode_every_format();
    let program = std::env::current_exe().unwrap();
    let output = Command::new("nm")
        .args(["--demangle", "--defined-only"])
        .arg(&program)
        .output()
        .unwrap_or_else(|e| panic!("running nm (binutils) on {}: {e}", program.display()));
    assert!(output.status.success(), "nm failed: {}", String::from_utf8_lossy(&output.stderr));
    let symbols = String::from_utf8_lossy(&output.stdout);

    // The decoders are really there (so an empty listing cannot pass).
    assert!(symbols.contains("WebCore::ScalableImageDecoder::create"), "the decoders are linked");
    assert!(symbols.contains("WebCore::PNGImageDecoder"), "the PNG decoder is linked");

    let mut offenders: Vec<&str> = symbols
        .lines()
        .filter_map(|line| line.splitn(3, ' ').nth(2))
        .filter(|name| names_the_rasteriser(name) || names_upper_class(name))
        .collect();
    offenders.sort_unstable();
    offenders.dedup();
    assert!(offenders.is_empty(), "symbols from outside the decoders' layers:\n{}", offenders.join("\n"));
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
