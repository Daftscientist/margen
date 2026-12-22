//! The painters' boundary, checked on the source text of the crates.
//!
//! The painters are the layer above the render tree, layout and the drawing vocabulary: they may use them, and none
//! of them may use the painters. Their C++ is not compiled by this crate's own build yet (they are the paint half of
//! the renderer classes, which `rendertree` owns but does not compile in its own build yet), so nothing else would
//! notice a wrong-direction include until the whole engine is linked. These tests notice it at once:
//!
//! - every file of the crate is recorded once (`native/PROVENANCE.tsv`, `native/sources.txt`, `native/forwarding.tsv`);
//! - no other crate includes one of the painters' headers or names their namespace;
//! - the painters include only their own headers, headers of the crates they will depend on, and the headers listed
//!   in `unclaimed-headers.tsv`, which are still in `webkit/`: a crate below the painters has yet to take them, or
//!   they are painter code that a render tree file still includes and that therefore cannot move here yet;
//! - the painters include no rasteriser: they draw through `paintlist`'s graphics context, never into Skia;
//! - the reference pages that the engine test paints are the pages of the first painter, `boxpaint`, unchanged.

use std::collections::{BTreeMap, BTreeSet};
use std::fs;
use std::path::{Path, PathBuf};

/// The crates the painters may include headers of: what is below them in the layer table of docs/ARCHITECTURE.md and
/// what painting is made of. `boxlayout` is among them, because text and inline boxes are painted from the lines
/// layout made. The rasterisers are not (`margen-skia`, `pixpaint`): the painters draw into `paintlist`'s abstract
/// graphics context. Neither is the style composer, `docshot` or the hosts.
const BELOW: [&str; 19] = [
    "margen-wtf",
    "gfxtypes",
    "webdata",
    "webnames",
    "resload",
    "paintlist",
    "textshape",
    "fontcore",
    "fontvalues",
    "imgcodec",
    "cssparse",
    "htmlparse",
    "domtree",
    "markdom",
    "svgdom",
    "cssstyle",
    "animtimeline",
    "rendertree",
    "boxlayout",
];

/// Preprocessor terms that are never true in Margen's build: other ports and features that were removed. An include
/// inside a block that only such a term can open is not part of the painters' closure (`never_true`).
const NEVER_BUILT: [&str; 8] = [
    "PLATFORM(COCOA)",
    "PLATFORM(IOS_FAMILY)",
    "PLATFORM(MAC)",
    "USE(CG)",
    "ENABLE(CONTENT_CHANGE_OBSERVER)",
    "ENABLE(MATHML)",
    "ENABLE(MULTI_REPRESENTATION_HEIC)",
    "ENABLE(WRITING_TOOLS)",
];

/// Where the painters' code is, under native/: the paint halves of the renderer families and the recording entry
/// (paint/), the painters and paint helpers that keep WebKit's place next to the renderers (rendering/), and the
/// painter of a block's lines, which keeps its place next to line layout (layout/integration/inline/).
const PAINTERS: [&str; 3] =
    ["Source/WebCore/paint/", "Source/WebCore/rendering/", "Source/WebCore/layout/integration/inline/"];

/// The crate's test on the whole engine. It is a program of its own, built by the engine job, and not one of the
/// painters' translation units; it may include any header of the engine, as a test of the whole may.
const ENGINE_TEST: &str = "Source/Margen/paintcompose_plumbing.cpp";

/// Whether a file of the crate (relative to native/) is painter code.
fn is_painter(file: &str) -> bool {
    PAINTERS.iter().any(|prefix| file.starts_with(prefix))
}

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

fn file_name(path: &Path) -> String {
    path.file_name().unwrap().to_string_lossy().into_owned()
}

/// The engine files of this crate, relative to native/ (the per-crate records excluded).
fn native_files() -> Vec<String> {
    let native = crate_dir().join("native");
    let mut files = Vec::new();
    files_under(&native, &mut files);
    let mut out: Vec<String> =
        files.iter().map(|f| f.strip_prefix(&native).unwrap().to_string_lossy().replace('\\', "/")).collect();
    out.retain(|f| !matches!(f.as_str(), "sources.txt" | "forwarding.tsv" | "PROVENANCE.tsv"));
    out.sort();
    out
}

/// Every crate of the workspace that holds engine code, by name, with its directory. Crates live in crates/,
/// crates/support/ and crates/internal/.
fn native_crates() -> BTreeMap<String, PathBuf> {
    let mut root = crate_dir();
    while root.file_name().is_some_and(|name| name != "crates") {
        root.pop();
    }
    let mut crates = BTreeMap::new();
    for group in ["", "support", "internal"] {
        let Ok(entries) = fs::read_dir(root.join(group)) else { continue };
        for entry in entries {
            let dir = entry.unwrap().path();
            if dir.join("native").is_dir() {
                crates.insert(file_name(&dir), dir);
            }
        }
    }
    assert!(crates.contains_key("paintcompose") && crates.contains_key("paintlist"), "found {:?}", crates.keys());
    crates
}

/// The C++ files of a crate that its own code is written in: native/ and the Rust-C++ bridge in shim/.
fn cpp_files(crate_dir: &Path) -> Vec<PathBuf> {
    let mut files = Vec::new();
    files_under(&crate_dir.join("native"), &mut files);
    files_under(&crate_dir.join("shim"), &mut files);
    files.retain(|f| f.extension().is_some_and(|e| e == "h" || e == "cpp" || e == "mm"));
    files.sort();
    files
}

/// The lines of a C++ file with comments blanked out, so that prose about another layer is not taken for a use of it.
fn code_lines(text: &str) -> Vec<String> {
    let mut in_block = false;
    let mut lines = Vec::new();
    for line in text.lines() {
        let mut code = String::new();
        let mut rest = line;
        loop {
            if in_block {
                match rest.find("*/") {
                    Some(end) => {
                        rest = &rest[end + 2..];
                        in_block = false;
                    }
                    None => break,
                }
            } else {
                let block = rest.find("/*");
                let line_comment = rest.find("//");
                match (block, line_comment) {
                    (Some(b), l) if l.is_none_or(|l| b < l) => {
                        code.push_str(&rest[..b]);
                        rest = &rest[b + 2..];
                        in_block = true;
                    }
                    (_, Some(l)) => {
                        code.push_str(&rest[..l]);
                        break;
                    }
                    _ => {
                        code.push_str(rest);
                        break;
                    }
                }
            }
        }
        lines.push(code);
    }
    lines
}

/// An `#include` of a file: the name between the quotes or angle brackets, and whether it was quoted.
struct Include {
    name: String,
    quoted: bool,
}

/// The operands of a preprocessor condition at its top level, split at `separator` (`&&` or `||`). An operator inside
/// parentheses belongs to a sub-expression and does not split.
fn top_level_operands<'a>(condition: &'a str, separator: &str) -> Vec<&'a str> {
    let mut operands = Vec::new();
    let mut depth = 0usize;
    let mut start = 0;
    for (at, character) in condition.char_indices() {
        match character {
            '(' => depth += 1,
            ')' => depth = depth.saturating_sub(1),
            _ if depth == 0 && at >= start && condition[at..].starts_with(separator) => {
                operands.push(condition[start..at].trim());
                start = at + separator.len();
            }
            _ => {}
        }
    }
    operands.push(condition[start..].trim());
    operands
}

/// Whether the condition of an `#if` or `#elif` can never be true in Margen's build.
///
/// Only two shapes count: one `NEVER_BUILT` term on its own, and an `&&` chain in which one operand is exactly such a
/// term. Every other condition is taken as live, so that its includes are checked: an `||` (the other side may be
/// true), a negated term, and a term buried in parentheses. Erring that way can only report an include that is in
/// fact dead; it can never hide one that is compiled.
fn never_true(condition: &str) -> bool {
    if top_level_operands(condition, "||").len() > 1 {
        return false;
    }
    top_level_operands(condition, "&&").iter().any(|operand| NEVER_BUILT.contains(operand))
}

/// The includes of a C++ file that Margen's build can reach: those inside a block that `never_true` rules out are
/// left out.
fn includes(text: &str) -> Vec<Include> {
    // One entry per open #if: whether the branch being read is never compiled.
    let mut dead: Vec<bool> = Vec::new();
    let mut out = Vec::new();
    for line in code_lines(text) {
        let Some(rest) = line.trim_start().strip_prefix('#').map(str::trim_start) else { continue };
        if rest.starts_with("ifdef") || rest.starts_with("ifndef") {
            dead.push(false);
        } else if let Some(condition) = rest.strip_prefix("if") {
            dead.push(never_true(condition));
        } else if let Some(condition) = rest.strip_prefix("elif") {
            if let Some(top) = dead.last_mut() {
                *top = never_true(condition);
            }
        } else if rest.starts_with("else") {
            if let Some(top) = dead.last_mut() {
                *top = false;
            }
        } else if rest.starts_with("endif") {
            dead.pop();
        } else if let Some(spec) = rest.strip_prefix("include") {
            if dead.iter().any(|&d| d) {
                continue;
            }
            let spec = spec.trim();
            match spec.chars().next() {
                Some('"') => out.push(Include { name: spec[1..].split('"').next().unwrap().to_string(), quoted: true }),
                Some('<') => out.push(Include { name: spec[1..].split('>').next().unwrap().to_string(), quoted: false }),
                _ => {}
            }
        }
    }
    out
}

/// The header rows of unclaimed-headers.tsv: the first column of every line that is not a comment.
fn unclaimed_headers() -> BTreeSet<String> {
    let text = fs::read_to_string(crate_dir().join("unclaimed-headers.tsv")).unwrap();
    let mut rows = BTreeSet::new();
    for line in text.lines().filter(|l| !l.starts_with('#') && !l.trim().is_empty()) {
        let name = line.split('\t').next().unwrap().to_string();
        assert!(name.ends_with(".h") && !name.contains('/'), "unclaimed-headers.tsv: {name} is not a header file name");
        assert!(rows.insert(name.clone()), "unclaimed-headers.tsv lists {name} twice");
    }
    rows
}

#[test]
fn every_file_is_recorded_once() {
    let files: BTreeSet<String> = native_files().into_iter().collect();
    assert!(files.len() >= 102, "the crate holds the painters: {} files", files.len());
    for file in &files {
        assert!(is_painter(file) || file == ENGINE_TEST, "{file} is not painter code");
    }

    let provenance = fs::read_to_string(crate_dir().join("native/PROVENANCE.tsv")).unwrap();
    let mut rows = BTreeSet::new();
    for line in provenance.lines().skip(1) {
        let file = line.split('\t').next().unwrap().strip_prefix("native/").expect("rows start with native/");
        assert!(rows.insert(file.to_string()), "{file} has two PROVENANCE.tsv rows");
    }
    assert_eq!(rows, files, "PROVENANCE.tsv lists exactly the crate's files");

    // sources.txt names the crate's translation units. The engine build compiles them today; this crate's build script
    // will read the same list.
    let sources = fs::read_to_string(crate_dir().join("native/sources.txt")).unwrap();
    let units: Vec<&str> = sources.lines().filter(|l| !l.is_empty()).collect();
    let listed: BTreeSet<String> = units.iter().map(|l| l.strip_prefix("native/").unwrap().to_string()).collect();
    assert_eq!(units.len(), listed.len(), "sources.txt lists a translation unit twice");
    let cpp: BTreeSet<String> = files.iter().filter(|f| is_painter(f) && f.ends_with(".cpp")).cloned().collect();
    assert_eq!(listed, cpp, "sources.txt lists every .cpp file of the painters");

    let forwarding = fs::read_to_string(crate_dir().join("native/forwarding.tsv")).unwrap();
    let mut forwarded = BTreeSet::new();
    for line in forwarding.lines() {
        let (name, target) = line.split_once('\t').unwrap();
        assert!(name.starts_with("WebCore/"), "{line}");
        assert!(files.contains(target), "forwarding.tsv: {target} is not a file of this crate");
        forwarded.insert(target.to_string());
    }
    let headers: BTreeSet<String> = files.iter().filter(|f| f.ends_with(".h")).cloned().collect();
    assert_eq!(forwarded, headers, "forwarding.tsv names every header of the crate");
}

#[test]
fn no_other_crate_reaches_the_painters() {
    let own: BTreeSet<String> =
        native_files().iter().filter(|f| f.ends_with(".h")).map(|f| f.rsplit('/').next().unwrap().to_string()).collect();
    assert!(own.contains("BackgroundPainter.h") && own.contains("PageRecorder.h"));

    let mut failures = Vec::new();
    let mut scanned = 0;
    for (name, dir) in native_crates() {
        // Skia is third-party code with no WebCore in it.
        if name == "paintcompose" || name == "margen-skia" {
            continue;
        }
        for file in cpp_files(&dir) {
            let Ok(text) = fs::read_to_string(&file) else { continue };
            scanned += 1;
            // Cheap filter before the line-by-line scan: most files mention neither.
            if !text.contains("PaintCompose") && !own.iter().any(|header| text.contains(header.as_str())) {
                continue;
            }
            let shown = file.strip_prefix(&dir).unwrap().display().to_string();
            for include in includes(&text) {
                let header = include.name.rsplit('/').next().unwrap();
                if own.contains(header) {
                    failures.push(format!("{name}/{shown} includes the painters' {header}"));
                }
            }
            for (number, line) in code_lines(&text).iter().enumerate() {
                if line.contains("PaintCompose::") || line.contains("namespace PaintCompose") {
                    failures.push(format!("{name}/{shown}:{} names the painters: {}", number + 1, line.trim()));
                }
            }
        }
    }
    assert!(scanned > 3000, "scanned only {scanned} files: the crates were not found");
    assert!(failures.is_empty(), "a crate below the painters depends on them:\n{}", failures.join("\n"));
}

#[test]
fn the_painters_include_only_what_is_below_them() {
    let crates = native_crates();
    // Header file name -> the crates that hold a header of that name. Includes are resolved by file name, as the
    // crates' builds resolve them (every directory of a crate's native tree is on the include path).
    let mut holders: BTreeMap<String, BTreeSet<&str>> = BTreeMap::new();
    for (name, dir) in &crates {
        let mut files = Vec::new();
        files_under(&dir.join("native"), &mut files);
        for file in files.iter().filter(|f| f.extension().is_some_and(|e| e == "h")) {
            holders.entry(file_name(file)).or_default().insert(name.as_str());
        }
    }
    let wtf = crates["margen-wtf"].join("native/Source/WTF");
    let unclaimed = unclaimed_headers();

    let native = crate_dir().join("native");
    let mut failures = Vec::new();
    let mut waiting = BTreeSet::new();
    for file in native_files().into_iter().filter(|f| is_painter(f)) {
        let text = fs::read_to_string(native.join(&file)).unwrap();
        for include in includes(&text) {
            let name = include.name.as_str();
            if name.starts_with("wtf/") {
                if !wtf.join(name).is_file() {
                    failures.push(format!("{file}: <{name}> is not in margen-wtf"));
                }
                continue;
            }
            // Angle brackets without an engine prefix are the standard library and system libraries (ICU, GLib).
            if !include.quoted && !name.starts_with("WebCore/") && !name.starts_with("pal/") {
                continue;
            }
            let header = name.rsplit('/').next().unwrap();
            match holders.get(header) {
                Some(found) if found.contains("paintcompose") || found.iter().any(|c| BELOW.contains(c)) => {}
                Some(found) => failures.push(format!(
                    "{file}: {name} belongs to {}, which is not below the painters",
                    found.iter().copied().collect::<Vec<_>>().join(", ")
                )),
                None if unclaimed.contains(header) => {
                    waiting.insert(header.to_string());
                }
                None => failures.push(format!("{file}: {name} is in no crate and not in unclaimed-headers.tsv")),
            }
        }
    }
    assert!(failures.is_empty(), "the painters include what they may not:\n{}", failures.join("\n"));

    // A row whose header a crate has taken since, or that the painters no longer include, is stale. That is progress
    // made elsewhere, so it is reported, not failed: the crate that takes a renderer header does not own this list.
    let stale: Vec<&String> = unclaimed.difference(&waiting).collect();
    if !stale.is_empty() {
        println!("unclaimed-headers.tsv: {} row(s) can be deleted: {stale:?}", stale.len());
    }
    println!("the painters wait for {} header(s) that no crate owns yet", waiting.len());
}

/// An include that names a rasteriser: Skia's own headers, the engine's Skia backend, or Cairo. The painters draw
/// through `paintlist`'s `GraphicsContext`; which backend is behind it is not theirs to know.
fn names_a_rasteriser(include: &str) -> bool {
    let header = include.rsplit('/').next().unwrap();
    let lower = include.to_ascii_lowercase();
    lower.contains("skia")
        || lower.contains("cairo")
        || (header.starts_with("Sk") && header[2..].starts_with(|c: char| c.is_ascii_uppercase()))
}

#[test]
fn the_painters_include_no_rasteriser() {
    let native = crate_dir().join("native");
    let mut failures = Vec::new();
    let mut scanned = 0;
    for file in native_files().into_iter().filter(|f| is_painter(f)) {
        let text = fs::read_to_string(native.join(&file)).unwrap();
        scanned += 1;
        for include in includes(&text) {
            if names_a_rasteriser(&include.name) {
                failures.push(format!("{file} includes {}", include.name));
            }
        }
    }
    assert!(scanned >= 101, "scanned only {scanned} painter files");
    assert!(failures.is_empty(), "the painters reach a rasteriser:\n{}", failures.join("\n"));

    for name in ["skia/GraphicsContextSkia.h", "include/core/SkCanvas.h", "SkPaint.h", "cairo.h", "PlatformContextCairo.h"] {
        assert!(names_a_rasteriser(name), "{name} is a rasteriser's header");
    }
    for name in ["GraphicsContext.h", "Skew.h", "WebCore/DisplayList.h", "wtf/text/StringView.h"] {
        assert!(!names_a_rasteriser(name), "{name} is not a rasteriser's header");
    }
}

#[test]
fn comments_and_dead_branches_are_not_code() {
    let text = "#include \"A.h\" // #include \"B.h\"\n/* #include \"C.h\"\n#include \"D.h\" */ #include <WebCore/E.h>\n\
                #if PLATFORM(COCOA)\n#include \"F.h\"\n#else\n#include \"G.h\"\n#endif\n#if !PLATFORM(COCOA)\n#include <wtf/H.h>\n#endif\n";
    let names: Vec<String> = includes(text).into_iter().map(|i| i.name).collect();
    assert_eq!(names, ["A.h", "WebCore/E.h", "G.h", "wtf/H.h"]);
    let code = code_lines("a(); // PaintCompose::x\n/* PaintCompose::y */ b();");
    assert_eq!(code, ["a(); ", " b();"]);
}

#[test]
fn only_a_condition_that_cannot_be_true_hides_its_includes() {
    // Dead: the term alone, or an `&&` chain with the term as one operand.
    for condition in [" PLATFORM(COCOA)", " ENABLE(MATHML) && ENABLE(VIDEO)", " defined(X) && (A || B) && USE(CG)"] {
        assert!(never_true(condition), "{condition} is never true");
    }
    // Live: the other side of an `||` may hold, a negation is true here, and a term inside parentheses is not read.
    for condition in [
        " PLATFORM(COCOA) || ENABLE(VIDEO)",
        " ENABLE(VIDEO) || (PLATFORM(MAC) && USE(CG))",
        " !PLATFORM(COCOA)",
        " !(PLATFORM(COCOA) && ENABLE(VIDEO))",
        " ENABLE(VIDEO) && !(USE(CG) && PLATFORM(MAC))",
        " (PLATFORM(COCOA))",
        " ENABLE(VIDEO)",
    ] {
        assert!(!never_true(condition), "{condition} can be true");
    }

    // An include behind `dead || live` is checked; so is the `#else` of a dead branch and an `#ifdef`.
    let text = "#if PLATFORM(COCOA) || ENABLE(VIDEO)\n#include \"A.h\"\n#endif\n\
                #if PLATFORM(MAC) && ENABLE(VIDEO)\n#include \"B.h\"\n#elif ENABLE(VIDEO)\n#include \"C.h\"\n#endif\n\
                #ifdef PLATFORM\n#include \"D.h\"\n#endif\n\
                #if USE(CG)\n#if ENABLE(VIDEO)\n#include \"E.h\"\n#endif\n#else\n#include \"F.h\"\n#endif\n";
    let names: Vec<String> = includes(text).into_iter().map(|i| i.name).collect();
    assert_eq!(names, ["A.h", "C.h", "D.h", "F.h"]);
}

/// The engine test (`native/Source/Margen/paintcompose_plumbing.cpp`) paints the reference pages of the first
/// painter, `boxpaint`, with the painters and makes the checks that `examples/html-to-png/tests/pages.rs` makes on
/// `boxpaint`'s pictures. The engine job has no access to the example's files, so the test carries the pages in its
/// source. This keeps the two the same: a page changed in one place and not the other fails here.
#[test]
fn the_reference_pages_are_boxpaints() {
    let test = fs::read_to_string(crate_dir().join("native").join(ENGINE_TEST)).unwrap();
    let pages = crate_dir().join("../../examples/html-to-png/tests/pages");
    // The pages set in Ahem. `article` and `fonts` are set in a font that the engine job does not have.
    for name in ["text", "boxes", "floats", "stacking", "inline", "overflow"] {
        let start = format!("static const char* const {name}Page = R\"HTML(");
        let from = test.find(&start).unwrap_or_else(|| panic!("the engine test has no {name}Page")) + start.len();
        let length = test[from..].find(")HTML\";").expect("the page ends");
        let page = pages.join(format!("{name}.html"));
        let expected = fs::read_to_string(&page).unwrap_or_else(|error| panic!("{}: {error}", page.display()));
        assert!(test[from..from + length] == expected, "{name}Page in the engine test is not {}", page.display());
    }
}
