//! The documentation site: every page as HTML and as Markdown at the same path, per language, with navigation, search
//! and a language switcher that keeps your place.
//!
//! ```text
//! index.html, index.md                 the home page: what Margen is, pick a language
//! <lang>/index.html, .md               the language's home: its guides and the reference
//! <lang>/guides/<guide>.html, .md
//! <lang>/reference/index.html, .md     every interface, by package
//! <lang>/reference/coverage.html, .md  how much is described
//! <lang>/reference/<Interface>.html, .md
//! <lang>/search.json                   the search index of the language
//! llms.txt, llms-full-<lang>.txt       for agents (see crate::llms)
//! assets/                              the theme (docs/site/theme) and the brand pack's fonts and logos
//! ```
//!
//! The page template, style sheet and script are in `docs/site/theme`; this module fills the template.

use crate::api::Interface;
use crate::lang::{self, Lang};
use crate::markdown::{self, escape, Heading};
use crate::{guides, llms, pages, Docs};
use margen_bindgen::groups;
use std::fmt::Write;
use std::path::Path;

/// One output file: path relative to the site root, and its bytes.
pub type File = (String, Vec<u8>);

/// The theme: the page template, style sheet and script (from `docs/site/theme`).
pub struct Theme {
    pub template: String,
    pub css: String,
    pub js: String,
}

impl Theme {
    pub fn load(dir: &Path) -> Result<Theme, String> {
        let read = |n: &str| std::fs::read_to_string(dir.join(n)).map_err(|e| format!("cannot read {}: {e}", dir.join(n).display()));
        Ok(Theme { template: read("page.html")?, css: read("site.css")?, js: read("site.js")? })
    }
}

/// A page before it is put into the template.
pub struct Page {
    /// Path relative to the site root, without extension (`python/reference/Element`).
    pub path: String,
    pub lang: Option<Lang>,
    pub title: String,
    pub description: String,
    pub markdown: String,
    /// Which section of the navigation it belongs to (for highlighting): a guide slug or an interface name.
    pub nav_key: String,
}

fn root_of(path: &str) -> String {
    "../".repeat(path.matches('/').count())
}

/// The sidebar of a language: guides, then the reference by package.
fn nav(docs: &Docs, lang: Lang, current: &str, root: &str) -> String {
    let mut o = String::new();
    let l = lang.slug();
    let cls = |key: &str| if key == current { " aria-current=\"page\" class=\"current\"" } else { "" };
    let _ = writeln!(o, "<p class=\"nav-title\">Guides</p>\n<ul>");
    let _ = writeln!(o, "<li><a href=\"{root}{l}/index.html\"{}>Overview</a></li>", cls("index"));
    for g in docs.guides.iter().filter(|g| g.languages.contains(&lang)) {
        let _ = writeln!(o, "<li><a href=\"{root}{l}/guides/{}.html\"{}>{}</a></li>", g.slug, cls(&g.slug), escape(&g.title));
    }
    let _ = writeln!(o, "</ul>\n<p class=\"nav-title\">Reference</p>\n<ul>");
    let _ = writeln!(o, "<li><a href=\"{root}{l}/reference/index.html\"{}>All interfaces</a></li>", cls("reference-index"));
    let _ = writeln!(o, "<li><a href=\"{root}{l}/reference/coverage.html\"{}>Coverage</a></li>\n</ul>", cls("coverage"));
    let section = |o: &mut String, title: &str, list: Vec<&Interface>| {
        let open = list.iter().any(|i| i.name == current);
        let _ = writeln!(o, "<details{}><summary>{}</summary>\n<ul>", if open { " open" } else { "" }, escape(title));
        for i in list {
            let _ = writeln!(o, "<li><a href=\"{root}{l}/reference/{0}.html\"{1}>{0}</a></li>", i.name, cls(&i.name));
        }
        let _ = writeln!(o, "</ul>\n</details>");
    };
    let own: Vec<&Interface> = docs.api.interfaces.values().filter(|i| i.margen_only).collect();
    section(&mut o, "Margen: window, engines, output", own);
    for g in groups::all().skip(1) {
        let list: Vec<&Interface> = docs.api.interfaces.values().filter(|i| i.group == Some(g)).collect();
        if !list.is_empty() {
            section(&mut o, groups::info(g).title, list);
        }
    }
    o
}

fn toc(headings: &[Heading], reference: bool) -> String {
    let shown: Vec<&Heading> = headings.iter().filter(|h| h.level == 2 || (h.level == 3 && !reference)).collect();
    if shown.len() < 2 {
        return String::new();
    }
    let mut o = String::from("<p class=\"nav-title\">On this page</p>\n<ul>\n");
    for h in shown {
        let _ = writeln!(o, "<li class=\"toc-{}\"><a href=\"#{}\">{}</a></li>", h.level, escape(&h.id), escape(&h.text));
    }
    o.push_str("</ul>\n");
    o
}

/// The language switcher: every language, the current one selected; the script keeps the page and the anchor.
fn switcher(current: Option<Lang>) -> String {
    let mut o = String::from("<label class=\"switch\"><span class=\"visually-hidden\">Language</span><select id=\"lang\" aria-label=\"Language\">\n");
    if current.is_none() {
        o.push_str("<option value=\"\" selected>Choose a language</option>\n");
    }
    for l in Lang::ALL {
        let sel = if Some(l) == current { " selected" } else { "" };
        let _ = writeln!(o, "<option value=\"{}\"{sel}>{}</option>", l.slug(), l.title());
    }
    o.push_str("</select></label>");
    o
}

/// The languages a page path exists in (guides can be for one language only).
fn languages_of(docs: &Docs, rest: &str) -> Vec<Lang> {
    if let Some(slug) = rest.strip_prefix("guides/") {
        if let Some(g) = docs.guides.iter().find(|g| g.slug == slug) {
            return g.languages.clone();
        }
    }
    Lang::ALL.to_vec()
}

/// Puts a page into the template.
pub fn html_page(docs: &Docs, theme: &Theme, page: &Page) -> String {
    let root = root_of(&page.path);
    let rendered = markdown::render(&page.markdown);
    let reference = page.path.contains("/reference/");
    let (nav_html, rest) = match page.lang {
        Some(l) => (nav(docs, l, &page.nav_key, &root), page.path.split_once('/').map(|x| x.1.to_string()).unwrap_or_default()),
        // The home page and the 404 page belong to no language: their sidebar is the list of languages.
        None => {
            let items: String = Lang::ALL.iter().map(|l| format!("<li><a href=\"{root}{}/index.html\">{}</a></li>", l.slug(), l.title())).collect();
            (format!("<p class=\"nav-title\">Languages</p><ul>{items}</ul>"), String::new())
        }
    };
    let langs: Vec<&str> = languages_of(docs, &rest).iter().map(|l| l.slug()).collect();
    let file = page.path.rsplit('/').next().unwrap_or("index");
    theme
        .template
        .replace("{{title}}", &escape(&page.title))
        .replace("{{description}}", &escape(&page.description))
        .replace("{{root}}", &root)
        .replace("{{lang}}", page.lang.map(|l| l.slug()).unwrap_or(""))
        .replace("{{lang_title}}", page.lang.map(|l| l.title()).unwrap_or(""))
        .replace("{{path}}", &escape(&rest))
        .replace("{{langs}}", &langs.join(" "))
        .replace("{{md}}", &format!("{file}.md"))
        .replace("{{switcher}}", &switcher(page.lang))
        .replace("{{nav}}", &nav_html)
        .replace("{{toc}}", &toc(&rendered.headings, reference))
        .replace("{{content}}", &rendered.html)
}

/// The home page.
fn home(docs: &Docs) -> String {
    let (desc, all) = pages::coverage_totals(docs);
    let mut o = String::new();
    let _ = writeln!(
        o,
        "# Margen API documentation\n\nMargen is a native, modular layout engine: HTML and CSS without the browser. You create a `Window` from your content, choose the engines it runs, and from then on use the web's own DOM and CSSOM, from Rust, C, C++, Python or Bun. Then you take the output you need: the box tree, a display list or pixels.\n"
    );
    let _ = writeln!(o, "## Choose your language\n\n| Language | Start here | Reference |\n|---|---|---|");
    for l in Lang::ALL {
        let _ = writeln!(o, "| **{}** | [Getting started]({}/guides/getting-started.md) | [Reference]({}/reference/index.md) |", l.title(), l.slug(), l.slug());
    }
    let _ = writeln!(
        o,
        "\nEvery page exists in every language at the same place: `/<language>/reference/<Interface>` for an interface and `#<member>` for a member, so the language switcher at the top keeps your place.\n"
    );
    let _ = writeln!(
        o,
        "## What works today\n\nThe web APIs come from WebKit's WebIDL through Margen's generator: every member marked *available* has a generated C function that every language wraps. The bindings are tested against a test double, not yet against the real engine. `Window`, the engines and the output functions are designed and documented here, but not implemented yet. {desc} of {all} callable members have a description of their own so far; see [coverage](rust/reference/coverage.md).\n"
    );
    let _ = writeln!(
        o,
        "## For agents\n\nEvery page is also plain Markdown: replace `.html` with `.md`. [llms.txt](llms.txt) indexes them, and `llms-full-<language>.txt` holds the whole reference of one language in one file: {}.\n",
        Lang::ALL.iter().map(|l| format!("[{}](llms-full-{}.txt)", l.title(), l.slug())).collect::<Vec<_>>().join(", ")
    );
    o
}

/// The home page of one language.
fn lang_home(docs: &Docs, lang: Lang) -> String {
    let mut o = String::new();
    let _ = writeln!(o, "# Margen for {}\n", lang.title());
    let _ = writeln!(o, "{}\n", lang_intro(lang));
    let _ = writeln!(o, "## Guides\n\n| Guide | What it covers |\n|---|---|");
    for g in docs.guides.iter().filter(|g| g.languages.contains(&lang)) {
        let _ = writeln!(o, "| [{}](guides/{}.md) | {} |", g.title, g.slug, g.summary);
    }
    let _ = writeln!(
        o,
        "\n## Reference\n\n[All interfaces](reference/index.md), by package, with what is available and what is described. Start with {}, {}, {}, {} and {}.\n",
        link_iface(lang, "Window"),
        link_iface(lang, "Document"),
        link_iface(lang, "Element"),
        link_iface(lang, "Node"),
        link_iface(lang, "CSSStyleDeclaration")
    );
    o
}

fn link_iface(lang: Lang, name: &str) -> String {
    format!("[`{}`](reference/{name}.md)", lang::type_name(lang, name))
}

pub fn lang_intro(lang: Lang) -> &'static str {
    match lang {
        Lang::Rust => "Safe Rust over the C ABI: handles that release themselves, `Result<T, DomException>` for everything that can fail, `&str` in and `String` out, and every handle `Send + Sync`.",
        Lang::C => "The C ABI itself: the layer every other language is built on. It is the hard one: you own and must release every handle and free every string you are given, errors are status codes you must check, and nothing is freed for you. Read the [memory guide](guides/c-memory.md) first, and use C++ if you can.",
        Lang::Cpp => "A header-only C++20 layer over the C API: RAII handles, `margen::DomException` for errors, `std::string_view` in and `std::string` out. It costs nothing over C and frees everything for you.",
        Lang::Python => "Python with the web's API in snake_case: properties for attributes, `DOMException` subclasses for errors, `None` for null, and `.pyi` stubs for your editor.",
        Lang::Bun => "JavaScript on Bun with exactly the web's names and shapes: `document.querySelector`, `element.classList.add`, `DOMException`. TypeScript declarations match `lib.dom.d.ts`.",
    }
}

/// Every page of the site, as Markdown, before rendering.
pub fn pages(docs: &Docs) -> Result<Vec<Page>, String> {
    let mut out = Vec::new();
    out.push(Page {
        path: "index".into(),
        lang: None,
        title: "Margen API documentation".into(),
        description: "The API of Margen, a native layout engine, in Rust, C, C++, Python and Bun.".into(),
        markdown: home(docs),
        nav_key: "home".into(),
    });
    for lang in Lang::ALL {
        let l = lang.slug();
        out.push(Page {
            path: format!("{l}/index"),
            lang: Some(lang),
            title: format!("Margen for {}", lang.title()),
            description: lang_intro(lang).into(),
            markdown: lang_home(docs, lang),
            nav_key: "index".into(),
        });
        for g in docs.guides.iter().filter(|g| g.languages.contains(&lang)) {
            out.push(Page {
                path: format!("{l}/guides/{}", g.slug),
                lang: Some(lang),
                title: format!("{} ({})", g.title, lang.title()),
                description: g.summary.clone(),
                markdown: guides::render(&docs.api, g, lang)?,
                nav_key: g.slug.clone(),
            });
        }
        out.push(Page {
            path: format!("{l}/reference/index"),
            lang: Some(lang),
            title: format!("Reference ({})", lang.title()),
            description: "Every interface Margen exposes.".into(),
            markdown: pages::reference_index(docs, lang),
            nav_key: "reference-index".into(),
        });
        out.push(Page {
            path: format!("{l}/reference/coverage"),
            lang: Some(lang),
            title: format!("Coverage ({})", lang.title()),
            description: "How much of the API is described.".into(),
            markdown: pages::coverage_page(docs),
            nav_key: "coverage".into(),
        });
        for iface in docs.api.interfaces.values() {
            out.push(Page {
                path: format!("{l}/reference/{}", iface.name),
                lang: Some(lang),
                title: format!("{} ({})", iface.name, lang.title()),
                description: pages::summary_of(docs, iface),
                markdown: pages::interface_page(docs, lang, iface),
                nav_key: iface.name.clone(),
            });
        }
    }
    Ok(out)
}

fn json_str(s: &str) -> String {
    let mut o = String::from("\"");
    for c in s.chars() {
        match c {
            '"' => o.push_str("\\\""),
            '\\' => o.push_str("\\\\"),
            '\n' => o.push_str("\\n"),
            c if (c as u32) < 0x20 => {
                let _ = write!(o, "\\u{:04x}", c as u32);
            }
            c => o.push(c),
        }
    }
    o.push('"');
    o
}

pub fn json_string(s: &str) -> String {
    json_str(s)
}

/// The search index of a language: interfaces, members and guide sections, as JSON.
pub fn search_index(docs: &Docs, lang: Lang) -> Result<String, String> {
    let mut entries: Vec<String> = Vec::new();
    let mut push = |title: &str, url: &str, kind: &str, summary: &str| {
        let s: String = markdown::plain(summary).chars().take(140).collect();
        entries.push(format!("{{\"t\":{},\"u\":{},\"k\":{},\"s\":{}}}", json_str(title), json_str(url), json_str(kind), json_str(&s)));
    };
    for g in docs.guides.iter().filter(|g| g.languages.contains(&lang)) {
        push(&g.title, &format!("guides/{}.html", g.slug), "guide", &g.summary);
        let md = guides::render(&docs.api, g, lang)?;
        for h in markdown::render(&md).headings.iter().filter(|h| h.level == 2) {
            push(&format!("{}: {}", g.title, h.text), &format!("guides/{}.html#{}", g.slug, h.id), "guide", "");
        }
    }
    for i in docs.api.interfaces.values() {
        let page = docs.reference.pages.get(&i.name);
        let tname = lang::type_name(lang, &i.name);
        let title = if tname == i.name { i.name.clone() } else { format!("{} ({tname})", i.name) };
        push(&title, &format!("reference/{}.html", i.name), "interface", &pages::summary_of(docs, i));
        for m in &i.members {
            if matches!(m.availability, crate::api::Availability::Skipped { .. }) {
                continue;
            }
            let summary = page.and_then(|p| p.member(&m.name)).map(|d| d.summary()).unwrap_or_default();
            let name = lang::qualified_name(lang, i, m);
            let web = format!("{}.{}", i.name, m.name);
            let title = if markdown::plain(&name) == web { name } else { format!("{name} ({web})") };
            push(&title, &format!("reference/{}.html#{}", i.name, m.name), m.kind.section(), &summary);
        }
    }
    Ok(format!("[\n{}\n]\n", entries.join(",\n")))
}

/// Builds the whole site. `brand` is the brand pack directory (fonts, logos, favicons), copied into `assets/`.
pub fn build(docs: &Docs, theme: &Theme, brand: Option<&Path>) -> Result<Vec<File>, String> {
    let mut files: Vec<File> = Vec::new();
    for p in pages(docs)? {
        files.push((format!("{}.md", p.path), p.markdown.clone().into_bytes()));
        files.push((format!("{}.html", p.path), html_page(docs, theme, &p).into_bytes()));
    }
    for lang in Lang::ALL {
        files.push((format!("{}/search.json", lang.slug()), search_index(docs, lang)?.into_bytes()));
        files.push((format!("llms-full-{}.txt", lang.slug()), llms::full(docs, lang)?.into_bytes()));
    }
    files.push(("llms.txt".into(), llms::index(docs).into_bytes()));
    files.push(("assets/site.css".into(), theme.css.clone().into_bytes()));
    files.push(("assets/site.js".into(), theme.js.clone().into_bytes()));
    files.push((".nojekyll".into(), Vec::new()));
    let not_found = Page {
        path: "404".into(),
        lang: None,
        title: "Page not found".into(),
        description: "This page does not exist.".into(),
        markdown: "# Page not found\n\nThere is no page here. The [home page](index.md) lists every language; in each, the reference has a page per interface at `<language>/reference/<Interface>.html`.\n".into(),
        nav_key: String::new(),
    };
    files.push(("404.html".into(), html_page(docs, theme, &not_found).into_bytes()));
    if let Some(brand) = brand {
        for (from, to) in [
            ("fonts/inter/Inter_400Regular.ttf", "assets/fonts/Inter-Regular.ttf"),
            ("fonts/inter/Inter_700Bold.ttf", "assets/fonts/Inter-Bold.ttf"),
            ("fonts/poppins/Poppins_700Bold.ttf", "assets/fonts/Poppins-Bold.ttf"),
            ("fonts/inter/OFL.txt", "assets/fonts/Inter-OFL.txt"),
            ("fonts/poppins/OFL.txt", "assets/fonts/Poppins-OFL.txt"),
            ("logos/margen-lockup-light.svg", "assets/margen-lockup-light.svg"),
            ("logos/margen-lockup-dark.svg", "assets/margen-lockup-dark.svg"),
            ("logos/margen-symbol-green.svg", "assets/margen-symbol-green.svg"),
            ("favicons/favicon.svg", "assets/favicon.svg"),
            ("favicons/favicon-32.png", "assets/favicon-32.png"),
            ("favicons/favicon-180.png", "assets/apple-touch-icon.png"),
        ] {
            let bytes = std::fs::read(brand.join(from)).map_err(|e| format!("cannot read {}: {e}", brand.join(from).display()))?;
            files.push((to.to_string(), bytes));
        }
    }
    files.sort_by(|a, b| a.0.cmp(&b.0));
    Ok(files)
}
