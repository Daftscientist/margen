//! The site, the files for agents and the editor files, built from the fixture (tests/common/mod.rs): the real
//! WebIDL, excerpts of the bindings, a few guides and programs, and bare templates. tests/checkout.rs checks the real
//! site.

mod common;

use margen_docgen::lang::Lang;
use margen_docgen::site;
use std::collections::BTreeMap;
use std::sync::OnceLock;

/// The whole site, built once.
fn files() -> &'static BTreeMap<String, Vec<u8>> {
    static FILES: OnceLock<BTreeMap<String, Vec<u8>>> = OnceLock::new();
    FILES.get_or_init(|| {
        let theme = site::Theme::load(&common::fixture_inputs().site.join("theme")).expect("the theme loads");
        site::build(common::fixture(), &theme, None, &site::Options::default()).expect("the site builds").into_iter().collect()
    })
}

fn text(path: &str) -> String {
    String::from_utf8(files().get(path).unwrap_or_else(|| panic!("{path} is built")).clone()).unwrap()
}

#[test]
fn every_page_is_html_and_markdown_at_the_same_path() {
    common::assert_every_page_has_a_markdown_twin(files());
}

#[test]
fn every_link_leads_somewhere() {
    common::assert_links_lead_somewhere(files());
}

#[test]
fn no_placeholder_is_left() {
    for (path, bytes) in files().iter().filter(|(p, _)| p.ends_with(".html") || p.ends_with(".md")) {
        assert!(!String::from_utf8_lossy(bytes).contains("{{"), "{path} has a placeholder nobody filled");
    }
}

#[test]
fn the_parts_of_the_site() {
    let pages: Vec<&str> = files().keys().filter_map(|p| p.strip_suffix(".md")).collect();
    for page in ["index", "status", "learn/index", "learn/threads", "python/index", "python/install", "python/quickstart", "python/read", "python/reference/index", "python/reference/Element"] {
        assert!(pages.contains(&page), "{page} is built: {pages:?}");
    }
    // A guide for one language is only in that language.
    assert!(pages.contains(&"c/memory") && !pages.contains(&"rust/memory"));
}

#[test]
fn a_reference_lists_what_the_language_has() {
    // Every language has `add`; the excerpts of the Python and the Bun binding lack `contains`.
    for lang in Lang::ALL {
        let page = text(&format!("{}/reference/DOMTokenList.md", lang.slug()));
        assert!(page.contains("{#add}"), "{}: {page}", lang.title());
        assert_eq!(page.contains("{#contains}"), !matches!(lang, Lang::Python | Lang::Bun), "{}: {page}", lang.title());
    }
}

#[test]
fn a_member_has_its_signature_words_result_and_errors() {
    let page = text("python/reference/Element.md");
    for part in [
        "### `get_attribute` {#getAttribute}\n\nReads an attribute.\n",
        "```python\nget_attribute(qualified_name: str) -> str | None\n```",
        "- **Takes:**\n  - `qualified_name`: the name\n",
        // null is said as Python says it.
        "- **Gives:** The value, or `None`.",
        "Example:\n\n```python\nlang = element.get_attribute(\"lang\")\n```\n\nGives:\n\n```text\nlang = \"en\"\n```",
    ] {
        assert!(page.contains(part), "{part:?} is on the page: {page}");
    }
    let tokens = text("python/reference/DOMTokenList.md");
    assert!(tokens.contains("- **Errors:** `margen.DOMSyntaxError` if a token is the empty string."), "{tokens}");
    assert!(text("c/reference/DOMTokenList.md").contains("- **Errors:** `MARGEN_SYNTAX_ERR` if a token is the empty string."));
    // Only C has rules about who releases what.
    assert!(text("c/reference/Element.md").contains("Who owns what:") && !page.contains("Who owns what:"));
}

#[test]
fn a_member_with_an_awaitable_form_names_it() {
    // The awaitable form is part of its member, not a member of its own.
    let python = text("python/reference/Element.md");
    assert!(python.contains("- **Async:** `get_attribute_async` takes the same and does the same."), "{python}");
    assert!(!python.contains("### `get_attribute_async`"));
    assert!(text("bun/reference/Element.md").contains("- **Async:** `getAttributeAsync` "));
    assert!(text("python/reference/Window.md").contains("- **Async:** `batch_async` "));
    assert!(!text("rust/reference/Element.md").contains("**Async:**"));
}

#[test]
fn many_calls_in_one_go_have_a_name_in_each_language_that_can() {
    let has = |lang: &str, signature: &str| {
        let page = text(&format!("{lang}/reference/Window.md"));
        assert!(page.contains(signature), "{lang}: {page}");
    };
    has("python", "\nbatch(function: Callable[[Document], Any]) -> Any\n");
    has("rust", "\nfn batch<R: Send>(&self, f: impl FnOnce(&dom::Document) -> R + Send) -> Result<R, DomException>\n");
    has("cpp", "\ntemplate<typename F> auto batch(F&& f) -> std::invoke_result_t<F&>\n");
    has("c", "\nbool margen_run_on_document_thread(margen_job_fn job, void* context)\n");
    assert!(!text("bun/reference/Window.md").contains("batch"));
}

#[test]
fn a_word_of_html_stays_as_it_is() {
    // `id` is an attribute of HTML here, while `getAttribute` is a member, which C calls something else.
    let page = text("c/reference/Element.md");
    assert!(page.contains("The `id` attribute, with"), "{page}");
    assert!(page.contains("Read it with `margen_element_get_attribute`. Setting it fires no `id` event."), "{page}");
}

#[test]
fn an_error_no_program_can_make_is_not_listed() {
    // Python and Bun find an argument of the wrong kind when the call runs, the other compilers before that.
    let element = |lang: &str| text(&format!("{lang}/reference/Element.md"));
    assert!(element("python").contains("- **Errors:** `TypeError` for an argument of the wrong kind."));
    assert!(!element("rust").contains("of the wrong kind") && !element("cpp").contains("of the wrong kind"));
    assert!(!element("c").contains("The status says"));
}

#[test]
fn a_member_that_fails_has_a_badge_and_no_example() {
    let page = text("python/reference/Element.md");
    let id = page.split("### `id`").nth(1).unwrap().split("###").next().unwrap();
    assert!(id.contains("*Does not work yet.*") && !id.contains("Example:"), "{id}");
    assert!(text("python/reference/Element.html").contains("<a class=\"badge\" href=\"../../status.html#calls-that-do-not-work-yet\">Does not work yet</a>"));
    // It does not count as a call that works.
    assert!(text("python/reference/index.md").contains("6 calls on 3 kinds of object"), "{}", text("python/reference/index.md"));
}

#[test]
fn members_link_the_specification_and_mdn() {
    let page = text("bun/reference/Element.md");
    assert!(page.contains("[Specification](https://dom.spec.whatwg.org/#dom-element-getattribute)"), "the spec anchor of getAttribute");
    assert!(page.contains("[MDN](https://developer.mozilla.org/en-US/docs/Web/API/Element/getAttribute)"));
    // A link given in the description replaces the one found from the IDL file.
    assert!(page.contains("[Specification](https://dom.spec.whatwg.org/#dom-element-id-test)"), "the description's spec link of id");
}

#[test]
fn switching_the_language_keeps_the_page() {
    for l in Lang::ALL {
        let page = text(&format!("{}/reference/Element.html", l.slug()));
        for other in Lang::ALL {
            let link = if l == other { "Element.html".to_string() } else { format!("../../{}/reference/Element.html", other.slug()) };
            assert!(page.contains(&format!("href=\"{link}\" data-lang=\"{}\"", other.slug())), "{} page links {}", l.title(), other.title());
        }
    }
    // A page the other language does not have leads to that language's home.
    assert!(text("c/memory.html").contains("href=\"../rust/index.html\" data-lang=\"rust\" class=\"away\""));
    // The button at the thumb says which language you are in; "Learn Margen" is in none, and has every name for the one you
    // chose before.
    assert!(text("c/memory.html").contains("aria-label=\"Language: C\""));
    assert!(text("learn/threads.html").contains("</svg>Language</span><span data-pick=\"python\">"));
}

#[test]
fn search_finds_a_member_by_its_own_name_and_by_its_web_name() {
    let c = text("c/search.json");
    assert!(c.contains("[\"margen_element_get_attribute\",\"c/reference/Element.html#getAttribute\",\"margen_element\",\"Reads an attribute.\",\"getAttribute\"]"), "{c}");
    let python = text("python/search.json");
    assert!(python.contains("\"python/read.html#set-it\"") && python.contains("\"learn/threads.html\""), "sections and Learn Margen are found: {python}");
    assert!(!python.contains("margen_element"), "nothing of another language is: {python}");
    // The Python excerpt has no `contains`, and the search says so.
    assert_eq!(python.matches("\"contains\"").count(), 1);
    assert!(python.contains("[\"contains\",\"status.html#what-works-in-each-language\",\"Not in Python yet\",\"\",\"\"]"), "{python}");
}

#[test]
fn files_for_agents() {
    let index = text("llms.txt");
    assert!(index.starts_with("# Margen\n"));
    for l in Lang::ALL {
        assert!(index.contains(&format!("llms-full-{}.txt", l.slug())), "llms.txt links the full {} file", l.title());
        let full = text(&format!("llms-full-{}.txt", l.slug()));
        for page in ["learn/threads.md".to_string(), format!("{}/reference/Element.md", l.slug()), format!("{}/quickstart.md", l.slug())] {
            assert!(full.contains(&format!("Page: {page}")), "{page} is in the {} file", l.title());
        }
    }
    assert!(text("llms-full-c.txt").contains("Page: c/memory.md"), "the C memory guide is in the C file");
    assert!(!text("llms-full-python.txt").contains("c/memory"), "and only there");
}

#[test]
fn the_status_page_says_what_works_in_each_language() {
    let page = text("status.md");
    assert!(page.contains("| Read names and attributes | yes | yes | yes | yes | yes |"), "{page}");
    assert!(page.contains("| Find with CSS selectors | not yet | not yet | not yet | not yet | not yet |"), "no excerpt has querySelector: {page}");
    assert!(page.contains("| Paint | Simple pages |"), "the README's table: {page}");
    assert!(page.contains("Measured on 2026-01-02."));
}

#[test]
fn the_home_page_shows_the_programs_that_ran() {
    let home = text("index.html");
    assert!(home.contains("<code data-for=\"python\"><u>open</u>()</code>") && home.contains("data-step=\"tap\""), "{home}");
    // Every language is there from the start, with its file, its code and the way to its pages.
    for lang in Lang::ALL {
        let slug = lang.slug();
        assert_eq!(home.matches(&format!("<code data-for=\"{slug}\">")).count(), 4, "{slug}: {home}");
        assert!(home.contains(&format!("<a class=\"read\" href=\"{slug}/index.html\">Start with {}</a>", lang.title())), "{home}");
    }
    assert!(home.contains("<span class=\"file\">demo.rs</span>"), "{home}");
    assert!(home.contains("1 by 2"), "the size that a program measured");
    // The badges of the tiles: no excerpt takes input from a pointer, the README says "Simple pages" of painting.
    assert!(home.contains("<p><span class=\"badge\">In progress</span></p><p><span class=\"badge\">Simple pages</span></p>"), "{home}");
}

#[test]
fn an_id_used_twice_is_found() {
    let page = |html: &str| vec![("a.html".to_string(), html.as_bytes().to_vec())];
    assert_eq!(site::double_ids(&page("<p id=\"a\"></p><p>&lt;i id=\"a\"&gt;</p><b id=\"b\"></b>")), Vec::<String>::new());
    assert_eq!(site::double_ids(&page("<p id=\"a\"></p><b class=\"x\" id=\"a\"></b>")), ["a.html: the id \"a\" is there twice"]);
}

#[test]
fn a_long_signature_breaks_between_words() {
    let page = text("c/reference/Element.html");
    assert!(page.contains("<span class=\"call\"><span class=\"f\">margen_<wbr>element_<wbr>get_<wbr>attribute</span>(</span><wbr>"), "{page}");
    assert!(text("python/reference/Element.html").contains("<span class=\"to\">-&gt;</span>"));
}

#[test]
fn editor_files_for_every_language() {
    let files = margen_docgen::editor::files(common::fixture());
    let get = |suffix: &str| files.iter().find(|(p, _)| p.ends_with(suffix)).map(|(_, t)| t.clone()).unwrap_or_else(|| panic!("{suffix} is generated"));
    let docs_json = get("docs.json");
    assert!(docs_json.contains("\"margen_dom_token_list_add\""), "docs.json is keyed by C function, for rustdoc");
    let pyi = get("python/margen/__init__.pyi");
    assert!(pyi.contains("def add(self, *tokens: str) -> None:"));
    assert!(pyi.contains("\"\"\"Adds one or more tokens"), "the descriptions are docstrings");
    let ts = get("typescript/margen.d.ts");
    assert!(ts.contains("add(...tokens: string[]): void;"));
    assert!(ts.contains("@see https://dom.spec.whatwg.org/#dom-domtokenlist-add"), "JSDoc links the spec");
    let c = get("c/margen/dom.doxygen.h");
    assert!(c.contains("@brief") || c.contains("Adds one or more tokens"), "Doxygen comments in the C declarations");
    let cpp = get("cpp/margen/margen.hpp");
    assert!(cpp.contains("void add(std::initializer_list<std::string_view> tokens = {});"));
    // What works says nothing of the kind; what is planned does, and a C header has no place for it.
    let comment = |text: &str, declaration: &str| {
        let at = text.find(declaration).unwrap_or_else(|| panic!("{declaration} is declared"));
        text[..at].rsplit("/**").next().unwrap().to_string()
    };
    assert!(!comment(&cpp, "Document document() const;").contains("implemented"));
    assert!(comment(&cpp, "void advance(double milliseconds)").contains("Not implemented yet."));
    assert!(comment(&ts, "advance(milliseconds: number): void;").contains("Not implemented yet."));
    assert!(comment(&ts, "batch(callback: BatchCallback): void;").contains("Not available in Bun."));
    let window = get("c/margen/window.doxygen.h");
    assert!(window.contains("margen_window_document(") && !window.contains("margen_window_advance("), "{window}");
    assert!(window.contains("Window.advance"), "the opening comment names what is planned");
    assert!(!files.iter().any(|(path, _)| path.ends_with("c/margen/window.h")), "that name is the real header's");
}

