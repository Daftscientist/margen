//! The crate's native code: every file is recorded once (PROVENANCE.tsv, sources.txt, forwarding.tsv), its includes
//! stay inside the crate and the crates below it (no GPU, compositing, DOM, style, rendering or page header), and a
//! program that draws with the Skia backend links the backend but no GPU, compositing or upper-layer code.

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

/// The engine files of a crate, relative to its native/ (the per-crate records excluded).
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

fn header_names(crate_dir: &Path) -> BTreeSet<String> {
    native_files(crate_dir).into_iter().filter(|f| f.ends_with(".h")).map(|f| f.rsplit('/').next().unwrap().to_string()).collect()
}

/// Conditions whose code this build does not compile: other ports (Apple's, Windows, the Cairo port, Core Image and
/// Accelerate), and the GPU and compositing code of the `MARGEN_GPU` configuration, which the crates' configuration
/// never defines.
fn not_compiled(condition: &str) -> bool {
    const OTHER: [&str; 15] = [
        "USE(CG)",
        "USE(CAIRO)",
        "USE(CORE_TEXT)",
        "USE(CORE_IMAGE)",
        "USE(ACCELERATE)",
        "USE(APPKIT)",
        "USE(MARGEN_GPU)",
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
    for below in ["margen-wtf", "gfxtypes", "webdata", "webnames", "resload", "paintlist", "fontcore", "fontvalues", "textshape", "imgcodec"] {
        allowed.extend(header_names(&sibling(below)));
    }
    let mut problems = Vec::new();
    for file in native_files(&crate_dir()).into_iter().chain(["../shim/pixpaint_ffi.cpp".to_string()]) {
        if !(file.ends_with(".h") || file.ends_with(".cpp")) {
            continue;
        }
        let text = fs::read_to_string(crate_dir().join("native").join(&file)).unwrap();
        // For each open #if: whether the code under it is not compiled here.
        let mut skipped: Vec<bool> = Vec::new();
        for line in text.lines() {
            let line = line.trim_start();
            if let Some(condition) = line.strip_prefix("#if") {
                skipped.push(not_compiled(condition));
                continue;
            }
            if let Some(condition) = line.strip_prefix("#elif") {
                if let Some(top) = skipped.last_mut() {
                    *top = not_compiled(condition);
                }
                continue;
            }
            if line.starts_with("#else") {
                if let Some(top) = skipped.last_mut() {
                    *top = false;
                }
                continue;
            }
            if line.starts_with("#endif") {
                skipped.pop();
                continue;
            }
            if skipped.iter().any(|&s| s) {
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
                // Skia is this crate's library, but not its GPU backend. The one exception is the declaration of
                // GrContextThreadSafeProxy, which raster signatures name (SkiaGPUTypes.h); nothing constructs one.
                let gpu = name.starts_with("skia/gpu/") || name.starts_with("skia/private/chromium/") || name.starts_with("epoxy/") || name.starts_with("GLES");
                if gpu && !(file.ends_with("skia/SkiaGPUTypes.h") && name == "skia/gpu/ganesh/GrContextThreadSafeProxy.h") {
                    problems.push(format!("{file}: {name} (GPU)"));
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

/// The qualified name a symbol defines, without its parameters: `WebCore::PathSkia::addPath` for
/// `WebCore::PathSkia::addPath(WebCore::PathSkia const&)`, `WebCore::NativeImage` for `vtable for WebCore::NativeImage`.
fn defined_name(symbol: &str) -> &str {
    let mut name = symbol;
    for prefix in ["construction vtable for ", "vtable for ", "VTT for ", "typeinfo name for ", "typeinfo for ", "guard variable for "] {
        if let Some(rest) = name.strip_prefix(prefix) {
            name = rest;
        }
    }
    name.split('(').next().unwrap_or(name)
}

/// Code a CPU raster backend must not link: the GPU backend (Skia's Ganesh contexts, GL, the GPU image buffers and
/// atlases), compositing (layers and the painting engine that records tiles for them), and the layers above paint:
/// the bitmap image and the decoders (a drawing program brings its own images), the DOM, the page, style and
/// rendering. A name matches when the next character does not continue a lowercase word, so `Render` finds
/// `RenderBox` but not the value type `RenderingMode`; names ending in `::` match members of that class only.
const FORBIDDEN: [&str; 21] = [
    "GrDirectContext::",
    "skgpu::ganesh::",
    "WebCore::GLContext",
    "WebCore::PlatformDisplay",
    "WebCore::ImageBufferSkiaAcceleratedBackend",
    "WebCore::SkiaGPUAtlas",
    "WebCore::SkiaPaintingEngine",
    "WebCore::SkiaReplayCanvas",
    "WebCore::SkiaRecordingResult",
    "WebCore::SkiaCompositingLayer",
    "WebCore::GraphicsLayer",
    "WebCore::TextureMapper",
    "WebCore::BitmapImage",
    "WebCore::ImageDecoder",
    "WebCore::Document::",
    "WebCore::Node::",
    "WebCore::Element::",
    "WebCore::Page::",
    "WebCore::LocalFrame",
    "WebCore::Style::",
    "WebCore::Render",
];

fn forbidden(symbol: &str) -> bool {
    let symbol = defined_name(symbol);
    FORBIDDEN.iter().any(|name| {
        symbol.match_indices(name).any(|(at, _)| {
            // At the start of the name or after a `::` or a template bracket, and not the first part of a longer
            // lowercase word.
            let starts = at == 0 || symbol[..at].ends_with("::") || symbol[..at].ends_with('<') || symbol[..at].ends_with(' ');
            let ends = name.ends_with("::") || symbol[at + name.len()..].chars().next().map_or(true, |next| !next.is_ascii_lowercase());
            starts && ends
        })
    })
}

/// Draws with every kind of item the Rust API makes, so the test program links what a drawing program links.
fn draw() {
    use gfxtypes::{Point, Rect};
    use paintlist::{Gradient, GraphicsContext, Path, Recorder, Spread};
    let mut recorder = Recorder::new(20.0, 20.0);
    recorder.save();
    recorder.set_fill_color([1, 2, 3, 255]);
    recorder.fill_rect(Rect::new(0.0, 0.0, 5.0, 5.0));
    let mut path = Path::new();
    path.move_to(Point::new(0.0, 0.0)).quad_to(Point::new(5.0, 0.0), Point::new(5.0, 5.0)).close();
    recorder.fill_path(&path);
    recorder.set_stroke_color([4, 5, 6, 255]);
    recorder.stroke_path(&path);
    recorder.clip_path(&path, true);
    let mut gradient = Gradient::linear(Point::new(0.0, 0.0), Point::new(5.0, 0.0), Spread::Pad);
    gradient.add_stop(0.0, [0, 0, 0, 255]).add_stop(1.0, [255, 255, 255, 255]);
    recorder.fill_rect_with_gradient(Rect::new(0.0, 0.0, 5.0, 5.0), &gradient);
    let image = pixpaint::image_from_bgra(1, 1, &[0, 0, 0, 255], false).unwrap();
    recorder.draw_image(&image, Rect::new(0.0, 0.0, 2.0, 2.0), Rect::new(0.0, 0.0, 1.0, 1.0));
    recorder.restore();
    let list = recorder.take();
    let mut surface = pixpaint::Surface::new(20, 20).unwrap();
    list.replay(&mut surface);
    assert_eq!(surface.pixel(1, 1)[3], 255);
}

#[test]
fn the_linked_test_program_holds_no_gpu_compositing_or_upper_layer_code() {
    draw();
    let program = std::env::current_exe().unwrap();
    let output = Command::new("nm")
        .args(["--demangle", "--defined-only"])
        .arg(&program)
        .output()
        .unwrap_or_else(|e| panic!("running nm (binutils) on {}: {e}", program.display()));
    assert!(output.status.success(), "nm failed: {}", String::from_utf8_lossy(&output.stderr));
    let symbols = String::from_utf8_lossy(&output.stdout);

    // The backend is really there (so an empty listing cannot pass).
    assert!(symbols.contains("WebCore::GraphicsContextSkia::"), "the Skia graphics context is linked");
    assert!(symbols.contains("WebCore::SkiaPaintBackend::"), "the Skia paint backend is linked");
    assert!(symbols.contains("WebCore::PathSkia::"), "Skia paths are linked");

    let mut offenders: Vec<&str> = symbols.lines().filter_map(|line| line.splitn(3, ' ').nth(2)).filter(|name| forbidden(name)).collect();
    offenders.sort_unstable();
    offenders.dedup();
    assert!(offenders.is_empty(), "GPU, compositing or upper-layer code in a raster program:\n{}", offenders.join("\n"));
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
