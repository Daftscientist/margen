//! The crate's native code: every file is recorded once (PROVENANCE.tsv, sources.txt, forwarding.tsv), its includes
//! stay inside the crate and the crates below it, and a program that records and replays display lists links no
//! rasteriser (Skia), font, image decoder or upper layer: the paint backend, the font backend and the decoders live
//! above it, and the font classes (fontcore, below it) are linked only by a program that draws text.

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

fn native_files(crate_dir: &Path) -> Vec<String> {
    let native = crate_dir.join("native");
    let mut files = Vec::new();
    files_under(&native, &mut files);
    let mut out: Vec<String> = files.iter().map(|f| f.strip_prefix(&native).unwrap().to_string_lossy().replace('\\', "/")).collect();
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

fn header_names(crate_dir: &Path) -> BTreeSet<String> {
    native_files(crate_dir).into_iter().filter(|f| f.ends_with(".h")).map(|f| f.rsplit('/').next().unwrap().to_string()).collect()
}

/// Conditions that hold only on other ports (Apple's, Windows, the Cairo port) or for features this build does not have.
fn only_other_port(condition: &str) -> bool {
    const OTHER: [&str; 12] = [
        "USE(CG)",
        "USE(CAIRO)",
        "USE(CORE_TEXT)",
        "USE(APPKIT)",
        "PLATFORM(COCOA)",
        "PLATFORM(MAC)",
        "PLATFORM(IOS",
        "PLATFORM(VISION)",
        "PLATFORM(WIN)",
        "HAVE(IOSURFACE)",
        "ENABLE(RE_DYNAMIC_CONTENT_SCALING)",
        "OS(DARWIN)",
    ];
    OTHER.iter().any(|p| condition.contains(p)) && !condition.contains('!') && !condition.contains("||")
}

#[test]
fn includes_stay_inside_the_crate_and_below_it() {
    let mut allowed = header_names(&crate_dir());
    for below in ["margen-wtf", "gfxtypes", "resload", "webdata", "fontcore", "fontvalues", "webnames"] {
        allowed.extend(header_names(&sibling(below)));
    }
    let mut problems = Vec::new();
    for file in native_files(&crate_dir()).into_iter().chain(["../shim/paintlist_ffi.cpp".to_string(), "../shim/text_ffi.cpp".to_string()]) {
        if !(file.ends_with(".h") || file.ends_with(".cpp")) {
            continue;
        }
        let text = fs::read_to_string(crate_dir().join("native").join(&file)).unwrap();
        // For each open #if: whether the code under it is skipped, and whether its condition was this port's
        // rasteriser alone (`USE(SKIA)`), whose #else is the other ports' code.
        let mut blocks: Vec<(bool, bool)> = Vec::new();
        for line in text.lines() {
            let line = line.trim_start();
            if let Some(condition) = line.strip_prefix("#if") {
                blocks.push((only_other_port(condition), condition.trim() == "USE(SKIA)"));
                continue;
            }
            if let Some(condition) = line.strip_prefix("#elif") {
                if let Some(top) = blocks.last_mut() {
                    *top = (only_other_port(condition), false);
                }
                continue;
            }
            if line.starts_with("#else") {
                if let Some(top) = blocks.last_mut() {
                    *top = (top.1, false);
                }
                continue;
            }
            if line.starts_with("#endif") {
                blocks.pop();
                continue;
            }
            if blocks.iter().any(|&(skipped, _)| skipped) {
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
            let engine = close == '"' || name.starts_with("WebCore/") || name.starts_with("wtf/") || name.starts_with("pal/");
            if !engine {
                let outside = ["skia/", "hb", "harfbuzz/", "fontconfig/", "freetype", "ft2build.h", "png.h", "jpeglib.h", "webp/", "cairo"];
                if outside.iter().any(|o| name.starts_with(o)) {
                    problems.push(format!("{file}: {name} (a rasteriser, font or image library)"));
                }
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

/// The qualified name a symbol defines, without its parameters: `WebCore::Path::addRect` for
/// `WebCore::Path::addRect(WebCore::FloatRect const&)`, `WebCore::NativeImage` for `vtable for WebCore::NativeImage`.
/// Parameter types are left out on purpose: the vocabulary's own functions may take an opaque pointer to a Skia type
/// that only a backend fills in (`GrDirectContext*`), which links no Skia code.
fn defined_name(symbol: &str) -> &str {
    let mut name = symbol;
    for prefix in ["construction vtable for ", "vtable for ", "VTT for ", "typeinfo name for ", "typeinfo for ", "guard variable for "] {
        if let Some(rest) = name.strip_prefix(prefix) {
            name = rest;
        }
    }
    name.split('(').next().unwrap_or(name)
}

/// Whether a defined name is Skia's: in a namespace or class named after Skia (`skia_private::`, `skgpu::`,
/// `GraphicsContextSkia::`), or a Skia type (`SkImage`, `GrDirectContext`, `sk_sp<...>`) or function (`sk_malloc`).
fn names_the_rasteriser(symbol: &str) -> bool {
    let name = defined_name(symbol);
    let components: Vec<&str> = name.split("::").map(|c| c.split('<').next().unwrap_or(c)).collect();
    components.iter().enumerate().any(|(index, component)| {
        let bytes = component.as_bytes();
        let skia_type = bytes.len() > 2 && (bytes.starts_with(b"Sk") || bytes.starts_with(b"Gr")) && bytes[2].is_ascii_uppercase();
        let skia_lower = ["skia", "skgpu", "sk_", "SkSL", "GrSL"].iter().any(|p| component.starts_with(p));
        // A namespace or class with Skia in its name (the last component is the function, which may be named for
        // Skia without being Skia's, like GraphicsContext::isSkiaContext).
        let skia_scope = index + 1 < components.len() && component.contains("Skia");
        skia_type || skia_lower || skia_scope
    })
}

/// Engine classes that a program that records and replays display lists must not link: the fonts (which only text
/// drawing, FontCascadePaint.cpp and shim/text_ffi.cpp, pulls in), the image decoders, the DOM, the page, style and
/// rendering. A name matches `WebCore::<name>` when the next character does not continue a
/// lowercase word, so `Render` finds `RenderBox` but not the value type `RenderingMode`; names ending in `::` match
/// members of that class only, so `Document::` does not match the value type `DocumentMarkerLineStyle`. `PaintFont`
/// and `FontSmoothingMode` are the vocabulary's own and are not listed. Only the defined name is checked, not the
/// parameter types.
const UPPER_CLASSES: [&str; 16] = [
    "Font::",
    "FontCascade",
    "FontCache",
    "FontPlatformData",
    "GlyphBuffer",
    "BitmapImage",
    "ImageDecoder",
    "ScalableImageDecoder",
    "Document::",
    "Node::",
    "Element::",
    "Page::",
    "LocalFrame",
    "Style::",
    "Render",
    "GraphicsLayer",
];

fn names_upper_class(symbol: &str) -> bool {
    let symbol = defined_name(symbol);
    UPPER_CLASSES.iter().any(|upper| {
        let needle = format!("WebCore::{upper}");
        symbol.match_indices(&needle).any(|(at, _)| {
            upper.ends_with("::") || symbol[at + needle.len()..].chars().next().map_or(true, |next| !next.is_ascii_lowercase())
        })
    })
}

/// Records a list with every kind of item the Rust API makes, and replays it, so the test program links what a
/// program that records and replays display lists links.
fn record_and_replay() {
    use gfxtypes::{Point, Rect};
    use paintlist::{Gradient, GraphicsContext, Image, Path, Recorder, Spread};
    paintlist::install_null_backend();
    let mut recorder = Recorder::new(20.0, 20.0);
    recorder.save();
    recorder.set_fill_color([1, 2, 3, 255]);
    recorder.fill_rect(Rect::new(0.0, 0.0, 5.0, 5.0));
    let mut path = Path::new();
    path.move_to(Point::new(0.0, 0.0)).quad_to(Point::new(5.0, 0.0), Point::new(5.0, 5.0)).close();
    recorder.fill_path(&path);
    let mut gradient = Gradient::linear(Point::new(0.0, 0.0), Point::new(5.0, 0.0), Spread::Pad);
    gradient.add_stop(0.0, [0, 0, 0, 255]).add_stop(1.0, [255, 255, 255, 255]);
    recorder.fill_rect_with_gradient(Rect::new(0.0, 0.0, 5.0, 5.0), &gradient);
    let image = Image::from_bgra(1, 1, &[0, 0, 0, 255], false).unwrap();
    recorder.draw_image(&image, Rect::new(0.0, 0.0, 1.0, 1.0), Rect::new(0.0, 0.0, 1.0, 1.0));
    recorder.restore();
    let list = recorder.take();
    let mut copy = Recorder::new(20.0, 20.0);
    list.replay(&mut copy);
    assert_eq!(copy.take().len(), list.len());
}

#[test]
fn the_linked_test_program_holds_no_rasteriser_font_decoder_or_upper_layer_code() {
    record_and_replay();
    let program = std::env::current_exe().unwrap();
    let output = Command::new("nm")
        .args(["--demangle", "--defined-only"])
        .arg(&program)
        .output()
        .unwrap_or_else(|e| panic!("running nm (binutils) on {}: {e}", program.display()));
    assert!(output.status.success(), "nm failed: {}", String::from_utf8_lossy(&output.stderr));
    let symbols = String::from_utf8_lossy(&output.stdout);

    // The vocabulary is really there (so an empty listing cannot pass).
    assert!(symbols.contains("WebCore::DisplayList::RecorderImpl::"), "the recorder is linked");
    assert!(symbols.contains("WebCore::GraphicsContext::"), "the graphics context is linked");
    assert!(symbols.contains("WebCore::NativeImage::"), "drawable images are linked");

    let mut offenders: Vec<&str> = symbols
        .lines()
        .filter_map(|line| line.splitn(3, ' ').nth(2))
        .filter(|name| names_the_rasteriser(name) || names_upper_class(name))
        .collect();
    offenders.sort_unstable();
    offenders.dedup();
    assert!(offenders.is_empty(), "symbols from outside the drawing vocabulary's layers:\n{}", offenders.join("\n"));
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
