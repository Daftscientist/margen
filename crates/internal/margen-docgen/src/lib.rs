//! margen-docgen: Margen's documentation, from one source.
//!
//! It reads what each language's binding really has, the descriptions in `docs/reference`, the guides in
//! `docs/site/guides` and the programs in `docs/site/programs` with what they printed, and writes:
//!
//! - the documentation site ([`site`]): the home page, "Learn Margen", and for each language its guides and its
//!   reference, as HTML and as Markdown at the same path, with search;
//! - `llms.txt` and one `llms-full-<language>.txt` for each language, for agents ([`llms`]);
//! - documentation for editors: `.pyi` stubs, TypeScript declarations with JSDoc, Doxygen-commented C and C++
//!   declarations, and `docs.json` with every description keyed by C function, which the bindings consume ([`editor`]).
//!
//! The modules, in the order the data flows. What exists: [`api`] (the WebIDL, through margen-bindgen's own parser and
//! plan) and [`surface`] (the bindings themselves). What we say: [`reference`], [`words`] and [`guides`], kept short by
//! [`limits`]. What runs: [`programs`], [`example`] and [`results`]. Pages: [`page`], [`refpages`], [`status`] and
//! [`home`], with [`markdown`] and [`highlight`]. Outputs: [`site`], [`llms`], [`editor`]. [`lang`] and [`pages`] hold
//! what several of these need to know about a language and about a member.

pub mod api;
pub mod editor;
pub mod example;
pub mod guides;
pub mod highlight;
pub mod home;
pub mod lang;
pub mod library;
pub mod limits;
pub mod llms;
pub mod loading;
pub mod markdown;
pub mod page;
pub mod pages;
pub mod programs;
pub mod reference;
pub mod refpages;
pub mod results;
pub mod site;
pub mod status;
pub mod surface;
pub mod trials;
pub mod words;

use std::collections::{BTreeMap, BTreeSet};
use std::path::{Path, PathBuf};

/// Where the inputs are. [`Inputs::for_checkout`] fills in the defaults for a Margen checkout.
pub struct Inputs {
    /// WebCore source directories with the `.idl` files, read as one tree (as margen-bindgen reads them).
    pub webcore: Vec<PathBuf>,
    /// The engine feature switches (`cmakeconfig.h`).
    pub features: PathBuf,
    /// `docs/reference`: one Markdown file per interface, and `margen.idl`.
    pub reference: PathBuf,
    /// `docs/site`: the guides and the site's theme.
    pub site: PathBuf,
    /// The brand pack (`docs/assets/brand`), whose icons the site uses.
    pub brand: PathBuf,
    /// The repository, for the bindings and the README's tables.
    pub root: PathBuf,
}

impl Inputs {
    /// The default inputs of a checkout at `root`: the same WebIDL tree margen-bindgen reads by default (`webkit/` and the
    /// `native/Source/WebCore` of every crate).
    pub fn for_checkout(root: &Path) -> Inputs {
        let mut webcore = vec![root.join("webkit/Source/WebCore")];
        let mut natives: Vec<PathBuf> = ["crates", "crates/support", "crates/internal"]
            .iter()
            .flat_map(|g| std::fs::read_dir(root.join(g)).map(|rd| rd.flatten().map(|e| e.path().join("native/Source/WebCore")).filter(|p| p.is_dir()).collect::<Vec<_>>()).unwrap_or_default())
            .collect();
        natives.sort();
        webcore.extend(natives);
        Inputs {
            webcore,
            features: root.join("crates/internal/margen-wtf/native/config/cmakeconfig.h"),
            reference: root.join("docs/reference"),
            site: root.join("docs/site"),
            brand: root.join("docs/assets/brand"),
            root: root.to_path_buf(),
        }
    }
}

/// Everything read from the inputs, ready to write any output from.
pub struct Docs {
    pub api: api::Api,
    pub reference: reference::Reference,
    pub words: words::Words,
    /// C only: the strings and errors that every call uses.
    pub library: library::Library,
    pub surface: surface::Surface,
    pub guides: Vec<guides::Guide>,
    pub programs: programs::Programs,
    pub trials: trials::Sources,
    pub examples: results::Results,
    pub facts: status::Facts,
    /// The crates the site names, with a few words about each (`docs/site/crates.tsv`).
    pub crates: Vec<(String, String)>,
    /// The crates that work on their own, as `docs/STATUS.md` says.
    pub standalone: BTreeSet<String>,
    /// The drawings of the guides, by name: the HTML, and what it shows in words (`docs/site/diagrams`).
    pub diagrams: BTreeMap<String, (String, String)>,
}

/// Reads every input. Errors are problems a writer must fix: a description of a member that does not exist, an
/// example that calls a member with the wrong number of arguments, a malformed guide.
pub fn load(inputs: &Inputs) -> Result<Docs, String> {
    let docs = read(inputs)?;
    let problems = check(&docs);
    if !problems.is_empty() {
        return Err(format!("{} problem(s) in the documentation sources:\n  {}", problems.len(), problems.join("\n  ")));
    }
    Ok(docs)
}

/// Reads every input, without looking for problems between them.
pub fn read(inputs: &Inputs) -> Result<Docs, String> {
    let features_text = std::fs::read_to_string(&inputs.features).map_err(|e| format!("cannot read {}: {e}", inputs.features.display()))?;
    let features = margen_bindgen::idl::Features::from_cmakeconfig(&features_text);
    let files = margen_bindgen::model::load_trees(&inputs.webcore, &features).map_err(|e| e.to_string())?;
    let margen_idl_path = inputs.reference.join("margen.idl");
    let margen_idl = std::fs::read_to_string(&margen_idl_path).map_err(|e| format!("cannot read {}: {e}", margen_idl_path.display()))?;
    let mut api = api::Api::build(files, features, &margen_idl)?;
    let reference = reference::Reference::load(&inputs.reference)?;
    let surface = surface::Surface::read(&inputs.root, &api)?;
    api.cpp_names = surface.names_with_arguments(lang::Lang::Cpp);
    let words = words::Words::load(&inputs.reference)?;
    let library = library::Library::load(&inputs.reference, &inputs.root)?;
    let guides = guides::load(&inputs.site.join("guides"))?;
    let programs = programs::Programs::load(&inputs.site.join("programs"))?;
    let readme = inputs.root.join("README.md");
    let facts = status::Facts::read(&std::fs::read_to_string(&readme).map_err(|e| format!("cannot read {}: {e}", readme.display()))?)?;
    let crates = words::pairs(&inputs.site.join("crates.tsv"))?;
    let status = inputs.root.join("docs/STATUS.md");
    let standalone = status::standalone_crates(&std::fs::read_to_string(&status).map_err(|e| format!("cannot read {}: {e}", status.display()))?, &inputs.root);
    let diagrams = diagrams(&inputs.site.join("diagrams"))?;
    let examples = results::Results::load(&programs);
    let trials = trials::Sources::load(&inputs.reference)?;
    Ok(Docs { trials, api, reference, words, library, surface, guides, programs, examples, facts, crates, standalone, diagrams })
}

/// The drawings: each file starts with a comment that says in words what it shows.
fn diagrams(dir: &Path) -> Result<BTreeMap<String, (String, String)>, String> {
    let mut out = BTreeMap::new();
    let Ok(entries) = std::fs::read_dir(dir) else { return Ok(out) };
    for path in entries.flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|e| e == "html")) {
        let text = std::fs::read_to_string(&path).map_err(|e| format!("cannot read {}: {e}", path.display()))?;
        let (words, html) = text.strip_prefix("<!--").and_then(|t| t.split_once("-->")).ok_or_else(|| format!("{}: starts with no <!-- comment --> that says what it shows", path.display()))?;
        out.insert(path.file_stem().unwrap_or_default().to_string_lossy().into_owned(), (html.trim().to_string(), words.split_whitespace().collect::<Vec<_>>().join(" ")));
    }
    Ok(out)
}

/// Checks the descriptions against the API: every described interface and member exists, and every example parses and
/// calls real members with a valid number of arguments.
pub fn check(docs: &Docs) -> Vec<String> {
    let mut problems = Vec::new();
    for page in docs.reference.pages.values() {
        let Some(iface) = docs.api.interfaces.get(&page.interface) else {
            problems.push(format!("{}: no interface {} in the WebIDL or margen.idl", page.path, page.interface));
            continue;
        };
        problems.extend(not_yet(docs, iface, page));
        for (name, d) in &page.members {
            if !iface.members.iter().any(|m| &m.name == name) {
                problems.push(format!("{}: {} has no member {name}", page.path, iface.name));
                continue;
            }
            if let Some(ex) = &d.example {
                if let Err(e) = example::Example::parse(ex).and_then(|e| e.check(&docs.api, &iface.name)) {
                    problems.push(format!("{}: example of {}.{name}: {e}", page.path, iface.name));
                }
            }
        }
        if let Some(ex) = &page.example {
            if let Err(e) = example::Example::parse(ex).and_then(|e| e.check(&docs.api, &iface.name)) {
                problems.push(format!("{}: example of {}: {e}", page.path, iface.name));
            }
        }
    }
    // Every guide is short enough, and names only programs, members and pages that exist.
    for guide in &docs.guides {
        problems.extend(limits::check(guide));
        if let Err(e) = guides::page(docs, guide) {
            problems.push(format!("{}: {e}", guide.source()));
        }
    }
    // The same holds for the pages the tool writes itself.
    for page in site::pages(docs).unwrap_or_default().iter().filter(|p| p.short.as_ref().is_some_and(|s| limits::sentences(s) > limits::INTRO_SENTENCES)) {
        problems.push(format!("{}: \"In short\" has more than {} sentences", page.path, limits::INTRO_SENTENCES));
    }
    problems.extend(status::check_crates(docs));
    problems.extend(refpages::check(docs));
    problems.extend(docs.examples.check(docs));
    problems
}

/// Whether a page of `docs/reference` says "not implemented yet" exactly where the bindings say so: of an interface or a
/// member that no language has. The editor files and the site ask the bindings themselves; this keeps the page true for
/// someone who reads it as it is.
fn not_yet(docs: &Docs, iface: &api::Interface, page: &reference::Page) -> Vec<String> {
    let all = |d: &reference::Description| [&d.text].into_iter().chain(&d.returns).chain(&d.errors).chain(&d.notes).any(|t| t.to_lowercase().contains("not implemented"));
    let who = |built: &dyn Fn(lang::Lang) -> bool| lang::Lang::ALL.into_iter().filter(|l| built(*l)).map(lang::Lang::title).collect::<Vec<_>>().join(", ");
    let compare = |what: &str, have: String, d: &reference::Description, page_says: bool| {
        if !have.is_empty() && all(d) {
            Some(format!("{}: {what} is said to be not implemented, and these languages have it: {have}", page.path))
        } else if have.is_empty() && !page_says && !d.notes.iter().any(|n| n.starts_with(editor::NOT_YET_NOTE)) {
            Some(format!("{}: no language has {what}, so the page must say `Note: {}`", page.path, editor::NOT_YET_NOTE))
        } else {
            None
        }
    };
    let interface = who(&|l| !iface.margen_only || docs.surface.built_interface(l, &iface.name));
    let planned = interface.is_empty();
    let mut problems: Vec<String> = compare(&iface.name, interface, &page.intro, false).into_iter().collect();
    for (name, d) in page.members.iter().filter(|(name, _)| iface.margen_only && iface.members.iter().any(|m| m.name == *name)) {
        // The note at the top of a planned interface is about its members too.
        problems.extend(compare(&format!("{}.{name}", iface.name), who(&|l| docs.surface.built(l, &iface.name, name).is_some()), d, planned));
    }
    problems
}

/// How many words a reader reads: the home page, and the guides of each part of the site.
pub fn word_counts(docs: &Docs, site: &Path) -> Result<Vec<(String, usize)>, String> {
    let path = site.join("theme/home.html");
    let home = std::fs::read_to_string(&path).map_err(|e| format!("cannot read {}: {e}", path.display()))?;
    let words = limits::home_words(&home::fill(docs, &home)?);
    if words > limits::HOME {
        return Err(format!("{}: {words} words, and the limit is {}", path.display(), limits::HOME));
    }
    let mut out = vec![("Home page".to_string(), words)];
    let mut all = words;
    for lang in std::iter::once(None).chain(lang::Lang::SHOWN.map(Some)) {
        let words = docs.guides.iter().filter(|g| g.lang == lang).map(|g| limits::words(&g.body) + limits::words(&g.short)).sum();
        out.push((format!("{} guides", lang.map_or("Learn Margen", lang::Lang::title)), words));
        all += words;
    }
    out.push(("All guides".into(), all));
    Ok(out)
}
