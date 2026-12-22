// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The home page. Its words and drawings are in `docs/site/theme/home.html`; its demo is real: every line of code comes
//! from a program that ran in that language (`demo` in `docs/site/programs`), and the picture is the one it drew.

use crate::lang::Lang;
use crate::markdown::escape;
use crate::site::json_string;
use crate::Docs;
use std::fmt::Write;

/// The steps of the demo, as marked in each `demo` program: the mark, then what the button says.
const STEPS: &[(&str, &str)] = &[("open", "Open a page"), ("draw", "Draw it"), ("add", "Add a lemon"), ("tap", "React to a tap")];

/// The members shown on the "API" tile, by interface.
const TILE: &[(&str, &str)] = &[("Element", "getAttribute"), ("Element", "classList"), ("Node", "appendChild")];

/// Fills the home page's template. The page stands at the site's root.
pub fn fill(docs: &Docs, template: &str) -> Result<String, String> {
    let mut data = String::from("{");
    let mut lines = String::new();
    let mut buttons = String::new();
    let mut tile = String::new();
    for (n, lang) in Lang::SHOWN.into_iter().enumerate() {
        let demo = docs.programs.get(lang, "demo").ok_or_else(|| format!("docs/site/programs: no `demo` program for {}", lang.title()))?;
        let step = |name: &str| demo.steps.iter().find(|(s, _)| s == name).map(|(_, code)| code.replace('\n', " ")).ok_or_else(|| format!("{}: no [step {name}] mark", demo.file));
        let code: Vec<String> = STEPS.iter().map(|(s, _)| step(s)).collect::<Result<_, _>>()?;
        let calls: Vec<String> = TILE.iter().filter_map(|(i, m)| docs.surface.declarations(lang, i, m)).map(|d| d[0].name.clone()).collect();
        let list = |items: &[String]| items.iter().map(|s| json_string(s)).collect::<Vec<_>>().join(",");
        write!(data, "{}{}:{{\"name\":{},\"file\":{},\"steps\":[{}],\"calls\":[{}]}}", if n > 0 { "," } else { "" }, json_string(lang.slug()), json_string(lang.title()), json_string(&demo.file), list(&code), list(&calls)).unwrap();
        // Without JavaScript the buttons are links to the languages, and the panel shows the first language.
        write!(buttons, "<a href=\"{0}/index.html\" data-lang=\"{0}\"><img src=\"assets/logos/{0}.svg\" alt=\"\">{1}</a>", lang.slug(), lang.title()).unwrap();
        if n == 0 {
            for ((name, label), code) in STEPS.iter().zip(&code) {
                write!(lines, "<button class=\"ln\" type=\"button\" data-step=\"{name}\"><svg aria-hidden=\"true\"><use href=\"#i-{name}\"/></svg><span><b>{label}</b><code>{}</code></span></button>", escape(code)).unwrap();
            }
            tile = calls.iter().map(|c| format!("<code>{}</code>", escape(c))).collect();
        }
    }
    data.push('}');
    // The size on the "Layout" drawing is what the layout engine answers for that very box.
    let size = docs.programs.get(Lang::Rust, "home-size").and_then(|p| p.output.clone()).ok_or("docs/site/programs: `home-size` has no recorded result")?;
    let mut template = template.to_string();
    for tile in ["interfaces", "images", "renderer", "tools"] {
        let badge = crate::status::badge(docs, tile)?;
        let shown = if badge.is_empty() { badge } else { format!("<span class=\"badge\">{}</span>", escape(&badge)) };
        let mark = format!("{{{{badge {tile}}}}}");
        if !template.contains(&mark) {
            return Err(format!("docs/site/theme/home.html: the tile {tile:?} has no {mark}"));
        }
        template = template.replace(&mark, &shown);
    }
    Ok(template
        .replace("{{languages}}", &buttons)
        .replace("{{lines}}", &lines)
        .replace("{{calls}}", &tile)
        .replace("{{size}}", size.trim())
        .replace("{{demo}}", &data.replace("</", "<\\/")))
}

/// The home page as Markdown, for agents and for people who read without a browser.
pub fn markdown() -> String {
    let mut out = String::from("# Margen\n\n**HTML and CSS for any program.** Build interfaces, make images and edit pages from your own code. No browser needed.\n\n## Pick your language\n\n");
    for lang in Lang::SHOWN {
        writeln!(out, "- [{0}]({1}/index.md): [install]({1}/install.md), [quickstart]({1}/quickstart.md), [reference]({1}/reference/index.md)", lang.title(), lang.slug()).unwrap();
    }
    out.push_str("\n## Then\n\n- [Learn Margen](learn/index.md)\n- [Status](status.md): what works today\n");
    out
}
