//! libmargen exports the C API that its headers declare, and nothing else: no Rust symbols, no WebKit C++ symbols.
//!
//! The build writes the list of functions the public headers declare (MARGEN_EXPORTS); this reads the dynamic symbol
//! table of the library cargo built and compares the two. The one exception is margen-platform's interface
//! (margen/platform.h, the engine's calls into the host's clock, threads and memory): Rust exports the C functions of
//! every crate in a shared library, and these are defined in Rust. They are allowed, and only they. The same holds for
//! the two functions margen-abi's C++ calls to reach the engine thread ([`ENGINE_LINK`], defined in Rust, never called
//! from outside the library).

use std::collections::BTreeSet;
use std::path::PathBuf;
use std::process::Command;

/// margen-abi's private C++ to Rust functions (crates/internal/margen-abi/cxx/engine_link.h).
const ENGINE_LINK: [&str; 2] = ["margen_abi_adopt_engine_thread", "margen_abi_post_to_engine_thread"];

/// libmargen.so in the target directory of this build. Cargo builds it next to the test programs or in the profile
/// directory above them (target/release, target/debug), depending on its version and layout, so each directory from
/// the test program up is tried, with its `deps` directory.
fn library() -> PathBuf {
    let exe = std::env::current_exe().unwrap();
    for dir in exe.ancestors().skip(1) {
        for candidate in [dir.join("libmargen.so"), dir.join("deps/libmargen.so")] {
            if candidate.exists() {
                return candidate;
            }
        }
    }
    panic!("no libmargen.so in a directory above {}: build it with `cargo build -p margen`", exe.display());
}

#[test]
#[cfg(target_os = "linux")]
fn the_library_exports_exactly_the_c_api() {
    let wanted: BTreeSet<String> = std::fs::read_to_string(env!("MARGEN_EXPORTS")).unwrap().lines().map(str::to_owned).collect();
    let library = library();
    let output = Command::new("nm").args(["-D", "--defined-only", "--format=posix"]).arg(&library).output().expect("nm runs");
    assert!(output.status.success(), "nm failed: {}", String::from_utf8_lossy(&output.stderr));
    let exported: BTreeSet<String> = String::from_utf8(output.stdout)
        .unwrap()
        .lines()
        .filter_map(|line| line.split_whitespace().next())
        // The linker's own symbols, and the version node a version script adds.
        .filter(|name| !matches!(*name, "_init" | "_fini" | "__bss_start" | "_edata" | "_end") && !name.starts_with("LIB"))
        .map(|name| name.split('@').next().unwrap().to_owned())
        .collect();
    let platform: BTreeSet<String> = declared(&std::fs::read_to_string(concat!(env!("CARGO_MANIFEST_DIR"), "/../internal/margen-platform/include/margen/platform.h")).unwrap(), "margen_platform_");
    let missing: Vec<_> = wanted.difference(&exported).collect();
    let extra: Vec<_> = exported.difference(&wanted).filter(|name| !platform.contains(*name) && !ENGINE_LINK.contains(&name.as_str())).collect();
    assert!(missing.is_empty(), "{} functions the headers declare are not exported, first: {:?}", missing.len(), &missing[..missing.len().min(10)]);
    assert!(extra.is_empty(), "{} symbols are exported that no header declares, first: {:?}", extra.len(), &extra[..extra.len().min(10)]);
    assert!(wanted.len() > 1000, "the list has the whole web API ({} functions)", wanted.len());
}

/// The functions a C header declares whose names start with `prefix`.
fn declared(header: &str, prefix: &str) -> BTreeSet<String> {
    let mut names = BTreeSet::new();
    for line in header.lines().filter(|line| !line.trim_start().starts_with("//") && !line.trim_start().starts_with('*')) {
        let mut rest = line;
        while let Some(at) = rest.find(prefix) {
            let tail = &rest[at..];
            let name: String = tail.chars().take_while(|c| c.is_ascii_alphanumeric() || *c == '_').collect();
            if tail[name.len()..].starts_with('(') {
                names.insert(name.clone());
            }
            rest = &tail[name.len()..];
        }
    }
    names
}
