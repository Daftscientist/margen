//! margen-bindgen: generates Margen's C ABI for the web APIs from WebKit's WebIDL files.
//!
//! The pipeline, one module per step:
//!
//! 1. [`idl`] parses WebKit's dialect of WebIDL;
//! 2. [`model`] merges partial interfaces and mixins into one model of every type;
//! 3. [`plan`] decides, member by member, which C functions exist and how each calls WebCore (or why it is skipped);
//! 4. [`decls`] decides which group declares each C type;
//! 5. [`emit_c`], [`emit_cpp`] and [`emit_rust`] write the headers, the C++ glue and the Rust wrappers;
//! 6. [`coverage`] writes the report of what was generated and what was skipped.
//!
//! See the crate README for how to run it and docs/BINDINGS.md for the design it implements.

pub mod abi;
pub mod adapters;
pub mod coverage;
pub mod decls;
pub mod emit_c;
pub mod emit_cpp;
pub mod emit_rust;
pub mod groups;
pub mod idl;
pub mod model;
pub mod naming;
pub mod plan;
mod snapshot;
#[cfg(test)]
mod tests;
pub mod types;

use std::path::{Path, PathBuf};

/// Where the generator reads its inputs.
pub struct Options {
    /// The WebCore source directory holding the `.idl` files (`webkit/Source/WebCore`).
    pub webcore: PathBuf,
    /// The engine's feature switches (`cmakeconfig.h`), for `#if ENABLE(...)` blocks and `[Conditional]`.
    pub features: PathBuf,
    /// More directories with engine headers (generated ones such as `HTMLElementTypeHelpers.h`), scanned together with
    /// `webcore` so the glue includes only headers that exist.
    pub engine_headers: Vec<PathBuf>,
}

/// Everything one run produces.
pub struct Output {
    /// Generated files, relative to the output directory, sorted by path.
    pub files: Vec<(String, String)>,
    /// The coverage report (COVERAGE.md).
    pub coverage: String,
    /// One line for the terminal.
    pub summary: String,
    /// Problems in the input that did not stop generation (duplicate definitions, unknown mixins).
    pub warnings: Vec<String>,
}

/// Reads the IDL tree and the engine configuration named by `opts` and generates everything.
pub fn generate(opts: &Options) -> Result<Output, Box<dyn std::error::Error>> {
    let features_text = std::fs::read_to_string(&opts.features).map_err(|e| format!("cannot read {}: {e}", opts.features.display()))?;
    let features = idl::Features::from_cmakeconfig(&features_text);
    let files = model::load_tree(&opts.webcore, &features)?;
    let mut scan_dirs = vec![opts.webcore.clone()];
    scan_dirs.extend(opts.engine_headers.iter().cloned());
    let engine = emit_cpp::Engine::scan(&scan_dirs);
    Ok(generate_from(files, features, &engine))
}

/// The model, plan and declarations of one run, before anything is written.
pub struct Bindings {
    pub model: model::Model,
    pub plan: plan::Plan,
    pub decls: decls::Decls,
}

impl Bindings {
    pub fn build(files: Vec<model::SourceFile>, features: idl::Features) -> Bindings {
        let model = model::Model::build(files, features);
        let plan = plan::build(&model);
        let decls = decls::build(&model, &plan);
        Bindings { model, plan, decls }
    }

    /// Everything generated for one interface, as one text: its C declarations, its C++ glue functions, its Rust methods
    /// and its coverage entry. Used by the snapshot tests.
    pub fn interface_snapshot(&self, name: &str) -> String {
        snapshot::interface(self, name)
    }
}

/// Generates from already parsed files. `engine` describes the C++ sources the glue is compiled against; it changes only
/// the glue, never the C ABI.
pub fn generate_from(files: Vec<model::SourceFile>, features: idl::Features, engine: &emit_cpp::Engine) -> Output {
    let b = Bindings::build(files, features);
    let (m, plan, decls) = (&b.model, &b.plan, &b.decls);
    let mut files: Vec<(String, String)> = Vec::new();
    files.extend(emit_c::all_headers(m, plan, decls));
    files.extend(emit_cpp::all_glue(m, plan, decls, engine));
    files.extend(emit_rust::all_modules(m, plan, decls));
    files.sort_by(|a, b| a.0.cmp(&b.0));
    let coverage = coverage::report(m, plan);
    let summary = coverage::summary(plan, files.len());
    Output { files, coverage, summary, warnings: m.warnings.clone() }
}

/// The IDL files (relative to `opts.webcore`) that the output depends on; see [`model::Model::input_files`].
pub fn input_files(opts: &Options) -> Result<Vec<String>, Box<dyn std::error::Error>> {
    let features_text = std::fs::read_to_string(&opts.features).map_err(|e| format!("cannot read {}: {e}", opts.features.display()))?;
    let features = idl::Features::from_cmakeconfig(&features_text);
    let files = model::load_tree(&opts.webcore, &features)?;
    let m = model::Model::build(files, features);
    Ok(m.input_files().into_iter().collect())
}

/// Parses IDL text given in memory (used by tests). Each entry is (path below `webkit/Source/WebCore`, text).
pub fn parse_sources(sources: &[(&str, &str)], features: &idl::Features) -> Result<Vec<model::SourceFile>, idl::ParseError> {
    sources.iter().map(|(path, text)| Ok(model::SourceFile { path: path.to_string(), defs: idl::parse(text, path, features)? })).collect()
}

/// Every file below `dir`, sorted (to find files that are no longer generated).
pub fn list_files(dir: &Path) -> Vec<PathBuf> {
    let mut out = Vec::new();
    let mut stack = vec![dir.to_path_buf()];
    while let Some(d) = stack.pop() {
        let Ok(rd) = std::fs::read_dir(&d) else { continue };
        for e in rd.flatten() {
            let p = e.path();
            if p.is_dir() {
                stack.push(p);
            } else {
                out.push(p);
            }
        }
    }
    out.sort();
    out
}
