// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The home page. Its words and drawings are in `docs/site/theme/home.html`; its demo is real: every line of code comes
//! from a program that ran in that language (`demo` in `docs/site/programs`), and the picture is the one it drew.

use crate::lang::Lang;
use crate::markdown::escape;
use crate::Docs;
use margen_bindgen::naming;
use std::fmt::Write;

/// The steps of the demo, as marked in each `demo` program: the mark, then what the button says.
const STEPS: &[(&str, &str)] = &[("open", "Open a page"), ("draw", "Draw it"), ("add", "Add a lemon"), ("tap", "React to a tap")];

/// The members shown on the "API" tile, by interface.
const TILE: &[(&str, &str)] = &[("Element", "getAttribute"), ("Element", "classList"), ("Node", "appendChild")];

/// Fills the home page's template. The page stands at the site's root.
///
/// The demo is there in every language, one behind the other: `home.css` shows the language that `<html data-chosen>`
/// names. So the page is right from its first paint, and nothing moves when you choose another language.
pub fn fill(docs: &Docs, template: &str) -> Result<String, String> {
    let mut buttons = String::new();
    let mut quickstarts = String::new();
    let mut tabs = Vec::new();
    let mut codes: Vec<Vec<String>> = vec![Vec::new(); STEPS.len()];
    let mut tiles = Vec::new();
    // Longest first: `margen_event_target_` before `margen_event_`.
    let mut objects: Vec<String> = docs.surface.interfaces(Lang::C).iter().map(|i| format!("margen_{}_", naming::snake(i))).collect();
    objects.sort_by_key(|o| std::cmp::Reverse(o.len()));
    for lang in Lang::SHOWN {
        let (slug, title) = (lang.slug(), lang.title());
        let demo = docs.programs.get(lang, "demo").ok_or_else(|| format!("docs/site/programs: no `demo` program for {title}"))?;
        for ((name, _), codes) in STEPS.iter().zip(&mut codes) {
            let code = demo.steps.iter().find(|(s, _)| s == name).map(|(_, code)| code.replace('\n', " ")).ok_or_else(|| format!("{}: no [step {name}] mark", demo.file))?;
            codes.push(format!("<code data-for=\"{slug}\">{}</code>", paint(&code, &objects)));
        }
        write!(buttons, "<a href=\"{slug}/index.html\" data-lang=\"{slug}\"><img src=\"assets/logos/{slug}.svg\" alt=\"\">{title}</a>").unwrap();
        write!(quickstarts, "<a href=\"{slug}/quickstart.html\" aria-label=\"{title} quickstart\"><img src=\"assets/logos/{slug}.svg\" alt=\"\"></a>").unwrap();
        tabs.push(format!("<div class=\"tab\" data-for=\"{slug}\"><img src=\"assets/logos/{slug}.svg\" alt=\"\"><span class=\"file\">{}</span><a class=\"read\" href=\"{slug}/index.html\">Start with {title}</a></div>", escape(&demo.file)));
        let calls: String = TILE.iter().filter_map(|(i, m)| docs.surface.declarations(lang, i, m)).map(|d| format!("<code>{}</code>", escape(&d[0].name))).collect();
        tiles.push(format!("<div class=\"api\" data-for=\"{slug}\">{calls}</div>"));
    }
    // The page starts at the first step, so that nothing changes size when the script arrives.
    let lines: String = STEPS.iter().zip(&codes).map(|((name, label), codes)| format!("<button class=\"ln\" type=\"button\" data-step=\"{name}\" aria-pressed=\"{}\"><svg aria-hidden=\"true\"><use href=\"#i-{name}\"/></svg><span><b>{label}</b><span class=\"each\">{}</span></span></button>", *name == "open", codes.concat())).collect();
    // A reader sees the words of one language, so the others do not count (limits.rs).
    let one_of = |parts: &[String]| format!("{}<!-- other languages -->{}<!-- /other languages -->", parts[0], parts[1..].concat());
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
        .replace("{{tabs}}", &one_of(&tabs))
        .replace("{{quickstarts}}", &quickstarts)
        .replace("{{calls}}", &one_of(&tiles))
        .replace("{{size}}", size.trim()))
}

/// The lengths from which a call's name moves to a line of its own, and from which it does not even fit that: then it
/// breaks once, between the object and what it does.
const LONG_NAME: usize = 26;
const TOO_LONG_NAME: usize = 36;

/// Colours a line of the demo and lets it break where a reader would break it: before a call and after its bracket, but
/// not inside a name, in `S("text")` or in an option such as `--width`. `objects` are the beginnings of C's names, such as
/// `margen_element_`.
fn paint(code: &str, objects: &[String]) -> String {
    let word = |c: char| c.is_ascii_alphanumeric() || c == '_';
    let mut out = String::new();
    let mut rest = code;
    let mut previous = 0;
    while let Some(first) = rest.chars().next() {
        let length = |more: &dyn Fn(char) -> bool| rest.find(|c| !more(c)).unwrap_or(rest.len());
        let end = match first {
            '"' => rest[1..].find('"').map_or(rest.len(), |n| n + 2),
            '-' if rest.starts_with("--") => length(&|c| word(c) || c == '-'),
            '-' if rest.starts_with("->") => 2,
            ':' if rest.starts_with("::") => 2,
            c if word(c) => length(&word),
            c => c.len_utf8(),
        };
        let (piece, after) = rest.split_at(end);
        let calls = |text: &str| { let n = text.find(|c| !word(c)).unwrap_or(text.len()); n > 0 && text[n..].starts_with('(') };
        let shown = escape(piece);
        match first {
            // An option in a command, whole.
            '"' => write!(out, "<i>{}</i>", shown.split(' ').map(|w| if w.contains("--") { format!("<span>{w}</span>") } else { w.into() }).collect::<Vec<_>>().join(" ")).unwrap(),
            '-' if piece.len() > 2 => write!(out, "<span>{shown}</span>").unwrap(),
            '(' if !after.starts_with(')') && previous != 1 => write!(out, "{shown}<wbr>").unwrap(),
            '.' | '-' | ':' if calls(after) => write!(out, "<wbr>{shown}").unwrap(),
            c if word(c) && calls(rest) => {
                let start = objects.iter().find(|o| piece.len() >= LONG_NAME && piece.starts_with(o.as_str())).map_or(0, |o| o.len());
                let name = if start > 0 { format!("{}<wbr>{}", &piece[..start], &piece[start..]) } else { shown };
                if start > 0 && piece.len() < TOO_LONG_NAME { write!(out, "<span class=\"call\"><u>{name}</u></span>").unwrap() } else { write!(out, "<u>{name}</u>").unwrap() }
            }
            _ => out.push_str(&shown),
        }
        previous = if word(first) { piece.len() } else { 0 };
        rest = after;
    }
    out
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

#[cfg(test)]
mod tests {
    #[test]
    fn code_breaks_where_a_reader_would_break_it() {
        let paint = |code| super::paint(code, &["margen_event_target_".to_string(), "margen_window_".to_string()]);
        assert_eq!(paint("page.add(\"a b\")"), "page<wbr>.<u>add</u>(<wbr><i>&quot;a b&quot;</i>)");
        assert_eq!(paint("a::new() x->id"), "a<wbr>::<u>new</u>() x-&gt;id");
        assert_eq!(paint("draw in.html --width 800"), "draw in.html <span>--width</span> 800");
        assert_eq!(paint("\"draw --scale 2\""), "<i>&quot;draw <span>--scale</span> 2&quot;</i>");
        assert_eq!(paint("margen_window_new(w)"), "<u>margen_window_new</u>(<wbr>w)");
        assert_eq!(paint("f(S(\"a\"))"), "<u>f</u>(<u>S</u>(<i>&quot;a&quot;</i>))");
        assert_eq!(paint("margen_window_get_style_now(w)"), "<span class=\"call\"><u>margen_window_<wbr>get_style_now</u></span>(<wbr>w)");
        assert_eq!(paint("margen_event_target_add_event_listener(b)"), "<u>margen_event_target_<wbr>add_event_listener</u>(<wbr>b)");
    }
}
