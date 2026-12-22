//! margen-docgen: Margen's API documentation, from one source.
//!
//! It reads the WebIDL that margen-bindgen reads (through margen-bindgen's own parser, model and binding plan, so every
//! C function and every skip reason is the generator's), the Margen-only API in `docs/reference/margen.idl`, the
//! descriptions in `docs/reference/*.md` and the guides in `docs/site/guides/*.md`, and writes:
//!
//! - the documentation site: for each of the five languages, a reference page per interface and the guides, as HTML and
//!   as plain Markdown at the same path, with search and a language switcher ([`site`]);
//! - `llms.txt` and one `llms-full-<language>.txt` per language, for agents ([`llms`]);
//! - documentation for editors: `.pyi` stubs, TypeScript declarations with JSDoc, Doxygen-commented C and C++
//!   declarations, and `docs.json` with every description keyed by C function, which the bindings consume ([`editor`]).
//!
//! The modules, in the order the data flows: [`api`] (what exists), [`reference`] (what we say about it), [`lang`]
//! (signatures in each language), [`example`] (examples written once, shown in each language), [`pages`] (reference
//! pages), [`guides`], [`markdown`] and [`highlight`] (Markdown to HTML), [`site`], [`llms`], [`editor`].

pub mod api;
pub mod editor;
pub mod example;
pub mod guides;
pub mod highlight;
pub mod lang;
pub mod llms;
pub mod markdown;
pub mod pages;
pub mod reference;
pub mod site;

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
    /// The brand pack (`docs/assets/brand`): fonts, logos and favicons copied into the site.
    pub brand: PathBuf,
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
        }
    }
}

/// Everything read from the inputs, ready to write any output from.
pub struct Docs {
    pub api: api::Api,
    pub reference: reference::Reference,
    pub guides: Vec<guides::Guide>,
}

/// Reads every input. Errors are problems a writer must fix: a description of a member that does not exist, an
/// example that calls a member with the wrong number of arguments, a malformed guide.
pub fn load(inputs: &Inputs) -> Result<Docs, String> {
    let features_text = std::fs::read_to_string(&inputs.features).map_err(|e| format!("cannot read {}: {e}", inputs.features.display()))?;
    let features = margen_bindgen::idl::Features::from_cmakeconfig(&features_text);
    let files = margen_bindgen::model::load_trees(&inputs.webcore, &features).map_err(|e| e.to_string())?;
    let margen_idl_path = inputs.reference.join("margen.idl");
    let margen_idl = std::fs::read_to_string(&margen_idl_path).map_err(|e| format!("cannot read {}: {e}", margen_idl_path.display()))?;
    let api = api::Api::build(files, features, &margen_idl)?;
    let reference = reference::Reference::load(&inputs.reference)?;
    let guides = guides::load(&inputs.site.join("guides"))?;
    let docs = Docs { api, reference, guides };
    let problems = check(&docs);
    if !problems.is_empty() {
        return Err(format!("{} problem(s) in the documentation sources:\n  {}", problems.len(), problems.join("\n  ")));
    }
    Ok(docs)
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
    // Every guide renders in every language it is for: its `{{...}}` links name real members and its `example`
    // blocks call real members with the right number of arguments.
    for g in &docs.guides {
        for lang in &g.languages {
            if let Err(e) = guides::render(&docs.api, g, *lang) {
                problems.push(format!("docs/site/guides/{}.md ({}): {e}", g.slug, lang.title()));
                break;
            }
        }
    }
    problems
}
