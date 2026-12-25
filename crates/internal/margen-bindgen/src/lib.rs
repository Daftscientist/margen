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
pub mod emit_api;
pub mod emit_c;
pub mod emit_cpp;
pub mod emit_hpp;
pub mod emit_js;
pub mod emit_python;
pub mod emit_python_native;
pub mod emit_rust;
pub mod groups;
pub mod idl;
pub mod model;
pub mod naming;
pub mod plan;
pub mod scope;
mod snapshot;
#[cfg(test)]
mod tests;
pub mod types;

use std::path::{Path, PathBuf};

/// Where the generator reads its inputs.
pub struct Options {
    /// The WebCore source directories holding the `.idl` files: `webkit/Source/WebCore` for files no crate owns, and
    /// the `native/Source/WebCore` of each crate that owns some. Together they are one tree; see [`model::load_trees`].
    pub webcore: Vec<PathBuf>,
    /// The engine's feature switches (`cmakeconfig.h`), for `#if ENABLE(...)` blocks and `[Conditional]`.
    pub features: PathBuf,
    /// More directories with engine headers (generated ones such as `HTMLElementTypeHelpers.h`), scanned together with
    /// the `webcore` directories so the glue includes only headers that exist.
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
    let files = model::load_trees(&opts.webcore, &features)?;
    let mut scan_dirs = opts.webcore.clone();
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
    files.extend(emit_hpp::all(m, plan, decls));
    files.extend(emit_api::all(m, plan, decls));
    files.extend(with_licence("#", emit_python::all(m, plan, decls)));
    files.extend(with_licence("//", emit_python_native::all(&scope::Scope::new(m, plan, decls))));
    files.extend(with_licence("//", emit_js::all(&scope::Scope::new(m, plan, decls), decls)));
    files.sort_by(|a, b| a.0.cmp(&b.0));
    let coverage = coverage::report(m, plan);
    let summary = coverage::summary(plan, files.len());
    Output { files, coverage, summary, warnings: m.warnings.clone() }
}

/// The IDL files (relative to the `opts.webcore` directory that holds each) that the output depends on; see [`model::Model::input_files`].
pub fn input_files(opts: &Options) -> Result<Vec<String>, Box<dyn std::error::Error>> {
    let features_text = std::fs::read_to_string(&opts.features).map_err(|e| format!("cannot read {}: {e}", opts.features.display()))?;
    let features = idl::Features::from_cmakeconfig(&features_text);
    let files = model::load_trees(&opts.webcore, &features)?;
    let m = model::Model::build(files, features);
    Ok(m.input_files().into_iter().collect())
}

/// Copies the IDL files that the output depends on (see [`input_files`]) below `dest`, keeping their relative paths, and
/// returns how many. `dest` is emptied first. The generator's tests read this copy because the remote builder receives
/// only `crates/`, not `webkit/`.
pub fn copy_inputs(opts: &Options, dest: &Path) -> Result<usize, Box<dyn std::error::Error>> {
    let names = input_files(opts)?;
    if dest.is_dir() {
        std::fs::remove_dir_all(dest)?;
    }
    for name in &names {
        let from = opts.webcore.iter().map(|root| root.join(name)).find(|p| p.is_file()).ok_or_else(|| format!("{name} is in none of the WebCore directories"))?;
        let to = dest.join(name);
        if let Some(parent) = to.parent() {
            std::fs::create_dir_all(parent)?;
        }
        std::fs::copy(&from, &to)?;
    }
    Ok(names.len())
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

/// The files with the licence notice as their first line, a comment that starts with `comment` in their language.
fn with_licence(comment: &str, files: Vec<(String, String)>) -> impl Iterator<Item = (String, String)> + '_ {
    files.into_iter().map(move |(path, text)| (path, format!("{comment} {}\n{text}", emit_c::LICENCE)))
}
