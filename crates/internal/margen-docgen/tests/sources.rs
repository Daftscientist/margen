//! The documentation sources: examples written once, guides, the reference files, and the check that keeps them true
//! to the API.

mod common;

use margen_docgen::api::Availability;
use margen_docgen::example::Example;
use margen_docgen::guides;
use margen_docgen::lang::Lang;

fn render(code: &str, iface: &str, lang: Lang) -> String {
    let api = &common::docs().api;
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
    assert!(cpp.contains("auto classes = element.class_list();") && cpp.contains("classes.add({\"card\"});"), "{cpp}");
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
    let api = &common::docs().api;
    let check = |code: &str, iface: &str| Example::parse(code).and_then(|e| e.check(api, iface));
    assert!(check("x = element.getAttribute(\"id\")", "Element").is_ok());
    assert!(check("x = element.noSuchMember", "Element").unwrap_err().contains("has no member noSuchMember"));
    assert!(check("x = element.getAttribute()", "Element").is_err(), "a missing argument is caught");
    assert!(check("x = element.getAttribute", "Element").unwrap_err().contains("call it with ()"));
    assert!(check("x = element.classList.add(\"a\")", "Element").unwrap_err().contains("do not chain"));
}

#[test]
fn a_guide_shows_each_language_its_own_passages() {
    let api = &common::docs().api;
    let g = guides::parse(
        "test",
        "---\ntitle: Test\norder: 1\nsummary: A test.\n---\n\nFor everyone.\n\n::: c\nOnly C.\n:::\n\n```python\nprint(1)\n```\n\n```ts\nconsole.log(1);\n```\n\nSee {{Element.getAttribute}}.\n",
    )
    .unwrap();
    let c = guides::render(api, &g, Lang::C).unwrap();
    assert!(c.contains("For everyone.") && c.contains("Only C.") && !c.contains("print(1)"), "{c}");
    assert!(c.contains("[`margen_element_get_attribute`](../reference/Element.md#getAttribute)"), "{c}");
    let py = guides::render(api, &g, Lang::Python).unwrap();
    assert!(!py.contains("Only C.") && py.contains("print(1)") && !py.contains("console.log"), "{py}");
    assert!(py.contains("[`get_attribute`](../reference/Element.md#getAttribute)"), "{py}");
    assert!(py.contains("*Checked: parsed in CI.*"), "checked blocks say so");
}

#[test]
fn guide_errors_are_reported() {
    let api = &common::docs().api;
    assert!(guides::parse("x", "no front matter").is_err());
    assert!(guides::parse("x", "---\norder: 1\n---\n").unwrap_err().contains("title"));
    let open = guides::parse("x", "---\ntitle: X\n---\n::: c\nnever closed\n").unwrap();
    assert!(guides::render(api, &open, Lang::C).unwrap_err().contains("not closed"));
    let bad = guides::parse("x", "---\ntitle: X\n---\nSee {{Element.noSuchMember}}.\n").unwrap();
    assert!(guides::render(api, &bad, Lang::Rust).unwrap_err().contains("no member"));
}

#[test]
fn the_sources_are_consistent() {
    // Loading runs margen_docgen::check, which fails on a description of a member that does not exist and on an
    // example or guide that does not render. common::docs() loading at all is the test; also make sure the common
    // interfaces are described in full.
    let docs = common::docs();
    assert!(margen_docgen::check(docs).is_empty());
    for iface in [
        "Window", "Document", "Node", "Element", "HTMLElement", "CSSStyleDeclaration", "DOMTokenList", "Event", "EventTarget", "DOMRect", "DOMRectReadOnly", "NodeList",
        "HTMLCollection", "Style", "Layout", "Load", "boxlayout", "paintlist", "pixpaint", "fonts",
    ] {
        // Every member Margen exposes or designs; the ones the engine does not have are listed as not available.
        let i = &docs.api.interfaces[iface];
        let page = &docs.reference.pages[iface];
        let missing: Vec<&str> = i.members.iter().filter(|m| !matches!(m.availability, Availability::Skipped { .. }) && page.member(&m.name).is_none()).map(|m| m.name.as_str()).collect();
        assert!(missing.is_empty(), "{iface}: not described: {missing:?}");
    }
}
