//! A crate's C interface: one header that both languages are checked against.
//!
//! The functions a crate's Rust code calls in its C++ are declared once, in C, in the crate's header
//! `include/margen/<name>.h`. The C++ files that define them include that header, so clang checks every
//! definition against its declaration (a definition whose parameters or result differ is an error, and the
//! shims turn a C function missing from the header into an error with `-Wmissing-prototypes`). The Rust
//! declarations are generated from the same header by [bindgen](https://docs.rs/bindgen) when the crate is
//! built, so they cannot drift from it either. Objects cross the line as typed opaque handles
//! (`margen_dom_node*`), never as `void*`.
//!
//! A crate's header may use the types of the headers of the crates below it (`margen/cssstyle.h` takes a
//! `margen_dom_node*` from `margen/domtree.h`). Those types are generated once, in the lower crate, and the
//! generated code of the crate above names them through the lower crate's module ([`Ffi::dep`]), so a handle
//! has one Rust type in every crate.
//!
//! In `build.rs`:
//!
//! ```no_run
//! let ffi = margen_build::Ffi::new("cssstyle").dep("margen_domtree", "domtree::sys");
//! let mut build = cc::Build::new();
//! ffi.configure(&mut build); // the include directories, for the C++ that includes the header
//! // ... add the sources, compile ...
//! ffi.generate(); // $OUT_DIR/ffi.rs, the Rust declarations
//! ```
//!
//! and in the crate:
//!
//! ```ignore
//! #[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
//! pub mod sys {
//!     include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
//! }
//! ```

use std::path::{Path, PathBuf};

/// The C interface of the crate being built: its headers, the include directories they need, and how the
/// generated Rust names the types of the headers below.
pub struct Ffi {
    /// This crate's headers, absolute: `include/margen/<name>.h` and any added with [`Ffi::header`].
    headers: Vec<PathBuf>,
    /// This crate's `include/` directory first, then the FFI include directories of its dependencies.
    include: Vec<PathBuf>,
    /// Rust modules whose items the generated code may name (`domtree::sys`).
    imports: Vec<String>,
    /// Header items the generated code does not declare, because `rust` provides them.
    replaced: Vec<String>,
    /// Code added at the top of the generated module.
    rust: Vec<String>,
    /// Integer macros generated as `i32` instead of bindgen's default (`u32` for a value that is not negative).
    signed_macros: Vec<String>,
    /// Structs that hold function pointers, generated without `PartialEq` and `Eq`.
    callback_structs: Vec<String>,
}

/// How the generated code differs from bindgen's defaults: the macros in `signed_macros` are `i32`, and the
/// headers' comments are made safe as Rust documentation.
#[derive(Debug)]
struct Callbacks {
    signed_macros: Vec<String>,
}

impl bindgen::callbacks::ParseCallbacks for Callbacks {
    fn int_macro(&self, name: &str, _value: i64) -> Option<bindgen::callbacks::IntKind> {
        self.signed_macros.iter().any(|m| m == name).then_some(bindgen::callbacks::IntKind::I32)
    }

    fn process_comment(&self, comment: &str) -> Option<String> {
        Some(doc_comment(comment))
    }
}

/// A C comment as Rust documentation. The comments are plain text, not Markdown: an indented example (C code,
/// a table) would become a Rust code block that rustdoc compiles as a test, so indented lines become a
/// `text` block, and the rest is left as written.
fn doc_comment(comment: &str) -> String {
    let mut out = Vec::new();
    let mut in_block = false;
    for line in comment.lines() {
        let indented = line.starts_with("    ") || line.starts_with('\t');
        if indented && !in_block {
            out.push("```text".to_string());
            in_block = true;
        } else if !indented && in_block && !line.trim().is_empty() {
            out.push("```".to_string());
            in_block = false;
        }
        out.push(line.to_string());
    }
    if in_block {
        // A blank line may have been taken into the block; the block ends after the last indented line.
        while out.last().is_some_and(|l| l.trim().is_empty()) {
            out.pop();
        }
        out.push("```".to_string());
    }
    out.join("\n")
}

impl Ffi {
    /// The interface of the crate being built, declared in `include/margen/<name>.h` under its manifest
    /// directory.
    pub fn new(name: &str) -> Self {
        let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").expect("CARGO_MANIFEST_DIR is set for build scripts"));
        Self::in_dir(&manifest, name)
    }

    /// [`Ffi::new`] for a crate in `crate_dir`.
    pub fn in_dir(crate_dir: &Path, name: &str) -> Self {
        let include = crate_dir.join("include");
        let header = include.join("margen").join(format!("{name}.h"));
        assert!(header.is_file(), "{} does not exist: every crate with native code declares its C functions there", header.display());
        Ffi { headers: vec![header], include: vec![include], imports: Vec::new(), replaced: Vec::new(), rust: Vec::new(), signed_macros: Vec::new(), callback_structs: Vec::new() }
    }

    /// Another header of this crate's interface, `include/margen/<file>`.
    pub fn header(mut self, file: &str) -> Self {
        let header = self.include[0].join("margen").join(file);
        assert!(header.is_file(), "{} does not exist", header.display());
        self.headers.push(header);
        self
    }

    /// A dependency whose headers this crate's headers include, by its `links` name. Its FFI include directories
    /// (`DEP_<LINKS>_FFI_INCLUDE`, which carries those of the crates below it too) are added, and the generated
    /// code names the types of its headers through `module`, the Rust path of its generated declarations
    /// (`"domtree::sys"`).
    pub fn dep(mut self, links: &str, module: &str) -> Self {
        let var = format!("DEP_{}_FFI_INCLUDE", links.to_uppercase());
        let value = std::env::var_os(&var).unwrap_or_else(|| panic!("{var} is not set: does the dependency declare `links = \"{links}\"` and generate its FFI with margen_build::Ffi?"));
        for dir in std::env::split_paths(&value) {
            if !dir.as_os_str().is_empty() && !self.include.contains(&dir) {
                self.include.push(dir);
            }
        }
        self.imports.push(module.to_string());
        self
    }

    /// Leave the header item `name` (a type) out of the generated code: `rust`, added at the top of the
    /// generated module, provides it instead. For types that a crate's Rust code gives a richer meaning with the
    /// same layout, such as margen-abi's strings.
    pub fn replace(mut self, name: &str, rust: &str) -> Self {
        self.replaced.push(name.to_string());
        self.rust.push(rust.to_string());
        self
    }

    /// Generate the integer macros `names` as `i32` constants, for macros that stand for values of a signed C type
    /// (a status code compared with an `int32_t` result). Other integer macros are `u32` when not negative.
    pub fn signed_macros(mut self, names: &[&str]) -> Self {
        self.signed_macros.extend(names.iter().map(|n| n.to_string()));
        self
    }

    /// Generate the structs `names`, which hold function pointers (a table of callbacks), without `PartialEq` and
    /// `Eq`: two function pointers to the same function need not compare equal, so the comparison would mean nothing.
    pub fn callback_structs(mut self, names: &[&str]) -> Self {
        self.callback_structs.extend(names.iter().map(|n| n.to_string()));
        self
    }

    /// The include directories the crate's C and C++ need for these headers.
    pub fn include_dirs(&self) -> &[PathBuf] {
        &self.include
    }

    /// Add the include directories to a C or C++ build.
    pub fn configure(&self, build: &mut cc::Build) {
        for dir in &self.include {
            build.include(dir);
        }
    }

    /// Generate the Rust declarations into `$OUT_DIR/ffi.rs`, and publish the include directories for the
    /// crates above (`cargo:ffi_include`, read by their [`Ffi::dep`]). Cargo is told to run the build script
    /// again when any header the declarations were generated from changes, this crate's or a dependency's.
    pub fn generate(&self) {
        let out = PathBuf::from(std::env::var("OUT_DIR").expect("OUT_DIR is set for build scripts"));
        let joined = std::env::join_paths(&self.include).expect("FFI include directory cannot be published");
        println!("cargo:ffi_include={}", joined.to_string_lossy());
        for header in &self.headers {
            println!("cargo:rerun-if-changed={}", header.display());
        }
        let bindings = self.builder().generate().unwrap_or_else(|e| panic!("generating the Rust declarations of {}: {e}", self.headers[0].display()));
        bindings.write_to_file(out.join("ffi.rs")).expect("write ffi.rs");
    }

    /// The bindgen configuration, shared with the tests.
    fn builder(&self) -> bindgen::Builder {
        let mut builder = bindgen::Builder::default()
            // The headers are C: what Rust sees is exactly what a C program would.
            .clang_arg("-xc")
            .clang_arg("-std=c11")
            // With no operating system there may be no C library either. The headers use only what the C standard
            // gives a program without one (<stdint.h>, <stddef.h>, <stdbool.h>), which the compiler brings itself.
            .clang_args(crate::no_os().then_some("-ffreestanding"))
            // For WebAssembly clang hides every symbol unless told otherwise, and bindgen leaves hidden functions out.
            .clang_arg("-fvisibility=default")
            // The headers' comments are plain C comments; carry them over as the Rust documentation.
            .clang_arg("-fparse-all-comments")
            .clang_args(self.include.iter().map(|dir| format!("-I{}", dir.display())))
            // The crates are no_std: C types and Option through `core`, never `std`.
            .use_core()
            .ctypes_prefix("::core::ffi")
            // Only this crate's declarations; the types of the headers below come from their own crates.
            .allowlist_recursively(false)
            .derive_default(true)
            .derive_partialeq(true)
            .derive_eq(true)
            .merge_extern_blocks(true)
            .sort_semantically(true)
            .layout_tests(true)
            .generate_comments(true)
            .prepend_enum_name(false)
            .default_enum_style(bindgen::EnumVariation::Consts)
            // Formatted in-process, so the output does not depend on whether rustfmt is installed.
            .formatter(bindgen::Formatter::Prettyplease)
            .parse_callbacks(Box::new(bindgen::CargoCallbacks::new()))
            .parse_callbacks(Box::new(Callbacks { signed_macros: self.signed_macros.clone() }));
        for header in &self.headers {
            builder = builder.header(header.to_string_lossy()).allowlist_file(regex_escape(&header.to_string_lossy()));
        }
        for module in &self.imports {
            builder = builder.raw_line(format!("#[allow(unused_imports)]\nuse {module}::*;"));
        }
        for name in &self.replaced {
            builder = builder.blocklist_type(regex_escape(name));
        }
        for name in &self.callback_structs {
            builder = builder.no_partialeq(regex_escape(name));
        }
        for rust in &self.rust {
            builder = builder.raw_line(rust);
        }
        builder
    }
}

/// `text` as a regular expression that matches exactly it.
fn regex_escape(text: &str) -> String {
    let mut out = String::with_capacity(text.len());
    for c in text.chars() {
        if "\\.+*?()|[]{}^$#&-~".contains(c) {
            out.push('\\');
        }
        out.push(c);
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A crate directory under the test's own temporary directory, with `include/margen/<name>.h`.
    fn crate_with_header(name: &str, header: &str) -> PathBuf {
        let dir = std::env::temp_dir().join(format!("margen-build-ffi-{}-{name}", std::process::id()));
        std::fs::create_dir_all(dir.join("include/margen")).unwrap();
        std::fs::write(dir.join(format!("include/margen/{name}.h")), header).unwrap();
        dir
    }

    #[test]
    fn handles_are_opaque_types_and_functions_use_them() {
        let dir = crate_with_header(
            "lower",
            "#include <stddef.h>\n#include <stdint.h>\ntypedef struct margen_thing margen_thing;\n\
             uint32_t margen_thing_size(const margen_thing* thing, size_t* out_len);\nvoid margen_thing_free(margen_thing* thing);\n",
        );
        let code = Ffi::in_dir(&dir, "lower").builder().generate().unwrap().to_string();
        assert!(code.contains("pub struct margen_thing"), "{code}");
        assert!(code.contains("thing: *const margen_thing"), "{code}");
        assert!(code.contains("out_len: *mut usize"), "{code}");
        assert!(code.contains("-> u32"), "{code}");
        assert!(!code.contains("c_void"), "{code}");
    }

    #[test]
    fn types_of_a_lower_header_are_named_not_generated_again() {
        let lower = crate_with_header("dep", "typedef struct margen_dep_node margen_dep_node;\n");
        let upper = crate_with_header("top", "#include <margen/dep.h>\nint margen_top_use(margen_dep_node* node);\n");
        let mut ffi = Ffi::in_dir(&upper, "top");
        ffi.include.push(lower.join("include"));
        ffi.imports.push("dep::sys".into());
        let code = ffi.builder().generate().unwrap().to_string();
        assert!(code.contains("use dep::sys::*;"), "{code}");
        assert!(code.contains("node: *mut margen_dep_node"), "{code}");
        assert!(!code.contains("pub struct margen_dep_node"), "{code}");
    }

    #[test]
    fn replaced_types_come_from_rust() {
        let dir = crate_with_header("rep", "typedef struct margen_text { const char* data; unsigned long len; } margen_text;\nvoid margen_rep(margen_text t);\n");
        let code = Ffi::in_dir(&dir, "rep").replace("margen_text", "pub use crate::Text as margen_text;").builder().generate().unwrap().to_string();
        assert!(code.contains("pub use crate::Text as margen_text;"), "{code}");
        assert!(!code.contains("pub struct margen_text"), "{code}");
    }

    #[test]
    fn callback_structs_are_not_compared() {
        let header = "typedef struct margen_cb { void* context; void (*call)(void* context); } margen_cb;\n\
                      typedef struct margen_pair { int a; int b; } margen_pair;\n";
        let dir = crate_with_header("cb", header);
        let code = Ffi::in_dir(&dir, "cb").callback_structs(&["margen_cb"]).builder().generate().unwrap().to_string();
        let derives_of = |name: &str| {
            let at = code.find(&format!("pub struct {name}")).unwrap_or_else(|| panic!("{code}"));
            code[..at].rsplit("#[derive(").next().unwrap().split(')').next().unwrap().to_string()
        };
        assert!(!derives_of("margen_cb").contains("PartialEq"), "{code}");
        assert!(derives_of("margen_pair").contains("PartialEq"), "{code}");
    }

    #[test]
    fn indented_comment_lines_become_text_blocks() {
        let doc = doc_comment("A handle:\n\n    typedef struct margen_node margen_node;\n    void f(void);\n\nThen prose.");
        assert_eq!(doc, "A handle:\n\n```text\n    typedef struct margen_node margen_node;\n    void f(void);\n\n```\nThen prose.");
        assert_eq!(doc_comment("Plain."), "Plain.");
        assert_eq!(doc_comment("End:\n    code"), "End:\n```text\n    code\n```");
    }

    #[test]
    fn escape_makes_a_path_literal() {
        assert_eq!(regex_escape("/a/b-c/margen.h"), "/a/b\\-c/margen\\.h");
    }
}
