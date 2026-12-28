//! libmargen exports the C API that its headers declare, and nothing else: no Rust symbols, no WebKit C++ symbols.
//!
//! The build writes the list of functions the public headers declare (MARGEN_EXPORTS); this reads the exported
//! names of the library cargo built and compares the two. The exceptions are the C functions of the crates below that are
//! defined in Rust, because Rust exports those from every shared library: margen-platform's interface
//! (margen/platform.h, the engine's calls into the host's clock, threads and memory), the font sets of margen-fonts
//! (margen/fonts.h, which textshape's C++ reads the bundled fonts through), and the two functions margen-abi's C++ calls to
//! reach the engine thread ([`ENGINE_LINK`]). They are allowed by name, and only they.

use std::collections::BTreeSet;
use std::path::{Path, PathBuf};
use std::process::Command;

/// margen-abi's private C++ to Rust functions (crates/internal/margen-abi/cxx/engine_link.h).
const ENGINE_LINK: [&str; 2] = ["margen_abi_adopt_engine_thread", "margen_abi_post_to_engine_thread"];

/// The headers of the other crates below whose C functions are defined in Rust, with the prefix of their names.
const DEFINED_IN_RUST: [(&str, &str); 2] =
    [("../internal/margen-platform/include/margen/platform.h", "margen_platform_"), ("../support/margen-fonts/include/margen/fonts.h", "margen_fonts_")];

/// The shared library (libmargen.so, libmargen.dylib or margen.dll) in the target directory of this build. Cargo builds
/// it next to the test programs or in the profile directory above them (target/release, target/debug), depending on its
/// version and layout, so each directory from the test program up is tried, with its `deps` directory.
fn library() -> PathBuf {
    let name = format!("{}margen{}", std::env::consts::DLL_PREFIX, std::env::consts::DLL_SUFFIX);
    let exe = std::env::current_exe().unwrap();
    for dir in exe.ancestors().skip(1) {
        for candidate in [dir.join(&name), dir.join("deps").join(&name)] {
            if candidate.exists() {
                return candidate;
            }
        }
    }
    panic!("no {name} in a directory above {}: build it with `cargo build -p margen`", exe.display());
}

/// What a program prints about the library.
fn output_of(program: &str, args: &[&str], library: &Path) -> String {
    let output = Command::new(program).args(args).arg(library).output().unwrap_or_else(|e| panic!("{program}: {e}"));
    assert!(output.status.success(), "{program} failed: {}", String::from_utf8_lossy(&output.stderr));
    String::from_utf8(output.stdout).unwrap()
}

/// The names a program that loads the library can find in it.
fn exported_names(library: &Path) -> BTreeSet<String> {
    if cfg!(windows) {
        // Each entry of the export table is printed as "Export {", its "Name: ..." and so on.
        let table = output_of("llvm-readobj", &["--coff-exports"], library);
        table.lines().filter_map(|line| line.trim().strip_prefix("Name: ")).filter(|name| !name.is_empty()).map(str::to_owned).collect()
    } else if cfg!(target_os = "macos") {
        // Defined external symbols; C names have an underscore in front.
        let table = output_of("nm", &["-gUj"], library);
        table.lines().map(|name| name.strip_prefix('_').unwrap_or(name).to_owned()).collect()
    } else {
        let table = output_of("nm", &["-D", "--defined-only", "--format=posix"], library);
        table
            .lines()
            .filter_map(|line| line.split_whitespace().next())
            // The linker's own symbols, and the version node a version script adds.
            .filter(|name| !matches!(*name, "_init" | "_fini" | "__bss_start" | "_edata" | "_end") && !name.starts_with("LIB"))
            .map(|name| name.split('@').next().unwrap().to_owned())
            .collect()
    }
}

#[test]
fn the_library_exports_exactly_the_c_api() {
    let wanted: BTreeSet<String> = std::fs::read_to_string(env!("MARGEN_EXPORTS")).unwrap().lines().map(str::to_owned).collect();
    let exported = exported_names(&library());
    let crates = PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    let defined_in_rust: BTreeSet<String> =
        DEFINED_IN_RUST.iter().flat_map(|(header, prefix)| declared(&std::fs::read_to_string(crates.join(header)).unwrap(), prefix)).collect();
    let missing: Vec<_> = wanted.difference(&exported).collect();
    let extra: Vec<_> = exported.difference(&wanted).filter(|name| !defined_in_rust.contains(*name) && !ENGINE_LINK.contains(&name.as_str())).collect();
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
