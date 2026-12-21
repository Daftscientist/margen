//! For agents: `llms.txt`, an index of every page as Markdown (the format of llmstxt.org), and one
//! `llms-full-<language>.txt` per language with every guide and reference page of that language in one file.

use crate::lang::Lang;
use crate::{guides, pages, Docs};
use std::fmt::Write;

/// `llms.txt`.
pub fn index(docs: &Docs) -> String {
    let mut o = String::new();
    let _ = writeln!(o, "# Margen\n");
    let _ = writeln!(
        o,
        "> Margen is a native, modular layout engine: HTML and CSS without the browser. Its API is the web's own DOM and CSSOM, in Rust, C, C++, Python and Bun, plus a Window you create with the engines you choose (Style, Layout) and output functions (boxes, record, rasterize).\n"
    );
    let _ = writeln!(
        o,
        "Every page below is Markdown. Pages exist in five languages at the same paths: `<language>/guides/<guide>.md` and `<language>/reference/<Interface>.md`, where `<language>` is one of {}; a member is the `#<webName>` anchor of its interface's page (`python/reference/Element.md#getAttribute`). Names follow each language: snake_case in Rust, C++ and Python, the web's names in Bun, `margen_<interface>_<member>` in C. Members marked available are generated in the C ABI; `Window`, the engines and the output functions are designed, not implemented yet.\n",
        Lang::ALL.iter().map(|l| format!("`{}`", l.slug())).collect::<Vec<_>>().join(", ")
    );
    let _ = writeln!(o, "## Whole reference in one file\n");
    for l in Lang::ALL {
        let _ = writeln!(o, "- [{} reference, complete](llms-full-{}.txt): every guide and every interface page for {}", l.title(), l.slug(), l.title());
    }
    let _ = writeln!(o, "\n## Guides\n");
    for g in &docs.guides {
        let links: Vec<String> = g.languages.iter().map(|l| format!("[{}]({}/guides/{}.md)", l.title(), l.slug(), g.slug)).collect();
        let _ = writeln!(o, "- {}: {} ({})", g.title, g.summary, links.join(", "));
    }
    let _ = writeln!(o, "\n## Reference\n");
    for l in Lang::ALL {
        let _ = writeln!(o, "- [{} reference index]({}/reference/index.md): every interface by package", l.title(), l.slug());
    }
    let _ = writeln!(o, "\n## Interfaces\n");
    for i in docs.api.interfaces.values() {
        let links: Vec<String> = Lang::ALL.iter().map(|l| format!("[{}]({}/reference/{}.md)", l.title(), l.slug(), i.name)).collect();
        let _ = writeln!(o, "- {}: {} ({})", i.name, pages::summary_of(docs, i), links.join(", "));
    }
    o
}

/// `llms-full-<language>.txt`: the language's home, guides, reference index and every interface page.
pub fn full(docs: &Docs, lang: Lang) -> Result<String, String> {
    let mut o = String::new();
    let _ = writeln!(
        o,
        "# Margen API documentation for {} (complete)\n\nEvery guide and every reference page of the {} documentation, one after the other. Each page starts with a line `Page: <path>`; the same page is on the site at that path.\n",
        lang.title(),
        lang.title()
    );
    let sep = |o: &mut String, path: &str| {
        let _ = writeln!(o, "\n---\n\nPage: {path}\n");
    };
    for g in docs.guides.iter().filter(|g| g.languages.contains(&lang)) {
        sep(&mut o, &format!("{}/guides/{}.md", lang.slug(), g.slug));
        o.push_str(&guides::render(&docs.api, g, lang)?);
    }
    sep(&mut o, &format!("{}/reference/index.md", lang.slug()));
    o.push_str(&pages::reference_index(docs, lang));
    for i in docs.api.interfaces.values() {
        sep(&mut o, &format!("{}/reference/{}.md", lang.slug(), i.name));
        o.push_str(&pages::interface_page(docs, lang, i));
    }
    Ok(o)
}
