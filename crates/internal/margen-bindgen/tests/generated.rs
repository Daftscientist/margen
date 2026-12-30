//! Tests over the real bound API set, generated from `tests/webidl` (a copy of exactly the WebKit IDL files the output
//! depends on; refresh it with `scripts/margen-bindgen --sync-test-idl`).
//!
//! - snapshots: everything generated for six interfaces, compared with `tests/snapshots/<Interface>.txt`;
//! - the committed output (each crate's `webapi/`, `generated/` and `COVERAGE.md`) is what the generator produces now;
//! - the output is the same on every run;
//! - every C header compiles as C11 with warnings as errors;
//! - the Rust wrappers of every group, the DOM core group among them, compile (the C functions are declared, not linked);
//! - the C++ layer compiles as C++20 with warnings as errors, with uses of each kind of argument and result.
//!
//! Set MARGEN_BINDGEN_BLESS=1 to rewrite the snapshot files after an intended change.

use margen_bindgen::emit_cpp::Engine;
use margen_bindgen::idl::Features;
use margen_bindgen::{generate_from, model, Bindings, Output};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::OnceLock;

fn crate_dir() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR"))
}

fn features() -> Features {
    let path = sibling("margen-wtf/native/config/cmakeconfig.h");
    Features::from_cmakeconfig(&std::fs::read_to_string(&path).unwrap_or_else(|e| panic!("{}: {e}", path.display())))
}

fn sources() -> Vec<model::SourceFile> {
    model::load_tree(&crate_dir().join("tests/webidl"), &features()).expect("tests/webidl parses")
}

fn output() -> &'static Output {
    static OUT: OnceLock<Output> = OnceLock::new();
    OUT.get_or_init(|| generate_from(sources(), features(), &Engine::default()))
}

fn file<'a>(out: &'a Output, name: &str) -> &'a str {
    &out.files.iter().find(|(n, _)| n == name).unwrap_or_else(|| panic!("{name} not generated")).1
}

/// A temporary folder of one test, removed when the test ends, also when it fails (a panic drops what it holds).
struct Scratch(PathBuf);

impl std::ops::Deref for Scratch {
    type Target = Path;

    fn deref(&self) -> &Path {
        &self.0
    }
}

impl Drop for Scratch {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

fn scratch(name: &str) -> Scratch {
    let dir = std::env::temp_dir().join(format!("margen-bindgen-test-{}-{name}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).unwrap();
    Scratch(dir)
}

#[test]
fn a_failing_test_removes_its_temporary_folder() {
    let folder = std::sync::Mutex::new(PathBuf::new());
    let failed = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
        let dir = scratch("fails");
        std::fs::write(dir.join("file"), "text").unwrap();
        *folder.lock().unwrap() = dir.to_path_buf();
        std::panic::resume_unwind(Box::new("as a failed assertion does, without its message"));
    }));
    assert!(failed.is_err());
    let folder = folder.into_inner().unwrap();
    assert!(folder.ends_with(format!("margen-bindgen-test-{}-fails", std::process::id())));
    assert!(!folder.exists(), "{} is still there", folder.display());
}

#[test]
fn interface_snapshots() {
    let b = Bindings::build(sources(), features());
    let bless = std::env::var_os("MARGEN_BINDGEN_BLESS").is_some();
    let mut failed = Vec::new();
    for name in ["Node", "Element", "CSSStyleDeclaration", "MutationObserver", "HTMLInputElement", "Event", "KeyframeEffect", "SVGPathElement", "SVGTransformList"] {
        let got = b.interface_snapshot(name);
        let path = crate_dir().join(format!("tests/snapshots/{name}.txt"));
        if bless {
            std::fs::write(&path, &got).unwrap();
            continue;
        }
        let want = std::fs::read_to_string(&path).unwrap_or_default();
        if got != want {
            let line = got.lines().zip(want.lines()).position(|(a, b)| a != b).unwrap_or(got.lines().count().min(want.lines().count()));
            failed.push(format!(
                "{name}: differs from {} at line {}:\n  got:  {}\n  want: {}",
                path.display(),
                line + 1,
                got.lines().nth(line).unwrap_or("<end>"),
                want.lines().nth(line).unwrap_or("<end>")
            ));
        }
    }
    assert!(failed.is_empty(), "{}\n(rerun with MARGEN_BINDGEN_BLESS=1 if the change is intended)", failed.join("\n"));
}

#[test]
fn committed_output_is_current() {
    // The glue's group headers list the engine headers found by scanning the engine sources, which the tests do not have;
    // everything else is independent of the engine. Each file is where `groups::output_path` puts it: in the `webapi/`
    // directory of the crate that compiles it, or in `generated/` while no crate does.
    let out = output();
    let root = repo_root();
    let mut stale = Vec::new();
    for (name, text) in &out.files {
        if name.starts_with("glue/glue/") {
            continue;
        }
        let relative = margen_bindgen::groups::output_path(name);
        // The language packages are outside `crates/`, which is all that a remote build of one crate is given.
        if relative.starts_with("bindings/") && !root.join("bindings").is_dir() {
            continue;
        }
        let path = root.join(relative);
        if std::fs::read_to_string(&path).ok().as_deref() != Some(text.as_str()) {
            stale.push(name.clone());
        }
    }
    let written: Vec<PathBuf> = out.files.iter().map(|(n, _)| root.join(margen_bindgen::groups::output_path(n))).collect();
    for dir in margen_bindgen::groups::output_dirs() {
        let dir = root.join(dir);
        assert!(dir.is_dir(), "{} is missing; run scripts/margen-bindgen", dir.display());
        for path in margen_bindgen::list_files(&dir) {
            if !written.contains(&path) {
                stale.push(format!("{} (no longer generated)", path.display()));
            }
        }
    }
    if std::fs::read_to_string(crate_dir().join("COVERAGE.md")).ok().as_deref() != Some(out.coverage.as_str()) {
        stale.push("COVERAGE.md".into());
    }
    assert!(stale.is_empty(), "out of date (run scripts/margen-bindgen): {stale:?}");
}

#[test]
fn each_group_is_written_to_the_crate_that_compiles_it() {
    use margen_bindgen::groups::output_path;
    assert_eq!(output_path("margen/dom.h"), "crates/domtree/webapi/margen/dom.h");
    assert_eq!(output_path("glue/dom.cpp"), "crates/domtree/webapi/glue/dom.cpp");
    assert_eq!(output_path("glue/glue/html.h"), "crates/markdom/webapi/glue/html.h");
    assert_eq!(output_path("glue/svg.cpp"), "crates/svgdom/webapi/glue/svg.cpp");
    assert_eq!(output_path("rust/cssom.rs"), "crates/cssstyle/webapi/rust/cssom.rs");
    assert_eq!(output_path("rust/cssom_view.rs"), "crates/boxlayout/webapi/rust/cssom_view.rs");
    assert_eq!(output_path("glue/web_animations.cpp"), "crates/animtimeline/webapi/glue/web_animations.cpp");
    // The shared runtime is the runtime group's, exported by domtree.
    assert_eq!(output_path("margen/common.h"), "crates/domtree/webapi/margen/common.h");
    assert_eq!(output_path("glue/MargenGlue.h"), "crates/domtree/webapi/glue/MargenGlue.h");
    assert_eq!(output_path("glue/runtime.cpp"), "crates/domtree/webapi/glue/runtime.cpp");
    assert_eq!(output_path("rust/runtime.rs"), "crates/domtree/webapi/rust/runtime.rs");
    // A group whose crate does not compile its glue yet stays with the generator.
    assert_eq!(output_path("glue/pointer_events.cpp"), "crates/internal/margen-bindgen/generated/glue/pointer_events.cpp");
    assert_eq!(output_path("glue/glue/selection.h"), "crates/internal/margen-bindgen/generated/glue/selection.h");
    assert_eq!(output_path("rust/mod.rs"), "crates/internal/margen-bindgen/generated/rust/mod.rs");
    // The C++ layer wraps every wired group, so it goes to the crate that links them all.
    assert_eq!(output_path("cpp/web.hpp"), "crates/margen/webapi/margen/web.hpp");
    // Every generated file has a place, and no two share one.
    let mut paths: Vec<String> = output().files.iter().map(|(n, _)| output_path(n)).collect();
    let n = paths.len();
    paths.sort();
    paths.dedup();
    assert_eq!(paths.len(), n, "two generated files map to one path");
}

/// The repository root: the directory that holds `crates/`.
fn repo_root() -> PathBuf {
    let mut root = crate_dir();
    while root.file_name().is_some_and(|n| n != "crates") {
        root.pop();
    }
    root.pop();
    root
}

#[test]
fn output_is_deterministic() {
    let again = generate_from(sources(), features(), &Engine::default());
    let first = output();
    assert_eq!(first.files.len(), again.files.len());
    for ((n1, t1), (n2, t2)) in first.files.iter().zip(&again.files) {
        assert_eq!(n1, n2);
        assert!(t1 == t2, "{n1} differs between two runs");
    }
    assert_eq!(first.coverage, again.coverage);
}

#[test]
fn c_headers_compile() {
    let out = output();
    let dir = scratch("c");
    std::fs::create_dir_all(dir.join("margen")).unwrap();
    let headers: Vec<&String> = out.files.iter().map(|(n, _)| n).filter(|n| n.starts_with("margen/") && n.ends_with(".h")).collect();
    assert!(headers.len() >= 12, "{headers:?}");
    for name in &headers {
        std::fs::write(dir.join(name), file(out, name)).unwrap();
    }
    // The workspace sets CC to clang-20 (.cargo/config.toml); fall back to the system compiler where it is not installed.
    let cc = std::env::var("CC").ok().into_iter().chain(["cc".to_string()]).find(|c| Command::new(c).arg("--version").output().is_ok()).expect("no C compiler");
    // margen/abi.h, the runtime every header includes, is the margen-abi crate's.
    let abi = sibling("margen-abi/include");
    assert!(abi.join("margen/abi.h").is_file(), "margen-abi's header is missing: {}", abi.display());
    for name in &headers {
        let r = Command::new(&cc)
            .args(["-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic", "-fsyntax-only", "-x", "c"])
            .arg("-I")
            .arg(&*dir)
            .arg("-I")
            .arg(&abi)
            .arg(dir.join(name))
            .output()
            .unwrap_or_else(|e| panic!("cannot run {cc}: {e}"));
        assert!(r.status.success(), "{name} does not compile:\n{}", String::from_utf8_lossy(&r.stderr));
    }
}

#[test]
fn cpp_layer_compiles() {
    let out = output();
    let dir = scratch("cpp");
    std::fs::create_dir_all(dir.join("margen")).unwrap();
    for (name, text) in &out.files {
        let file = name.strip_prefix("margen/").or_else(|| name.strip_prefix("cpp/"));
        if let Some(file) = file.filter(|f| f.ends_with(".h") || f.ends_with(".hpp")) {
            std::fs::write(dir.join("margen").join(file), text).unwrap();
        }
    }
    std::fs::write(dir.join("uses.cpp"), CPP_USES).unwrap();
    let cxx = std::env::var("CXX").ok().into_iter().chain(["c++".to_string()]).find(|c| Command::new(c).arg("--version").output().is_ok()).expect("no C++ compiler");
    let r = Command::new(&cxx)
        .args(["-std=c++20", "-Wall", "-Wextra", "-Werror", "-pedantic", "-fsyntax-only"])
        .arg("-I")
        .arg(&*dir)
        .arg("-I")
        .arg(sibling("margen-abi/include"))
        .arg(dir.join("uses.cpp"))
        .output()
        .unwrap_or_else(|e| panic!("cannot run {cxx}: {e}"));
    assert!(r.status.success(), "the C++ layer does not compile:\n{}", String::from_utf8_lossy(&r.stderr));
}

/// Uses of the C++ layer, one for each kind of argument and result, so that the overloads, conversions and implicit
/// constructions the layer promises keep compiling.
const CPP_USES: &str = r#"
#include <margen/web.hpp>

#include <cstdio>

using namespace margen;

void uses(const Document& document, const Element& element)
{
    Element div = document.create_element("div");                    // a string in, a handle out
    element.append_child(div);                                         // a handle in (an Element is a Node)
    std::optional<Node> first = element.first_child();                 // a nullable handle out
    std::optional<std::string> title = div.get_attribute("title");     // a nullable string out
    div.set_attribute("data-x", "1");
    div.class_list().add({"card", "wide"});                            // a variadic list as a braced list
    std::vector<std::string_view> names { "a", "b" };
    div.class_list().remove(names);                                    // or as a span
    EventListener listener = EventListener::create([&](const Event& event) { std::puts(event.type().c_str()); });
    div.add_event_listener("click", &listener, true);                  // a union from a bool
    div.add_event_listener("click", &listener, AddEventListenerOptions { .once = true });  // or from a dictionary
    div.add_event_listener("click", &listener);                        // a trailing optional argument left out
    Event event = Event::create("click", EventInit { .bubbles = true }); // a constructor, a dictionary in
    bool handled = div.dispatch_event(event);
    std::optional<Element> again = Element::downcast(*first);          // casts
    MutationObserver observer = MutationObserver::create(document, [](std::span<const MutationRecord> records, const MutationObserver&) {
        std::printf("%zu\n", records.size());
    });
    observer.observe(div, MutationObserverInit { .child_list = true, .subtree = true });
    std::vector<MutationRecord> records = observer.take_records();      // a list of handles out
    try {
        document.create_element("not a name");
    } catch (const DomException& error) {
        std::printf("%d %s %s\n", error.code(), error.name().c_str(), error.message().c_str());
    }
    (void)title;
    (void)handled;
    (void)again;
    (void)records;
    (void)(div == element);
}
"#;

#[test]
fn rust_wrappers_compile() {
    // Every group's module (the DOM core group among them) in one crate, plus the Rust worked examples of
    // docs/BINDINGS.md section 22, so that the API the design shows keeps compiling. The C functions are declared, not
    // linked: `cargo check` only.
    let out = output();
    let dir = scratch("rust");
    std::fs::create_dir_all(dir.join("src")).unwrap();
    std::fs::write(
        dir.join("Cargo.toml"),
        "[package]\nname = \"margen-bindgen-rust-check\"\nversion = \"0.0.0\"\nedition = \"2021\"\n\n[lib]\npath = \"src/lib.rs\"\n\n[workspace]\n",
    )
    .unwrap();
    for (name, text) in &out.files {
        if let Some(module) = name.strip_prefix("rust/") {
            if module != "mod.rs" {
                std::fs::write(dir.join("src").join(module), text).unwrap();
            }
        }
    }
    // `no_std`, as the crates that compile the groups are; std is there for the examples' println! only.
    let lib = format!("#![no_std]\n#![deny(warnings)]\n{}\nextern crate alloc;\nextern crate std;\nmod examples;\n", file(out, "rust/mod.rs"));
    assert!(lib.contains("pub mod dom;"), "{lib}");
    std::fs::write(dir.join("src/lib.rs"), lib).unwrap();
    std::fs::write(dir.join("src/examples.rs"), EXAMPLES).unwrap();
    let cargo = std::env::var("CARGO").unwrap_or_else(|_| "cargo".into());
    let r = Command::new(&cargo)
        .args(["check", "--offline", "--quiet"])
        .current_dir(&*dir)
        .env("CARGO_TARGET_DIR", dir.join("target"))
        .env_remove("RUSTFLAGS")
        .output()
        .unwrap_or_else(|e| panic!("cannot run {cargo}: {e}"));
    assert!(r.status.success(), "the generated Rust wrappers do not compile:\n{}", String::from_utf8_lossy(&r.stderr));
}

const EXAMPLES: &str = r#"
#![allow(dead_code)]
use std::println;
use crate::cssom::*;
use crate::cssom_view::*;
use crate::dom::*;
use crate::runtime::DomException;

// docs/BINDINGS.md section 22, as written there.
fn bounding_client_rect(element: &Element) -> Result<(), DomException> {
    let rect = element.get_bounding_client_rect()?;
    println!("{} x {} at ({}, {})", rect.width(), rect.height(), rect.x(), rect.y());
    Ok(())
}

fn class_list_add(element: &Element) -> Result<(), DomException> {
    element.class_list().add(&["a", "b"])?;
    Ok(())
}

fn add_event_listener(button: &Element) -> Result<(), DomException> {
    let listener = EventListener::new(|event: &Event| println!("{} on button", event.type_()));
    button.add_event_listener("click", Some(&listener),
        Some(&AddEventListenerOptionsOrBool::AddEventListenerOptions(
            AddEventListenerOptions { once: true, ..Default::default() })))?;
    Ok(())
}

fn mutation_observer(document: &Document, root: &Element) -> Result<MutationObserver, DomException> {
    let observer = MutationObserver::new(&document, |records: &[MutationRecord], _observer: &MutationObserver| {
        for r in records { println!("mutation: {}", r.type_()); }
    })?;
    observer.observe(&root, Some(&MutationObserverInit {
        child_list: true, subtree: true, ..Default::default() }))?;
    Ok(observer)
}

// Section 20: casts, identity, namespaces, callback interfaces.
fn casts(target: &EventTarget, element: &Element) -> bool {
    let node: &Node = &element;
    let owned: Node = Node::clone(element);
    let back = Element::downcast(target);
    back.as_ref() == Some(element) && *node == owned
}

fn supports(document: &Document) -> Result<bool, DomException> {
    Css::supports(document, "display", "grid")
}

fn walk(document: &Document, root: &Node) -> Result<(), DomException> {
    let filter = NodeFilter::new(|_node: &Node| NodeFilter::FILTER_ACCEPT);
    let walker = document.create_tree_walker(root, NodeFilter::SHOW_ELEMENT, Some(&filter))?;
    while let Some(node) = walker.next_node()? {
        let _ = node.node_name();
    }
    Ok(())
}
"#;

#[test]
fn every_bound_file_is_in_the_fixture() {
    // tests/webidl must hold at least the bound files themselves, or the tests above would test less than the tool does.
    for g in margen_bindgen::groups::GROUPS {
        // Margen's own IDL files are part of the generator.
        for f in g.files.iter().filter(|f| !f.starts_with(model::OVERLAY_DIR)) {
            assert!(crate_dir().join("tests/webidl").join(f).is_file(), "tests/webidl/{f} is missing; run scripts/margen-bindgen --sync-test-idl");
        }
    }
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

/// Copies `tests/webidl` into two directories, the way the IDL files are split between `webkit/` and the crates that
/// own some of them, and returns both, with the temporary folder they are in.
fn split_idl_tree(name: &str) -> (Scratch, PathBuf, PathBuf) {
    let scratch = scratch(name);
    let (webkit, crate_owned) = (scratch.join("webkit"), scratch.join("crate"));
    let sources = model::load_tree(&crate_dir().join("tests/webidl"), &features()).unwrap();
    for source in sources.iter().filter(|s| !s.path.starts_with(model::OVERLAY_DIR)) {
        // Everything under animation/ is "owned by a crate", the rest stays in webkit/.
        let root = if source.path.starts_with("animation/") { &crate_owned } else { &webkit };
        let to = root.join(&source.path);
        std::fs::create_dir_all(to.parent().unwrap()).unwrap();
        std::fs::copy(crate_dir().join("tests/webidl").join(&source.path), to).unwrap();
    }
    (scratch, webkit, crate_owned)
}

#[test]
fn idl_files_in_several_directories_are_one_tree() {
    let (_scratch, webkit, crate_owned) = split_idl_tree("split");
    assert!(crate_owned.join("animation").is_dir(), "the fixture has animation IDL files");
    let whole = model::load_tree(&crate_dir().join("tests/webidl"), &features()).unwrap();
    let split = model::load_trees(&[webkit.clone(), crate_owned.clone()], &features()).unwrap();
    let paths = |files: &[model::SourceFile]| files.iter().map(|f| f.path.clone()).collect::<Vec<_>>();
    assert_eq!(paths(&split), paths(&whole), "the same files, in the same order, whichever directory holds each");
    let generated = |sources| generate_from(sources, features(), &Engine::default()).files;
    assert_eq!(generated(split), generated(whole), "the same output");
}

#[test]
fn margen_idl_replaces_the_members_webkit_writes_for_javascript() {
    let header = file(output(), "margen/web_animations.h");
    for wanted in [
        // `object? keyframes` is a list of structs, and one struct holds the properties as names and values.
        "margen_status margen_element_animate(margen_element* self, margen_keyframe_slice keyframes, const margen_f64_or_keyframe_animation_options* options",
        "margen_keyframe_property_slice properties;",
        "margen_status margen_keyframe_effect_get_keyframes(margen_keyframe_effect* self, margen_computed_keyframe_array* result);",
        // `timeline: null` is no timeline, and leaving it out is the document's.
        "bool has_timeline;",
        // A time is a number of milliseconds, the text of a percentage, or none.
        "margen_f64_or_string_result margen_animation_current_time(margen_animation* self);",
        "margen_status margen_animation_set_current_time(margen_animation* self, const margen_f64_or_string* value);",
        // A number or none is written through a pointer.
        "margen_status margen_animation_overall_progress(margen_animation* self, margen_optional_f64* result);",
    ] {
        assert!(header.contains(wanted), "{wanted}\n{header}");
    }
    let glue = file(output(), "glue/web_animations.cpp");
    assert_eq!(glue.matches("needsAnimations(").count(), 11, "the members that need the Animations engine");
    // Returned lists of dictionaries are copied item by item, and freed as a whole.
    let rust = file(output(), "rust/web_animations.rs");
    assert!(rust.contains("ComputedKeyframe::copy_result(") && rust.contains("margen_computed_keyframe_array_free("), "{rust}");
}

#[test]
fn an_idl_file_in_two_directories_is_an_error() {
    let (_scratch, webkit, crate_owned) = split_idl_tree("duplicate");
    std::fs::create_dir_all(webkit.join("animation")).unwrap();
    std::fs::copy(crate_owned.join("animation/ComputedEffectTiming.idl"), webkit.join("animation/ComputedEffectTiming.idl")).unwrap();
    let error = model::load_trees(&[webkit, crate_owned], &features()).err().expect("a duplicate is refused").to_string();
    assert!(error.contains("animation/ComputedEffectTiming.idl is in two places"), "{error}");
}

#[test]
fn copy_inputs_finds_each_file_in_whichever_directory_holds_it() {
    let (_scratch, webkit, crate_owned) = split_idl_tree("copy");
    let opts = margen_bindgen::Options {
        webcore: vec![webkit, crate_owned],
        features: sibling("margen-wtf/native/config/cmakeconfig.h"),
        engine_headers: Vec::new(),
    };
    let wanted = margen_bindgen::input_files(&opts).unwrap();
    let dest = scratch("copy-dest");
    assert_eq!(margen_bindgen::copy_inputs(&opts, &dest).unwrap(), wanted.len());
    for name in &wanted {
        assert!(dest.join(name).is_file(), "{name} was not copied");
    }
}

/// Python's compiled members (bindings/python/native) and Bun's calls that also describe their result are made inside a job
/// on the engine's thread, where a callback of the program would run on the wrong thread.
#[test]
fn a_call_that_can_run_a_listener_is_never_made_inside_a_job() {
    let out = output();
    let name_of = |end: &str| &out.files.iter().find(|(n, _)| n.ends_with(end)).unwrap_or_else(|| panic!("no {end}")).1;
    let members = name_of("members.h");
    let functions = name_of("bun/abi.js").split("const NODE_FUNCTIONS").nth(1).expect("the list of functions that return a node");
    // How Python makes the call: the text of `static PyObject *call_<member>`, up to the next function.
    let python = |member: &str| {
        let rest = members.split(&format!("static PyObject *call_{member}(")).nth(1).unwrap_or_else(|| panic!("{member} is not compiled"));
        rest.split("\n}\n").next().unwrap()
    };
    for (function, member) in [("margen_document_create_element", "Document_create_element"), ("margen_node_clone_node", "Node_clone_node")] {
        assert!(functions.contains(&format!("\"{function}\"")), "{function} is not described in its call");
        assert!(python(member).contains(", SILENT,"), "{member}");
    }
    for (function, member) in [("margen_node_append_child", "Node_append_child"), ("margen_node_remove_child", "Node_remove_child")] {
        assert!(!functions.contains(&format!("\"{function}\"")), "{function} fires events");
        assert!(python(member).contains(", WITH_CALLBACKS,"), "{member} fires events");
    }
}
