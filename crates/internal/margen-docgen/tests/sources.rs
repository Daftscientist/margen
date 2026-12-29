//! The documentation sources: examples written once, guides, the reference files, and the check that keeps them true
//! to the API.
//!
//! They read the fixture (tests/common/mod.rs); tests/checkout.rs checks the real sources the same way.

mod common;

use margen_docgen::example::Example;
use margen_docgen::guides;
use margen_docgen::lang::Lang;

fn render(code: &str, iface: &str, lang: Lang) -> String {
    let api = &common::fixture().api;
    Example::parse(code).and_then(|e| e.resolve(api, iface)).map(|r| r.render(api, lang).trim_end().to_string()).unwrap_or_else(|e| panic!("{e}"))
}

#[test]
fn an_example_in_every_language() {
    let code = "classes = element.classList\nclasses.add(\"card\")\nopen = classes.contains(\"open\")";
    assert_eq!(render(code, "DOMTokenList", Lang::Python), "classes = element.class_list\nclasses.add(\"card\")\nopen = classes.contains(\"open\")");
    assert_eq!(render(code, "DOMTokenList", Lang::Bun), "const classes = element.classList;\nclasses.add(\"card\");\nconst open = classes.contains(\"open\");");
    let rust = render(code, "DOMTokenList", Lang::Rust);
    assert!(rust.contains("let classes = element.class_list();"), "{rust}");
    assert!(rust.contains("classes.add(&[\"card\"])?;"), "{rust}");
    let cpp = render(code, "DOMTokenList", Lang::Cpp);
    assert!(cpp.contains("auto classes = element.class_list();") && cpp.contains("classes.add({ \"card\" });"), "{cpp}");
    // C spells out ownership: the list is released, every status is checked.
    let c = render(code, "DOMTokenList", Lang::C);
    assert!(c.contains("classes = margen_element_class_list(element);"), "{c}");
    assert!(c.contains("margen_dom_token_list_release(classes);"), "{c}");
    assert!(c.contains("if (status != MARGEN_OK)\n        goto done;"), "{c}");
}

#[test]
fn variables_are_named_as_each_language_names_them() {
    // `type` is a Rust keyword; the variable gets an underscore there and only there.
    let code = "type = event.type";
    assert!(render(code, "Event", Lang::Rust).starts_with("let type_ = event.type_();"));
    assert!(render(code, "Event", Lang::Python).starts_with("type = event.type"));
    assert!(render(code, "Event", Lang::Bun).starts_with("const type = event.type;"));
    assert_eq!(margen_docgen::example::var_ident(Lang::Python, "class"), "class_");
    assert_eq!(margen_docgen::example::var_ident(Lang::Cpp, "textContent"), "text_content");
    assert_eq!(margen_docgen::example::var_ident(Lang::Bun, "textContent"), "textContent");
}

#[test]
fn examples_are_checked_against_the_api() {
    let api = &common::fixture().api;
    let check = |code: &str, iface: &str| Example::parse(code).and_then(|e| e.check(api, iface));
    assert!(check("x = element.getAttribute(\"id\")", "Element").is_ok());
    assert!(check("x = element.noSuchMember", "Element").unwrap_err().contains("has no member noSuchMember"));
    assert!(check("x = element.getAttribute()", "Element").is_err(), "a missing argument is caught");
    assert!(check("x = element.getAttribute", "Element").unwrap_err().contains("call it with ()"));
    assert!(check("x = element.classList.add(\"a\")", "Element").unwrap_err().contains("do not chain"));
}

fn guide(lang: Option<Lang>, body: &str) -> guides::Guide {
    guides::parse(lang, "test", &format!("---\ntitle: Test\nsummary: A test.\nshort: It is short.\n---\n\n{body}\n")).unwrap()
}

/// A guide's page as Markdown, or what is wrong with it.
fn page(lang: Option<Lang>, body: &str) -> Result<String, String> {
    guides::page(common::fixture(), &guide(lang, body)).map(|p| p.markdown())
}

#[test]
fn a_guide_names_members_as_its_language_does() {
    let c = page(Some(Lang::C), "See {{Element.getAttribute}}.").unwrap();
    assert!(c.contains("[`margen_element_get_attribute`](reference/Element.md#getAttribute)"), "{c}");
    let py = page(Some(Lang::Python), "See {{Element.getAttribute}} and {{Element}}.").unwrap();
    assert!(py.contains("[`get_attribute`](reference/Element.md#getAttribute) and [`Element`](reference/Element.md)"), "{py}");
    let cpp = page(Some(Lang::Cpp), "See {{Element.id=}}.").unwrap();
    assert!(cpp.contains("[`set_id`](reference/Element.md#id)"), "{cpp}");
}

#[test]
fn a_guide_shows_a_program_with_what_it_printed() {
    let py = page(Some(Lang::Python), "{{program read}}").unwrap();
    assert!(py.contains("```python\nprint(\"read\")\n```") && py.contains("Prints:\n\n```text\nread in python\n```"), "{py}");
    assert!(!py.contains("SPDX"), "the licence header is not shown: {py}");
}

#[test]
fn a_guide_cannot_promise_what_a_language_lacks() {
    // C has DOMTokenList.contains; Python does not.
    assert!(page(Some(Lang::C), "{{DOMTokenList.contains}}").is_ok());
    assert!(page(Some(Lang::Python), "See {{DOMTokenList.contains}}.").unwrap_err().contains("Python does not have it"));
    assert!(page(Some(Lang::Python), "See {{Element.noSuchMember}}.").unwrap_err().contains("does not have it"));
    // "Learn Margen" knows no language, so it cannot name a member or show a program.
    assert!(page(None, "See {{Element.getAttribute}}.").unwrap_err().contains("cannot name a member"));
    assert!(page(None, "{{program read}}").unwrap_err().contains("only a language's guide"));
}

#[test]
fn guide_errors_are_reported() {
    assert!(guides::parse(None, "x", "no front matter").is_err());
    assert!(guides::parse(None, "x", "---\norder: 1\n---\n").unwrap_err().contains("title"));
    assert!(guides::parse(None, "x", "---\ntitle: X\nsummary: Y.\n---\n").unwrap_err().contains("short"));
    assert!(guides::parse(None, "x", "---\ntitle: X\ncolour: red\n---\n").unwrap_err().contains("unknown front matter"));
    assert!(page(Some(Lang::Rust), "{{program no-such-program}}").unwrap_err().contains("there is none"));
    assert!(page(Some(Lang::Rust), "See [this](nowhere.md).").unwrap_err().contains("no such guide"));
    assert!(page(Some(Lang::Rust), "See {{Element").unwrap_err().contains("without"));
}

#[test]
fn an_example_reaches_a_page_only_if_it_ran() {
    let docs = common::fixture();
    let (code, result) = docs.examples.shown(Lang::Python, "Element", "getAttribute").expect("it ran");
    assert_eq!((code.as_str(), result.as_str()), ("lang = element.get_attribute(\"lang\")", "lang = \"en\""), "without the line that prints the result");
    assert_eq!(docs.examples.shown(Lang::Python, "Element", "id"), None, "it stopped with an error");
    assert_eq!(docs.examples.failure(Lang::Python, "Element", "id"), Some(margen_docgen::results::Failure::Broken));
    assert_eq!(docs.examples.shown(Lang::Rust, "Element", "getAttribute"), None, "it was never run in Rust");
}

#[test]
fn loading_checks_the_descriptions_against_the_api() {
    // The fixture loads, so it passed the check.
    assert!(margen_docgen::check(common::fixture()).is_empty());
    // A description of a member that does not exist, and an example that calls one wrongly, stop the load.
    let dir = std::env::temp_dir().join(format!("margen-docgen-test-{}-reference", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).unwrap();
    for file in ["margen.idl", "interfaces.tsv", "groups.tsv", "members.tsv", "params.tsv"] {
        std::fs::copy(common::crate_dir().join("tests/fixture/reference").join(file), dir.join(file)).unwrap();
    }
    let page = "---\ninterface: Element\n---\n\n# Element\n\nAn element.\n\n## noSuchMember\n\nNot there.\n\n## getAttribute\n\nReads one.\n\n```example\nx = element.getAttribute()\n```\n";
    std::fs::write(dir.join("Element.md"), page).unwrap();
    let inputs = margen_docgen::Inputs { reference: dir.clone(), ..common::fixture_inputs() };
    let err = margen_docgen::load(&inputs).err().expect("the load fails");
    let _ = std::fs::remove_dir_all(&dir);
    // Without a description or a short sentence, a member of a page is a problem too.
    assert!(err.contains("no sentence for DOMTokenList.add"), "{err}");
    assert!(err.contains("Element has no member noSuchMember"), "{err}");
    assert!(err.contains("example of Element.getAttribute"), "{err}");
}

#[test]
fn the_list_of_crates_follows_the_status() {
    let status = std::fs::read_to_string(common::fixture_inputs().root.join("docs/STATUS.md")).unwrap();
    let alone = |text: &str| margen_docgen::status::standalone_crates(text, &common::fixture_inputs().root).into_iter().collect::<Vec<_>>();
    // `markdom` runs in the whole engine only, and `pagerun` is planned.
    assert_eq!(alone(&status), ["domtree"]);
    // When a crate begins to work on its own, the list on the site must follow.
    assert_eq!(alone(&status.replace("In the whole engine", "Works on its own")), ["domtree", "markdom"]);
}

/// The problems that `margen-docgen check` finds when the fixture's page of `Window` is written differently.
fn problems_with(change: impl Fn(&mut margen_docgen::reference::Page)) -> Vec<String> {
    let mut docs = margen_docgen::read(&common::fixture_inputs()).expect("the fixture is read");
    change(docs.reference.pages.get_mut("Window").expect("the fixture describes Window"));
    margen_docgen::check(&docs)
}

fn notes<'a>(page: &'a mut margen_docgen::reference::Page, member: &str) -> &'a mut Vec<String> {
    &mut page.members.iter_mut().find(|(name, _)| name == member).expect(member).1.notes
}

#[test]
fn a_page_says_not_implemented_exactly_where_it_is_true() {
    assert_eq!(problems_with(|_| ()), Vec::<String>::new());
    // `document` works in every language.
    let wrong = problems_with(|page| notes(page, "document").push("not implemented yet.".into()));
    assert_eq!(wrong.len(), 1, "{wrong:?}");
    assert!(wrong[0].contains("Window.document is said to be not implemented, and these languages have it: "), "{wrong:?}");
    // No language of the fixture has `advance`.
    let missing = problems_with(|page| notes(page, "advance").clear());
    assert_eq!(missing.len(), 1, "{missing:?}");
    assert!(missing[0].contains("no language has Window.advance"), "{missing:?}");
}
