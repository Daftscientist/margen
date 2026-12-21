//! Rebuilds follow the headers: a change to a crate's sources or headers runs its build script again, and the build
//! scripts of the crates that depend on it after it; a build with nothing changed runs none of them.
//!
//! The test builds a small two-crate workspace with Cargo: `lower` compiles a vendored source and a shim and
//! declares its C functions in `margen/lower.h`; `upper` depends on it, includes `margen/lower.h` from its own
//! header and compiles a shim of its own. Each build script appends its crate's name to `runs.log`, so the test sees
//! which scripts ran after each change. It needs the crates.io packages of this workspace in Cargo's cache (it builds
//! offline, with this workspace's lock file) and libclang, as every crate build does.

use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::{Duration, SystemTime};

const LOWER_BUILD: &str = r#"
fn main() {
    let manifest = std::path::PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    log_run(&manifest);
    let native = manifest.join("native");
    let ffi = margen_build::Ffi::new("lower");
    let mut build = cc::Build::new();
    margen_build::Native::new().root(&native).configure(&mut build);
    ffi.configure(&mut build);
    for source in margen_build::Native::sources(&manifest) {
        build.file(source);
    }
    build.file(manifest.join("shim/lower.cpp"));
    build.compile("lower");
    ffi.generate();
    println!("cargo:root={}", native.display());
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
"#;

const UPPER_BUILD: &str = r#"
fn main() {
    let manifest = std::path::PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    log_run(&manifest);
    let ffi = margen_build::Ffi::new("upper").dep("lower", "lower::sys");
    let mut build = cc::Build::new();
    build.cpp(true);
    ffi.configure(&mut build);
    build.file(manifest.join("shim/upper.cpp"));
    build.compile("upper");
    ffi.generate();
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
}
"#;

/// Appended to both build scripts: records that the script ran.
const LOG_RUN: &str = r#"
fn log_run(manifest: &std::path::Path) {
    use std::io::Write;
    let log = manifest.parent().unwrap().join("runs.log");
    let name = manifest.file_name().unwrap().to_string_lossy().into_owned();
    let mut file = std::fs::OpenOptions::new().create(true).append(true).open(log).unwrap();
    writeln!(file, "{name}").unwrap();
}
"#;

fn write(path: &Path, text: &str) {
    fs::create_dir_all(path.parent().unwrap()).unwrap();
    fs::write(path, text).unwrap();
}

/// Declarations as a C header that C++ includes too.
fn c_header(declarations: &str) -> String {
    format!("#ifdef __cplusplus\nextern \"C\" {{\n#endif\n{declarations}#ifdef __cplusplus\n}}\n#endif\n")
}

/// The two-crate workspace in `dir`, using the margen-build crate this test belongs to.
fn workspace(dir: &Path) {
    let margen_build = Path::new(env!("CARGO_MANIFEST_DIR"));
    let deps = format!(
        "[build-dependencies]\nmargen-build = {{ path = {:?} }}\ncc = \"1\"\n",
        margen_build.display().to_string()
    );
    write(&dir.join("Cargo.toml"), "[workspace]\nmembers = [\"lower\", \"upper\"]\nresolver = \"2\"\n");
    // This workspace's lock file, so the build uses the versions (and the cached packages) the crates use.
    let lock = margen_build.join("../../../Cargo.lock");
    fs::copy(&lock, dir.join("Cargo.lock")).unwrap_or_else(|e| panic!("{}: {e}", lock.display()));

    let lower = dir.join("lower");
    write(&lower.join("Cargo.toml"), &format!("[package]\nname = \"lower\"\nversion = \"0.1.0\"\nedition = \"2021\"\nlinks = \"lower\"\n\n{deps}"));
    write(&lower.join("build.rs"), &format!("{LOWER_BUILD}{LOG_RUN}"));
    write(&lower.join("src/lib.rs"), "pub mod sys {\n    include!(concat!(env!(\"OUT_DIR\"), \"/ffi.rs\"));\n}\n");
    write(&lower.join("native/sources.txt"), "native/Source/WebCore/lower/Lower.cpp\n");
    write(&lower.join("native/Source/WebCore/lower/Lower.h"), "int lowerValue();\n");
    write(&lower.join("native/Source/WebCore/lower/Lower.cpp"), "#include \"Lower.h\"\nint lowerValue() { return 1; }\n");
    write(&lower.join("include/margen/lower.h"), &c_header("typedef struct lower_thing lower_thing;\nint lower_value(const lower_thing* thing);\n"));
    write(
        &lower.join("shim/lower.cpp"),
        "#include \"Lower.h\"\n#include <margen/lower.h>\nextern \"C\" int lower_value(const lower_thing*) { return lowerValue(); }\n",
    );

    let upper = dir.join("upper");
    write(
        &upper.join("Cargo.toml"),
        &format!("[package]\nname = \"upper\"\nversion = \"0.1.0\"\nedition = \"2021\"\nlinks = \"upper\"\n\n[dependencies]\nlower = {{ path = \"../lower\" }}\n\n{deps}"),
    );
    write(&upper.join("build.rs"), &format!("{UPPER_BUILD}{LOG_RUN}"));
    write(&upper.join("src/lib.rs"), "pub mod sys {\n    include!(concat!(env!(\"OUT_DIR\"), \"/ffi.rs\"));\n}\n");
    write(&upper.join("include/margen/upper.h"), &format!("#include <margen/lower.h>\n{}", c_header("int upper_value(const lower_thing* thing);\n")));
    write(&upper.join("shim/upper.cpp"), "#include <margen/upper.h>\nextern \"C\" int upper_value(const lower_thing*) { return 2; }\n");
}

/// Builds the workspace and checks that exactly the build scripts in `expected` ran, in that order. On a mismatch
/// the message carries Cargo's reasons for each rebuild (its fingerprint log).
#[track_caller]
fn assert_rebuilds(dir: &Path, expected: &[&str], what: &str) {
    let (ran, log) = build(dir);
    assert_eq!(ran, expected, "{what}\nCargo's reasons:\n{log}");
}

/// Builds the workspace and returns the build scripts that ran, in order, and Cargo's fingerprint log.
fn build(dir: &Path) -> (Vec<String>, String) {
    let log = dir.join("runs.log");
    let _ = fs::remove_file(&log);
    let cargo = std::env::var("CARGO").unwrap_or_else(|_| "cargo".into());
    let mut command = Command::new(cargo);
    command.args(["build", "--offline", "--quiet", "--manifest-path"]).arg(dir.join("Cargo.toml"));
    // The outer build's settings are for the outer workspace, not this one.
    for (name, _) in std::env::vars() {
        if name.starts_with("CARGO_") && name != "CARGO_HOME" {
            command.env_remove(name);
        }
    }
    command.env("CARGO_TARGET_DIR", dir.join("target"));
    command.env("CARGO_LOG", "cargo::core::compiler::fingerprint=info");
    let output = command.output().unwrap();
    let stderr = String::from_utf8_lossy(&output.stderr).into_owned();
    assert!(output.status.success(), "cargo build failed:\n{stderr}");
    let ran = fs::read_to_string(&log).map(|text| text.lines().map(str::to_string).collect()).unwrap_or_default();
    (ran, stderr)
}

/// Marks `path` as changed: newer than the outputs of the build before, older than those of the build after.
///
/// Cargo reruns a build script when a file it watches is newer than the script's last run. The pauses keep the two
/// times apart by more than the coarsest file-time resolution (a second on some file systems; the kernel's file
/// clock also lags the one `SystemTime::now` reads by a few milliseconds), so neither build can see the file as
/// changed at the same time as its own outputs.
fn touch(path: &Path) {
    std::thread::sleep(Duration::from_millis(1100));
    fs::File::options().append(true).open(path).unwrap().set_modified(SystemTime::now()).unwrap();
    std::thread::sleep(Duration::from_millis(1100));
}

#[test]
fn touching_a_header_reruns_the_build_scripts_that_depend_on_it() {
    let dir: PathBuf = std::env::temp_dir().join(format!("margen-build-rebuild-{}", std::process::id()));
    let _ = fs::remove_dir_all(&dir);
    workspace(&dir);

    assert_rebuilds(&dir, &["lower", "upper"], "the first build runs both build scripts");
    assert_rebuilds(&dir, &[], "a build with nothing changed runs no build script");

    // A header of lower's native root (on its include path, watched through Native::configure).
    touch(&dir.join("lower/native/Source/WebCore/lower/Lower.h"));
    assert_rebuilds(&dir, &["lower", "upper"], "a native header of lower reruns lower, then upper");

    // A source sources.txt lists.
    touch(&dir.join("lower/native/Source/WebCore/lower/Lower.cpp"));
    assert_rebuilds(&dir, &["lower", "upper"], "a listed source of lower reruns lower, then upper");

    // lower's C header, which upper's header includes (watched by Ffi::generate in both).
    touch(&dir.join("lower/include/margen/lower.h"));
    assert_rebuilds(&dir, &["lower", "upper"], "lower's C header reruns lower, then upper");

    // upper's own header changes upper alone.
    touch(&dir.join("upper/include/margen/upper.h"));
    assert_rebuilds(&dir, &["upper"], "upper's C header reruns upper only");

    let _ = fs::remove_dir_all(&dir);
}
