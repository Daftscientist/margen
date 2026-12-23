//! The render tree's boundary, checked on the source text of the crates.
//!
//! The render tree sits on the DOM and computed style, and under the layout engine, the painters and the style
//! composer: it may use the crates below it, and no crate below it may use it. The crate's own build compiles all of its
//! C++ against the crates below it, so an include of a header from above fails there too; these tests name the header
//! and the crate that holds it, and also see what no compiler does:
//!
//! - every file of the crate is recorded once (`native/PROVENANCE.tsv`, `native/sources.txt`, `native/forwarding.tsv`);
//! - no crate below the render tree includes one of its headers;
//! - the render tree includes only its own headers, headers of the crates below it, and the headers recorded in
//!   `unclaimed-headers.tsv` (still in `webkit/`) and `upper-headers.tsv` (of the crates above). Both lists are empty
//!   since the crate builds on its own, and stay so.

use std::collections::{BTreeMap, BTreeSet};
use std::fs;
use std::path::{Path, PathBuf};

/// The crates the render tree may include headers of: everything below it in the layer table of
/// docs/ARCHITECTURE.md. Not the layout engine (`boxlayout`), the painters (`paintlist`, `pixpaint`, `textshape`'s
/// drawing, `margen-skia`), the style composer or anything else above it: the render tree reaches those only through
/// its stage contract.
const BELOW: [&str; 15] = [
    "margen-wtf",
    "gfxtypes",
    "webdata",
    "webnames",
    "resload",
    "fontvalues",
    "fontcore",
    "imgcodec",
    "cssparse",
    "htmlparse",
    "domtree",
    "markdom",
    "svgdom",
    "cssstyle",
    "animtimeline",
];

/// The crates above the render tree, which may include its headers: the style composer builds and updates renderers,
/// the layout engine is where the renderers' layout halves go, the painters hold their paint halves
/// (docs/DECISIONS.md, 2026-12-18, "the renderers are split by family"), and the accessibility tree is made from it.
const ABOVE: [&str; 4] = ["stylecompose", "boxlayout", "paintcompose", "axtree"];

/// Preprocessor terms that are never true in Margen's build: other ports, and features that are off in it
/// (PlatformEnable.h and cmakeconfig.h). An include inside a block that only such a term can open is not part of a
/// file's closure (`never_true`).
const NEVER_BUILT: [&str; 16] = [
    "PLATFORM(COCOA)",
    "PLATFORM(IOS_FAMILY)",
    "PLATFORM(MAC)",
    "PLATFORM(WIN)",
    "ENABLE(CONTENT_CHANGE_OBSERVER)",
    "ENABLE(IOS_GESTURE_EVENTS)",
    "ENABLE(IOS_TOUCH_EVENTS)",
    "ENABLE(MATHML)",
    "ENABLE(IMAGE_ANALYSIS)",
    "ENABLE(THREADED_ANIMATIONS)",
    "ENABLE(MULTI_REPRESENTATION_HEIC)",
    "ENABLE(SERVICE_CONTROLS)",
    "HAVE(RUBBER_BANDING)",
    "USE(QUICK_LOOK)",
    "USE(CF)",
    "USE(CG)",
];

/// Where the render tree's code is, under native/: the renderers, the tree builder, the renderer factory and the
/// stage contract in rendering/; the line and box iterators that the tree reads from a block's lines; and the scroll
/// model that WebKit keeps in platform/ and page/ (docs/ARCHITECTURE.md, scrolling): widgets, scroll views and
/// scrollable areas, scrollbars, scroll animation and snapping, and the fixed and sticky position constraints.
const TREE: [&str; 13] = [
    "Source/WebCore/rendering/",
    "Source/WebCore/layout/integration/inline/",
    "Source/WebCore/page/ScrollBehavior.",
    "Source/WebCore/platform/FixedContainerEdges.",
    "Source/WebCore/platform/HostWindow.",
    "Source/WebCore/platform/KeyboardScroll",
    "Source/WebCore/platform/RubberbandingState.",
    "Source/WebCore/platform/Scroll",
    "Source/WebCore/platform/SelectionGeometry.",
    "Source/WebCore/platform/UserInterfaceLayoutDirection.",
    "Source/WebCore/platform/WheelEventTestMonitor.",
    "Source/WebCore/platform/Widget.",
    "Source/WebCore/platform/generic/ScrollbarsControllerGeneric.",
];

/// The crates of the layer table in docs/ARCHITECTURE.md that hold no engine code yet. A row of
/// `unclaimed-headers.tsv` may name one of them as the crate that is to hold a header.
const PLANNED: [&str; 2] = ["paintcompose", "pagerun"];

/// The crate's test on the whole engine: three files of one program, built by the engine job, and not translation
/// units of the render tree. As a test of the whole engine, they may include any header of it.
const ENGINE_TEST: [&str; 3] =
    ["Source/Margen/g5_plumbing.cpp", "Source/Margen/g5_family_plumbing.cpp", "Source/Margen/g5_modern_plumbing.cpp"];

/// The pages that test reads, with WebKit's render tree dumps of them (copies of LayoutTests, see its README.md).
const ENGINE_TEST_DATA: &str = "Source/Margen/render-tree-dumps/";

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

fn is_tree_file(file: &str) -> bool {
    TREE.iter().any(|prefix| file.starts_with(prefix))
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
    assert!(crates.contains_key("rendertree") && crates.contains_key("svgdom"), "found {:?}", crates.keys());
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

/// A row of a header list.
struct HeaderRow {
    /// Where the header is under webkit/ (`unclaimed-headers.tsv` only).
    place: Option<String>,
    /// The crate that holds the header (`upper-headers.tsv`), or that is to hold it (`unclaimed-headers.tsv`).
    owner: String,
    /// Why the render tree still includes it, and what removes the include.
    reason: String,
}

/// The rows of a header list, by the header's file name. `unclaimed-headers.tsv` has the columns header, where it is,
/// owner, reason and the files that include it; `upper-headers.tsv` the same without where it is. The last column is
/// for readers and is not checked.
fn header_rows(list: &str) -> BTreeMap<String, HeaderRow> {
    let with_place = list == "unclaimed-headers.tsv";
    let text = fs::read_to_string(crate_dir().join(list)).unwrap();
    let mut rows = BTreeMap::new();
    for line in text.lines().filter(|l| !l.starts_with('#') && !l.trim().is_empty()) {
        let mut columns = line.split('\t').map(str::trim);
        let name = columns.next().unwrap().to_string();
        let place = if with_place { Some(columns.next().unwrap_or_default().to_string()) } else { None };
        let owner = columns.next().unwrap_or_default().to_string();
        let reason = columns.next().unwrap_or_default().to_string();
        assert!(name.ends_with(".h") && !name.contains('/'), "{list}: {name} is not a header file name");
        assert!(!owner.is_empty() && !reason.is_empty(), "{list}: the row of {name} needs an owner and a reason");
        assert!(rows.insert(name.clone(), HeaderRow { place, owner, reason }).is_none(), "{list} lists {name} twice");
    }
    rows
}

#[test]
fn the_cargo_build_compiles_every_translation_unit() {
    // The library this test program links must hold one object for each unit of sources.txt: a filter in build.rs would
    // otherwise go unnoticed until a crate above needs the missing code. Objects are named "<hash>-<unit>.o".
    let library = fs::read(Path::new(env!("OUT_DIR")).join("libmargen_rendertree.a")).unwrap();
    let mut objects = BTreeSet::new();
    for piece in library.split(|byte| matches!(byte, b'/' | b'\n' | b'\0' | b' ')) {
        let Some(name) = std::str::from_utf8(piece).ok().and_then(|piece| piece.strip_suffix(".o")) else { continue };
        if let Some((_, unit)) = name.split_once('-') {
            objects.insert(unit.to_string());
        }
    }
    let sources = fs::read_to_string(crate_dir().join("native/sources.txt")).unwrap();
    let units: Vec<&str> = sources.lines().map(str::trim).filter(|line| !line.is_empty() && !line.starts_with('#')).collect();
    assert!(units.len() > 200, "sources.txt lists {} units", units.len());
    let missing: Vec<&&str> =
        units.iter().filter(|unit| !objects.contains(Path::new(unit).file_stem().unwrap().to_str().unwrap())).collect();
    assert!(missing.is_empty(), "the crate's own build does not compile {missing:#?}");
}

#[test]
fn every_file_is_recorded_once() {
    let files: BTreeSet<String> = native_files().into_iter().collect();
    assert!(files.len() >= 440, "the crate holds the render tree: {} files", files.len());
    for file in &files {
        let test_data = file.starts_with(ENGINE_TEST_DATA)
            && [".html", "-expected.txt", "/tests.txt", "/README.md", "/REUSE.toml"].iter().any(|end| file.ends_with(end));
        assert!(is_tree_file(file) || ENGINE_TEST.contains(&file.as_str()) || test_data, "{file} is not render tree code");
    }

    // Each page of the engine test comes with WebKit's dump of it, and the list names every page.
    let data: BTreeSet<&String> = files.iter().filter(|f| f.starts_with(ENGINE_TEST_DATA)).collect();
    let pages: BTreeSet<String> = data
        .iter()
        .filter_map(|f| f.strip_prefix(ENGINE_TEST_DATA).filter(|p| p.ends_with(".html")).map(str::to_string))
        .collect();
    assert!(pages.len() >= 90, "render-tree-dumps holds {} pages", pages.len());
    for page in &pages {
        let expected = format!("{ENGINE_TEST_DATA}{}-expected.txt", page.strip_suffix(".html").unwrap());
        assert!(files.contains(&expected), "{page} has no -expected.txt");
    }
    let list = fs::read_to_string(crate_dir().join("native").join(ENGINE_TEST_DATA).join("tests.txt")).unwrap();
    let listed: BTreeSet<String> =
        list.lines().filter(|l| !l.is_empty() && !l.starts_with('#')).map(str::to_string).collect();
    assert_eq!(listed, pages, "tests.txt lists every page of render-tree-dumps/");

    let provenance = fs::read_to_string(crate_dir().join("native/PROVENANCE.tsv")).unwrap();
    let mut rows = BTreeSet::new();
    for line in provenance.lines().skip(1) {
        let file = line.split('\t').next().unwrap().strip_prefix("native/").expect("rows start with native/");
        assert!(rows.insert(file.to_string()), "{file} has two PROVENANCE.tsv rows");
    }
    assert_eq!(rows, files, "PROVENANCE.tsv lists exactly the crate's files");

    // sources.txt names every translation unit of the render tree; build.rs and the engine build compile them all.
    let sources = fs::read_to_string(crate_dir().join("native/sources.txt")).unwrap();
    let units: Vec<&str> = sources.lines().filter(|l| !l.is_empty()).collect();
    let listed: BTreeSet<String> = units.iter().map(|l| l.strip_prefix("native/").unwrap().to_string()).collect();
    assert_eq!(units.len(), listed.len(), "sources.txt lists a translation unit twice");
    let cpp: BTreeSet<String> = files.iter().filter(|f| is_tree_file(f) && f.ends_with(".cpp")).cloned().collect();
    assert_eq!(listed, cpp, "sources.txt lists every .cpp file of the render tree");
    assert!(listed.contains("Source/WebCore/rendering/stage/RenderStageServices.cpp"));

    let forwarding = fs::read_to_string(crate_dir().join("native/forwarding.tsv")).unwrap();
    let mut forwarded = BTreeSet::new();
    let mut names = BTreeSet::new();
    for line in forwarding.lines() {
        let (name, target) = line.split_once('\t').unwrap();
        assert!(name.starts_with("WebCore/"), "{line}");
        assert!(names.insert(name.to_string()), "forwarding.tsv declares {name} twice");
        assert!(files.contains(target), "forwarding.tsv: {target} is not a file of this crate");
        forwarded.insert(target.to_string());
    }
    let headers: BTreeSet<String> = files.iter().filter(|f| f.ends_with(".h")).cloned().collect();
    assert_eq!(forwarded, headers, "forwarding.tsv names every header of the crate");
}

#[test]
fn every_renderer_family_is_in_the_crate() {
    // One renderer of each family that the G5 packages split (docs/STUBS.md, the "G5" sections), with the tree
    // builder, the renderer factory and the dump. If one of these leaves the crate, the render tree is no longer whole.
    let files: BTreeSet<String> = native_files().into_iter().collect();
    for file in [
        "rendering/RenderObject.cpp",
        "rendering/RenderElement.cpp",
        "rendering/RenderLayerModelObject.cpp",
        "rendering/RenderBox.cpp",
        "rendering/RenderBoxModelObject.cpp",
        "rendering/RenderBlock.cpp",
        "rendering/RenderBlockFlow.cpp",
        "rendering/RenderView.cpp",
        "rendering/RenderLayer.cpp",
        "rendering/RenderText.cpp",
        "rendering/RenderInline.cpp",
        "rendering/RenderFlexibleBox.cpp",
        "rendering/RenderGrid.cpp",
        "rendering/RenderTable.cpp",
        "rendering/RenderTableCell.cpp",
        "rendering/RenderListItem.cpp",
        "rendering/RenderTextControl.cpp",
        "rendering/RenderMenuList.cpp",
        "rendering/RenderImage.cpp",
        "rendering/RenderReplaced.cpp",
        "rendering/RenderMultiColumnFlow.cpp",
        "rendering/RenderLayerScrollableArea.cpp",
        "rendering/svg/RenderSVGRoot.cpp",
        "rendering/svg/RenderSVGShape.cpp",
        "rendering/svg/RenderSVGText.cpp",
        "rendering/svg/RenderSVGResourceGradient.cpp",
        "rendering/svg/legacy/LegacyRenderSVGRoot.cpp",
        "rendering/svg/legacy/LegacyRenderSVGShape.cpp",
        "rendering/updating/RenderTreeBuilder.cpp",
        "rendering/updating/ElementRendererFactory.cpp",
        "rendering/RenderTreeAsText.cpp",
        "rendering/HitTestResult.cpp",
        "layout/integration/inline/LayoutIntegrationLineLayout.cpp",
    ] {
        assert!(files.contains(&format!("Source/WebCore/{file}")), "{file} is not in the crate");
    }
}

#[test]
fn no_crate_below_reaches_the_render_tree() {
    let own: BTreeSet<String> = native_files()
        .iter()
        .filter(|f| is_tree_file(f) && f.ends_with(".h"))
        .map(|f| f.rsplit('/').next().unwrap().to_string())
        .collect();
    assert!(own.contains("RenderTable.h") && own.contains("RenderTreeBuilder.h") && own.contains("RenderTreeAsText.h"));

    let mut failures = Vec::new();
    let mut scanned = 0;
    for (name, dir) in native_crates() {
        // Skia is third-party code with no WebCore in it.
        if name == "rendertree" || name == "margen-skia" || ABOVE.contains(&name.as_str()) {
            continue;
        }
        for file in cpp_files(&dir) {
            let Ok(text) = fs::read_to_string(&file) else { continue };
            scanned += 1;
            // Cheap filter before the line-by-line scan: most files name no render tree header.
            if !text.contains("Render") && !text.contains("Inline") && !own.iter().any(|header| text.contains(header.as_str())) {
                continue;
            }
            let shown = file.strip_prefix(&dir).unwrap().display().to_string();
            for include in includes(&text) {
                let header = include.name.rsplit('/').next().unwrap();
                if own.contains(header) {
                    failures.push(format!("{name}/{shown} includes the render tree's {header}"));
                }
            }
        }
    }
    assert!(scanned > 3000, "scanned only {scanned} files: the crates were not found");
    assert!(failures.is_empty(), "a crate that is not above the render tree depends on it:\n{}", failures.join("\n"));
}

#[test]
fn the_render_tree_includes_only_what_is_below_it() {
    let crates = native_crates();
    // Header file name -> the crates that hold a header of that name. Includes are resolved by file name, as the
    // crates' builds resolve them (every directory of a crate's native tree is on the include path). Skia's own
    // headers are not WebCore's: a WebCore "Image.h" is never Skia's.
    let mut holders: BTreeMap<String, BTreeSet<&str>> = BTreeMap::new();
    for (name, dir) in &crates {
        if name == "margen-skia" {
            continue;
        }
        let mut files = Vec::new();
        files_under(&dir.join("native"), &mut files);
        for file in files.iter().filter(|f| f.extension().is_some_and(|e| e == "h")) {
            holders.entry(file_name(file)).or_default().insert(name.as_str());
        }
    }
    let wtf = crates["margen-wtf"].join("native/Source/WTF");
    let unclaimed = header_rows("unclaimed-headers.tsv");
    let upper = header_rows("upper-headers.tsv");

    let native = crate_dir().join("native");
    let mut failures = Vec::new();
    let mut waiting = BTreeSet::new();
    let mut reaching_up = BTreeSet::new();
    for file in native_files().into_iter().filter(|f| is_tree_file(f)) {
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
                Some(found) if found.contains("rendertree") || found.iter().any(|c| BELOW.contains(c)) => {}
                Some(found) => {
                    let owners = found.iter().copied().collect::<Vec<_>>().join(",");
                    if upper.get(header).is_some_and(|row| row.owner == owners) {
                        reaching_up.insert(header.to_string());
                    } else {
                        failures.push(format!("{file}: {name} belongs to {owners}, which is not below the render tree"));
                    }
                }
                None if unclaimed.contains_key(header) => {
                    waiting.insert(header.to_string());
                }
                None => failures.push(format!("{file}: {name} is in no crate and not in unclaimed-headers.tsv")),
            }
        }
    }
    assert!(failures.is_empty(), "the render tree includes what it may not:\n{}", failures.join("\n"));

    // A row whose header a crate has taken since, or that the render tree no longer includes, is stale. That is
    // progress, often made elsewhere, so it is reported, not failed: the crate that takes a header does not own these
    // lists.
    for (list, rows, used) in [("unclaimed-headers.tsv", &unclaimed, &waiting), ("upper-headers.tsv", &upper, &reaching_up)] {
        let stale: Vec<&String> = rows.keys().filter(|header| !used.contains(*header)).collect();
        if !stale.is_empty() {
            println!("{list}: {} row(s) can be deleted: {stale:?}", stale.len());
        }
    }
    println!(
        "the render tree includes {} header(s) that no crate owns yet and {} of the layout engine and the drawing vocabulary",
        waiting.len(),
        reaching_up.len()
    );
}

#[test]
fn every_listed_header_has_an_owner_and_a_reason() {
    // header_rows fails on a row with an empty owner or reason; this checks what the columns say.
    let crates = native_crates();
    for (header, row) in header_rows("unclaimed-headers.tsv") {
        let place = row.place.as_deref().unwrap();
        assert!(
            place.starts_with("Source/") && place.ends_with(&format!("/{header}")),
            "unclaimed-headers.tsv: {header} is at {place}, which is not a path under webkit/ that ends in its name"
        );
        assert!(
            crates.contains_key(&row.owner) || PLANNED.contains(&row.owner.as_str()),
            "unclaimed-headers.tsv: {header} is to go to {}, which is neither a crate nor a planned one",
            row.owner
        );
        assert!(row.reason.len() >= 20, "unclaimed-headers.tsv: say why the render tree includes {header}");
    }
    for (header, row) in header_rows("upper-headers.tsv") {
        // the_render_tree_includes_only_what_is_below_it checks the owner against the crates that hold the header.
        assert!(
            row.owner.split(',').all(|owner| crates.contains_key(owner) && !BELOW.contains(&owner)),
            "upper-headers.tsv: {header} is listed as {}, which is not a crate above the render tree",
            row.owner
        );
        assert!(row.reason.len() >= 20, "upper-headers.tsv: say why the render tree includes {header}");
    }
}

#[test]
fn comments_and_dead_branches_are_not_code() {
    let text = "#include \"A.h\" // #include \"B.h\"\n/* #include \"C.h\"\n#include \"D.h\" */ #include <WebCore/E.h>\n\
                #if PLATFORM(COCOA)\n#include \"F.h\"\n#else\n#include \"G.h\"\n#endif\n#if !PLATFORM(COCOA)\n#include <wtf/H.h>\n#endif\n";
    let names: Vec<String> = includes(text).into_iter().map(|i| i.name).collect();
    assert_eq!(names, ["A.h", "WebCore/E.h", "G.h", "wtf/H.h"]);
}

#[test]
fn only_a_condition_that_cannot_be_true_hides_its_includes() {
    for condition in [" PLATFORM(COCOA)", " ENABLE(IMAGE_ANALYSIS) && ENABLE(VIDEO)", " defined(X) && (A || B) && USE(CG)"] {
        assert!(never_true(condition), "{condition} is never true");
    }
    for condition in [
        " PLATFORM(COCOA) || ENABLE(VIDEO)",
        " ENABLE(VIDEO) || (PLATFORM(MAC) && USE(CF))",
        " !PLATFORM(COCOA)",
        " !(PLATFORM(COCOA) && ENABLE(VIDEO))",
        " (PLATFORM(COCOA))",
        " ENABLE(VIDEO)",
    ] {
        assert!(!never_true(condition), "{condition} can be true");
    }
    let text = "#if PLATFORM(COCOA) || ENABLE(VIDEO)\n#include \"A.h\"\n#endif\n\
                #if PLATFORM(MAC) && ENABLE(VIDEO)\n#include \"B.h\"\n#elif ENABLE(VIDEO)\n#include \"C.h\"\n#endif\n\
                #ifdef PLATFORM\n#include \"D.h\"\n#endif\n\
                #if USE(CF)\n#if ENABLE(VIDEO)\n#include \"E.h\"\n#endif\n#else\n#include \"F.h\"\n#endif\n";
    let names: Vec<String> = includes(text).into_iter().map(|i| i.name).collect();
    assert_eq!(names, ["A.h", "C.h", "D.h", "F.h"]);
}
